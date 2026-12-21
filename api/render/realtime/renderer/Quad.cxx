/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Quad.h"

#include "Clip.h"

#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/renderer/internal/TextModes.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/StreamRing.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>
#include <api/render/realtime/vulkan/pipeline/Formats.h>
#include <api/render/realtime/vulkan/pipeline/Pipeline.h>
#include <api/render/realtime/renderer/Services.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::renderer {

namespace {

/**
 * The quad pipeline's shader modules, compiled to SPIR-V at build time by glslc and
 * included here as the C initialiser lists its -mfmt=c writes, by v3d_add_shader in
 * cmake/v3dHelpers.cmake.
 **/
const uint32_t vertexShader[] =
#include "shaders/quad.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t fragmentShader[] =
#include "shaders/quad.frag.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t linearFragmentShader[] =
#include "shaders/linear_quad.frag.inc"
;  // NOLINT(whitespace/semicolon)

};  // namespace

/**
 **/
Quad::Quad(const Services& services, const Spec& spec) :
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
Quad::~Quad() {
    // the pipelines are released with their variants, and the textures belong to the context's
    // Textures. The geometry buffers are owned here and are destroyed with it
}

/**
 **/
void Quad::createPipelines(const vulkan::pipeline::Formats & formats) {
    const VkFormat colour = formats.colour;
    const VkFormat depth = formats.depth;
    // a quad's colour is the colour that should appear. An _SRGB target encodes what is stored,
    // so for one of those the quad is decoded first and the encode gives the colour back
    const bool linear = vulkan::pipeline::encodesSrgb(colour);
    // the fragment stage writes premultiplied colour, laid over what is there by its alpha
    vulkan::pipeline::Builder::Blend over;
    over.sourceColour = VK_BLEND_FACTOR_ONE;
    pipelines_.emplace(resources_, std::vector<bool>{false, true}, [&](bool depthed) {
        vulkan::pipeline::Builder builder(device_);
        builder.name(depthed ? "quad-depth" : "quad")
            .shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
            .shader(VK_SHADER_STAGE_FRAGMENT_BIT, linear ? linearFragmentShader : fragmentShader,
                linear ? sizeof(linearFragmentShader) : sizeof(fragmentShader))
            .vertexBinding({.binding = 0, .stride = sizeof(canvas::Canvas::Vertex)})
            .vertexAttribute({.location = 0, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(canvas::Canvas::Vertex, position)})
            .vertexAttribute({.location = 1, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(canvas::Canvas::Vertex, uv)})
            .vertexAttribute({.location = 2, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offsetof(canvas::Canvas::Vertex, colour)})
            .vertexAttribute({.location = 3, .binding = 0, .format = VK_FORMAT_R32_UINT, .offset = offsetof(canvas::Canvas::Vertex, glyph)})
            .vertexAttribute({.location = 4, .binding = 0, .format = VK_FORMAT_R32_SFLOAT, .offset = offsetof(canvas::Canvas::Vertex, contrast)})
            // nothing 2D has a back face worth culling, and not culling means a caller cannot
            // get a quad's winding wrong and have it silently disappear
            .cull(VK_CULL_MODE_NONE)
            .set(uniforms_->layout())
            .set(textures_->layout())
            .push({.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .size = sizeof(Push)})
            .colourFormat(colour)
            .blend(over);
        if (depthed) {
            builder.depthFormat(depth);
        }
        return builder.build(cache_);
    });
}

/**
 **/
void Quad::submit(const canvas::Canvas& canvas, frame::Pass* pass, uint16_t layer) {
    if (pass == nullptr || canvas.empty()) {
        return;
    }

    const VkDeviceSize vertexBytes = canvas.vertices().size() * sizeof(canvas::Canvas::Vertex);
    const VkDeviceSize indexBytes = canvas.indices().size() * sizeof(uint32_t);
    const vulkan::frame::StreamRing::Geometry claimed = stream_->claim({.vertexBytes = vertexBytes, .indexBytes = indexBytes});
    const boost::shared_ptr<vulkan::memory::Buffer>& vertices = claimed.vertices;
    const boost::shared_ptr<vulkan::memory::Buffer>& indices = claimed.indices;

    vertices->write(canvas.vertices().data(), vertexBytes);
    indices->write(canvas.indices().data(), indexBytes);

    const glm::mat4 projection = canvas.projection();

    // dynamic rendering matches a pipeline to the pass's attachments, so which of the two
    // is drawn with follows from whether the pass has a depth buffer
    const resource::PipelineHandle handle = pipelines_ ? pipelines_->pick(pass->depth()) : resource::PipelineHandle();
    const vulkan::pipeline::Pipeline* pipeline = resources_->pipeline(handle);
    for (const canvas::Canvas::Batch& batch : canvas.batches()) {
        if (batch.indices == 0) {
            continue;
        }
        frame::DrawItem item;
        item.key.layer = layer;
        item.pipeline = handle;
        item.material = textures_->material();
        item.vertexBuffer = vertices->handle();
        item.indexBuffer = indices->handle();
        item.indexType = VK_INDEX_TYPE_UINT32;
        item.indices = batch.indices;
        item.firstIndex = batch.firstIndex;
        item.instances = 1;

        if (batch.clipped) {
            // the canvas clips in its own pixels, which are the image's because the ui is
            // drawn into a pass covering the whole image
            clip(&item, batch.clip);
        }

        if (pipeline != nullptr && pipeline->pushStages != 0) {
            Push constants;
            constants.projection = projection;
            // a run with bands draws curves, and the shader takes the curves from its texture
            if (batch.bands.valid()) {
                constants.text = internal::CURVES;
                constants.bands = textures_->slot(batch.bands);
            } else {
                constants.text = batch.text ? internal::DISTANCE : internal::PICTURE;
            }
            // an unset texture is the untextured case, drawn against white
            constants.texture = textures_->slot(batch.texture);
            constants.straight = textures_->premultiplied(batch.texture) ? 0U : 1U;
            std::memcpy(item.push.data(), &constants, sizeof(constants));
            item.pushSize = sizeof(constants);
        }

        pass->submit(item);
    }
}

};  // namespace v3d::render::realtime::renderer
