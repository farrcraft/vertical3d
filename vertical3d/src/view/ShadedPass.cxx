/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "ShadedPass.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Layer.h>
#include <api/brep/Slots.h>
#include <api/brep/Triangulation.h>
#include <api/brep/weight/Edit.h>
#include <api/material/Material.h>
#include <api/render/realtime/DeviceContext.h>
#include <api/render/realtime/frame/DrawItem.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/frame/Pass.h>
#include <api/render/realtime/vulkan/device/Device.h>
#include <api/render/realtime/vulkan/frame/FrameUniforms.h>
#include <api/render/realtime/vulkan/frame/Ring.h>
#include <api/render/realtime/resource/Mesh.h>
#include <api/render/realtime/vulkan/pipeline/Builder.h>
#include <api/render/realtime/resource/Variants.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Shape.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Shading.h"
#include "ViewPort.h"
#include "weight/Shown.h"

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view {

namespace {

/**
 * How many indices a triangle has.
 **/
constexpr std::size_t CORNERS = 3;

const uint32_t vertexShader[] =
#include "shaders/shaded.vert.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

const uint32_t fragmentShader[] =
#include "shaders/shaded.frag.inc"
;  // NOLINT(whitespace/semicolon) - the initialiser it terminates is the include above

VkPolygonMode polygon(ViewPort::Fill fill) {
    switch (fill) {
        case ViewPort::Fill::Points:
            return VK_POLYGON_MODE_POINT;
        case ViewPort::Fill::Lines:
            return VK_POLYGON_MODE_LINE;
        case ViewPort::Fill::Fill:
            break;
    }
    return VK_POLYGON_MODE_FILL;
}

};  // namespace

/**
 **/
ShadedPass::ShadedPass(const boost::shared_ptr<v3d::render::realtime::DeviceContext>& context) :
    device_(context->device()),
    uploader_(context->uploader()),
    ring_(context->ring()),
    nonSolid_(context->device()->nonSolidFill()) {
    std::vector<Variant> variants;
    for (const std::size_t side : { FRONT, BACK }) {
        for (const ViewPort::Fill fill : { ViewPort::Fill::Points, ViewPort::Fill::Lines, ViewPort::Fill::Fill }) {
            variants.push_back({.side = side, .fill = fill});
        }
    }
    pipelines_.emplace(context->resources(), variants, [this, &context](const Variant& variant) {
        const std::size_t side = variant.side;
        const ViewPort::Fill fill = variant.fill;
        // a fill the device cannot draw is drawn filled, so its pipeline is the filled one
        const VkPolygonMode mode = nonSolid_ ? polygon(fill) : VK_POLYGON_MODE_FILL;
        v3d::render::realtime::vulkan::pipeline::Builder builder(device_);
        builder.name(side == FRONT ? "editor-shaded-front" : "editor-shaded-back")
            .shader(VK_SHADER_STAGE_VERTEX_BIT, vertexShader, sizeof(vertexShader))
            .shader(VK_SHADER_STAGE_FRAGMENT_BIT, fragmentShader, sizeof(fragmentShader))
            .vertexBinding({.binding = 0, .stride = sizeof(Vertex)})
            .vertexAttribute({.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(Vertex, position)})
            .vertexAttribute({.location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(Vertex, normal)})
            .vertexAttribute({.location = 2, .binding = 0, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offsetof(Vertex, colour)})
            .polygon(mode)
            // a triangle winds counter-clockwise seen from outside. A view mirrors x and its
            // projection flips y, so what reaches the rasterizer still winds counter-clockwise
            .cull(side == FRONT ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_FRONT_BIT, VK_FRONT_FACE_COUNTER_CLOCKWISE)
            .depth(true, true)
            .depthBias(true)
            .blend(false)
            .set(context->frameUniforms()->layout())
            .push({.stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .size = sizeof(Object)})
            .colourFormat(context->colourFormat())
            .depthFormat(context->depthFormat());
        return builder.build(context->pipelineCache());
    });
}

/**
 **/
ShadedPass::~ShadedPass() {
    for (auto& [key, upload] : uploads_) {
        retire(&upload);
    }
}

/**
 **/
void ShadedPass::submit(const scene::Scene& scene, const ViewPort::Display& display, v3d::render::realtime::frame::Pass* pass,
    const weight::Shown* weights, const scene::evaluation::Evaluation* evaluation) {
    if (pass == nullptr) {
        return;
    }
    const std::vector<Variant> sides = kept(display);
    if (sides.empty()) {
        return;
    }
    pass->depthBias(BIAS_CONSTANT, BIAS_SLOPE);

    const scene::evaluation::Evaluation found = evaluation != nullptr ? *evaluation : scene.evaluate();
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<scene::item::Mesh> mesh = as<scene::item::Mesh>(item);
        if (!mesh || !scene.shown(mesh->id()).views) {
            continue;
        }
        const scene::evaluation::Shape shape = found.shape(*mesh);
        const std::optional<v3d::brep::Index> group = weights == nullptr ? std::nullopt : weights->of(*shape.geometry);
        const Upload* uploaded = upload(shape, display.shading, group);
        if (uploaded == nullptr) {
            continue;
        }

        v3d::render::realtime::frame::DrawItem draw;
        uploaded->mesh->describe(&draw);
        draw.instances = 1;
        const glm::mat4 world = found.placed(mesh->id()).world;
        // weights take the place of the materials, so the whole mesh is one run
        const std::vector<std::pair<Run, glm::vec4>> runs = group ? std::vector<std::pair<Run, glm::vec4>>{ whole(*uploaded) } :
            worn(scene, *mesh, *shape.geometry, *uploaded);
        for (const auto& [run, material] : runs) {
            draw.firstIndex = run.first;
            draw.indices = run.count;
            const Object object{ .model = world, .material = material };
            std::memcpy(draw.push.data(), &object, sizeof(object));
            draw.pushSize = sizeof(object);
            for (const Variant& side : sides) {
                draw.pipeline = pipelines_ ? pipelines_->pick(side) : v3d::render::realtime::resource::PipelineHandle();
                pass->submit(draw);
            }
        }
    }
}

