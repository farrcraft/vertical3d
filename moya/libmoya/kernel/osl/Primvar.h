/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/Qualifiers.h>
#include <moya/libmoya/kernel/surface/Primvar.h>
#include <moya/libmoya/kernel/surface/Surfaces.h>

#include <cstddef>
#include <cstdint>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::osl {

/**
 * A point on a primitive, as a primvar is read at it: the weights of a triangle's corners, and
 * how u and v change along each axis of the footprint.
 **/
struct PrimvarPoint {
    std::uint32_t geometry { 0 };
    std::uint32_t primitive { 0 };
    glm::vec3 weights { 1.0F, 0.0F, 0.0F };
    float dudx { 0.0F };
    float dvdx { 0.0F };
    float dudy { 0.0F };
    float dvdy { 0.0F };
};

/**
 * Writes a primvar of a geometry at a point into count floats, as a material's geompropvalue reads
 * it, or returns false, where the geometry has no primvar of the number or one of another width.
 *
 * derivatives is null when none are asked for. Otherwise it is given the primvar's changes along
 * x and then along y, count floats each. A primvar is read linearly in a triangle's weights. The
 * weights change along each axis of the footprint as u and v do. Each change is therefore the
 * primvar read at the weights moved along the axis, less its value.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - number then width; value then changes
MOYA_KERNEL inline bool primvarAt(const surface::Surfaces & surfaces, const PrimvarPoint & point, std::uint32_t number, std::uint32_t count, float * out,
    float * derivatives) {
    if (point.geometry >= surfaces.geometries.size) {
        return false;
    }
    const surface::Primvar * primvar = surfaces.primvar(point.geometry, number);
    if (primvar == nullptr || !surfaces.read(*primvar, point.primitive, point.weights, out, count)) {
        return false;
    }
    if (derivatives == nullptr) {
        return true;
    }
    const glm::vec3 changes[2] { { -point.dudx - point.dvdx, point.dudx, point.dvdx }, { -point.dudy - point.dvdy, point.dudy, point.dvdy } };
    for (std::uint32_t axis = 0; axis < 2U; ++axis) {
        float * moved = derivatives + (static_cast<std::size_t>(axis) * count);
        surfaces.read(*primvar, point.primitive, point.weights + changes[axis], moved, count);
        for (std::uint32_t i = 0; i < count; ++i) {
            moved[i] -= out[i];
        }
    }
    return true;
}

};  // namespace v3d::moya::kernel::osl
