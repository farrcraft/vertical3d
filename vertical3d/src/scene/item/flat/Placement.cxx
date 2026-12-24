/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placement.h"

#include <api/animation/rig/Compose.h>
#include <api/animation/rig/Pose.h>

#include <cmath>
#include <optional>

#include "Inherit.h"

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::scene::item::flat {

namespace {

constexpr float TURN = 360.0F;
constexpr float HALF_TURN = 180.0F;

bool finite(const glm::vec2& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y);
}

/**
 * A placement in the engine's form, whose angles are in radians.
 **/
v3d::animation::rig::Pose::Joint engine(const Placement& placement, Inherit inherit) {
    return { .translation = placement.translation, .rotation = glm::radians(placement.rotation), .scale = placement.scale,
        .shear = glm::radians(placement.shear), .inherit = inherit };
}

};  // namespace

/**
 **/
bool valid(const Placement& rest) noexcept {
    return finite(rest.translation) && std::isfinite(rest.rotation) && finite(rest.scale) && finite(rest.shear) &&
        rest.scale.x != 0.0F && rest.scale.y != 0.0F;
}

/**
 **/
Placement posed(const Placement& rest, const Placement& own) {
    return { .translation = rest.translation + own.translation, .rotation = rest.rotation + own.rotation, .scale = rest.scale * own.scale,
        .shear = rest.shear + own.shear };
}

/**
 **/
Placement fromRest(const Placement& rest, const Placement& stands) {
    return { .translation = stands.translation - rest.translation, .rotation = stands.rotation - rest.rotation, .scale = stands.scale / rest.scale,
        .shear = stands.shear - rest.shear };
}

/**
 **/
Placement restFor(const Placement& rest, const Placement& own, const Placement& stands) {
    Placement made{ .translation = stands.translation - own.translation, .rotation = stands.rotation - own.rotation, .scale = rest.scale,
        .shear = stands.shear - own.shear };
    for (int axis = 0; axis < 2; axis++) {
        const float scale = stands.scale[axis] / own.scale[axis];
        if (std::isfinite(scale) && scale != 0.0F) {
            made.scale[axis] = scale;
        }
    }
    return made;
}

/**
 **/
glm::mat3 compose(const Placement& stands, Inherit inherit, const glm::mat3* parent) {
    return v3d::animation::rig::compose(engine(stands, inherit), parent);
}

/**
 **/
std::optional<Placement> localise(const glm::mat3& world, const glm::mat3* parent, Inherit inherit, const Placement& like) {
    v3d::animation::rig::Pose::Joint local = engine(like, inherit);
    if (!v3d::animation::rig::localise(world, parent, &local)) {
        return std::nullopt;
    }
    Placement made{ .translation = local.translation, .rotation = glm::degrees(local.rotation), .scale = local.scale,
        .shear = glm::degrees(local.shear) };
    if (like.scale.x < 0.0F) {
        // both axes mirrored and half a turn more give the same matrix
        made.scale = -made.scale;
        made.rotation += HALF_TURN;
    }
    if (inherit != Inherit::NoScale && inherit != Inherit::NoScaleOrReflection) {
        // the turn of the x axis is split between the angle and the shear, as it was
        made.rotation -= like.shear.x;
        made.shear += glm::vec2(like.shear.x);
    }
    made.rotation = like.rotation + std::remainder(made.rotation - like.rotation, TURN);
    return made;
}

/**
 **/
glm::mat4 inSpace(const glm::mat3& plane) {
    return { glm::vec4(plane[0].x, plane[0].y, 0.0F, 0.0F), glm::vec4(plane[1].x, plane[1].y, 0.0F, 0.0F), glm::vec4(0.0F, 0.0F, 1.0F, 0.0F),
        glm::vec4(plane[2].x, plane[2].y, 0.0F, 1.0F) };
}

/**
 **/
glm::mat3 inPlane(const glm::mat4& space) {
    return { glm::vec3(space[0].x, space[0].y, 0.0F), glm::vec3(space[1].x, space[1].y, 0.0F), glm::vec3(space[3].x, space[3].y, 1.0F) };
}

};  // namespace v3d::editor::scene::item::flat
