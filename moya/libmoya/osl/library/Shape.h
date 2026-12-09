/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::osl::library {

/** A texture's first level's size, and how many channels it holds. **/
struct Shape {
    std::uint32_t width { 0 };
    std::uint32_t height { 0 };
    std::uint32_t channels { 0 };

    /** 1 for a UDIM image asked of with no coordinate, which holds no one size. **/
    std::uint32_t udim { 0 };
};

};  // namespace v3d::moya::osl::library
