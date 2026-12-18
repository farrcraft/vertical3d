/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/osl/library/Point.h>

#include <cstdint>

namespace v3d::moya::osl::library {

/**
 * The surface a ray a shader traced met, which getmessage("trace", ...) reads. Each vector is
 * three floats in world space.
 **/
struct Hit {
    /** How far along the ray the surface is, in world units. **/
    float distance { 0.0F };

    float position[3] {};

    /** The shading normal and the surface's own normal there, each of unit length. **/
    float normal[3] { 0.0F, 0.0F, 1.0F };
    float geometric[3] { 0.0F, 0.0F, 1.0F };

    /** The hit's parameters on its primitive. **/
    float u { 0.0F };
    float v { 0.0F };

    /** The innermost instance that places the surface met, by its index in the scene. **/
    std::uint32_t instance { kNone };

    /** That instance's name, which lives as long as the services that traced the ray, or null. **/
    const char * name { nullptr };
};

};  // namespace v3d::moya::osl::library
