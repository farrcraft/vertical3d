/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/kernel/integrate/manifold/Origin.h>

#include <cstdint>
#include <limits>

#include <glm/vec3.hpp>

/** Manifold next event estimation: walks across refracting casters to a light. **/
namespace v3d::moya::kernel::integrate::manifold {

/** The count of a path's chain that no walk can find. **/
inline constexpr std::uint32_t kBroken = std::numeric_limits<std::uint32_t>::max();

/** The most interfaces a walk's chain holds, whatever the options ask. **/
inline constexpr std::uint32_t kMostInterfaces = 8;

/**
 * What a path keeps of the casters it has refracted through since it last scattered from a
 * surface by a lobe that is not singular.
 *
 * origin is that surface's point, and set its set of linked lights. count is how many casters'
 * refractions the path has made since, and kBroken once it has made any other bounce, or
 * scattered in a medium. rough is how many of those refractions were not singular. first is
 * where it met the first caster. density is the density of the BSDF sample at the origin, times
 * the density of each refraction after it. outsides are the indices of refraction the BSDF of
 * each of those casters took beyond it.
 **/
struct Chained {
    Origin origin;
    glm::vec3 first { 0.0F };
    float density { 0.0F };
    float outsides[kMostInterfaces] {};
    std::uint32_t set { 0 };
    std::uint32_t count { kBroken };
    std::uint32_t rough { 0 };
};

};  // namespace v3d::moya::kernel::integrate::manifold
