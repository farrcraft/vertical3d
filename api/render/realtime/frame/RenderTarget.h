/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/DepthBuffer.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/memory/Image.h>
#include <api/render/realtime/vulkan/pipeline/Sampler.h>
#include <api/render/realtime/vulkan/pipeline/Texture.h>

#include <vulkan/vulkan.h>

#include <cstdint>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime {
class DeviceContext;
};  // namespace v3d::render::realtime

namespace v3d::render::realtime::frame {

/**
 * An image a pass draws into that is not the swapchain's, and that a later pass samples.
 *
 * A target is created with sampled usage, and Recorder leaves it in
 * VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL once the last pass drawing into it has finished,
 * so a later pass can read what an earlier one rendered. A shadow map, a scene rendered
 * before it is graded, and a second view of one scene are all render targets.
 *
 * The caller gives the extent, and it does not follow the swapchain. A shadow map is sized by
 * the detail it needs, not by the window. To track the window, the app recreates the target
 * when WindowRenderer::beginFrame reports a new size.
 *
 * The colour format is given too, and is not taken from the swapchain. A pipeline under
 * dynamic rendering is built against the format of what it draws into, so a pass drawing
 * into a target of a different format needs a pipeline built for that format. A target
 * cannot adapt a pipeline at record time.
 *
 * recreate() replaces a target's images while a frame in flight may still draw into them or
 * read them. The images a target releases, on recreate() or on destruction, are therefore
 * retired through the Ring, not destroyed at once.
 *
 * A target holds one image, or one per frame in flight. With one per frame, a pass draws
 * into current() and what the previous frame drew is still readable at previous(). One
 * image cannot do that, because it would be read as last frame and written as this one at
 * once. The accessors that take no slot return current()'s.
 *
 * A depth-only target can have several layers, as the cascades of a shadow map do. A pass
 * draws into one layer, named by Pass::layer(), and a reader samples every layer as one
 * sampler2DArray.
 **/
class RenderTarget final {
 public:
    /**
     * What a target holds.
     **/
    struct Spec final {
        uint32_t width = 0;   /**< in pixels **/
        uint32_t height = 0;  /**< in pixels **/
        /**
         * The format of the colour image, or VK_FORMAT_UNDEFINED for none. A shadow map target
         * has sampled depth and no colour, and every colour accessor then returns null.
         **/
        VkFormat colour = VK_FORMAT_UNDEFINED;
        bool depth = false;  /**< whether to allocate a depth image the same size, for a pass that tests **/
        /**
         * Whether that depth image is also read by a later pass, as a shadow map is. It costs a
         * sampler and can change which depth format the device gives, so a pipeline drawing
         * into this has to be built against depthFormat(), not against
         * DepthBuffer::chooseFormat's default.
         **/
        bool sampledDepth = false;
        /**
         * One, or the ring's frames in flight for a target a pass reads the previous frame of.
         * Each image of a target with more than one starts cleared and readable, so previous()
         * can be read on the first frame.
         **/
        uint32_t images = 1;
        /**
         * How many layers the depth image has. More than one needs sampled depth and no
         * colour.
         **/
        uint32_t layers = 1;
    };

    /**
     * @param context the device to allocate on, and the ring that images recreate() releases
     *        are retired through
     * @param spec the size, images and layers the target holds
     * @throw std::runtime_error if allocation fails or either dimension is zero. A target with
     *        no colour and no sampled depth throws too, because it would have nothing to read.
     *        Images that are neither one nor the frames in flight throw, as does more than one
     *        layer with a colour image or without sampled depth
     **/
    RenderTarget(const DeviceContext& context, const Spec& spec);

    /**
     * The same, on a device and a ring named apart from a context, as a renderer holds them.
     **/
    RenderTarget(const boost::shared_ptr<vulkan::device::Device>& device, const boost::shared_ptr<vulkan::frame::Ring>& ring, const Spec& spec);

    /**
     **/
    ~RenderTarget();

    RenderTarget(const RenderTarget&) = delete;
    RenderTarget& operator=(const RenderTarget&) = delete;

    /**
     * Replace the images with new ones at the new size. The formats stay the same, so no
     * pipeline built against this target has to be rebuilt.
     *
     * The view and the sampler are new, so anything holding a descriptor set written
     * against the old ones has to write it again. A Resources texture registered
     * from the old images keeps them alive and goes on naming them, so it has to be
     * released and the target registered again.
     *
     * The new images are built before the old ones are released. When this throws, the target
     * keeps its old images, size and views, and stays usable.
     *
     * @throw std::runtime_error if either dimension is zero or the new allocation fails
     **/
    void recreate(uint32_t width, uint32_t height);

    /**
     * Clear every image to transparent black and the far plane, and leave each in the layout a
     * reader samples it in, as though a pass had drawn into it. A target read before any pass
     * has drawn into it then reads a defined image. It waits for nothing, and runs before the
     * next frame's passes.
     **/
    void clear();

    /**
     * @return how many images the target holds
     **/
    uint32_t images() const noexcept;

