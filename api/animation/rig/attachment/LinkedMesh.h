/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/attachment/Images.h>

#include <cstdint>

#include <glm/vec4.hpp>

namespace v3d::animation::rig::attachment {

/**
 * A mesh that takes another's vertices, uvs, triangles and weights, and shows images and a
 * colour of its own.
 **/
struct LinkedMesh final {
    std::uint32_t source{ 0 };  /**< the mesh, an index into the rig's attachments **/
    glm::vec4 colour{ 1.0F };
    Images images;

    /**
     * Whether it bends by the deform tracks of its source, rather than by its own.
     **/
    bool sourceDeform{ true };
};

};  // namespace v3d::animation::rig::attachment
