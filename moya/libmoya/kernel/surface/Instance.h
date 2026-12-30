/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <limits>

#include <glm/mat4x4.hpp>

namespace v3d::moya::kernel::surface {

/** The geometry of an instance that places a group, which places no geometry. **/
inline constexpr std::uint32_t kGroup = std::numeric_limits<std::uint32_t>::max();

/** The place among the instances of one a chain does not hold. **/
inline constexpr std::uint32_t kNoInstance = std::numeric_limits<std::uint32_t>::max();

/**
 * An instance as shading reads it: its transformation from its prototype's space into the space
 * of the group that holds it, and its keys when it moves. It also holds the geometry it places,
 * its list of materials and its priority.
 **/
struct Instance {
    /** The transformation when it holds still, and at its first sample when it moves. **/
    glm::mat4 transform { 1.0F };

    /** Its first key and how many it has, which is more than one when it moves. **/
    std::uint32_t keys { 0 };
    std::uint32_t keyCount { 0 };

    std::uint32_t geometry { kGroup };

    /**
     * The first of its materials among the surfaces' slotMaterials, one for each slot, and how
     * many it has, which is zero for an instance that names none.
     **/
    std::uint32_t materials { 0 };
    std::uint32_t materialCount { 0 };

    /**
     * Its priority where the media of closed surfaces overlap. A hit takes the priority of the
     * innermost instance in its chain whose priority is not zero.
     **/
    std::int32_t priority { 0 };

    /**
     * One when it is marked as a caster: a manifold walk crosses the refracting surfaces it
     * places, and those of every instance below it.
     **/
    std::uint32_t caster { 0 };

    /** The figure it is a part of, or zero for none, and its number in the figure's order. **/
    std::int32_t figure { 0 };
    std::int32_t order { 0 };
};

};  // namespace v3d::moya::kernel::surface
