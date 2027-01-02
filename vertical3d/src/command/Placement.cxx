/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placement.h"

#include <api/type/Transform.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>

#include <cmath>
#include <optional>

#include <glm/ext/quaternion_float.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command {

namespace {

/**
 * How far apart two placements may be and still be the same one. A drag is measured
 * in world units of a scene whose primitives are one unit across.
 **/
const float tolerance = 1e-6F;

/**
 **/
bool close(float first, float second) {
    return std::fabs(first - second) <= tolerance;
}

/**
 **/
bool close(const glm::vec3& first, const glm::vec3& second) {
    return close(first.x, second.x) && close(first.y, second.y) && close(first.z, second.z);
}

/**
 **/
bool close(const glm::vec2& first, const glm::vec2& second) {
    return close(first.x, second.x) && close(first.y, second.y);
}

/**
 **/
bool close(const glm::quat& first, const glm::quat& second) {
    return close(first.w, second.w) && close(first.x, second.x) && close(first.y, second.y) && close(first.z, second.z);
}

};  // namespace

/**
 **/
bool same(const v3d::type::Transform& first, const v3d::type::Transform& second) {
    return close(first.position, second.position) &&
        close(first.rotation, second.rotation) &&
        close(first.scale, second.scale);
}

/**
 **/
bool same(const scene::item::flat::Placement& first, const scene::item::flat::Placement& second) {
    return close(first.translation, second.translation) && close(first.rotation, second.rotation) && close(first.scale, second.scale) &&
        close(first.shear, second.shear);
}

/**
 **/
Stand standOf(const scene::item::Item& item) {
    const scene::Pose held = scene::pose(item);
    return { .placement = held.placement, .rest = held.rest, .flat = held.flat };
}

/**
 **/
Stand moved(const scene::item::Item& item, const scene::Pose& pose, const v3d::type::Transform& stands) {
    if (!pose.rest) {
        return { .placement = stands };
    }
    return { .placement = item.placement(), .rest = scene::item::restFor(*pose.rest, pose.placement, stands) };
}

/**
 **/
glm::mat4 heldAt(const scene::Pose& pose, const scene::evaluation::Placed& placed) {
    return placed.solved ? placed.parent * pose.stands().matrix() : placed.world;
}

/**
 **/
Stand movedUnder(const scene::item::Item& item, const scene::Pose& pose, const glm::mat4& world, const scene::evaluation::Placed* above) {
    namespace flat = scene::item::flat;
    if (!pose.flat) {
        const glm::mat4 under = above == nullptr ? glm::mat4(1.0F) : above->world;
        return moved(item, pose, scene::evaluation::placement(glm::inverse(under) * world));
    }
    Stand made = standOf(item);
    const scene::evaluation::Placed::Flat plane = scene::evaluation::planeOf(above);
    const float volume = glm::determinant(plane.space);
    if (!std::isfinite(volume) || volume == 0.0F) {
        return made;
    }
    const flat::Placement stood = pose.flat->stands();
    const std::optional<flat::Placement> stands = flat::localise(flat::inPlane(glm::inverse(plane.space) * world),
        above != nullptr && above->flat ? &plane.joint : nullptr, pose.flat->inherit, stood);
    if (stands) {
        const flat::Placement rest = flat::restFor(pose.flat->rest, pose.flat->own, *stands);
        if (made.flat && flat::valid(rest)) {
            made.flat->rest = rest;
        }
    }
    return made;
}

/**
 **/
void stand(scene::item::Item* item, const Stand& stand) {
    if (item->kind() == scene::item::Item::Kind::Joint2D) {
        if (stand.flat) {
            static_cast<scene::item::flat::Joint*>(item)->pose(*stand.flat);
        }
        return;
    }
    item->placement(stand.placement);
    if (item->kind() == scene::item::Item::Kind::Joint && stand.rest) {
        static_cast<scene::item::Joint*>(item)->rest(*stand.rest);
    }
}

};  // namespace v3d::editor::command
