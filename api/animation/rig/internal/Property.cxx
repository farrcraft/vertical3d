/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Property.h"

#include <api/animation/constraint/Space.h>
#include <api/animation/internal/Range.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Mapping.h>

#include "Placed.h"

namespace v3d::animation::rig::internal {

using constraint::Mapping;

float* valueOf(Pose::Joint* place, Mapping::Property property) {
    switch (property) {
        case Mapping::Property::TranslationX:
            return &place->translation.x;
        case Mapping::Property::TranslationY:
            return &place->translation.y;
        case Mapping::Property::Rotation:
            return &place->rotation;
        case Mapping::Property::ScaleX:
            return &place->scale.x;
        case Mapping::Property::ScaleY:
            return &place->scale.y;
        case Mapping::Property::ShearY:
            return &place->shear.y;
    }
    return &place->rotation;
}

float Reading::in(const Solved& pose, const animation::internal::Range& range) const {
    Pose::Joint place = placeOf(pose, joint, space);
    const float number = *valueOf(&place, property);
    const bool folded = property == Mapping::Property::Rotation && space == animation::constraint::Space::World;
    return folded ? range.turned(number) : number;
}

};  // namespace v3d::animation::rig::internal
