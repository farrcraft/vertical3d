/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/Vertices.h>

#include <cstdint>
#include <string>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig::attachment {

/**
 * Triangles of an image that bend with the joints that weight them.
 *
 * The image is the whole part the mesh stands for, so its uvs need not reach the image's edges.
 **/
struct Mesh final {
    Vertices vertices;
    std::vector<glm::vec2> uvs;            /**< one for each vertex, from 0 to 1 across its image **/
    std::vector<std::uint16_t> triangles;  /**< three indices a triangle, counter-clockwise **/
    glm::vec4 colour{ 1.0F };

    /**
     * Offsets a deform track weights, each holding one offset for each vertex, added to the
     * vertices' positions before the joints move them.
     **/
    std::vector<std::vector<glm::vec2>> targets;
    Images images;

    /**
     * By target: its name, unique in the mesh, or empty for a target without one. A mesh whose
     * targets are not named has no names. Nothing here uses them. A file and an editor do.
     **/
    std::vector<std::string> targetNames{};
};

};  // namespace v3d::animation::rig::attachment
