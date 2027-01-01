/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Marks.h"

#include <api/animation/rig/Part.h>
#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Groups.h>
#include <api/brep/weight/Influence.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/geometry/AABBox.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Bent.h>
#include <vertical3d/src/view/figure/Meshed.h>
#include <vertical3d/src/view/figure/Posed.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <variant>
#include <vector>

#include "Shown.h"

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::weight {

namespace {

/**
 * A mark's half size, as a part of the mesh's longest side.
 **/
constexpr float SIZE = 0.01F;

/**
 * From the middle of a mark to a corner of it.
 **/
glm::vec3 cornerOf(const v3d::brep::BRep& mesh) {
    const v3d::type::geometry::AABBox bound = mesh.bound();
    const glm::vec3 extent = bound.max() - bound.min();
    return glm::vec3(std::max({ extent.x, extent.y, extent.z }) * SIZE);
}

/**
 * Mark the points of one mesh, through the canvas's own transform.
 **/
void mark(const v3d::brep::BRep& mesh, unsigned int limit, v3d::render::realtime::canvas::Line* canvas) {
    const auto* lists = mesh.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    const glm::vec3 corner = cornerOf(mesh);
    for (v3d::brep::Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        const std::size_t groups = lists == nullptr ? 0 : (*lists)[vertex].size();
        const bool crowded = limit > 0 && groups > limit;
        if (groups == 0 || crowded) {
            const glm::vec3 point = mesh.vertex(vertex)->point();
            canvas->box(point - corner, point + corner, crowded ? CROWDED : UNWEIGHTED);
        }
    }
}

/**
 * Mark the points of one mesh of a figure, on the figure's plane.
 * @param binds the joints the mesh's groups follow, of which there is at least one
 **/
void mark(const figure::Bent& mesh, const std::vector<scene::item::flat::Mesh::Bind>& binds, unsigned int limit,
    v3d::render::realtime::canvas::Line* canvas) {
    const v3d::brep::BRep& geometry = *mesh.geometry;
    const auto* lists = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    std::vector<bool> bound(geometry.groups().size(), false);
    for (const scene::item::flat::Mesh::Bind& bind : binds) {
        if (const std::optional<v3d::brep::Index> group = v3d::brep::weight::groupNamed(geometry, bind.group)) {
            bound[*group] = true;
        }
    }
    const glm::vec3 corner = cornerOf(geometry);
    for (std::size_t vertex = 0; vertex < mesh.points.size(); vertex++) {
        if (!mesh.points[vertex]) {
            continue;
        }
        const v3d::brep::weight::Influences held = lists == nullptr ? v3d::brep::weight::Influences{} : (*lists)[vertex];
        const bool crowded = limit > 0 && held.size() > limit;
        const bool weighted = std::ranges::any_of(held, [&bound](const v3d::brep::weight::Influence& each) { return bound[each.group]; });
        if (!weighted || crowded) {
            canvas->box(*mesh.points[vertex] - corner, *mesh.points[vertex] + corner, weighted ? CROWDED : UNWEIGHTED);
        }
    }
}

};  // namespace

/**
 **/
void mark(const scene::Scene& scene, const Shown& shown, v3d::render::realtime::canvas::Line* canvas,
    const scene::evaluation::Evaluation* evaluation) {
    const scene::evaluation::Evaluation found = evaluation != nullptr ? *evaluation : scene.evaluate();
    for (const boost::shared_ptr<scene::item::Item>& item : scene.items()) {
        const boost::shared_ptr<scene::item::Mesh> mesh = scene::item::as<scene::item::Mesh>(item);
        if (!mesh || mesh->geometry()->groups().empty() || !scene.shown(mesh->id()).views) {
            continue;
        }
        canvas->push();
        canvas->transform(found.placed(mesh->id()).world);
        mark(*found.shape(*mesh).geometry, shown.limit, canvas);
        canvas->pop();
    }
}

/**
 **/
void mark(const std::vector<figure::Posed>& figures, const Shown& shown, const glm::mat4& toward, v3d::render::realtime::canvas::Line* canvas) {
    for (const figure::Posed& posed : figures) {
        canvas->push();
        canvas->transform(toward * posed.world);
        for (const v3d::animation::rig::Part& part : posed.parts) {
            const std::optional<figure::Bent> mesh = figure::bentOf(posed, part);
            if (!mesh) {
                continue;
            }
            const auto& source = std::get<scene::item::flat::Mesh>(posed.figure->setup().attachments[mesh->source].shape);
            if (!source.binds.empty()) {
                mark(*mesh, source.binds, shown.limit, canvas);
            }
        }
        canvas->pop();
    }
}

};  // namespace v3d::editor::view::weight
