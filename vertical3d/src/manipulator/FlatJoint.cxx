/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "FlatJoint.h"

#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/Properties.h>

#include <algorithm>
#include <cmath>
#include <optional>

#include <boost/shared_ptr.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::manipulator {

namespace {

namespace flat = scene::item::flat;

/**
 * The share of a move below which its part along one axis is rounding, and is dropped.
 **/
constexpr float ROUNDING = 1e-5F;

/**
 * A move with the part that is only rounding dropped, so a drag along an axis changes one number.
 **/
glm::vec2 cleaned(glm::vec2 move) {
    const float least = glm::length(move) * ROUNDING;
    for (int axis = 0; axis < 2; axis++) {
        if (std::abs(move[axis]) <= least) {
            move[axis] = 0.0F;
        }
    }
    return move;
}

};  // namespace

/**
 **/
FlatJoint::FlatJoint(const boost::shared_ptr<scene::item::flat::Joint>& joint, const scene::evaluation::Evaluation& evaluation) :
    joint_(joint),
    pose_(joint->pose()),
    plane_(1.0F),
    parent_(1.0F),
    origin_(0.0F),
    collapsed_(false) {
    const scene::Pose shown = evaluation.pose(*joint);
    pose_ = shown.flat.value_or(pose_);
    scene::evaluation::Placed placed = evaluation.placed(joint->id());
    if (!placed.flat) {
        placed = scene::evaluation::under(shown, nullptr);
    }
    origin_ = glm::vec3(placed.world[3]);
    plane_ = placed.flat.value_or(scene::evaluation::Placed::Flat()).space;
    const glm::vec3 normal = glm::cross(glm::vec3(plane_[0]), glm::vec3(plane_[1]));
    const float area = glm::length(normal);
    collapsed_ = !std::isfinite(area) || area <= 0.0F;
    if (!collapsed_) {
        plane_[2] = glm::vec4(normal / area, 0.0F);
        parent_ = flat::inPlane(glm::inverse(plane_) * placed.parent);
    }
}

/**
 **/
glm::vec3 FlatJoint::origin() const noexcept {
    return origin_;
}

/**
 **/
glm::quat FlatJoint::frame(const glm::vec3& along, const glm::vec3& beside, const glm::quat& fallback) {
    const glm::vec3 normal = glm::cross(along, beside);
    const float area = glm::length(normal);
    if (!std::isfinite(area) || area <= 0.0F) {
        return fallback;
    }
    const glm::vec3 x = glm::normalize(along);
    const glm::vec3 z = normal / area;
    return glm::normalize(glm::quat_cast(glm::mat3(x, glm::cross(z, x), z)));
}

/**
 **/
glm::quat FlatJoint::plane() const {
    return frame(glm::vec3(plane_[0]), glm::vec3(plane_[1]), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
}

/**
 **/
glm::quat FlatJoint::axes() const {
    const glm::mat4 world = plane_ * flat::inSpace(flat::compose(pose_.stands(), pose_.inherit, &parent_));
    return frame(glm::vec3(world[0]), glm::vec3(world[1]), plane());
}

/**
 **/
flat::Placement FlatJoint::aim() const {
    const flat::Placement stands = pose_.stands();
    flat::Placement aimed{ .rotation = stands.rotation };
    // a joint that refuses its parent's scale is sheared after its angle has met the parent, so its
    // angle turns the axis it has before the shear
    if (pose_.inherit != flat::Inherit::NoScale && pose_.inherit != flat::Inherit::NoScaleOrReflection) {
        aimed.shear.x = stands.shear.x;
    }
    return aimed;
}

/**
 **/
void FlatJoint::apply(const glm::vec3& shift, const glm::quat& turn, const glm::vec3& stretch, float least) {
    if (collapsed_) {
        return;
    }
    const glm::mat4 unplane = glm::inverse(plane_);
    const glm::vec3 normal(plane_[2]);
    // the part of the turn about the plane's normal
    const float angle = 2.0F * std::atan2(glm::dot(glm::vec3(turn.x, turn.y, turn.z), normal), turn.w);
    // only a move of the origin is wanted, so the parent is taken at the figure's origin, where no
    // distance is lost to rounding
    glm::mat3 parent = parent_;
    parent[2] = glm::vec3(0.0F, 0.0F, 1.0F);
    const flat::Placement aimed = aim();
    const glm::mat4 turned = unplane * glm::mat4_cast(glm::angleAxis(angle, normal)) * plane_;
    glm::mat3 to = glm::mat3(flat::inPlane(turned)) * flat::compose(aimed, pose_.inherit, &parent);
    to[2] = glm::vec3(glm::vec2(unplane * glm::vec4(shift, 0.0F)), 1.0F);
    const std::optional<flat::Placement> local = flat::localise(to, &parent, pose_.inherit, aimed);
    if (!local) {
        return;
    }

    pose_.own.translation += cleaned(local->translation);
    if (angle != 0.0F) {
        pose_.own.rotation += local->rotation - aimed.rotation;
    }
    for (int axis = 0; axis < 2; axis++) {
        if (stretch[axis] != 1.0F) {
            const float scale = pose_.own.scale[axis];
            pose_.own.scale[axis] = std::copysign(std::max(std::abs(scale) * stretch[axis], least), scale);
        }
    }
    joint_->pose(pose_);
    origin_ = glm::vec3(plane_ * glm::vec4(glm::vec2(flat::compose(pose_.stands(), pose_.inherit, &parent_)[2]), 0.0F, 1.0F));
}

};  // namespace v3d::editor::manipulator
