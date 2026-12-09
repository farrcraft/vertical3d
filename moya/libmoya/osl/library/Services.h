/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/osl/library/Hit.h>
#include <moya/libmoya/osl/library/Point.h>

#include <cstdint>

namespace v3d::moya::osl::library {

/** The kind of the values an attribute holds. **/
enum class Base : std::uint8_t {
    /** Floats. **/
    Float,

    /** 32-bit integers. **/
    Integer,

    /** Strings, each a pointer to UTF-8 that lives as long as the services. **/
    String
};

/**
 * What a shader asks of the renderer while it runs, as functions libmoya gives moya_osl by
 * address with the context they read. A shader's matrix(), getattribute() and trace() reach
 * them. Each function returns 1 when it gives what was asked, and 0, writing nothing, when it
 * cannot. None throws.
 **/
struct Services {
    /** What each function is given as its first argument. **/
    void * context { nullptr };

    /**
     * Writes the matrix from a named space into world space at a time, or from world space into
     * the named space when inverse is 1, as sixteen floats column after column. The matrix of a
     * projection, such as into raster space, divides by w.
     **/
    std::uint32_t (*space)(void * context, const char * name, float time, std::uint32_t inverse, float * out) noexcept { nullptr };

    /**
     * Writes an attribute of a point: elements values of components each, of the kind base names,
     * one after another.
     **/
    std::uint32_t (*attribute)(void * context, const Point * point, const char * name, Base base, std::uint32_t components, std::uint32_t elements,
        void * out) noexcept { nullptr };

    /**
     * Traces a ray from a point along a direction, meeting surfaces between the distances start
     * and end along it, and writes the nearest it meets. A ray that meets none returns 0.
     **/
    std::uint32_t (*trace)(void * context, const Point * point, const float * origin, const float * direction, float start, float end,
        Hit * out) noexcept { nullptr };
};

};  // namespace v3d::moya::osl::library
