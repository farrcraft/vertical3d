/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "LatticePart.h"

#include <api/brep/Index.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/lattice/Cage.h>
#include <vertical3d/src/scene/item/lattice/Lattice.h>
#include <vertical3d/src/scene/item/Parts.h>

#include <functional>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::manipulator {

/**
 **/
LatticePart LatticePart::selected(const boost::shared_ptr<scene::item::lattice::Lattice>& lattice, const scene::item::Components& components,
    const scene::evaluation::Evaluation& evaluation) {
    LatticePart part{ .lattice = lattice, .world = evaluation.placed(lattice->id()).world,
        .shown = evaluation.pose(*lattice).cage.value_or(lattice->cage()) };
    for (const v3d::brep::Index point : components.of(lattice->id(), scene::item::Component::Vertex)) {
        if (scene::item::holds(*lattice, scene::item::Component::Vertex, point)) {
            part.points.push_back(point);
        }
    }
    return part;
}

/**
 **/
std::vector<glm::vec3> LatticePart::positions() const {
    std::vector<glm::vec3> found;
    found.reserve(points.size());
    for (const v3d::brep::Index point : points) {
        found.emplace_back(world * glm::vec4(shown.position(point), 1.0F));
    }
    return found;
}

/**
 **/
void LatticePart::reshape(const std::function<glm::vec3(const glm::mat4& world, const glm::vec3& point)>& moved) {
    scene::item::lattice::Cage cage = lattice->cage();
    scene::item::lattice::Cage reached = shown;
    for (const v3d::brep::Index point : points) {
        const glm::vec3 offset = moved(world, shown.position(point)) - shown.rest(point);
        reached.offset(point, offset);
        cage.offset(point, offset);
    }
    // points moved out of all measure stay where they were
    if (cage.valid()) {
        lattice->cage(cage);
        shown = reached;
    }
}

};  // namespace v3d::editor::manipulator
