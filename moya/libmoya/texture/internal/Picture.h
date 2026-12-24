/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/texture/Level.h>

#include <cstdint>
#include <string>

namespace v3d::moya::texture::internal {

/** An image read to be made into a texture. **/
struct Picture {
    Level level;
    std::uint32_t channels { 0 };

    /** Whether any channel read was held as 32-bit values. **/
    bool floats { false };

    /**
     * Whether it was of halves or floats, which hold linear values where the file states no
     * space.
     **/
    bool linear { false };

    /** The space the file states, as image::production::Header gives it, or empty. **/
    std::string space;

    /** Whether the file's chromaticities are of no space with an ID. **/
    bool unnamedSpace { false };
};

};  // namespace v3d::moya::texture::internal