/**
 **/
std::vector<ShadedPass::Variant> ShadedPass::kept(const ViewPort::Display& display) {
    std::vector<Variant> sides;
    if (display.cull == ViewPort::Cull::None || display.cull == ViewPort::Cull::Back) {
        sides.push_back({ .side = FRONT, .fill = display.front });
    }
    if (display.cull == ViewPort::Cull::None || display.cull == ViewPort::Cull::Front) {
        sides.push_back({ .side = BACK, .fill = display.back });
    }
    return sides;
}

/**
 **/
std::pair<ShadedPass::Run, glm::vec4> ShadedPass::whole(const Upload& upload) {
    return { Run{ .count = upload.mesh->indexCount() }, glm::vec4(0.0F) };
}

/**
 **/
std::vector<std::pair<ShadedPass::Run, glm::vec4>> ShadedPass::worn(const scene::Scene& scene, const scene::item::Mesh& item, const v3d::brep::BRep& shape,
    const Upload& upload) {
    std::vector<std::pair<Run, glm::vec4>> made;
    bool dressed = false;
    const std::vector<std::string>& slots = shape.slots();
    for (const Run& run : upload.runs) {
        glm::vec4 colour(0.0F);
        if (run.slot && *run.slot < slots.size() && !item.materials().empty()) {
            if (const boost::shared_ptr<const v3d::material::Material> material = scene.material(item.material(slots[*run.slot]))) {
                colour = glm::vec4(colours_.baseOf(*material), 1.0F);
                dressed = true;
            }
        }
        made.emplace_back(run, colour);
    }
    if (!dressed) {
        return { whole(upload) };
    }
    return made;
}

/**
 **/
std::vector<ShadedPass::Run> ShadedPass::divide(const v3d::brep::BRep& mesh, std::vector<std::uint32_t>* indices) {
    if (mesh.slots().empty()) {
        return { { .count = static_cast<std::uint32_t>(indices->size()) } };
    }
    std::map<std::optional<v3d::brep::Index>, std::vector<std::uint32_t>> divided;
    std::size_t at = 0;
    for (v3d::brep::Index face = 0; face < mesh.faceCount(); face++) {
        const std::size_t end = std::min(at + (v3d::brep::triangulateFace(mesh, face).size() * CORNERS), indices->size());
        std::vector<std::uint32_t>& run = divided[v3d::brep::slotOf(mesh, face)];
        run.insert(run.end(), indices->begin() + static_cast<std::ptrdiff_t>(at), indices->begin() + static_cast<std::ptrdiff_t>(end));
        at = end;
    }
    std::vector<Run> runs;
    indices->clear();
    for (const auto& [slot, run] : divided) {
        if (!run.empty()) {
            runs.push_back({ .slot = slot, .first = static_cast<std::uint32_t>(indices->size()), .count = static_cast<std::uint32_t>(run.size()) });
            indices->insert(indices->end(), run.begin(), run.end());
        }
    }
    return runs;
}

