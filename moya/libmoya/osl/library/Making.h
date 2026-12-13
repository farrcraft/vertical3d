/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/osl/library/Shape.h>

#include <cstddef>
#include <cstdint>

namespace v3d::moya::osl::library {

/**
 * Receives a text: the name of an attribute or a texture a group reads, or why a call failed.
 * The text lives until the function returns.
 **/
using Named = void (*)(void * context, const char * text, std::size_t size);

/** What making a group gives back besides the group. **/
struct Making {
    /** Given the floats of each output, one for each output named. **/
    std::uint32_t * floats { nullptr };

    /** Given 1 for each output of integers and 0 for each of floats, one for each output named. **/
    std::uint32_t * integers { nullptr };

    /** What each function below is given as its first argument. **/
    void * context { nullptr };

    /** Given the name of each attribute the group reads of the point, with no object named. **/
    Named needed { nullptr };

    /** Given why the group is not made. **/
    Named failed { nullptr };

    /** Set to 1 when the group reads attributes whose names are known only while it runs. **/
    std::uint32_t unknown { 0 };

    /** Given the name of each texture the group reads that OSL's optimiser finds. **/
    Named texture { nullptr };

    /** Set to 1 when the group reads textures whose names are known only while it runs. **/
    std::uint32_t unknownTextures { 0 };

    /**
     * Writes the shape of the texture of a name, as Services::shape does with no coordinate, while
     * the group is optimised. OSL's optimiser asks it of each gettextureinfo() whose names are
     * constant, and holds the answer in the group. A texture that is not found returns 0, as
     * every texture does when there is no function.
     **/
    std::uint32_t (*shape)(void * context, const char * name, Shape * out) noexcept { nullptr };

    /** Set to 1 when the group gives closures and needs emission or uniform_edf: it may emit. **/
    std::uint32_t emits { 0 };

    /**
     * Set to 1 when the group gives closures and needs medium_vdf or anisotropic_vdf: it may give
     * the medium its surface encloses.
     **/
    std::uint32_t encloses { 0 };

    /**
     * Set to 1 when the group gives closures and needs subsurface_bssrdf: a path may walk the
     * medium below its surface.
     **/
    std::uint32_t subsurfaces { 0 };
};

};  // namespace v3d::moya::osl::library
