/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/osl/library/Hit.h>
#include <moya/libmoya/osl/library/Point.h>
#include <moya/libmoya/osl/library/Shape.h>
#include <moya/libmoya/osl/library/Texture.h>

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
 * address with the context they read. A shader's matrix(), getattribute(), trace(), texture()
 * and gettextureinfo() reach them. Each function returns 1 when it gives what was asked, and 0,
 * writing nothing, when it cannot. None throws.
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
     * one after another. derivatives is null when no derivatives are asked for. Otherwise it holds
     * the attribute's changes along x and then along y, each as many floats as the attribute,
     * zero until the function writes them.
     **/
    std::uint32_t (*attribute)(void * context, const Point * point, const char * name, Base base, std::uint32_t components, std::uint32_t elements,
        void * out, float * derivatives) noexcept { nullptr };

    /**
     * Traces a ray from a point along a direction, meeting surfaces between the distances start
     * and end along it, and writes the nearest it meets. A ray that meets none returns 0.
     **/
    std::uint32_t (*trace)(void * context, const Point * point, const float * origin, const float * direction, float start, float end,
        Hit * out) noexcept { nullptr };

    /**
     * Reads the texture of a name at a lookup, filtered over its footprint, and writes its texel's
     * four channels to out and how many channels the texture holds to channels. A name no texture
     * is held under, and a UDIM tile that is not found, return 0.
     **/
    std::uint32_t (*texture)(void * context, const char * name, const Lookup * lookup, float * out, std::uint32_t * channels) noexcept { nullptr };

    /**
     * Writes the shape of the texture of a name: of the UDIM tile a coordinate s and t names when
     * placed is 1. A UDIM image asked of with placed 0 is udim, with no size and no channels. A
     * name no texture is held under, and a UDIM tile that is not found, return 0.
     **/
    std::uint32_t (*shape)(void * context, const char * name, std::uint32_t placed, float s, float t, Shape * out) noexcept { nullptr };

    /**
     * The render's labels, labelCount of them, each UTF-8 that lives as long as the services. A
     * closure's label is numbered by its place among them, and one they do not hold is none.
     **/
    const char * const * labels { nullptr };
    std::uint32_t labelCount { 0 };
};

};  // namespace v3d::moya::osl::library
