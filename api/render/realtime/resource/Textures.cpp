/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Textures.h"

#include <api/asset/Manager.h>
#include <api/asset/Worker.h>
#include <api/asset/media/kind/Image.h>
#include <api/image/Image.h>
#include <api/log/Logger.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/device/Result.h>
#include <api/render/realtime/frame/RenderTarget.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/memory/TextureFactory.h>
#include <api/render/realtime/vulkan/memory/Uploader.h>
#include <api/render/realtime/resource/Material.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/vulkan/pipeline/Sampler.h>
#include <api/render/realtime/vulkan/pipeline/Texture.h>
#include <api/render/realtime/vulkan/pipeline/TextureArray.h>
#include <api/type/Failure.h>

#include "Handle.h"
#include "UploadQueue.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <map>
#include <stdexcept>
#include <string>

#include <boost/make_shared.hpp>
#include <glm/vec2.hpp>

namespace v3d::render::realtime::resource {

/**
 **/
Textures::Textures(const boost::shared_ptr<vulkan::device::Device>& device,
    const boost::shared_ptr<Resources>& resources,
    const boost::shared_ptr<vulkan::frame::Ring>& ring,
    const boost::shared_ptr<vulkan::memory::Uploader>& uploader) :
    device_(device),
    resources_(resources),
    ring_(ring) {
    factory_ = boost::make_shared<vulkan::memory::TextureFactory>(device_, uploader);
    array_ = boost::make_shared<vulkan::pipeline::TextureArray>(device_, ring);

    Material array;
    array.set = array_->set();
    material_ = resources_->add(array);

    const unsigned char pixel[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    white_ = add(factory_->create({.data = pixel, .width = 1, .height = 1, .channels = 4}, vulkan::memory::TextureFactory::Encoding::Display,
        vulkan::pipeline::Sampler::Spec()));
}

/**
 **/
std::expected<TextureHandle, v3d::type::Failure> Textures::texture(const boost::shared_ptr<v3d::image::Image>& image,
    vulkan::memory::TextureFactory::Encoding encoding, const vulkan::pipeline::Sampler::Spec& sampler) {
    try {
        const TextureHandle handle = add(factory_->create(image, encoding, sampler));
        if (image && image->alpha() == v3d::image::Image::Alpha::Premultiplied) {
            premultiplied_.insert(handle);
        }
        return handle;
    } catch (const vulkan::device::Refused& refused) {
        return v3d::type::fail(refused.what());
    }
}

/**
 **/
std::expected<TextureHandle, v3d::type::Failure> Textures::texture(const unsigned char* pixels, uint32_t width, uint32_t height,
    uint32_t channels, const vulkan::pipeline::Sampler::Spec& sampler) {
    try {
        return add(factory_->create({.data = pixels, .width = width, .height = height, .channels = channels},
            vulkan::memory::TextureFactory::Encoding::Display, sampler));
    } catch (const vulkan::device::Refused& refused) {
        return v3d::type::fail(refused.what());
    }
}

/**
 **/
bool Textures::update(const TextureHandle& handle, const glm::uvec2& at, const vulkan::memory::TextureFactory::Pixels& pixels) {
    // a request still waiting shares the white texture's image, as the white texture does
    // with every untextured draw
    const auto request = requests_.find(handle);
    const bool waiting = request != requests_.end() && request->second.pending;
    const bool target = std::any_of(targets_.begin(), targets_.end(), [&handle](const auto& registered) { return registered.second == handle; });
    const vulkan::pipeline::Texture* texture = resources_->texture(handle);
    if (handle == white_ || waiting || target || texture == nullptr || !vulkan::memory::TextureFactory::fits(*texture->image, pixels, at.x, at.y)) {
        return false;
    }
    factory_->update(*texture->image, pixels, at.x, at.y);
    return true;
}

/**
 **/
std::expected<TextureHandle, v3d::type::Failure> Textures::texture(const vulkan::memory::TextureFactory::Texels& texels) {
    try {
        return add(factory_->create(texels));
    } catch (const vulkan::device::Refused& refused) {
        return v3d::type::fail(refused.what());
    }
}

/**
 **/
bool Textures::update(const TextureHandle& handle, const glm::uvec2& at, const vulkan::memory::TextureFactory::Texels& texels) {
    const vulkan::pipeline::Texture* texture = resources_->texture(handle);
    if (handle == white_ || texture == nullptr || !vulkan::memory::TextureFactory::fits(*texture->image, texels, at.x, at.y)) {
        return false;
    }
    factory_->update(*texture->image, texels, at.x, at.y);
    return true;
}

/**
 **/
void Textures::requestFrom(const boost::shared_ptr<asset::Manager>& assets, const boost::shared_ptr<asset::Worker>& worker,
    const boost::shared_ptr<log::Logger>& logger) {
    assets_ = assets;
    worker_ = worker;
    logger_ = logger;
}

/**
 **/
TextureHandle Textures::request(const std::string& path, vulkan::memory::TextureFactory::Encoding encoding,
    const vulkan::pipeline::Sampler::Spec& sampler, image::Image::Alpha alpha) {
    if (!assets_ || !worker_) {
        throw std::logic_error("Textures has no asset manager and worker to request " + path + " from");
    }
    const std::map<std::string, TextureHandle>::const_iterator known = requested_.find(path);
    if (known != requested_.end()) {
        return known->second;
    }

    // until the image arrives the handle names the white texture's image, and has no slot of its
    // own, so slot() gives the white texture's
    const TextureHandle handle = resources_->add(*resources_->texture(white_));
    requests_[handle] = Request{.path = path, .encoding = encoding, .sampler = sampler, .alpha = alpha};
    requested_[path] = handle;
    try {
        uploads_.post(worker_.get(), handle, [assets = assets_, path]() {
            // what the job throws is the reason the request's failure is logged with
            const std::expected<boost::shared_ptr<asset::media::kind::Image>, v3d::type::Failure> image =
                assets->load<asset::media::kind::Image>(path);
            if (!image) {
                throw std::runtime_error(image.error().reason);
            }
            return (*image)->image();
        });
    } catch (...) {
        release(handle);
        throw;
    }
    return handle;
}

/**
 **/
std::size_t Textures::poll(std::size_t budget) {
    return uploads_.poll(budget,
        [this](const TextureHandle& handle) {
            // a request released before its image arrived has nothing left to fill
            const std::map<TextureHandle, Request>::const_iterator found = requests_.find(handle);
            return found != requests_.end() && found->second.pending;
        },
        [this](const TextureHandle& handle, const boost::shared_ptr<image::Image>& image) {
            return fill(handle, image, &requests_.at(handle));
        },
        [this](const TextureHandle& handle, const std::string& reason) {
            const std::map<TextureHandle, Request>::iterator found = requests_.find(handle);
            if (logger_) {
                logger_->get()->error("The texture {} could not be loaded, and is drawn white: {}", found->second.path, reason);
            }
            // the handle keeps the white texture until it is released, and the path is free for
            // a request that reads the file again
            requested_.erase(found->second.path);
            requests_.erase(found);
        });
}

/**
 **/
std::size_t Textures::fill(const TextureHandle& handle, const boost::shared_ptr<image::Image>& image, Request* request) {
    if (!image) {
        throw std::runtime_error("the file holds no image");
    }
    const vulkan::pipeline::Texture texture = factory_->create(image, request->encoding, request->sampler);
    const uint32_t slot = place(texture);
    request->pending = false;
    // items queued before now were given the white texture's slot and draw white. Every one
    // submitted after reads the texture's own
    resources_->replace(handle, texture);
    slots_[handle] = slot;
    if (request->alpha == image::Image::Alpha::Premultiplied) {
        premultiplied_.insert(handle);
    }
    return static_cast<std::size_t>(image->width()) * image->height() * 4;
}

/**
 **/
TextureHandle Textures::texture(const frame::RenderTarget& target, uint32_t slot) {
    // a depth-only target has no colour to read, and a slot written against no image is a
    // validation error. It gets the white texture, as depthTexture() does for a target with
    // no depth to read
    if (target.view() == VK_NULL_HANDLE || slot >= target.images()) {
        return white_;
    }
    return registered(target.texture(slot));
}

/**
 **/
TextureHandle Textures::depthTexture(const frame::RenderTarget& target, uint32_t slot) {
    if (!target.sampledDepth() || slot >= target.images()) {
        return white_;
    }
    return registered(target.depthTexture(slot));
}

/**
 **/
TextureHandle Textures::registered(const vulkan::pipeline::Texture& texture) {
    VkImageView view = texture.image->view();
    const std::map<VkImageView, TextureHandle>::const_iterator found = targets_.find(view);
    if (found != targets_.end()) {
        return found->second;
    }
    const TextureHandle handle = add(texture);
    targets_[view] = handle;
    return handle;
}

/**
 **/
TextureHandle Textures::add(const vulkan::pipeline::Texture& texture) {
    const uint32_t slot = place(texture);
    TextureHandle handle;
    try {
        handle = resources_->add(texture);
    } catch (...) {
        array_->release(slot);
        ring_->retire([texture]() {});
        throw;
    }
    slots_[handle] = slot;
    return handle;
}

/**
 **/
uint32_t Textures::place(const vulkan::pipeline::Texture& texture) {
    try {
        return array_->add(texture.descriptor());
    } catch (...) {
        ring_->retire([texture]() {});
        throw;
    }
}

/**
 **/
TextureHandle Textures::white() const noexcept {
    return white_;
}

/**
 **/
MaterialHandle Textures::material() const noexcept {
    return material_;
}

/**
 **/
TextureHandle Textures::unslotted(const vulkan::pipeline::Texture& texture) {
    const TextureHandle handle = resources_->add(texture);
    unslotted_.insert(handle);
    return handle;
}

/**
 **/
uint32_t Textures::slot(const TextureHandle& handle) const {
    std::map<TextureHandle, uint32_t>::const_iterator found = slots_.find(handle);
    if (found == slots_.end()) {
        if (unslotted_.contains(handle)) {
            throw std::logic_error("A texture held without a slot was asked for its slot");
        }
        found = slots_.find(white_);
    }
    return found != slots_.end() ? found->second : 0;
}

/**
 **/
bool Textures::premultiplied(const TextureHandle& handle) const {
    return premultiplied_.contains(handle);
}

/**
 **/
VkDescriptorSetLayout Textures::layout() const noexcept {
    return array_->layout();
}

/**
 **/
uint32_t Textures::capacity() const noexcept {
    return array_->capacity();
}

/**
 **/
bool Textures::release(const TextureHandle& handle) {
    if (handle == white_) {
        return false;
    }

    const std::map<TextureHandle, Request>::const_iterator request = requests_.find(handle);
    if (request != requests_.end()) {
        // what the worker decodes for a request still pending finds nothing to fill
        requested_.erase(request->second.path);
        requests_.erase(request);
    }

    unslotted_.erase(handle);
    premultiplied_.erase(handle);
    const std::map<TextureHandle, uint32_t>::const_iterator found = slots_.find(handle);
    if (found != slots_.end()) {
        // items queued before the release were given this slot, so it is freed only once the
        // frame being queued has finished
        array_->release(found->second);
        slots_.erase(found);
    }
    for (std::map<VkImageView, TextureHandle>::const_iterator target = targets_.begin(); target != targets_.end(); ++target) {
        if (target->second == handle) {
            targets_.erase(target);
            break;
        }
    }

    return resources_->release(handle);
}

};  // namespace v3d::render::realtime::resource
