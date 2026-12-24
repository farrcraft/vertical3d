/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::moya::device::hip {

/** The scene of an instance that places a geometry, which holds no scene. **/
inline constexpr std::uint32_t kNoScene = 0xffffffffU;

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

/**
 * An instance of a HIP RT scene, as a hit names it there: by its index among that scene's
 * instances.
 **/
struct Slot {
    /** The instance's index in the scene, which a hit's chain names it by. **/
    std::uint32_t id { 0 };

    /** The HIP RT scene of the group it places, or kNoScene. **/
    std::uint32_t scene { kNoScene };

    /** The geometry it places, when it places one. **/
    std::uint32_t geometry { 0 };

    Cut cut { Cut::Inherited };

    /** The figure it is a part of, or zero for none, and its number in the figure's order. **/
    std::int32_t figure { 0 };
    std::int32_t order { 0 };
};

};  // namespace v3d::moya::device::hip