/**
 **/
const ShadedPass::Upload* ShadedPass::upload(const scene::evaluation::Shape& shape, Shading shading, const std::optional<v3d::brep::Index>& group) {
    Upload& upload = uploads_[Key{ .geometry = shape.source.geometry.get(), .item = shape.source.item, .game = shape.source.game,
        .shading = shading, .group = group }];
    upload.drawn = true;
    // a mesh freed and another made at its address is another mesh, so the pointer alone is
    // not enough to say an upload is current
    if (upload.mesh && upload.source.lock() == shape.source.geometry && upload.revision == shape.revision) {
        return &upload;
    }
    retire(&upload);
    upload.source = shape.source.geometry;
    upload.revision = shape.revision;

    const v3d::brep::Normals normals = shading == Shading::Smooth ? v3d::brep::Normals::Stored : v3d::brep::Normals::Face;
    v3d::brep::Triangles triangles = group ? v3d::brep::triangulate(weighted(*shape.geometry, *group), normals) : v3d::brep::triangulate(*shape.geometry, normals);
    if (triangles.indices.empty()) {
        return nullptr;
    }
    std::vector<Vertex> vertices;
    vertices.reserve(triangles.positions.size());
    for (std::size_t index = 0; index < triangles.positions.size(); index++) {
        const glm::vec4 colour = triangles.colors.empty() ? surface : glm::vec4(glm::vec3(triangles.colors[index]), group ? 0.0F : 1.0F);
        vertices.push_back({ .position = triangles.positions[index], .normal = triangles.normals[index], .colour = colour });
    }
    upload.runs = divide(*shape.geometry, &triangles.indices);
    built_++;
    upload.mesh = boost::make_shared<v3d::render::realtime::resource::Mesh>(device_, uploader_,
        std::as_bytes(std::span<const Vertex>(vertices)), static_cast<std::uint32_t>(vertices.size()),
        std::span<const std::uint32_t>(triangles.indices));
    return &upload;
}

/**
 **/
v3d::brep::BRep ShadedPass::weighted(const v3d::brep::BRep& mesh, v3d::brep::Index group) {
    v3d::brep::BRep copy = mesh;
    std::vector<std::string> others;
    for (const v3d::brep::Layer& layer : copy.attributes().layers()) {
        if (layer.type == v3d::brep::Type::Color || layer.type == v3d::brep::Type::Uv) {
            others.push_back(layer.name);
        }
    }
    for (const std::string& name : others) {
        copy.attributes().remove(name);
    }
    if (copy.attributes().add(v3d::brep::Attributes::COLOR, v3d::brep::Domain::Point, v3d::brep::Type::Color, copy.vertexCount())) {
        std::vector<glm::vec4>& colours = *copy.attributes().values<glm::vec4>(v3d::brep::Attributes::COLOR);
        for (v3d::brep::Index vertex = 0; vertex < copy.vertexCount(); vertex++) {
            colours[vertex] = glm::vec4(v3d::brep::weight::weightOf(mesh, vertex, group), 0.0F, 0.0F, 0.0F);
        }
    }
    return copy;
}

/**
 **/
void ShadedPass::collect() {
    for (auto it = uploads_.begin(); it != uploads_.end();) {
        if (!it->second.drawn || it->second.source.expired()) {
            retire(&it->second);
            it = uploads_.erase(it);
            continue;
        }
        it->second.drawn = false;
        ++it;
    }
}

/**
 **/
std::size_t ShadedPass::uploaded() const noexcept {
    return uploads_.size();
}

/**
 **/
std::size_t ShadedPass::built() const noexcept {
    return built_;
}

/**
 **/
bool ShadedPass::nonSolid() const noexcept {
    return nonSolid_;
}

/**
 **/
void ShadedPass::retire(Upload* upload) {
    if (!upload->mesh) {
        return;
    }
    // a frame still in flight may read the buffers, so they go when the ring says it is safe
    boost::shared_ptr<v3d::render::realtime::resource::Mesh> mesh = std::move(upload->mesh);
    ring_->retire([mesh]() mutable { mesh.reset(); });
}

};  // namespace v3d::editor::view
