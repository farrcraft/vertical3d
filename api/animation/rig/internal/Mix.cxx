/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Mix.h"

#include <api/animation/internal/Constraints.h>
#include <api/animation/internal/Numbers.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <algorithm>
#include <cmath>
#include <cstddef>

#include <glm/common.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Reach.h"

namespace v3d::animation::rig::internal {

namespace {

/**
 * An angle mixed the short way round.
 **/
float mixAngle(float from, float to, float weight) {
    return from + (std::remainder(to - from, 2.0F * glm::pi<float>()) * weight);
}

template <typename Colour>
Colour tinted(const Colour& base, const Colour& change) {
    return glm::clamp(base + change, glm::min(base, Colour(0.0F)), glm::max(base, Colour(1.0F)));
}

};  // namespace

Pose::Joint mixed(const Pose::Joint& from, const Pose::Joint& to, float weight) {
    if (weight <= 0.0F) {
        return from;
    }
    if (weight >= 1.0F) {
        return to;
    }
    Pose::Joint joint = from;
    joint.translation = glm::mix(from.translation, to.translation, weight);
    joint.rotation = mixAngle(from.rotation, to.rotation, weight);
    joint.scale = glm::mix(from.scale, to.scale, weight);
    joint.shear = glm::vec2(mixAngle(from.shear.x, to.shear.x, weight), mixAngle(from.shear.y, to.shear.y, weight));
    return joint;
}

Pose::Joint difference(const Pose::Joint& joint, const Pose::Joint& reference) {
    return {
        .translation = joint.translation - reference.translation,
        .rotation = joint.rotation - reference.rotation,
        .scale = glm::vec2(animation::internal::growth(joint.scale.x, reference.scale.x),
            animation::internal::growth(joint.scale.y, reference.scale.y)),
        .shear = joint.shear - reference.shear,
        .inherit = joint.inherit
    };
}

Pose::Joint added(const Pose::Joint& base, const Pose::Joint& change, float weight) {
    return {
        .translation = base.translation + (change.translation * weight),
        .rotation = base.rotation + (change.rotation * weight),
        .scale = base.scale * glm::mix(glm::vec2(1.0F), change.scale, weight),
        .shear = base.shear + (change.shear * weight),
        .inherit = base.inherit
    };
}

Pose::Slot mixed(const Pose::Slot& from, const Pose::Slot& to, float weight) {
    Pose::Slot slot = from;
    slot.colour = glm::mix(from.colour, to.colour, weight);
    slot.dark = glm::mix(from.dark, to.dark, weight);
    if (from.deformed == to.deformed && from.deform.size() == to.deform.size()) {
        for (std::size_t target = 0; target < slot.deform.size(); target++) {
            slot.deform[target] = std::lerp(from.deform[target], to.deform[target], weight);
        }
    }
    return slot;
}

Pose::Slot difference(const Pose::Slot& slot, const Pose::Slot& reference) {
    Pose::Slot change = slot;
    change.colour = slot.colour - reference.colour;
    change.dark = slot.dark - reference.dark;
    change.deform.resize(std::min(slot.deform.size(), reference.deform.size()));
    for (std::size_t target = 0; target < change.deform.size(); target++) {
        change.deform[target] = slot.deform[target] - reference.deform[target];
    }
    return change;
}

Pose::Slot added(const Pose::Slot& base, const Pose::Slot& change, float weight) {
    Pose::Slot slot = base;
    slot.colour = tinted(base.colour, change.colour * weight);
    slot.dark = tinted(base.dark, change.dark * weight);
    const std::size_t targets = std::min(base.deform.size(), change.deform.size());
    for (std::size_t target = 0; target < targets; target++) {
        slot.deform[target] = base.deform[target] + (change.deform[target] * weight);
    }
    return slot;
}

Pose mixed(const Rig& rig, const Pose& from, const Pose& to, const Reach& reach) {
    Pose pose = from;
    for (std::size_t joint = 0; joint < pose.joints.size(); joint++) {
        pose.joints[joint] = mixed(from.joints[joint], to.joints[joint], reach.joint(joint));
    }
    for (std::size_t slot = 0; slot < pose.slots.size(); slot++) {
        pose.slots[slot] = mixed(from.slots[slot], to.slots[slot], reach.slot(rig, slot));
    }
    for (std::size_t index = 0; index < pose.constraints.size(); index++) {
        pose.constraints[index] = animation::internal::mixed(from.constraints[index], to.constraints[index], reach.joint(from.constraints[index].joint));
    }
    return pose;
}

};  // namespace v3d::animation::rig::internal
