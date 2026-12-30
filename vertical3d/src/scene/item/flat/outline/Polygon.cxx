/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Polygon.h"

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/Topology.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Binds.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>

#include <algorithm>
#include <cmath>
#include <expected>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::editor::scene::item::flat::outline {

/**
 **/
std::vector<v3d::brep::Index> loopOf(const v3d::brep::BRep& geometry) {
    std::vector<v3d::brep::Index> vertices;
    for (const v3d::brep::Index corner : v3d::brep::faceLoop(geometry, 0)) {
        vertices.push_back(geometry.edge(corner)->vertex());
    }
    std::ranges::rotate(vertices, std::ranges::min_element(vertices));
    return vertices;
}

/**
 **/
std::expected<void, v3d::type::Failure> checkPolygon(const v3d::brep::BRep* geometry, const std::vector<Mesh::Bind>& binds) {
    if (geometry == nullptr) {
        return v3d::type::fail("has no geometry");
    }
    if (const auto sound = geometry->validate(); !sound) {
        return v3d::type::fail("has geometry that is not sound: " + sound.error().reason);
    }
    if (geometry->faceCount() != 1 || loopOf(*geometry).size() != geometry->vertexCount()) {
        return v3d::type::fail("is not one polygon");
    }
    for (v3d::brep::Index id = 0; id < geometry->vertexCount(); id++) {
        const glm::vec3 point = geometry->vertex(id)->point();
        if (!std::isfinite(point.x) || !std::isfinite(point.y) || point.z != 0.0F) {
            return v3d::type::fail("has a point that is not in the figure's plane");
        }
    }
    return checkBinds(binds, geometry->groups());
}

};  // namespace v3d::editor::scene::item::flat::outline
