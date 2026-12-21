/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pose.h"

#include <api/animation/Skeleton.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <span>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

namespace v3d::animation {

namespace {

/**
 * A weight held between 0 and 1, with a weight that is not finite as 0.
 **/
float held(float weight) {
    return std::isfinite(weight) ? std::clamp(weight, 0.0F, 1.0F) : 0.0F;
}

/**
 * A joint's weight under a mask: the weight times the joint's weight in the mask, 0 past its end.
 **/
float masked(std::span<const float> mask, std::size_t joint, float weight) {
    return joint < mask.size() ? held(held(mask[joint]) * weight) : 0.0F;
}

Pose::Joint blended(const Pose::Joint& from, const Pose::Joint& to, float weight) {
    if (weight <= 0.0F) {
        return from;
    }
    if (weight >= 1.0F) {
        return to;
    }
    return Pose::Joint{ glm::mix(from.translation, to.translation, weight), glm::normalize(glm::slerp(from.rotation, to.rotation, weight)),
        glm::mix(from.scale, to.scale, weight) };
}

Pose::Joint added(const Pose::Joint& base, const Pose::Joint& change, float weight) {
    if (weight <= 0.0F) {
        return base;
    }
    const glm::quat turn = weight >= 1.0F ? change.rotation : glm::slerp(glm::identity<glm::quat>(), change.rotation, weight);
    return Pose::Joint{ base.translation + change.translation * weight, glm::normalize(base.rotation * turn),
        base.scale * glm::mix(glm::vec3(1.0F), change.scale, weight) };
}

};  // namespace

Pose rest(const Skeleton& skeleton) {
    Pose pose;
    pose.joints.reserve(skeleton.joints.size());
    for (const Skeleton::Joint& joint : skeleton.joints) {
        pose.joints.push_back(Pose::Joint{ joint.translation, joint.rotation, joint.scale });
    }
    return pose;
}

Pose blend(const Pose& from, const Pose& to, float weight) {
    if (from.joints.size() != to.joints.size() || weight <= 0.0F) {
        return from;
    }
    if (weight >= 1.0F) {
        return to;
    }
    Pose mixed;
    mixed.joints.resize(from.joints.size());
    for (std::size_t joint = 0; joint < from.joints.size(); joint++) {
        mixed.joints[joint] = blended(from.joints[joint], to.joints[joint], weight);
    }
    return mixed;
}

Pose blend(const Pose& from, const Pose& to, std::span<const float> mask, float weight) {
    if (from.joints.size() != to.joints.size()) {
        return from;
    }
    Pose mixed;
    mixed.joints.resize(from.joints.size());
    for (std::size_t joint = 0; joint < from.joints.size(); joint++) {
        mixed.joints[joint] = blended(from.joints[joint], to.joints[joint], masked(mask, joint, weight));
    }
    return mixed;
}

Pose difference(const Pose& pose, const Pose& reference) {
    Pose change;
    change.joints.resize(pose.joints.size());
    if (pose.joints.size() != reference.joints.size()) {
        return change;
    }
    for (std::size_t joint = 0; joint < pose.joints.size(); joint++) {
        const Pose::Joint& posed = pose.joints[joint];
        const Pose::Joint& base = reference.joints[joint];
        change.joints[joint].translation = posed.translation - base.translation;
        // the turn that follows the reference's own, so adding it to the reference gives the pose
        glm::quat turn = glm::normalize(glm::conjugate(base.rotation) * posed.rotation);
        // the short way round, so a part weight turns part of the way rather than the long way
        if (turn.w < 0.0F) {
            turn = -turn;
        }
        change.joints[joint].rotation = turn;
        for (glm::length_t axis = 0; axis < 3; axis++) {
            change.joints[joint].scale[axis] = base.scale[axis] == 0.0F ? 1.0F : posed.scale[axis] / base.scale[axis];
        }
    }
    return change;
}

Pose add(const Pose& base, const Pose& change, float weight) {
    if (base.joints.size() != change.joints.size()) {
        return base;
    }
    const float clamped = held(weight);
    Pose sum;
    sum.joints.resize(base.joints.size());
    for (std::size_t joint = 0; joint < base.joints.size(); joint++) {
        sum.joints[joint] = added(base.joints[joint], change.joints[joint], clamped);
    }
    return sum;
}

Pose add(const Pose& base, const Pose& change, std::span<const float> mask, float weight) {
    if (base.joints.size() != change.joints.size()) {
        return base;
    }
    Pose sum;
    sum.joints.resize(base.joints.size());
    for (std::size_t joint = 0; joint < base.joints.size(); joint++) {
        sum.joints[joint] = added(base.joints[joint], change.joints[joint], masked(mask, joint, weight));
    }
    return sum;
}

void palette(const Skeleton& skeleton, const Pose& pose, std::vector<glm::mat4>* out) {
    out->resize(skeleton.joints.size());
    // a parent precedes its children, so its global matrix is ready by the time a child needs it
    for (std::size_t index = 0; index < skeleton.joints.size(); index++) {
        const Skeleton::Joint& joint = skeleton.joints[index];
        const Pose::Joint local = index < pose.joints.size()
            ? pose.joints[index]
            : Pose::Joint{ joint.translation, joint.rotation, joint.scale };
        const glm::mat4 matrix = glm::translate(glm::mat4(1.0F), local.translation) * glm::mat4_cast(local.rotation) *
            glm::scale(glm::mat4(1.0F), local.scale);
        const glm::mat4& above = joint.parent < 0 ? skeleton.root : (*out)[static_cast<std::size_t>(joint.parent)];
        (*out)[index] = above * matrix;
    }
    // a second pass, because a child reads its parent's global matrix, not its skinning one
    for (std::size_t index = 0; index < skeleton.joints.size(); index++) {
        (*out)[index] = (*out)[index] * skeleton.joints[index].inverseBind;
    }
}

};  // namespace v3d::animation
