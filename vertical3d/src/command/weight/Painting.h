/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/brush/Brush.h>
#include <api/type/geometry/Plane.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace v3d::editor::command::weight {

/**
 * What a stroke paints, and what it leaves as it is.
 **/
struct Painting final {
    std::string group;
    v3d::brep::weight::brush::Brush brush{};
    std::vector<std::string> locked{};      /**< the groups whose weights stay as they are **/
    std::optional<std::size_t> limit{};     /**< how many groups a painted point may be in, or nothing for any number **/
    bool whole = true;                      /**< whether each painted point's weights sum to one after the stroke **/

    /**
     * The mirror the stroke's image is painted across at once, in the geometry's own space, or
     * nothing for no image. The image is in the group of the opposite name, and in the same group
     * when the name has no side.
     **/
    std::optional<v3d::type::geometry::Plane> mirror{};
};

};  // namespace v3d::editor::command::weight
