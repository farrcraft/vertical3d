/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/rig/Clip.h>
#include <vertical3d/src/scene/item/flat/Placement.h>

#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::cutout {

/**
 * How a value of a joint's channel becomes one measured from the joint's rest: times the scale,
 * less the offset.
 **/
struct Measured final {
    std::vector<std::string> paths{};   /**< the curve of each of the value's numbers **/
    glm::vec2 scale{ 1.0F };
    glm::vec2 offset{ 0.0F };

    static Measured from(const item::flat::Placement& rest, v3d::animation::rig::Clip::JointChannel::Path path);
};

};  // namespace v3d::editor::scene::exchange::cutout
