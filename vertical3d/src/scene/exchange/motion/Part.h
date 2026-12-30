/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <vertical3d/src/scene/Properties.h>

#include <functional>
#include <string>
#include <vector>

#include <glm/vec4.hpp>

/**
 * What the curves of an item drive, as the keys of a file.
 **/
namespace v3d::editor::scene::exchange::motion {

/**
 * One part of an item that a curve drives, such as its translation.
 *
 * paths names the properties it is made from. of gives its value in a pose, and is a sum of
 * those properties' values when exact holds, so a key's tangents follow from its slopes.
 **/
struct Part final {
    std::vector<std::string> paths{};
    std::function<glm::vec4(const Pose&)> of{};
    bool exact = true;
    bool turns = false;     /**< whether the value is a quaternion, whose negative is the same rotation **/
};

};  // namespace v3d::editor::scene::exchange::motion
