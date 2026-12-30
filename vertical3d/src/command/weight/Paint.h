/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/type/Failure.h>

#include <expected>
#include <optional>
#include <vector>

#include "Change.h"
#include "Painting.h"

#include <glm/vec3.hpp>

namespace v3d::editor::command::weight {

/**
 * How much of a brush reaches each point of a mesh item when it is drawn over the item as the
 * current frame shows it, after its deformers.
 *
 * @param places the stroke, as places in the scene
 * @param eye where in the scene the stroke is seen from, or nothing to reach faces whichever way
 *        they face
 * @return each point's share, by the numbers the geometry's own points have, or why there is none:
 *         no place is given, the stroke reaches no point, or v3d::brep::weight::brush::Stroke
 *         refuses
 **/
[[nodiscard]] std::expected<std::vector<float>, v3d::type::Failure> stroked(const Change::Subject& subject, const v3d::brep::weight::brush::Brush& brush,
    const std::vector<glm::vec3>& places, const std::optional<v3d::brep::weight::brush::Eye>& eye);

/**
 * Paint the points a stroke reached, as one change. A mirrored stroke adds the group on the other
 * side when the geometry does not have it.
 *
 * @param shares each point's share of the stroke, as stroked() gives them
 * @param reflection the item's geometry matched across the mirror the painting names, for a caller
 *        that paints one stroke again as it grows. Null has it matched here
 **/
[[nodiscard]] Change::Made paint(const Change::Subject& subject, const Painting& painting, const std::vector<float>& shares,
    const v3d::brep::weight::brush::Reflection* reflection = nullptr);

};  // namespace v3d::editor::command::weight
