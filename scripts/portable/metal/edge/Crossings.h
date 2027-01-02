/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <scripts/portable/metal/edge/Crossing.h>

#include <cstdint>
#include <string>
#include <vector>

namespace v3d::trial {

/** Crossings of one kind, and the signs that the formula of Triangle.h gives in double. **/
struct Crossings {
    std::string name;
    std::vector<Crossing> crossings;
    std::vector<std::uint32_t> exact;

    /** Crossings on an edge, beside one, near one, and at a scale where losses underflow. **/
    static std::vector<Crossings> make();

    /** Whether a ray with these signs slips between the two triangles, and meets neither. **/
    static bool slips(std::uint32_t signs);
};

};  // namespace v3d::trial
