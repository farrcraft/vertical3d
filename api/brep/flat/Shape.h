/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/brep/Index.h>

#include <array>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::brep::flat {

/**
 * An area of a plane to cut into triangles: its outlines, the points inside it, and the edges that
 * no triangle may cross.
 *
 * An outline is a closed loop of three points or more, and its last point joins its first. It can
 * run either way. An outline inside another is a hole in it, and one inside a hole is filled. No
 * outline crosses or touches itself or another.
 *
 * An edge joins two points, which can be on an outline or inside it. It can run along an outline,
 * and through another point. Two edges cross only where a point is, which both then run through.
 **/
struct Shape final {
    std::vector<glm::vec2> points;              /**< the points of the outlines, and those inside them **/
    std::vector<std::vector<Index>> outlines;   /**< each outline, as places in points **/
    std::vector<std::array<Index, 2>> edges;    /**< the fixed edges, each as two places in points **/
    /**
     * The number a refusal gives each point, for a shape made from part of something else. A point
     * past the end of the list is named by its place in points.
     **/
    std::vector<Index> names{};

    /**
     * @return a shape of these outlines, each given as its points in order, with no point inside
     *         and no fixed edge
     **/
    static Shape of(const std::vector<std::vector<glm::vec2>>& outlines);
};

};  // namespace v3d::brep::flat
