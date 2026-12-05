/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/type/Failure.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <expected>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::image {
class Image;
};  // namespace v3d::image

namespace v3d::render::realtime::vulkan::frame {

class Ring;
class Swapchain;

/**
 * A drawn image read back from the device and written out as a png: a presented frame from the
 * swapchain, or an offscreen target a pass drew into.
 *
 * Copying and writing are two calls because a queue submit sits between them. record() adds
 * the copy to the command buffer the frame is already being drawn into, and write() reads
 * the result once that frame's fence has signalled. The caller provides that wait, through a
 * fence it already waits on or a device wait. A record() with no write() after it is not
 * detected: the copy runs and is discarded.
 *
 * The readback allocation is made by the first record() and reused by every later one, so a
 * renderer that holds a Capture and never asks for one pays nothing for it. A record() of a
 * larger image replaces it, and retires the old one through the ring, because a copy recorded
 * earlier may still be writing into it.
 **/
class Capture final {
 public:
    /**
     * What a capture reads from. A swapchain image and a render target differ only in these
     * fields, so record() takes them, not either class.
     **/
    struct Source {
        Source() noexcept;

        VkImage image;         /**< the image to copy out of **/
        VkExtent2D extent;     /**< its size **/
        VkFormat format;       /**< its colour format, which decides the channel order **/
        VkImageLayout layout;  /**< what it is in when record() is called, and what it is left in **/
        /**
         * Whether to copy the depth aspect rather than colour. Only a D32_SFLOAT image can be
         * read this way, because its copy is one plain float per texel, which a test compares.
         * It is also the depth format the renderer prefers.
         **/
        bool depth;
        /** which layer of a layered image, such as one cascade of a shadow map **/
        uint32_t layer;
    };

    /**
     * @param device the device to allocate the readback buffer on
     * @param ring what paces the frames a copy is recorded into, which an outgrown readback
     *        buffer is retired through
     * @param logger where a written file is reported
     **/
    Capture(const boost::shared_ptr<device::Device>& device, const boost::shared_ptr<Ring>& ring,
        const boost::shared_ptr<log::Logger>& logger);

    ~Capture() = default;

    Capture(const Capture&) = delete;
    Capture& operator=(const Capture&) = delete;

    /**
     * Copy an image into the readback buffer.
     *
     * The image is handed back in the layout it arrived in, so an image that is captured is
     * used afterwards exactly as one that is not.
     *
     * @param commands a command buffer that is still recording
     * @param source the image to copy, with its size, format, layout and aspect
     * @pre the image is in source.layout, and what wrote it is an attachment write
     * @throw std::runtime_error for a depth source in a format other than D32_SFLOAT
     **/
    void record(VkCommandBuffer commands, const Source& source);

    /**
     * Copy an acquired swapchain image into the readback buffer.
     *
     * @param commands the buffer the frame was recorded into, still recording
     * @param swapchain the swapchain whose image is copied
     * @param image which of the swapchain's images was acquired
     * @pre the image is in PRESENT_SRC. Recorder::record leaves it there.
     * @throw std::runtime_error when the swapchain's images lack TRANSFER_SRC usage, because
     *        the surface does not support it (Swapchain::copyable() is false), or when image
     *        is not an index into the swapchain's images
     **/
    void record(VkCommandBuffer commands, const Swapchain& swapchain, uint32_t image);

    /**
     * Write what the last record() copied as a png.
     *
     * @pre the submit carrying that record() has completed
     * @return why no file was written: the copy could not be encoded, or the file could not be
     *         written
     * @throw std::logic_error when nothing has been recorded, or the last record() was of a
     *        depth source, which depth() reads instead
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> write(std::string_view filename);

    /**
     * What the last record() of a depth source copied, one float per pixel in row order.
     * Compared in a test rather than written as a png, because a picture of depth would round
     * it to the eight bits a png channel holds.
     *
     * @pre the submit carrying that record() has completed
     * @return the depths, or nothing when the last record() was not of a depth source
     **/
    std::vector<float> depth() const;

    /**
     * Turn a copied image into one the writers understand.
     *
     * A swapchain is commonly BGRA and a png is RGBA. The alpha a swapchain presents has no
     * meaning once the image has been composited, so it is written opaque.
     *
     * Needs no device, so a test can check the channel order without a swapchain.
     *
     * @param pixels one tightly packed 4 byte texel per pixel, as the copy left them
     * @param width the image's width in pixels
     * @param height the image's height in pixels
     * @param format the format the pixels were copied from. A B8G8R8A8 format has its red and
     *        blue swapped, and any other is read as RGBA
     **/
    static boost::shared_ptr<image::Image> convert(const unsigned char* pixels, uint32_t width, uint32_t height,
        VkFormat format);

 private:
    boost::shared_ptr<device::Device> device_;
    boost::shared_ptr<Ring> ring_;
    boost::shared_ptr<log::Logger> logger_;
    boost::shared_ptr<memory::Buffer> readback_;
    uint32_t width_;
    uint32_t height_;
    VkFormat format_;
    bool depth_;
};

};  // namespace v3d::render::realtime::vulkan::frame
