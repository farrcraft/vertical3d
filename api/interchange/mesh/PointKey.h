/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::mesh {

/**
 * Where a mesh's points are at one time.
 *
 * points holds one place for each of the mesh's points. normals holds one for each value of the
 * mesh's normals, on their domain, and is empty when the file gives none at that time.
 **/
struct PointKey {
    float time = 0.0F;   /**< in seconds **/
    std::vector<glm::vec3> points {};
    std::vector<glm::vec3> normals {};

    bool operator==(const PointKey&) const = default;
};

};  // namespace v3d::interchange::mesh
