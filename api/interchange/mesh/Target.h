/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::interchange::mesh {

/**
 * A blend shape, or morph target: how far each of a mesh's points and normals moves when the
 * target's weight is one. A node that holds the mesh has the weights, and the offsets of its
 * targets add, each times its weight.
 *
 * points holds one offset for each of the mesh's points. normals holds one for each value of the
 * mesh's normals, on their domain, and is empty when the file gives none.
 **/
struct Target {
    std::string name {};   /**< unique among the mesh's targets **/
    std::vector<glm::vec3> points {};
    std::vector<glm::vec3> normals {};

    bool operator==(const Target&) const = default;
};

/**
 * Add a target to a mesh's. A name that is taken gains _1, _2 and so on, and an empty one is
 * "target".
 *
 * @return the target's index
 **/
std::size_t addTarget(std::vector<Target>* targets, Target target);

};  // namespace v3d::interchange::mesh
