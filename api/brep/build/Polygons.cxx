/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Polygons.h"

#include <cstdint>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::brep::build {

/**
 **/
Polygons Polygons::of(const std::vector<std::vector<glm::vec3>>& faces) {
    Polygons polygons;
    for (const std::vector<glm::vec3>& face : faces) {
        polygons.counts.push_back(static_cast<std::uint32_t>(face.size()));
        for (const glm::vec3& point : face) {
            polygons.indices.push_back(static_cast<std::uint32_t>(polygons.points.size()));
            polygons.points.push_back(point);
        }
    }
    return polygons;
}

};  // namespace v3d::brep::build
