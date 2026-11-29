/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/resource/Registry.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/pipeline/Pipeline.h>
#include <api/render/realtime/vulkan/pipeline/Texture.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>

#include "Material.h"

#include <boost/shared_ptr.hpp>

/**
 * What draw items name by handle, such as meshes, materials, textures and pipelines, and the
 * registries that own them.
 **/
namespace v3d::render::realtime::resource {

/**
 * Everything a draw item can name by handle, and the owner that destroys it.
 *
 * Draw items refer to resources by handle, not by pointer, so the sort key they carry is
 * stable. Handles need an owner that outlives the frames using a resource, and Resources is
 * that owner.
 *
 * A resource lives until it is released or the Resources is destroyed. Pipelines are built at
 * load time and are not released. A released material or texture keeps its slot until every
 * frame that may name it has finished, so its handle is never reused early.
 **/
class Resources final {
 public:
    /**
     * @param device the device everything registered here was created on
     * @param ring the frames in flight. Released resources are retired through it.
     **/
    Resources(const boost::shared_ptr<vulkan::device::Device>& device, const boost::shared_ptr<vulkan::frame::Ring>& ring);

    /**
     * Destroys every resource that was registered, in the order vulkan requires.
     **/
    ~Resources();

    Resources(const Resources&) = delete;
    Resources& operator=(const Resources&) = delete;

    /**
     * Take ownership of a pipeline, and of its layout when the pipeline owns it.
     **/
    PipelineHandle add(const vulkan::pipeline::Pipeline& pipeline);

    /**
     * Take ownership of a material. The descriptor set belongs to the pool it was
     * allocated from, so only the handle is recorded here.
     **/
    MaterialHandle add(const Material& material);

    /**
     * Stop addressing a pipeline, and destroy it once no frame can draw with it.
     *
     * Draw items queued before the release may name it, and are recorded into the frame
     * Ring::recording() names. The handle goes on resolving until that frame is submitted, and
     * resolves to nothing after. The pipeline, and its layout when it owns one, are destroyed
     * once that frame has finished.
     *
     * A release that cannot be queued leaves the pipeline registered, to be destroyed with the
     * Resources, and returns false.
     *
     * @return whether the handle referred to a pipeline not already released
     **/
    bool release(const PipelineHandle& handle) noexcept;

    /**
     * Stop addressing a material.
     *
     * Draw items queued before the release may name it, and are recorded into the frame
     * Ring::recording() names. The handle goes on resolving until that frame is submitted, and
     * resolves to nothing after. Its slot is freed once that frame has finished.
     *
     * The descriptor set belongs to the pool it came from, and whoever allocated it returns it
     * there.
     *
     * @return whether the handle referred to anything not already released
     **/
    bool release(const MaterialHandle& handle);

    /**
     * Stop addressing a texture.
     *
     * The handle resolves to nothing at once. A texture is resolved only to write a descriptor,
     * which may be bound after the frame. What it owns is destroyed, and its slot freed, once the
     * frame Ring::recording() names has finished.
     *
     * A material naming it has to be released as well, by whoever made it.
     *
     * @return whether the handle referred to anything not already released
     **/
    bool release(const TextureHandle& handle);

    /**
     * @return the pipeline the handle refers to, or nullptr. A released pipeline resolves
     *         until the frame its release was queued into is submitted.
     **/
    const vulkan::pipeline::Pipeline* pipeline(const PipelineHandle& handle) const;

    /**
     * @return the material the handle refers to, or nullptr. A released material resolves
     *         until the frame its release was queued into is submitted.
     **/
    const Material* material(const MaterialHandle& handle) const;

    /**
     * @return the texture the handle refers to, or nullptr once it is released
     **/
    const vulkan::pipeline::Texture* texture(const TextureHandle& handle) const;

    /**
     * @return how many pipelines are held. A released pipeline is counted until it is destroyed,
     *         once the frames that may draw with it have finished.
     **/
    std::size_t pipelineCount() const noexcept;

    /**
     * @return how many textures are held. A released texture is counted until it is destroyed,
     *         once the frames that may read it have finished.
     **/
    std::size_t textureCount() const noexcept;

 private:
    /**
     * Textures is the one way a texture is registered, so that every texture a draw reads by
     * slot has one.
     **/
    friend class Textures;

    /**
     * Take ownership of a texture and everything backing it.
     **/
    TextureHandle add(const vulkan::pipeline::Texture& texture);

    /**
     * Put another texture behind a handle, which goes on naming it.
     *
     * Draw items queued before now may read what the handle named, so that is destroyed once
     * the frame Ring::recording() names has finished.
     *
     * @return whether the handle referred to a texture not released
     **/
    bool replace(const TextureHandle& handle, const vulkan::pipeline::Texture& texture);

    /**
     * The registries a release's callback updates. The Ring may run the callback after the
     * Resources is destroyed, so each callback shares ownership of Held.
     **/
    struct Held final {
        Registry<PipelineTag, vulkan::pipeline::Pipeline> pipelines;
        Registry<MaterialTag, Material> materials;
        Registry<TextureTag, vulkan::pipeline::Texture> textures;
        /**< each released material, and the last frame it may be recorded into **/
        std::map<MaterialHandle, uint64_t> retiringMaterials;
        /**< each released pipeline, and the last frame it may be recorded into **/
        std::map<PipelineHandle, uint64_t> retiringPipelines;
        std::set<TextureHandle> retiringTextures;
    };

    boost::shared_ptr<vulkan::device::Device> device_;
    boost::shared_ptr<vulkan::frame::Ring> ring_;
    boost::shared_ptr<Held> held_;
};

};  // namespace v3d::render::realtime::resource
