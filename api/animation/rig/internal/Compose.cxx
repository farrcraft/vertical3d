/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Compose.h"

#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <cmath>
#include <cstddef>
#include <limits>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/mat2x2.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::rig::internal {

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
 * An angle by the fewest turns from another.
 **/
float nearTo(float angle, float other) {
    return other + std::remainder(angle - other, glm::two_pi<float>());
}

/**
 * The turn, scale and shear whose axes are these, the inverse of axes(). An axis with no length is
 * taken to stand square to the other.
 *
 * @param own the joint's x and y axes
 * @param local written to. Its angle picks the turn nearest to it
 **/
void split(const glm::mat2& own, Pose::Joint* local) {
    const float width = glm::length(own[0]);
    const float height = glm::length(own[1]);
    const float yTurn = std::atan2(own[1].y, own[1].x) - HALF_TURN;
    const float turn = width > 0.0F ? std::atan2(own[0].y, own[0].x) : yTurn;
    float shear = height > 0.0F ? std::remainder(yTurn - turn, glm::two_pi<float>()) : 0.0F;
    local->scale = glm::vec2(width, height);
    if (std::abs(shear) > HALF_TURN) {
        // the y axis points the other way, so the joint is mirrored
        local->scale.y = -height;
        shear = std::remainder(shear - glm::pi<float>(), glm::two_pi<float>());
    }
    local->rotation = nearTo(turn, local->rotation);
    local->shear = glm::vec2(0.0F, shear);
}

};  // namespace

Pose::Joint localOf(const Rig& rig, const Pose& pose, std::size_t index) {
    if (index < pose.joints.size()) {
        return pose.joints[index];
    }
    const Joint& joint = rig.joints[index];
    return { .translation = joint.translation, .rotation = joint.rotation, .scale = joint.scale, .shear = joint.shear, .inherit = joint.inherit };
}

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

bool localise(const glm::mat3& world, const glm::mat3* parent, Pose::Joint* local) {
    const glm::mat2 linear(world);
    if (parent == nullptr) {
        local->translation = glm::vec2(world[2]);
        split(linear, local);
        return true;
    }
    const glm::mat2 above(*parent);
    if (std::abs(glm::determinant(above)) <= std::numeric_limits<float>::min()) {
        return false;
    }
    const glm::mat2 undo = glm::inverse(above);
    local->translation = undo * (glm::vec2(world[2]) - glm::vec2((*parent)[2]));
    switch (local->inherit) {
        case Joint::Inherit::Normal:
            split(undo * linear, local);
            break;
        case Joint::Inherit::OnlyTranslation:
            split(linear, local);
            break;
        case Joint::Inherit::NoRotationOrReflection: {
            float turn = 0.0F;
            const glm::mat2 kept = unturned(above, &turn);
            const float was = local->rotation;
            split(glm::inverse(kept) * linear, local);
            local->rotation = nearTo(local->rotation + turn, was);
            break;
        }
        case Joint::Inherit::NoScale:
        case Joint::Inherit::NoScaleOrReflection: {
            // what is kept of the parent follows the joint's own turn, so the turn is found first
            const glm::vec2 facing = undo * linear[0];
            const float rotation = nearTo(std::atan2(facing.y, facing.x), local->rotation);
            const glm::mat2 kept = unscaled(above, rotation, local->inherit == Joint::Inherit::NoScale);
            local->rotation = 0.0F;
            split(glm::inverse(kept) * linear, local);
            // the kept axes hold the joint's turn already, so what is left of it is shear
            local->shear += glm::vec2(local->rotation);
            local->rotation = rotation;
            break;
        }
    }
    return true;
}

};  // namespace v3d::animation::rig::internal
