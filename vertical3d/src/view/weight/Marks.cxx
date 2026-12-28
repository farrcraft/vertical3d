/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Marks.h"

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/Influence.h>
#include <api/render/realtime/canvas/Line.h>
#include <api/type/geometry/AABBox.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>

#include <algorithm>
#include <cstddef>
#include <vector>

#include "Shown.h"

#include <boost/shared_ptr.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::view::weight {

namespace {

/**
 * A mark's half size, as a part of the mesh's longest side.
 **/
constexpr float SIZE = 0.01F;

/**
 * Mark the points of one mesh, through the canvas's own transform.
 **/
void mark(const v3d::brep::BRep& mesh, unsigned int limit, v3d::render::realtime::canvas::Line* canvas) {
    const auto* lists = mesh.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    const v3d::type::geometry::AABBox bound = mesh.bound();
    const glm::vec3 extent = bound.max() - bound.min();
    const glm::vec3 corner(std::max({ extent.x, extent.y, extent.z }) * SIZE);
    for (v3d::brep::Index vertex = 0; vertex < mesh.vertexCount(); vertex++) {
        const std::size_t groups = lists == nullptr ? 0 : (*lists)[vertex].size();
        const bool crowded = limit > 0 && groups > limit;
        if (groups == 0 || crowded) {
            const glm::vec3 point = mesh.vertex(vertex)->point();
            canvas->box(point - corner, point + corner, crowded ? CROWDED : UNWEIGHTED);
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

};  // namespace v3d::editor::view::weight
