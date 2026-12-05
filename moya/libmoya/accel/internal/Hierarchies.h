/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "Part.h"

namespace v3d::moya::accel::internal {

/**
 * The hierarchy an Assembler built of each geometry, and of each group and the world, by the
 * scene's index.
 **/
struct Hierarchies {
    /** A group's hierarchy, and the scene's indices of the instances it was built over. **/
    struct Group {
        Part part;
        std::vector<std::uint32_t> members;
    };

    std::map<std::uint32_t, Part> geometries;
    std::map<std::uint32_t, Group> groups;
};

};  // namespace v3d::moya::accel::internal
