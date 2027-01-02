/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>
#include <api/type/Failure.h>

#include <array>
#include <expected>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>

#include "Shape.h"

/**
 * Areas of a plane cut into triangles.
 **/
namespace v3d::brep::flat {

/**
 * The triangles a shape was cut into.
 *
 * Each triangle winds from x toward y: counter-clockwise where y points up, and clockwise where it
 * points down, as in an image.
 **/
struct Cut final {
    std::vector<glm::vec2> points;                  /**< the shape's points in their order, then those added **/
    std::vector<std::array<Index, 3>> triangles;    /**< each triangle, as places in points **/
    /**
     * The shape's fixed edges as sides of the triangles, each once with its lower place first. An
     * edge that passes through a point is in a part for each side of it.
     **/
    std::vector<std::array<Index, 2>> edges;
};

/**
 * Cut a shape into triangles that fill it and use each of its points.
 *
 * - No triangle crosses an outline or a fixed edge.
 * - Between those edges the triangles are as far from thin as the points allow.
 * - A point on an outline becomes one of the outline's points.
 * - With a spacing, points are added in even rows inside the shape. Each is at least half the
 *   spacing from every outline, fixed edge and point of the shape. No point is added to an outline
 *   or a fixed edge.
 *
 * The points can be in any unit. Points that are almost in a line, or almost in one place, are cut
 * exactly.
 *
 * @param shape the shape to cut
 * @param spacing how far apart the points added inside are, or nothing to add none
 * @return the triangles. It fails when:
 *         - the shape has no outline, or an outline has fewer than three points
 *         - two outlines cross or touch, or one crosses or touches itself
 *         - a fixed edge crosses another where no point is, leaves the outlines, or has one point
 *           for both ends
 *         - a point is outside the outlines, at the place of another, or not finite
 *         - an outline or an edge names a point the shape does not have
 *         - the spacing is not above 0, or would add more points than a mesh can use
 **/
[[nodiscard]] std::expected<Cut, v3d::type::Failure> cut(const Shape& shape, std::optional<float> spacing = std::nullopt);

};  // namespace v3d::brep::flat
