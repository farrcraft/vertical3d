/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Capture.h"

#include <api/asset/Writer.h>
#include <api/image/Image.h>
#include <api/image/Writer.h>
#include <api/image/writer/Png.h>
#include <api/log/Logger.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/memory/Barriers.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/memory/BufferSpec.h>
#include <api/type/Failure.h>

#include "Ring.h"
#include "Swapchain.h"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::vulkan::frame {

/**
 **/
Capture::Capture(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Ring>& ring,
    const boost::shared_ptr<log::Logger>& logger) :
    device_(device),
    ring_(ring),
    logger_(logger),
    width_(0),
    height_(0),
    format_(VK_FORMAT_UNDEFINED),
    depth_(false) {
}

/**
 **/
Capture::Source::Source() noexcept :
image(VK_NULL_HANDLE),
extent{0, 0},
format(VK_FORMAT_UNDEFINED),
layout(VK_IMAGE_LAYOUT_UNDEFINED),
depth(false),
layer(0) {
}

/**
 **/
void Capture::record(VkCommandBuffer commands, const Source& source) {
    if (source.depth && source.format != VK_FORMAT_D32_SFLOAT) {
        throw std::runtime_error("A depth capture can only read a D32_SFLOAT image");
    }
    depth_ = source.depth;
    width_ = source.extent.width;
    height_ = source.extent.height;
    format_ = source.format;

    const VkDeviceSize bytes = static_cast<VkDeviceSize>(width_) * height_ * 4;
    if (!readback_ || readback_->size() < bytes) {
        const boost::shared_ptr<memory::Buffer> outgrown = readback_;
        readback_ = boost::make_shared<memory::Buffer>(device_, memory::BufferSpec{.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT, .bytes = bytes});
        if (outgrown) {
            ring_->retire([outgrown]() {});
        }
    }

    const VkImageAspectFlags aspect = depth_ ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    memory::record(commands, {memory::forReadback(source.image, aspect, source.layout)});

    VkBufferImageCopy region{};
    region.imageSubresource.aspectMask = aspect;
    region.imageSubresource.mipLevel = 0;
    region.imageSubresource.baseArrayLayer = source.layer;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {0, 0, 0};
    region.imageExtent = {width_, height_, 1};
    vkCmdCopyImageToBuffer(commands, source.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback_->handle(), 1, &region);

    memory::record(commands, {memory::afterReadback(source.image, aspect, source.layout)});
}

/**
 **/
void Capture::record(VkCommandBuffer commands, const Swapchain& swapchain, uint32_t image) {
    if (!swapchain.copyable()) {
        throw std::runtime_error("The swapchain images were created without TRANSFER_SRC usage and cannot be captured");
    }
    if (image >= swapchain.images().size()) {
        throw std::runtime_error("A swapchain capture names image " + std::to_string(image) + " of a chain of " +
            std::to_string(swapchain.images().size()));
    }
    Source source;
    source.image = swapchain.images()[image];
    source.extent = swapchain.extent();
    source.format = swapchain.format();
    source.layout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    record(commands, source);
}

/**
 **/
std::expected<void, v3d::type::Failure> Capture::write(std::string_view filename) {
    if (!readback_ || width_ == 0 || height_ == 0) {
        throw std::logic_error("A capture is written only once an image has been recorded");
    }
    if (depth_) {
        throw std::logic_error("A capture of depth is read with depth(), not written");
    }

    std::vector<unsigned char> pixels(static_cast<std::size_t>(width_) * height_ * 4);
    readback_->read(pixels.data(), static_cast<VkDeviceSize>(pixels.size()));

    image::writer::Png png;
    const image::Encoded encoded = png.encode(convert(pixels.data(), width_, height_, format_));
    if (!encoded) {
        return v3d::type::fail(std::format("A capture could not be encoded as a png: {}", encoded.error().reason));
    }
    if (const std::expected<void, v3d::type::Failure> written = v3d::asset::writeFile(std::string(filename), *encoded); !written) {
        return v3d::type::fail("A capture could not be written: " + written.error().reason);
    }

    logger_->get()->info("Wrote a {} x {} capture to {}", width_, height_, std::string(filename));
    return {};
}

/**
 **/
std::vector<float> Capture::depth() const {
    if (!readback_ || !depth_) {
        return std::vector<float>();
    }
    std::vector<float> depths(static_cast<std::size_t>(width_) * height_);
    readback_->read(depths.data(), static_cast<VkDeviceSize>(depths.size() * sizeof(float)));
    return depths;
}

/**
 **/
boost::shared_ptr<image::Image> Capture::convert(const unsigned char* pixels, uint32_t width, uint32_t height,
    VkFormat format) {
    boost::shared_ptr<image::Image> img = boost::make_shared<image::Image>(glm::uvec2(width, height), 32);

    const bool swizzle = format == VK_FORMAT_B8G8R8A8_UNORM || format == VK_FORMAT_B8G8R8A8_SRGB;

    unsigned char* out = img->data();
    const std::size_t texels = static_cast<std::size_t>(width) * height;
    for (std::size_t i = 0; i < texels; i++) {
        const std::size_t at = i * 4;
        out[at + 0] = swizzle ? pixels[at + 2] : pixels[at + 0];
        out[at + 1] = pixels[at + 1];
        out[at + 2] = swizzle ? pixels[at + 0] : pixels[at + 2];
        out[at + 3] = 255;
    }

    return img;
}

};  // namespace v3d::render::realtime::vulkan::frame
