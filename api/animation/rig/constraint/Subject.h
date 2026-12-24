/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>

namespace v3d::animation {

struct Spring;

};  // namespace v3d::animation

namespace v3d::animation::rig {

struct Pose;
struct Rig;

};  // namespace v3d::animation::rig

namespace v3d::animation::rig::constraint {

/**
 * The figure a rig's constraints are solved for. A constraint reads from it what solving does not
 * change, such as the rig's attachments or its own spring.
 *
 * Its pose is as the clips left it. The solved pose has the joints, the slots and the constraints'
 * values as the constraints listed before this one left them.
 **/
struct Subject final {
    const Rig& rig;
    const Pose& pose;
    std::size_t skin;  /**< the skin shown, an index into the rig's **/
    const Spring& spring;  /**< the figure's own for this constraint, at rest for a figure without springs **/
};

};  // namespace v3d::animation::rig::constraint
