/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/log/Logger.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/frame/StreamRing.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/pipeline/Cache.h>
#include <api/render/realtime/vulkan/pipeline/Formats.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Variants.h>
#include <api/render/realtime/vulkan/pipeline/Pipeline.h>
#include <api/render/realtime/renderer/Services.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <compare>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/vec4.hpp>

namespace v3d::render::realtime::renderer {

/**
 * The device side of the world space quad primitive.
 *
 * An app fills a canvas::World on the CPU during a tick. submit() uploads it into buffers of
 * the frame about to be recorded, and turns each of its batches into a draw item on a pass.
 * The buffers are per frame in flight, because the device may still be reading the previous
 * frame's buffers.
 *
 * A frame may submit any number of canvases, and each submission claims a pair of buffers of
 * its own from the StreamRing. They cannot share one pair: growing a buffer replaces the
 * allocation, which invalidates the handle every draw item already queued holds.
 *
 * **Textures and their descriptors belong to the context's Textures.** A world quad samples
 * through the same set 1 layout as a ui quad, so an atlas uploaded once serves both and there
 * is one descriptor pool rather than two. What differs is the vertex stage, which reads the
 * pass camera at set 0 instead of pushing a projection of its own.
 *
 * **Every quad blends premultiplied.** A batch names its blend and vertex format, which choose
 * its pipeline. Normal and additive pictures and text share one, and multiply and screen have
 * one each. Each of the three has a two-colour twin for pictures with a dark colour. A batch
 * whose texture is stored straight is premultiplied after sampling.
 *
 * **Colours are what the target holds**: display values, or linear light for an _SRGB or a
 * floating-point target. Text has its display weight in each. A floating-point target keeps
 * light above white, and there screen's scaling of what is behind a quad is held between 0 and 1.
 **/
class World final {
 public:
    /**
     * What the world quad pipelines are built against.
     **/
    struct Spec final {
        /**
         * The format of the image the pass draws into, which dynamic rendering needs at
         * pipeline creation because there is no render pass to take it from.
         **/
        VkFormat colour = VK_FORMAT_UNDEFINED;
        VkFormat depth = VK_FORMAT_UNDEFINED;  /**< the depth format, for the second of the two pipelines **/
    };

    /**
     * @param services the device, pipeline cache, resources, ring, frame uniforms and textures
     *        the quads are built on and drawn through. Every pipeline reads set 0. A world
     *        canvas is in world space, so the pass's camera is its only transform
     * @param spec the colour and depth formats the pipelines are built against
     * @throw std::runtime_error if the pipelines cannot be created
     **/
    World(const Services& services, const Spec& spec);

    /**
     **/
    ~World();

    World(const World&) = delete;
    World& operator=(const World&) = delete;

    /**
     * Upload a canvas and add a draw item to the pass for each of its batches.
     *
     * An empty canvas costs neither an upload nor a draw.
     *
     * @param canvas the geometry to draw, which is copied and not kept
     * @param pass where the draw items are submitted. Its camera is what the quads are
     *        drawn through, so a pass that never had one set draws them in clip space
     * @param layer the layer the items' sort key carries, which only has an effect in a
     *        pass that sorts
     * @param tint multiplied into the colour of every quad in the canvas as it is drawn. It
     *        lights a canvas kept across frames without building it again, and two submissions
     *        of one canvas can be lit differently. White leaves the colours alone
     **/
    void submit(const canvas::World& canvas, frame::Pass* pass, uint16_t layer = 0, const glm::vec4& tint = glm::vec4(1.0F));

 private:
    /**
     * The push constant block, laid out as world.vert and world.frag declare it. The tint is the
     * vertex stage's and the texture's slot the fragment stage's.
     **/
    struct Push final {
        glm::vec4 tint;
        uint32_t texture;
        uint32_t bands = 0;   /**< a curve batch's bands **/
        uint32_t mode = 0;    /**< 0 for a picture, 1 for glyphs drawn from their curves, 2 for a distance field **/
        uint32_t straight = 0;  /**< 1 when a picture's texture is stored straight **/
    };

    /**
     * What each buffer starts at, in bytes. They double from here when a canvas does not fit.
     **/
    static constexpr VkDeviceSize initialVertexBytes = 64ULL * 1024;
    static constexpr VkDeviceSize initialIndexBytes = 16ULL * 1024;

    /**
     * Compile the world quad pipeline for each blend and vertex format twice: once for a pass
     * with a depth attachment and once for a pass without. Dynamic rendering matches a pipeline
     * to the attachments of the pass it draws into.
     *
     * The ones built for a pass with depth **test without writing**. Solid geometry in front
     * of a quad hides it, and two blended quads do not cut holes in each other where their
     * transparent parts overlap.
     **/
    void createPipelines(const vulkan::pipeline::Formats & formats);

    /**
     * What the target a pipeline draws into holds, which chooses its fragment stage and how it
     * blends by screen.
     **/
    enum class Target : uint8_t {
        Display,        /**< display values **/
        Encoded,        /**< linear light, encoded as it is stored and cut off at white **/
        Float,          /**< linear light above white too, on a device that blends from two colours **/
        FloatOneColour  /**< the same on a device that does not, where a screened quad is held at white **/
    };

    /**
     * @return what a target of a colour format holds, on this device
     **/
    Target holds(VkFormat colour) const noexcept;

    /**
     * @return the fragment stage of one world quad pipeline
     **/
    static std::span<const uint32_t> fragmentStage(canvas::World::Blend blend, bool dark, Target target);

    /**
     * Compile one world quad pipeline.
     *
     * @param formats the attachment formats. A depth format of VK_FORMAT_UNDEFINED is for a
     *        pass without depth, and anything else is tested against.
     * @param blend Normal, Multiply or Screen. Additive is drawn by Normal's
     * @param dark whether the vertices carry a dark colour
     **/
    vulkan::pipeline::Pipeline createPipeline(const std::string& name, const vulkan::pipeline::Formats & formats, canvas::World::Blend blend,
        bool dark);

    /**
     * What tells the world quad pipelines apart. The first is whether the pass has a depth
     * attachment, which one with depth tests against without writing. The others are how a quad
     * is put on what is there, and whether its vertices carry a dark colour.
     **/
    struct Variant final {
        bool depth = false;
        canvas::World::Blend blend = canvas::World::Blend::Normal;
        bool dark = false;

        auto operator<=>(const Variant&) const = default;
    };

    boost::shared_ptr<vulkan::device::Device> device_;
    boost::shared_ptr<vulkan::pipeline::Cache> cache_;
    boost::shared_ptr<resource::Resources> resources_;
    boost::shared_ptr<vulkan::frame::Ring> ring_;
    boost::shared_ptr<vulkan::frame::FrameUniforms> uniforms_;
    boost::shared_ptr<resource::Textures> textures_;

    std::optional<resource::Variants<Variant>> pipelines_;

    boost::shared_ptr<vulkan::frame::StreamRing> stream_;  /**< what a frame's geometry is streamed through **/
};

};  // namespace v3d::render::realtime::renderer
