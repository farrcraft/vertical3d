/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Measured.h"

#include <api/animation/rig/Clip.h>
#include <vertical3d/src/scene/item/flat/Placement.h>

#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::cutout {

/**
 **/
Measured Measured::from(const item::flat::Placement& rest, v3d::animation::rig::Clip::JointChannel::Path path) {
    using Path = v3d::animation::rig::Clip::JointChannel::Path;
    const glm::vec2 degrees(glm::degrees(1.0F));
    switch (path) {
        case Path::Translation:
            return { .paths = { "translation.x", "translation.y" }, .offset = rest.translation };
        case Path::Rotation:
            return { .paths = { "rotation" }, .scale = degrees, .offset = glm::vec2(rest.rotation) };
        case Path::Scale:
            return { .paths = { "scale.x", "scale.y" }, .scale = 1.0F / rest.scale };
        case Path::Shear:
            return { .paths = { "shear.x", "shear.y" }, .scale = degrees, .offset = rest.shear };
    }
    return {};
}

};  // namespace v3d::editor::scene::exchange::cutout
