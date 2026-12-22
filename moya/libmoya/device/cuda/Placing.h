/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::cuda {

/**
 * Whether the surfaces an instance places may be cut out. An instance that names no material
 * leaves them as the chain around it has them. One that names any makes them cut out where one of
 * its materials is, and solid otherwise.
 **/
enum class Cut : std::uint8_t {
    Inherited,
    Solid,
    Out
};

/** What a hit's chain reads of an instance, found by the instance's index in the scene. **/
struct Placing {
    /** The geometry it places, when it places one. **/
    std::uint32_t geometry { 0 };

    Cut cut { Cut::Inherited };
};

};  // namespace v3d::moya::device::cuda
