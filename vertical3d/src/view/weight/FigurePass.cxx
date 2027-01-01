/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FigurePass.h"

#include <api/animation/rig/Part.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/render/realtime/canvas/World.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/resource/Mesh.h>
#include <api/render/realtime/resource/Resources.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>
#include <vertical3d/src/scene/figure/Shape.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Bent.h>
#include <vertical3d/src/view/figure/Meshed.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <vulkan/vulkan.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "Shown.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::view::weight {

namespace {

using v3d::animation::rig::Part;

const uint32_t vertexShader[] =
#include "shaders/figure_weight.vert.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

const uint32_t fragmentShader[] =
#include "shaders/figure_weight.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

};  // namespace

/**
 **/
FigurePass::FigurePass(const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context) :
    device_(context->device()),
    uploader_(context->uploader()),
    ring_(context->ring()),
    resources_(context->resources()) {
    using v3d::render::realtime::vulkan::pipeline::Builder;
    Builder builder(device_);
    builder.name("editor-figure-weight")
        .shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
        .shader(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader, sizeof(fragmentShader))
        .vertexBinding({ .binding = 0, .stride = sizeof(Vertex) })
        .vertexAttribute({ .location = 0, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(Vertex, position) })
        .vertexAttribute({ .location = 1, .binding = 0, .format = VK_FORMAT_R32_SFLOAT, .offset = offsetof(Vertex, weight) })
        // a figure is seen from either side
        .cull(VK_CULL_MODE_NONE)
        .depth(true, false)
        .set(context->frameUniforms()->layout())
        .push({ .stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .size = sizeof(glm::mat4) })
        .blend(Builder::Blend{})
        .colourFormat(context->colourFormat())
        .depthFormat(context->depthFormat());
    pipeline_ = resources_->add(builder.build(context->pipelineCache()));
}

/**
 **/
FigurePass::~FigurePass() {
    for (auto& [id, upload] : uploads_) {
        retire(&upload);
    }
    resources_->release(pipeline_);
}

/**
 **/
void FigurePass::submit(const figure::Posed& posed, const scene::Scene::Revision& revision, const Shown& shown, const glm::mat4& place,
    v3d::render::realtime::frame::Pass* pass) {
    Upload& upload = uploads_[posed.figure->id()];
    upload.drawn = true;
    // another scene can have a figure of the same number at the same revision
    if (upload.figure.lock() != posed.figure || upload.revision != revision || upload.group != shown.group) {
        upload.figure = posed.figure;
        upload.revision = revision;
        upload.group = shown.group;
        fill(posed, shown);
        std::vector<Vertex> vertices;
        vertices.reserve(canvas_.vertices().size());
        for (const v3d::render::realtime::canvas::World::Vertex& vertex : canvas_.vertices()) {
            vertices.push_back({ .position = glm::vec2(vertex.position), .weight = vertex.uv.x });
        }
        // most changes to a scene leave a figure's weights and its pose as they were
        if (vertices != upload.vertices || canvas_.indices() != upload.indices) {
            retire(&upload);
            upload.vertices = std::move(vertices);
            upload.indices = canvas_.indices();
            if (!upload.indices.empty()) {
                upload.mesh = boost::make_shared<v3d::render::realtime::resource::Mesh>(device_, uploader_,
                    std::as_bytes(std::span<const Vertex>(upload.vertices)), static_cast<std::uint32_t>(upload.vertices.size()),
                    std::span<const std::uint32_t>(upload.indices));
                uploaded_++;
            }
        }
    }
    if (!upload.mesh) {
        return;
    }
    v3d::render::realtime::frame::DrawItem item;
    upload.mesh->describe(&item);
    item.pipeline = pipeline_;
    item.instances = 1;
    std::memcpy(item.push.data(), &place, sizeof(place));
    item.pushSize = sizeof(place);
    pass->submit(item);
}

/**
 **/
void FigurePass::fill(const figure::Posed& posed, const Shown& shown) {
    parts_.clear();
    canvas_.clear();
    for (const Part& part : posed.parts) {
        if (part.kind == Part::Kind::ClipStart || part.kind == Part::Kind::ClipEnd) {
            parts_.push_back(part);
            continue;
        }
        const std::optional<figure::Bent> mesh = figure::bentOf(posed, part);
        const std::optional<v3d::brep::Index> group = mesh ? shown.ofFigure(*mesh->geometry) : std::nullopt;
        if (!group) {
            continue;
        }
        Part& made = parts_.emplace_back(Part{ .kind = part.kind, .slot = part.slot, .attachment = part.attachment, .positions = part.positions,
            .indices = part.indices });
        for (const v3d::brep::Index vertex : scene::figure::vertexOfEach(*mesh->geometry)) {
            made.uvs.emplace_back(v3d::brep::weight::weightOf(*mesh->geometry, vertex, *group), 0.0F);
        }
    }
    figure_.draw(parts_, {}, glm::mat4(1.0F), &canvas_);
}

/**
 **/
void FigurePass::collect() {
    std::erase_if(uploads_, [this](auto& each) {
        Upload& upload = each.second;
        if (!upload.drawn) {
            retire(&upload);
            return true;
        }
        upload.drawn = false;
        return false;
    });
}

/**
 **/
std::size_t FigurePass::uploads() const noexcept {
    return uploaded_;
}

/**
 **/
void FigurePass::retire(Upload* upload) {
    if (!upload->mesh) {
        return;
    }
    boost::shared_ptr<v3d::render::realtime::resource::Mesh> mesh = std::move(upload->mesh);
    upload->mesh.reset();
    ring_->retire([mesh]() mutable { mesh.reset(); });
}

};  // namespace v3d::editor::view::weight
