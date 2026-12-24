/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Layout.h>
#include <api/curve/Measured.h>

#include <vector>

namespace v3d::animation::internal {

/**
 * Where a path constraint puts each of its joints.
 **/
struct Laid final {
    constraint::Layout layout{};
    float position{ 0.0F };  /**< where the first joint stands, in what the layout gives it in **/

    /**
     * How far each joint stands past the one before it, or past the end of that joint in a chain.
     **/
    float spacing{ 0.0F };

    /**
     * What distances are measured by: a length for each of the curve's segments, whose points are
     * spaced evenly by the segment's parameter. Empty for true distances along the curve.
     **/
    std::vector<float> segments{};

    /**
     * Lay joints along a curve.
     *
     * @param curve one that has a length
     * @param lengths each joint's length. A joint with none in a chain turns the way the curve runs
     * @return each joint's place and the way it points
     **/
    std::vector<curve::Measured::Place> places(const curve::Measured& curve, const std::vector<float>& lengths) const;

    /**
     * @return whether a curve has a length to lay joints along
     **/
    static bool possible(const curve::Measured& curve);

 private:
    /**
     * The true distance along the curve of one given in the segments' lengths.
     **/
    float distance(const curve::Measured& curve, float given, float whole) const;
};

};  // namespace v3d::animation::internal
