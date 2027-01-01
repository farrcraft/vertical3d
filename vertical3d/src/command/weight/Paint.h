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

#include "Canvas.h"
#include "Change.h"
#include "Painting.h"

#include <glm/vec3.hpp>

namespace v3d::editor::command::weight {

/**
 * How much of a brush reaches each point of a mesh when it is drawn over the mesh as the current
 * frame shows it.
 *
 * An item is shown after its deformers, and a figure's mesh where the joints bend it. A stroke on a
 * linked mesh lies where that mesh is, and the points are its source's. The stroke goes on over the
 * meshes that welds hold to it and that the figure shows, as Canvas joins them.
 *
 * @param places the stroke, as places in the scene
 * @param eye where in the scene the stroke is seen from, or nothing to reach faces whichever way
 *        they face
 * @return each point's share, by the numbers the geometry's own points have, or by those a Canvas
 *         gives for a mesh that is welded. Or why there is none: no place is given, the stroke
 *         reaches no point, or the figure has no such mesh or cannot show it.
 *         v3d::brep::weight::brush::Stroke can refuse too
 **/
[[nodiscard]] std::expected<std::vector<float>, v3d::type::Failure> stroked(const Change::Subject& subject, const v3d::brep::weight::brush::Brush& brush,
    const std::vector<glm::vec3>& places, const std::optional<v3d::brep::weight::brush::Eye>& eye);

/**
 * Paint the points a stroke reached, as one change. A mirrored stroke adds the group on the other
 * side when the geometry does not have it.
 *
 * A stroke paints every mesh of a weld it reaches, whichever of them is the subject. Their groups
 * are matched by the joints they follow. A mesh with none for the joint is bound to it when the
 * brush gives it weight there, and a group that follows no joint is painted on the subject alone. A
 * group locked in one is locked in the others.
 *
 * The points a weld holds then have the weights of their source. Where the figure does not show the
 * source it is not painted, and the change says which points were left out. It is refused when the
 * stroke reaches held points alone.
 *
 * @param subject a mesh with weights of its own, as Target::painted() gives one
 * @param shares each point's share of the stroke, as stroked() gives them
 * @param reflection the mesh's geometry, or the canvas as it is modelled, matched across the mirror
 *        the painting names. It is for a caller that paints one stroke again as it grows, and null
 *        has it matched here
 * @param canvas what the shares of a figure's mesh are by, for the same caller. Null has it made
 *        here
 **/
[[nodiscard]] Change::Made paint(const Change::Subject& subject, const Painting& painting, const std::vector<float>& shares,
    const v3d::brep::weight::brush::Reflection* reflection = nullptr, const Canvas* canvas = nullptr);

};  // namespace v3d::editor::command::weight