    /**
     * @return how many layers the depth image has
     **/
    uint32_t layers() const noexcept;

    /**
     * @return the slot the frame being built draws into: the Ring's frame() modulo images()
     **/
    uint32_t current() const noexcept;

    /**
     * @return the slot the frame before this one drew into, which is current() for a target of
     *         one image
     **/
    uint32_t previous() const noexcept;

    /**
     * @return the colour image, for the layout transitions either side of a pass
     **/
    VkImage image() const noexcept;

    /**
     * @return the view a pass attaches as its colour attachment, and that a descriptor
     *         set samples
     **/
    VkImageView view() const noexcept;

    /**
     * @return the sampler a descriptor set reads the view through
     **/
    VkSampler sampler() const noexcept;

    /**
     * @return the colour format, which a pipeline drawing into this has to be built against
     **/
    VkFormat format() const noexcept;

    /**
     * @return the size of the images
     **/
    const VkExtent2D& extent() const noexcept;

    /**
     * @return the depth image, or null when the target was made without one
     **/
    VkImage depthImage() const noexcept;

    /**
     * @return the view a pass attaches to draw into one layer of the depth image, or null when
     *         there is no depth or no such layer
     **/
    VkImageView depthView(uint32_t layer = 0) const noexcept;

    /**
     * @return the depth format, or VK_FORMAT_UNDEFINED when there is no depth image
     **/
    VkFormat depthFormat() const noexcept;

    /**
     * Recorder leaves a sampled depth image in a readable layout after its last pass.
     *
     * @return whether the depth image can be read as well as written
     **/
    bool sampledDepth() const noexcept;

    /**
     * One slot's depth image described as something Resources can own, so that a draw
     * item can name it as a material's texture and sample what was rendered into it. This is
     * how a shadow map is read.
     *
     * The same sharing rules as texture() apply. Its images are empty when the target carries
     * no depth, was not built to have it sampled, or has no such slot. A descriptor set
     * written against those would read an image with no sampled usage, which only the
     * validation layer reports.
     **/
    vulkan::pipeline::Texture depthTexture(uint32_t slot = 0) const;

    /**
     * One slot described as something Resources can own, so that a draw item can name
     * it as a material's texture and sample what was rendered into it. A target of more than
     * one image is registered once per slot, and a reader names current() or previous() each
     * frame.
     *
     * What is registered shares the target's image and sampler rather than copying them, so
     * whichever of the target and the registration releases them last frees them. This
     * returns a value rather than registering itself, because the caller owns the
     * registration and releases it.
     **/
    vulkan::pipeline::Texture texture(uint32_t slot = 0) const;

 private:
    /** The colour and depth attachments of a target, either of which may be null. **/
    struct Views {
        VkImageView colour = VK_NULL_HANDLE;
        VkImageView depth = VK_NULL_HANDLE;
    };

    /**
     * Clear what is attached to transparent black and the far plane, with no draws.
     **/
    static void clear(VkCommandBuffer commands, const Views& views, const VkExtent2D& extent);

    /**
     * Clear a slot's images. Each goes from undefined into the layout a pass draws in, and then
     * into the layout the recorder leaves a target in after its last pass. A slot no pass has
     * drawn into then looks like one a pass has. A null image is one the slot does not have, and
     * each depth view is one layer of the depth image.
     **/
    static void readied(VkCommandBuffer commands, VkImage colour, VkImageView colourView, VkImage depth,
        const std::vector<VkImageView>& depthViews, const VkExtent2D& extent);

    /**
     * One frame's images: the colour, and the depth when the target has one.
     **/
    struct Slot final {
        boost::shared_ptr<vulkan::memory::Image> image;
        boost::shared_ptr<vulkan::frame::DepthBuffer> depth;
    };

    /**
     * Build a full set of images at the given size and replace the current set with it. The
     * current set is only released once every new image exists.
     **/
    void create(uint32_t width, uint32_t height);

    /**
     * A colour image of the target's format.
     **/
    boost::shared_ptr<vulkan::memory::Image> createColour(const VkExtent2D& extent) const;

    /**
     * Clear every slot and leave it in the layout a reader samples it in, as though a pass had
     * drawn into it. A frame that reads previous() before anything has drawn then reads a
     * defined image rather than one in an undefined layout.
     **/
    void ready(const std::vector<Slot>& slots, const VkExtent2D& extent) const;

    /**
     **/
    void destroy();

    /**
     * @return the current slot, or a slot with no images when the target holds none. A
     *         constructed target always holds at least one.
     **/
    const Slot& slot() const noexcept;

    boost::shared_ptr<vulkan::device::Device> device_;
    boost::shared_ptr<vulkan::frame::Ring> ring_;
    VkFormat format_;
    uint32_t images_;
    uint32_t layers_;
    std::vector<Slot> slots_;
    boost::shared_ptr<vulkan::pipeline::Sampler> sampler_;
    VkExtent2D extent_;
    bool wantsDepth_;
    bool sampledDepth_;
};

};  // namespace v3d::render::realtime::frame
