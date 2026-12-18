/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::texture {

/** The size of a texture's first level, and how many channels it holds. **/
struct Shape {
    std::uint32_t width { 0 };
    std::uint32_t height { 0 };
    std::uint32_t channels { 0 };
};

};  // namespace v3d::moya::texture
