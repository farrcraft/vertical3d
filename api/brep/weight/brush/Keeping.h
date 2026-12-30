/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <cstddef>
#include <optional>
#include <vector>

namespace v3d::brep::weight::brush {

/**
 * What painting keeps true of each point it changes.
 **/
struct Keeping {
    std::vector<Index> locked{};            /**< the groups whose weights stay as they are **/
    std::optional<std::size_t> limit{};     /**< how many groups a point may be in, at least 1, or nothing for any number **/
    bool whole = true;                      /**< whether the point's weights sum to one after the change **/
};

};  // namespace v3d::brep::weight::brush
