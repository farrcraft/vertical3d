/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>

#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::moya::kernel::light {

/**
 * A light as it stands at one time: its transformation from its prototype's space into the world,
 * and the inverse. A light is evaluated through its pose, so that no evaluation inverts the
 * transformation again.
 **/
struct Pose {
    glm::mat4 toWorld { 1.0F };
    glm::mat4 toLocal { 1.0F };

    /** The pose of a transformation into the world, with its inverse taken. **/
    MOYA_KERNEL static Pose of(const glm::mat4 & toWorld) {
        return Pose { .toWorld = toWorld, .toLocal = glm::inverse(toWorld) };
    }
};

};  // namespace v3d::moya::kernel::light
