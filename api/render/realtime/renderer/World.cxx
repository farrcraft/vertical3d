/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "World.h"

#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/renderer/internal/TextModes.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/StreamRing.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>
#include <api/render/realtime/vulkan/pipeline/Formats.h>
#include <api/render/realtime/vulkan/pipeline/Pipeline.h>
#include <api/render/realtime/renderer/Services.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::render::realtime::renderer {

namespace {

/**
 * The world quad pipeline's shader modules, compiled to SPIR-V at build time by glslc and
 * included here as the C initialiser lists its -mfmt=c writes, by v3d_add_shader in
 * cmake/v3dHelpers.cmake.
 **/
const uint32_t vertexShader[] =
#include "shaders/world.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t fragmentShader[] =
#include "shaders/world.frag.inc"
;  // NOLINT(whitespace/semicolon)

// the fragment stages for a target that holds linear light, which correct text's coverage to its
// display weight: an _SRGB target, then a floating-point one
const uint32_t linearFragmentShader[] =
#include "shaders/linear_world.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t floatFragmentShader[] =
#include "shaders/float_world.frag.inc"
;  // NOLINT(whitespace/semicolon)

// the stages of a picture with a dark colour, which draw no text and so are the same for a target
// of light
const uint32_t darkVertexShader[] =
#include "shaders/dark_world.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t darkFragmentShader[] =
#include "shaders/dark_world.frag.inc"
;  // NOLINT(whitespace/semicolon)

// the fragment stages of a picture blended by screen into a floating-point target. The first of
// each pair writes a second colour for the blend, and the second holds the picture at white
const uint32_t screenFragmentShader[] =
#include "shaders/screen_world.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t clampedScreenFragmentShader[] =
#include "shaders/clamped_screen_world.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t darkScreenFragmentShader[] =
#include "shaders/dark_screen_world.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t clampedDarkScreenFragmentShader[] =
#include "shaders/clamped_dark_screen_world.frag.inc"
;  // NOLINT(whitespace/semicolon)

/**
 * @param twoColours whether the fragment stage writes a second colour, which stays between 0 and
 *        1, for screen to scale what is there by
 * @return the blend factors of a pipeline drawing premultiplied colour. Normal lays a colour
 *         over what is there, and an additive picture's alpha of 0 makes the same factors add
 *         it. Multiply scales what is there by the colour, and screen by its inverse. Each
 *         covers what is there by the colour's alpha, so the target's alpha is that of normal
 **/
vulkan::pipeline::Builder::Blend factors(canvas::World::Blend blend, bool twoColours) {
    vulkan::pipeline::Builder::Blend factors;
    factors.sourceColour = VK_BLEND_FACTOR_ONE;
    factors.destinationColour = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    factors.sourceAlpha = VK_BLEND_FACTOR_ONE;
    factors.destinationAlpha = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    if (blend == canvas::World::Blend::Multiply) {
        factors.sourceColour = VK_BLEND_FACTOR_DST_COLOR;
    } else if (blend == canvas::World::Blend::Screen) {
        factors.destinationColour = twoColours ? VK_BLEND_FACTOR_ONE_MINUS_SRC1_COLOR : VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
    }
    return factors;
}

/**
 * @return the name a pipeline is given, as a validation message or a capture shows it
 **/
std::string named(canvas::World::Blend blend, bool dark, bool depth) {
    std::string name = "world";
    if (blend == canvas::World::Blend::Multiply) {
        name += "-multiply";
    } else if (blend == canvas::World::Blend::Screen) {
        name += "-screen";
    }
    return name + (dark ? "-dark" : "") + (depth ? "-depth" : "");
}

};  // namespace

/**
 **/
World::World(const Services& services, const Spec& spec) :
    device_(services.device),
    cache_(services.pipelineCache),
    resources_(services.resources),
    ring_(services.ring),
    uniforms_(services.frameUniforms),
    textures_(services.textures) {
    stream_ = boost::make_shared<vulkan::frame::StreamRing>(device_, ring_, vulkan::frame::StreamRing::Sizes{.vertexBytes = initialVertexBytes, .indexBytes = initialIndexBytes});
    createPipelines({.colour = spec.colour, .depth = spec.depth});
}

