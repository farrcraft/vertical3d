/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Key.h>
#include <moya/libmoya/kernel/geometry/Motion.h>
#include <moya/libmoya/kernel/Qualifiers.h>

#include <cstdint>

#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::moya::kernel::osl {

/**
 * A coordinate system the scene names, as a GPU reads it: the hash of its name, as OSL hashes a
 * string, and its transformation into world space. A system with keys moves over the shutter, and
 * one with none is still.
 **/
struct Space {
    std::uint64_t name { 0 };
    glm::mat4 still { 1.0F };

    /** Where its keys start among the scene's keys, and how many it has. **/
    std::uint32_t keys { 0 };
    std::uint32_t keyCount { 0 };
};

/**
 * The matrix from a coordinate system into world space at a time, or from world space into it
 * when inverse is true. keys are the scene's keys the system's are among.
 **/
MOYA_KERNEL inline glm::mat4 spaceAt(const Space & space, const geometry::Key * keys, float time, bool inverse) {
    const glm::mat4 toWorld = space.keyCount == 0U ? space.still : geometry::transformAt(keys + space.keys, space.keyCount, time);
    return inverse ? glm::inverse(toWorld) : toWorld;
}

};  // namespace v3d::moya::kernel::osl
