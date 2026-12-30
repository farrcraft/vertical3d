/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::editor::scene::exchange::cutout {

/**
 * What the joints of a rig are known by in the setup an import makes, each in the rig's order.
 **/
struct Joints final {
    std::vector<std::int64_t> ids;
    std::vector<std::string> names;     /**< no two alike, which the weight groups are named by **/
};

};  // namespace v3d::editor::scene::exchange::cutout
