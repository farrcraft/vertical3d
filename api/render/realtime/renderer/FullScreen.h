/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/pipeline/Cache.h>
#include <api/render/realtime/vulkan/pipeline/DescriptorPool.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/renderer/Services.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::render::realtime::renderer {

/**
 * A pass over the whole of a target, one fragment per pixel. A triangle covers the target, and
 * the caller's fragment stage reads images bound at set 1. A colour grade is one, and so is any
 * other post pass, such as a blur, a tone map or a vignette.
 *
 * The images are the source, named as a material, so the item binds them the way any draw
 * binds a texture. Set 0 is declared, as every pipeline in the engine declares it, and need
 * not be read. The pass that draws it must name what it samples in Pass::reads(), so the
 * frame records whatever drew them first.
 *
 * A pass may also read push constants, which are given with each draw, for what changes from one
 * frame to the next.
 **/
class FullScreen final {
 public:
    /**
     * What one full-screen pipeline is.
     **/
    struct Spec final {
        std::string name;
        std::vector<uint32_t> fragment;  /**< SPIR-V. It reads uv at location 0 **/
        uint32_t sources = 1;            /**< combined image samplers at set 1, bindings 0 upwards **/
        VkFormat colour = VK_FORMAT_UNDEFINED;  /**< what the pass draws into **/
        /**
         * The depth format of the pass it is drawn in, which it neither tests nor writes but is
         * still built against, or undefined for a pass with no depth.
         **/
        VkFormat depth = VK_FORMAT_UNDEFINED;
        /**
         * The bytes of push constants the fragment stage reads, a multiple of 4 and at most
         * DrawItem::pushCapacity, or 0 for a stage that declares none.
         **/
        uint32_t push = 0;
    };

    /**
     * @param services the device, pipeline cache, resources, ring and frame uniforms the
     *        pipeline is built on
     * @param spec the fragment shader, how many images it samples, and the formats it draws into
     * @throw std::runtime_error if the pipeline cannot be built, names no source, or declares
     *        push constants of a size a draw cannot carry
     **/
    FullScreen(const Services& services, const Spec& spec);

    /**
     * Release the pipeline, which is destroyed once no frame draws with it.
     **/
    ~FullScreen();

    FullScreen(const FullScreen&) = delete;
    FullScreen& operator=(const FullScreen&) = delete;

    /**
     * Bind images as a source, each read through the sampler it was registered with. A depth
     * image is bound in DEPTH_READ_ONLY_OPTIMAL, the layout Recorder leaves a sampled depth
     * image in.
     *
     * A source names its images as they are now. After a target is resized or a texture is
     * released, make a new source, because the old one is not updated. Release a source before
     * the FullScreen is destroyed, because its set comes from the FullScreen's pool.
     *
     * @param textures one per binding the spec declared, in binding order
     * @return the material an item names
     * @throw std::runtime_error if the count is wrong or a handle names nothing
     **/
    resource::MaterialHandle source(const std::vector<resource::TextureHandle>& textures);

    /**
     * Release a source. Its set goes back to the pool through the Ring once no frame can read
     * it.
     *
     * @return whether there was anything to release
     **/
    bool release(const resource::MaterialHandle& source);

    /**
     * @param source what the draw reads
     * @param push the push constants, as many bytes as the spec declared. They are copied
     * @return the one draw that covers the pass
     * @throw std::runtime_error if push is not the size the spec declared
     **/
    frame::DrawItem item(const resource::MaterialHandle& source, std::span<const std::byte> push = {}) const;

    /**
     * Submit item() into a pass.
     *
     * @throw std::runtime_error if push is not the size the spec declared
     **/
    void submit(const resource::MaterialHandle& source, frame::Pass* pass, std::span<const std::byte> push = {}) const;

    /**
     * @return the pipeline
     **/
    resource::PipelineHandle pipeline() const noexcept;

 private:
    /**
     * How many sources each descriptor pool holds before DescriptorPool adds another. A source is
     * made when a target is created or resized, so a few cover most programs.
     **/
    static constexpr uint32_t setsPerPool = 8;

    boost::shared_ptr<vulkan::device::Device> device_;
    boost::shared_ptr<resource::Resources> resources_;
    boost::shared_ptr<vulkan::pipeline::DescriptorPool> sources_;
    uint32_t count_;
    uint32_t push_;  /**< the bytes of push constants each draw is given **/
    resource::PipelineHandle pipeline_;
};

};  // namespace v3d::render::realtime::renderer
