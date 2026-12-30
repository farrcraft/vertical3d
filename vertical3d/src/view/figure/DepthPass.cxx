/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "DepthPass.h"

#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/resource/Textures.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/StreamRing.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <cstring>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::view::figure {

namespace {

using Canvas = v3d::render::realtime::canvas::World;

const uint32_t vertexShader[] =
#include "shaders/figure_depth.vert.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

const uint32_t fragmentShader[] =
#include "shaders/figure_depth.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

/** What the buffers start at, in bytes. They grow for a figure that does not fit. **/
constexpr VkDeviceSize VERTEX_BYTES = 16ULL * 1024;
constexpr VkDeviceSize INDEX_BYTES = 8ULL * 1024;

};  // namespace

/**
 **/
DepthPass::DepthPass(const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context) :
    resources_(context->resources()),
    textures_(context->textures()),
    stream_(context->device(), context->ring(), { .vertexBytes = VERTEX_BYTES, .indexBytes = INDEX_BYTES }) {
    using v3d::render::realtime::vulkan::pipeline::Builder;
    Builder builder(context->device());
    builder.name("editor-figure-depth")
        .shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
        .shader(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader, sizeof(fragmentShader))
        .vertexBinding({ .binding = 0, .stride = sizeof(Vertex) })
        .vertexAttribute({ .location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(Vertex, position) })
        .vertexAttribute({ .location = 1, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(Vertex, uv) })
        .vertexAttribute({ .location = 2, .binding = 0, .format = VK_FORMAT_R32_SFLOAT, .offset = offsetof(Vertex, alpha) })
        // a figure is seen from either side
        .cull(VK_CULL_MODE_NONE)
        .depth(true, true)
        .set(context->frameUniforms()->layout())
        .set(textures_->layout())
        .push({ .stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT, .size = sizeof(std::uint32_t) })
        // nothing of what the shader gives, and all of what is there
        .blend(Builder::Blend{ .sourceColour = VK_BLEND_FACTOR_ZERO, .destinationColour = VK_BLEND_FACTOR_ONE, .sourceAlpha = VK_BLEND_FACTOR_ZERO,
            .destinationAlpha = VK_BLEND_FACTOR_ONE })
        .colourFormat(context->colourFormat())
        .depthFormat(context->depthFormat());
    pipeline_ = resources_->add(builder.build(context->pipelineCache()));
}

/**
 **/
DepthPass::~DepthPass() {
    resources_->release(pipeline_);
}

/**
 **/
void DepthPass::submit(const Canvas& canvas, v3d::render::realtime::frame::Pass* pass) {
    // both of the canvas's streams as one, the two-coloured after the other
    vertices_.clear();
    for (const Canvas::Vertex& vertex : canvas.vertices()) {
        vertices_.push_back({ .position = vertex.position, .uv = vertex.uv, .alpha = vertex.colour.a });
    }
    for (const Canvas::DarkVertex& vertex : canvas.darkVertices()) {
        vertices_.push_back({ .position = vertex.position, .uv = vertex.uv, .alpha = vertex.colour.a });
    }
    if (vertices_.empty() || canvas.indices().empty()) {
        return;
    }
    const VkDeviceSize vertexBytes = vertices_.size() * sizeof(Vertex);
    const VkDeviceSize indexBytes = canvas.indices().size() * sizeof(std::uint32_t);
    const v3d::render::realtime::vulkan::frame::StreamRing::Geometry claimed = stream_.claim({ .vertexBytes = vertexBytes, .indexBytes = indexBytes });
    claimed.vertices->write(vertices_.data(), vertexBytes);
    claimed.indices->write(canvas.indices().data(), indexBytes);

    for (const Canvas::Batch& batch : canvas.batches()) {
        if (batch.indices == 0 || batch.blend != Canvas::Blend::Normal) {
            continue;
        }
        v3d::render::realtime::frame::DrawItem item;
        item.pipeline = pipeline_;
        item.material = textures_->material();
        item.vertexBuffer = claimed.vertices->handle();
        item.vertexBufferOffset = batch.dark ? canvas.vertices().size() * sizeof(Vertex) : 0;
        item.indexBuffer = claimed.indices->handle();
        item.indexType = VK_INDEX_TYPE_UINT32;
        item.indices = batch.indices;
        item.firstIndex = batch.firstIndex;
        item.instances = 1;
        const std::uint32_t slot = textures_->slot(batch.texture);
        std::memcpy(item.push.data(), &slot, sizeof(slot));
        item.pushSize = sizeof(slot);
        pass->submit(item);
    }
}

};  // namespace v3d::editor::view::figure
