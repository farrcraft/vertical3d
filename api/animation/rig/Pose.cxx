/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pose.h"

#include <api/animation/internal/Constraints.h>
#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Compose.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/internal/Local.h>
#include <api/animation/rig/internal/Mix.h>
#include <api/animation/rig/internal/Reach.h>
#include <api/animation/rig/internal/Sample.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

#include <boost/shared_ptr.hpp>

#include <glm/common.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig {

Pose rest(const Rig& rig) {
    Pose pose;
    pose.joints.reserve(rig.joints.size());
    for (const Joint& joint : rig.joints) {
        pose.joints.push_back({ .translation = joint.translation, .rotation = joint.rotation, .scale = joint.scale, .shear = joint.shear, .inherit = joint.inherit });
    }
    pose.slots.reserve(rig.slots.size());
    for (const Slot& slot : rig.slots) {
        Pose::Slot shown;
        shown.attachment = slot.attachment;
        shown.colour = slot.colour;
        shown.dark = slot.dark.value_or(glm::vec3(0.0F));
        pose.slots.push_back(shown);
    }
    pose.constraints.reserve(rig.constraints.size());
    for (const boost::shared_ptr<const constraint::Solver>& solver : rig.constraints) {
        pose.constraints.push_back(solver->constraint().rest());
    }
    pose.order.resize(rig.slots.size());
    std::iota(pose.order.begin(), pose.order.end(), static_cast<std::uint16_t>(0));
    return pose;
}

void sample(const Rig& rig, const Clip& clip, float time, Pose* pose) {
    const internal::Reach whole;
    internal::sampleNumbers(rig, clip, time, pose);
    internal::sampleInherits(clip, time, whole, pose);
    internal::sampleShown(rig, clip, time, whole, pose);
    internal::sampleOrder(clip, time, pose);
    animation::internal::sampleSwitches(clip.constraints, time, &pose->constraints);
}

Pose blend(const Pose& from, const Pose& to, float weight) {
    if (from.joints.size() != to.joints.size() || from.slots.size() != to.slots.size() || weight <= 0.0F) {
        return from;
    }
    if (weight >= 1.0F) {
        return to;
    }
    // what cannot be mixed comes from the heavier pose, so start from it
    const bool heavier = weight > 0.5F;
    Pose mixed = heavier ? to : from;
    for (std::size_t index = 0; index < from.joints.size(); index++) {
        const Pose::Joint& was = from.joints[index];
        const Pose::Joint& next = to.joints[index];
        const Joint::Inherit inherit = mixed.joints[index].inherit;
        mixed.joints[index] = internal::mixed(was, next, weight);
        mixed.joints[index].inherit = inherit;
    }
    for (std::size_t index = 0; index < from.slots.size(); index++) {
        const Pose::Slot& was = from.slots[index];
        const Pose::Slot& next = to.slots[index];
        Pose::Slot& slot = mixed.slots[index];
        slot.colour = glm::mix(was.colour, next.colour, weight);
        slot.dark = glm::mix(was.dark, next.dark, weight);
        if (was.deformed == next.deformed && was.deform.size() == next.deform.size()) {
            for (std::size_t target = 0; target < slot.deform.size(); target++) {
                slot.deform[target] = std::lerp(was.deform[target], next.deform[target], weight);
            }
        }
    }
    if (from.constraints.size() == to.constraints.size()) {
        for (std::size_t index = 0; index < from.constraints.size(); index++) {
            const std::vector<bool> switches = mixed.constraints[index].switches;
            mixed.constraints[index] = animation::internal::mixed(from.constraints[index], to.constraints[index], weight);
            mixed.constraints[index].switches = switches;
        }
    } else {
        mixed.constraints = from.constraints;
    }
    return mixed;
}

void world(const Rig& rig, const Pose& pose, std::vector<glm::mat3>* out) {
    out->resize(rig.joints.size());
    // a parent precedes its children, so its matrix is ready by the time a child needs it
    for (std::size_t index = 0; index < rig.joints.size(); index++) {
        const Joint& joint = rig.joints[index];
        const bool hasParent = joint.parent >= 0 && static_cast<std::size_t>(joint.parent) < index;
        (*out)[index] = compose(internal::localOf(rig, pose, index), hasParent ? &(*out)[static_cast<std::size_t>(joint.parent)] : nullptr);
    }
}

};  // namespace v3d::animation::rig
