/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/volume/Medium.h>

#include <cstdint>

namespace v3d::moya::kernel::integrate::media {

/**
 * A closed surface a path is inside: the key of the chain of instances that placed it, its
 * priority, the index of refraction of the medium it encloses, and its material, whose medium it
 * encloses. walk is one when the path walks the medium the material's subsurface gives, and zero
 * when it is in the material's own medium. object and asset are the innermost and the outermost
 * instance of the chain, by their indices in the scene, which name the medium for what a camera
 * sample covers.
 *
 * shaded is one when the surface's material shades its medium, which medium then holds as the
 * path took it where it crossed into the surface. A path that walks the subsurface of a material
 * that is not layered holds the medium below the subsurface there.
 **/
struct Enclosure {
    std::uint32_t key { 0 };
    std::int32_t priority { 0 };
    float index { 1.0F };
    std::uint32_t material { 0 };
    std::uint32_t walk { 0 };
    std::uint32_t object { 0 };
    std::uint32_t asset { 0 };
    std::uint32_t shaded { 0 };
    volume::Medium medium {};
};

};  // namespace v3d::moya::kernel::integrate::media
