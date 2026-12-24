/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placement.h"

#include <api/type/Transform.h>
#include <vertical3d/src/scene/item/Bone.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>

#include <cmath>

#include <glm/ext/quaternion_float.hpp>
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
Stand standOf(const scene::item::Item& item) {
    const scene::Pose held = scene::pose(item);
    return { .placement = held.placement, .rest = held.rest };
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
void stand(scene::item::Item* item, const Stand& stand) {
    item->placement(stand.placement);
    if (scene::item::Bone* bone = scene::item::asBone(item); bone != nullptr && stand.rest) {
        bone->rest(*stand.rest);
    }
}

};  // namespace v3d::editor::command
