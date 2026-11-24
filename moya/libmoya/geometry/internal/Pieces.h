/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <map>

#include "Piece.h"

namespace v3d::moya::geometry::internal {

/** What a Cache holds of each geometry, by the scene's index of the geometry. **/
struct Pieces {
    std::map<std::uint32_t, Piece> byIndex;
};

};  // namespace v3d::moya::geometry::internal
