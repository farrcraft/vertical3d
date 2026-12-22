/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Pose.h"

#include <api/animation/rig/Clip.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Slot.h>
#include <api/animation/rig/internal/Mix.h>
#include <api/animation/rig/internal/Reach.h>
#include <api/animation/rig/internal/Sample.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig {

namespace {

constexpr float HALF_TURN = glm::half_pi<float>();

/**
 * Below this, a parent's x axis is taken to have no length.
 **/
constexpr float NO_LENGTH = 0.0001F;

/**
 * Below this, a joint's x axis turned by its parent is taken to have no length.
 **/
constexpr float NO_TURNED_LENGTH = 0.00001F;

/**
 * A joint's x and y axes, before it is placed.
 **/
glm::mat2 axes(float rotation, glm::vec2 scale, glm::vec2 shear) {
    const float alongX = rotation + shear.x;
    const float alongY = rotation + HALF_TURN + shear.y;
    return glm::mat2(glm::vec2(std::cos(alongX), std::sin(alongX)) * scale.x, glm::vec2(std::cos(alongY), std::sin(alongY)) * scale.y);
}

glm::mat3 affine(const glm::mat2& linear, glm::vec2 origin) {
    return glm::mat3(glm::vec3(linear[0], 0.0F), glm::vec3(linear[1], 0.0F), glm::vec3(origin, 1.0F));
}

/**
 * The parent's axes with its turn and any mirroring taken out, keeping its scale and shear.
 **/
glm::mat2 unturned(const glm::mat2& parent, float* turn) {
    glm::vec2 xAxis = parent[0];
    glm::vec2 yAxis = parent[1];
    float scale = glm::dot(xAxis, xAxis);
    if (scale > NO_LENGTH) {
        scale = std::abs(glm::determinant(parent)) / scale;
        yAxis = glm::vec2(-xAxis.y, xAxis.x) * scale;
        *turn = std::atan2(xAxis.y, xAxis.x);
    } else {
        // with no x axis to turn by, the turn is read from the y axis, which is then mirrored
        // across y as the x axis's case would leave it
        *turn = HALF_TURN - std::atan2(yAxis.y, yAxis.x);
        xAxis = glm::vec2(0.0F);
        yAxis.x = -yAxis.x;
    }
    return glm::mat2(xAxis, yAxis);
}

/**
 * The joint's x axis turned by the parent and made unit length, and y square to it, mirrored
 * when the parent is and the joint keeps a mirroring.
 **/
glm::mat2 unscaled(const glm::mat2& parent, float rotation, bool keepMirror) {
    glm::vec2 xAxis = parent * glm::vec2(std::cos(rotation), std::sin(rotation));
    const float length = glm::length(xAxis);
    if (length > NO_TURNED_LENGTH) {
        xAxis /= length;
    }
    float scale = glm::length(xAxis);
    if (keepMirror && glm::determinant(parent) < 0.0F) {
        scale = -scale;
    }
    const float turn = HALF_TURN + std::atan2(xAxis.y, xAxis.x);
    return glm::mat2(xAxis, glm::vec2(std::cos(turn), std::sin(turn)) * scale);
}

/**
 * A joint's transform in the rig's space, from its local one and its parent's, taking from the
 * parent what the joint inherits.
 **/
glm::mat3 compose(const Pose::Joint& local, const glm::mat3* parent) {
    const glm::mat2 own = axes(local.rotation, local.scale, local.shear);
    if (parent == nullptr) {
        return affine(own, local.translation);
    }
    const glm::mat2 above(*parent);
    const glm::vec2 origin = glm::vec2((*parent) * glm::vec3(local.translation, 1.0F));
    switch (local.inherit) {
        case Joint::Inherit::Normal:
            return affine(above * own, origin);
        case Joint::Inherit::OnlyTranslation:
            return affine(own, origin);
        case Joint::Inherit::NoRotationOrReflection: {
            float turn = 0.0F;
            const glm::mat2 kept = unturned(above, &turn);
            return affine(kept * axes(local.rotation - turn, local.scale, local.shear), origin);
        }
        case Joint::Inherit::NoScale:
        case Joint::Inherit::NoScaleOrReflection: {
            const glm::mat2 kept = unscaled(above, local.rotation, local.inherit == Joint::Inherit::NoScale);
            return affine(kept * axes(0.0F, local.scale, local.shear), origin);
        }
    }
    return affine(own, origin);
}

};  // namespace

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
    return mixed;
}

void world(const Rig& rig, const Pose& pose, std::vector<glm::mat3>* out) {
    out->resize(rig.joints.size());
    // a parent precedes its children, so its matrix is ready by the time a child needs it
    for (std::size_t index = 0; index < rig.joints.size(); index++) {
        const Joint& joint = rig.joints[index];
        const Pose::Joint local = index < pose.joints.size()
            ? pose.joints[index]
            : Pose::Joint{ .translation = joint.translation, .rotation = joint.rotation, .scale = joint.scale, .shear = joint.shear, .inherit = joint.inherit };
        const bool hasParent = joint.parent >= 0 && static_cast<std::size_t>(joint.parent) < index;
        (*out)[index] = compose(local, hasParent ? &(*out)[static_cast<std::size_t>(joint.parent)] : nullptr);
    }
}

};  // namespace v3d::animation::rig
