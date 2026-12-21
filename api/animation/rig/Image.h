/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

#include <glm/vec2.hpp>

namespace v3d::animation::rig {

/**
 * Part of a texture, in uvs. An attachment's own uvs run from 0 to 1 across its image, and
 * this places them on the texture. The rig names the texture, and whoever draws the rig
 * resolves the name.
 **/
struct Image final {
    std::string texture;
    glm::vec2 min{ 0.0F };
    glm::vec2 max{ 1.0F };
};

};  // namespace v3d::animation::rig