/**
 **/
World::~World() {
    // the pipelines and their layouts belong to Resources, and the buffers go with the
    // shared pointers holding them
}

/**
 **/
void World::createPipelines(const vulkan::pipeline::Formats & formats) {
    const vulkan::pipeline::Formats flat{.colour = formats.colour};
    std::vector<Variant> variants;
    for (const bool depth : {false, true}) {
        for (const canvas::World::Blend blend : {canvas::World::Blend::Normal, canvas::World::Blend::Multiply, canvas::World::Blend::Screen}) {
            for (const bool dark : {false, true}) {
                variants.push_back({.depth = depth, .blend = blend, .dark = dark});
            }
        }
    }
    pipelines_.emplace(resources_, variants, [this, &flat, &formats](const Variant& variant) {
        return createPipeline(named(variant.blend, variant.dark, variant.depth), variant.depth ? formats : flat, variant.blend, variant.dark);
    });
}

/**
 **/
World::Target World::holds(VkFormat colour) const noexcept {
    if (!vulkan::pipeline::holdsLight(colour)) {
        return Target::Display;
    }
    if (vulkan::pipeline::encodesSrgb(colour)) {
        return Target::Encoded;
    }
    return device_->dualSourceBlend() ? Target::Float : Target::FloatOneColour;
}

/**
 **/
std::span<const uint32_t> World::fragmentStage(canvas::World::Blend blend, bool dark, Target target) {
    if (blend == canvas::World::Blend::Screen && target == Target::Float) {
        return dark ? std::span<const uint32_t>(darkScreenFragmentShader) : std::span<const uint32_t>(screenFragmentShader);
    }
    if (blend == canvas::World::Blend::Screen && target == Target::FloatOneColour) {
        return dark ? std::span<const uint32_t>(clampedDarkScreenFragmentShader) : std::span<const uint32_t>(clampedScreenFragmentShader);
    }
    if (dark) {
        return darkFragmentShader;
    }
    if (target == Target::Display) {
        return fragmentShader;
    }
    return target == Target::Encoded ? std::span<const uint32_t>(linearFragmentShader) : std::span<const uint32_t>(floatFragmentShader);
}

/**
 **/
vulkan::pipeline::Pipeline World::createPipeline(const std::string& name, const vulkan::pipeline::Formats & formats, canvas::World::Blend blend,
    bool dark) {
    const VkFormat colour = formats.colour;
    const VkFormat depth = formats.depth;
    const Target target = holds(colour);
    const std::span<const uint32_t> fragment = fragmentStage(blend, dark, target);
    vulkan::pipeline::Builder builder(device_);
    builder.name(name).shader(VK_SHADER_STAGE_FRAGMENT_BIT, fragment.data(), fragment.size_bytes());
    if (dark) {
        builder.shader(VK_SHADER_STAGE_VERTEX_BIT, darkVertexShader, sizeof(darkVertexShader))
            .vertexBinding({.binding = 0, .stride = sizeof(canvas::World::DarkVertex)})
            .vertexAttribute({.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(canvas::World::DarkVertex, position)})
            .vertexAttribute({.location = 1, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(canvas::World::DarkVertex, uv)})
            .vertexAttribute({.location = 2, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offsetof(canvas::World::DarkVertex, colour)})
            .vertexAttribute({.location = 3, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(canvas::World::DarkVertex, dark)});
    } else {
        builder.shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
            .vertexBinding({.binding = 0, .stride = sizeof(canvas::World::Vertex)})
            .vertexAttribute({.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(canvas::World::Vertex, position)})
            .vertexAttribute({.location = 1, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(canvas::World::Vertex, uv)})
            .vertexAttribute({.location = 2, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offsetof(canvas::World::Vertex, colour)})
            .vertexAttribute({.location = 3, .binding = 0, .format = VK_FORMAT_R32_UINT, .offset = offsetof(canvas::World::Vertex, glyph)})
            .vertexAttribute({.location = 4, .binding = 0, .format = VK_FORMAT_R32_SFLOAT, .offset = offsetof(canvas::World::Vertex, contrast)});
    }
    builder
        // a quad standing in the world is seen from whichever side the camera is on, and a
        // tile highlight is seen from above and below
        .cull(VK_CULL_MODE_NONE)
        .set(uniforms_->layout())
        .set(textures_->layout())
        .push({.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .size = sizeof(Push)})
        .colourFormat(colour)
        .blend(factors(blend, target == Target::Float));

    // tests, and does not write unless the pass says otherwise. The scene occludes a quad,
    // and a quad does not cut a hole in the one behind it where both are transparent
    if (depth != VK_FORMAT_UNDEFINED) {
        builder.depth(true, false).depthWriteDynamic(true).depthFormat(depth);
    }
    return builder.build(cache_);
}

