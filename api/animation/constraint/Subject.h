/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::animation {

struct Pose;
struct Skeleton;
struct Spring;

};  // namespace v3d::animation

namespace v3d::animation::constraint {

/**
 * The figure a skeleton's constraints are solved for. A constraint reads from it what is not a
 * joint, such as its spring.
 *
 * Its joints are where the clips put them. The solved pose has them as the constraints listed
 * before this one left them.
 **/
struct Subject final {
    const Skeleton& skeleton;
    const Pose& pose;
    const Spring& spring;  /**< the figure's own for this constraint, at rest for a figure without springs **/
};

};  // namespace v3d::animation::constraint
