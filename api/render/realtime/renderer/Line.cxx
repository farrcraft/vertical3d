/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Line.h"

#include "Clip.h"

#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/StreamRing.h>
#include <api/render/realtime/vulkan/memory/Buffer.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>
#include <api/render/realtime/vulkan/pipeline/Formats.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>

namespace v3d::render::realtime::renderer {

namespace {

/**
 * The line pipeline's shader modules, compiled to SPIR-V at build time by glslc and
 * included here as the C initialiser lists its -mfmt=c writes, by v3d_add_shader in
 * cmake/v3dHelpers.cmake.
 **/
const uint32_t vertexShader[] =
#include "shaders/line.vert.inc"
;  // NOLINT(whitespace/semicolon)

const uint32_t fragmentShader[] =
#include "shaders/line.frag.inc"
;  // NOLINT(whitespace/semicolon)

};  // namespace

/**
 **/
Line::Line(const DeviceContext& context, const Spec& spec) :
    device_(context.device()),
    cache_(context.pipelineCache()),
    resources_(context.resources()),
    ring_(context.ring()),
    uniforms_(context.frameUniforms()) {
    stream_ = boost::make_shared<vulkan::frame::StreamRing>(device_, ring_, vulkan::frame::StreamRing::Sizes{.vertexBytes = initialVertexBytes, .indexBytes = 0});
    createPipelines({.colour = spec.colour, .depth = spec.depth});
}

/**
 **/
Line::~Line() {
    // the pipelines are released with their variants, and the buffers go with the shared
    // pointers holding them
}

/**
 **/
void Line::createPipelines(const vulkan::pipeline::Formats & formats) {
    const VkFormat colour = formats.colour;
    const VkFormat depth = formats.depth;
    pipelines_.emplace(resources_, std::vector<bool>{false, true}, [&](bool depthed) {
        vulkan::pipeline::Builder builder(device_);
        builder.name(depthed ? "line-depth" : "line")
            .shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
            .shader(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader, sizeof(fragmentShader))
            .vertexBinding({.binding = 0, .stride = sizeof(canvas::Line::Vertex)})
            .vertexAttribute({.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(canvas::Line::Vertex, position)})
            .vertexAttribute({.location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offsetof(canvas::Line::Vertex, colour)})
            .topology(VK_PRIMITIVE_TOPOLOGY_LINE_LIST)
            // a line has no facing to cull by
            .cull(VK_CULL_MODE_NONE)
            .set(uniforms_->layout())
            .colourFormat(colour);
        if (depthed) {
            // writes depth unless the pass says otherwise, so a near wireframe hides a far one
            builder.depth(true, true).depthWriteDynamic(true).depthFormat(depth);
        }
        return builder.build(cache_);
    });
}

/**
 **/
void Line::submit(const canvas::Line& canvas, frame::Pass* pass, uint16_t layer) {
    if (pass == nullptr || canvas.empty()) {
        return;
    }

    const VkDeviceSize vertexBytes = canvas.vertices().size() * sizeof(canvas::Line::Vertex);
    const boost::shared_ptr<vulkan::memory::Buffer> vertices = stream_->claim({.vertexBytes = vertexBytes, .indexBytes = 0}).vertices;
    vertices->write(canvas.vertices().data(), vertexBytes);

    // dynamic rendering matches a pipeline to the pass's attachments, so which of the two
    // is drawn with follows from whether the pass has a depth buffer
    const resource::PipelineHandle handle = pipelines_ ? pipelines_->pick(pass->depth()) : resource::PipelineHandle();

    for (const canvas::Line::Batch& batch : canvas.batches()) {
        if (batch.vertices == 0) {
            continue;
        }

        frame::DrawItem item;
        item.key.layer = layer;
        item.pipeline = handle;
        item.vertexBuffer = vertices->handle();
        // a line list is not indexed
        item.vertices = batch.vertices;
        item.firstVertex = batch.firstVertex;
        item.instances = 1;

        if (batch.clipped) {
            // the canvas clips in the image's pixels already, since a world space stream
            // has no transform that would carry a rectangle to the screen
            clip(&item, batch.clip);
        }

        pass->submit(item);
    }
}

};  // namespace v3d::render::realtime::renderer
