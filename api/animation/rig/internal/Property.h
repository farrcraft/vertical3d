/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Space.h>
#include <api/animation/internal/Range.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Mapping.h>

#include <cstdint>

namespace v3d::animation::rig::internal {

/**
 * Where a rig's joint holds a property.
 **/
float* valueOf(Pose::Joint* place, constraint::Mapping::Property property);

/**
 * What a constraint reads of a rig's joint.
 **/
struct Reading final {
    std::uint16_t joint;
    constraint::Mapping::Property property;
    animation::constraint::Space space;  /**< what the joint's place is measured from **/

    /**
     * @param range the numbers the property is taken from. A rotation in the rig's space is the
     *        angle nearest its middle, and one relative to the parent counts whole turns
     **/
    float in(const Solved& pose, const animation::internal::Range& range) const;
};

};  // namespace v3d::animation::rig::internal
