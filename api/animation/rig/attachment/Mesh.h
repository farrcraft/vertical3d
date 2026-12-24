/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Images.h>
#include <api/animation/rig/attachment/Vertices.h>

#include <cstdint>
#include <vector>

#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig::attachment {

/**
 * Triangles of an image that bend with the joints that weight them.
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
};

};  // namespace v3d::animation::rig::attachment
