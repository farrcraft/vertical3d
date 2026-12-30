/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <vector>

#include <CDT.h>

namespace v3d::brep::flat::internal {

/**
 * The edges of a shape that no triangle may cross.
 **/
struct Lines final {
    CDT::EdgeVec sides;                     /**< the sides of the outlines **/
    CDT::EdgeVec fixed;                     /**< the fixed edges **/
    std::vector<std::uint8_t> onOutline;    /**< 1 for each point that an outline names **/
};

};  // namespace v3d::brep::flat::internal
