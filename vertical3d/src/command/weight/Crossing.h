/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/brep/weight/brush/Stroke.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/figure/Change.h>

#include <expected>
#include <optional>
#include <vector>

#include "Canvas.h"
#include "Change.h"
#include "Painting.h"

/*
 * A stroke over a mesh of a figure that goes on over those welds hold to it. stroked() and paint()
 * use these for a part of a figure.
 */
namespace v3d::editor::command::weight {

/**
 * Begin a stroke on a mesh of a figure and on those that welds hold to it, where the joints bend
 * them.
 **/
[[nodiscard]] std::expected<v3d::brep::weight::brush::Stroke, v3d::type::Failure> begun(const figure::Change::Subject& part,
    const v3d::brep::weight::brush::Brush& brush, const std::optional<v3d::brep::weight::brush::Eye>& eye);

/**
 * Paint a mesh of a figure and those that welds hold to it, as one change of the figure.
 *
 * @param subject a part of a figure
 * @param shares each point's share of the stroke, by the canvas
 * @param reflection the canvas as it is modelled, matched across the mirror, or null to match it
 *        here
 * @param given the canvas, or null to make it here
 **/
[[nodiscard]] Change::Made paintPart(const Change::Subject& subject, const Painting& painting, const std::vector<float>& shares,
    const v3d::brep::weight::brush::Reflection* reflection, const Canvas* given);

};  // namespace v3d::editor::command::weight