/**
 **/
void World::submit(const canvas::World& canvas, frame::Pass* pass, uint16_t layer, const glm::vec4& tint) {
    if (pass == nullptr || canvas.empty() || !textures_) {
        return;
    }

    // the two vertex streams go into one buffer, the two-coloured after the other
    const VkDeviceSize plainBytes = canvas.vertices().size() * sizeof(canvas::World::Vertex);
    const VkDeviceSize darkBytes = canvas.darkVertices().size() * sizeof(canvas::World::DarkVertex);
    const VkDeviceSize indexBytes = canvas.indices().size() * sizeof(uint32_t);
    const vulkan::frame::StreamRing::Geometry claimed = stream_->claim({.vertexBytes = plainBytes + darkBytes, .indexBytes = indexBytes});
    if (plainBytes > 0) {
        claimed.vertices->write(canvas.vertices().data(), plainBytes);
    }
    if (darkBytes > 0) {
        claimed.vertices->write(canvas.darkVertices().data(), darkBytes, plainBytes);
    }
    claimed.indices->write(canvas.indices().data(), indexBytes);

    // a picture's colours are premultiplied, and so is the tint they are multiplied by
    const glm::vec4 premultipliedTint(glm::vec3(tint) * tint.a, tint.a);

    for (const canvas::World::Batch& batch : canvas.batches()) {
        if (batch.indices == 0) {
            continue;
        }
        // an unset texture is the untextured case, drawn against white
        // a run with bands draws curves, and the shader takes the curves from its texture
        uint32_t mode = batch.bands.valid() ? internal::CURVES : internal::PICTURE;
        if (batch.field) {
            mode = internal::DISTANCE;
        }
        const bool picture = mode == internal::PICTURE;
        const Push constants{.tint = picture ? premultipliedTint : tint, .texture = textures_->slot(batch.texture),
            .bands = batch.bands.valid() ? textures_->slot(batch.bands) : 0U, .mode = mode,
            .straight = picture && !textures_->premultiplied(batch.texture) ? 1U : 0U};

        // dynamic rendering matches a pipeline to the pass's attachments, so whether the pass has
        // a depth buffer chooses among the pipelines as the batch's blend and format do
        const resource::PipelineHandle handle =
            pipelines_ ? pipelines_->pick({.depth = pass->depth(), .blend = batch.blend, .dark = batch.dark}) : resource::PipelineHandle();

        frame::DrawItem item;
        item.key.layer = layer;
        item.pipeline = handle;
        item.material = textures_->material();
        item.vertexBuffer = claimed.vertices->handle();
        item.vertexBufferOffset = batch.dark ? plainBytes : 0;
        item.indexBuffer = claimed.indices->handle();
        item.indexType = VK_INDEX_TYPE_UINT32;
        item.indices = batch.indices;
        item.firstIndex = batch.firstIndex;
        item.instances = 1;
        std::memcpy(item.push.data(), &constants, sizeof(constants));
        item.pushSize = sizeof(constants);

        pass->submit(item);
    }
}

};  // namespace v3d::render::realtime::renderer
