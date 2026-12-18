/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/geometry/Hit.h>
#include <moya/libmoya/kernel/geometry/Ray.h>
#include <moya/libmoya/kernel/surface/Derivatives.h>

#include <cstdint>

#include <glm/vec3.hpp>

namespace v3d::moya::kernel::integrate::manifold {

/**
 * One refracting interface of a walk's chain: the ray that met it and the hit, where it lies,
 * its geometric and shading normals, and how they change across it. key names its surface, and
 * ratio is the index of refraction behind its shading normal over the one in front of it. smooth
 * is whether the closure it refracts by is singular.
 **/
struct Vertex {
    geometry::Ray ray;
    geometry::Hit hit;
    glm::vec3 position { 0.0F };
    glm::vec3 geometric { 0.0F, 0.0F, 1.0F };
    glm::vec3 shading { 0.0F, 0.0F, 1.0F };
    surface::Derivatives derivatives;
    std::uint32_t key { 0 };
    float ratio { 1.0F };
    bool smooth { true };
};

};  // namespace v3d::moya::kernel::integrate::manifold
