/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::osl::library {

/** How a texture lookup reads beyond the texture's edge along one axis. **/
enum class Wrap : std::uint8_t {
    /** A coordinate outside zero to one reads zero, and a filter past the edge reads the edge. **/
    Black,

    /** A texel beyond the edge is the nearest edge texel. **/
    Clamp,

    /** The texture repeats. **/
    Periodic,

    /** The texture repeats, every other copy reflected. **/
    Mirror
};

/**
 * A lookup a shader's texture() asks for, in OSL's texture coordinates: s runs across the texture
 * from its left edge, and t down it from its top edge, each from zero to one. The footprint's two
 * axes are the changes in s and t along x and along y.
 **/
struct Lookup {
    float s { 0.0F };
    float t { 0.0F };
    float dsdx { 0.0F };
    float dtdx { 0.0F };
    float dsdy { 0.0F };
    float dtdy { 0.0F };
    Wrap swrap { Wrap::Periodic };
    Wrap twrap { Wrap::Periodic };

    /** 1 to read the first level's texel the coordinate lies in, and 0 to filter. **/
    std::uint32_t closest { 0 };
};

};  // namespace v3d::moya::osl::library
