/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Placed.h"

#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/Properties.h>

#include <cmath>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::editor::scene::evaluation {

/**
 **/
Placed under(const Pose& pose, const Placed* above) {
    Placed made;
    if (above != nullptr) {
        made.parent = above->world;
    }
    if (!pose.flat) {
        made.local = pose.stands().matrix();
        made.world = made.parent * made.local;
        return made;
    }
    const item::flat::Placement stands = pose.flat->stands();
    const bool beneath = above != nullptr && above->flat;
    Placed::Flat flat = planeOf(above);
    const glm::mat3 parent = flat.joint;
    flat.joint = item::flat::compose(stands, pose.flat->inherit, beneath ? &parent : nullptr);
    glm::mat3 local = item::flat::compose(stands, item::flat::Inherit::Normal, nullptr);
    if (beneath && pose.flat->inherit != item::flat::Inherit::Normal) {
        const float area = glm::determinant(parent);
        if (std::isfinite(area) && area != 0.0F) {
            local = glm::inverse(parent) * flat.joint;
        }
    }
    made.local = item::flat::inSpace(local);
    made.world = flat.space * item::flat::inSpace(flat.joint);
    made.flat = flat;
    return made;
}

/**
 **/
Placed::Flat planeOf(const Placed* above) {
    if (above == nullptr) {
        return {};
    }
    return above->flat ? *above->flat : Placed::Flat{ .space = above->world };
}

};  // namespace v3d::editor::scene::evaluation
