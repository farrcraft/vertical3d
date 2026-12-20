/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

#include <glm/vec2.hpp>

namespace v3d::animation::rig {

/**
 * A joint's place relative to its parent. Angles are in radians, counter-clockwise, and the
 * rig's space has y up.
 **/
struct Joint final {
    /**
     * What a joint takes from its parent's transform. Every choice takes the parent's
     * translation.
     **/
    enum class Inherit : std::uint8_t {
        Normal,                  /**< the whole transform **/
        OnlyTranslation,         /**< the position, and none of the turn, scale or shear **/
        NoRotationOrReflection,  /**< the scale and shear, but not the turn or a mirroring **/
        NoScale,                 /**< the turn and a mirroring, but not the scale **/
        NoScaleOrReflection      /**< the turn, but neither the scale nor a mirroring **/
    };

    std::string name;
    std::int32_t parent{ -1 };  /**< an index into the rig's joints, always lower than this one's, or -1 **/
    glm::vec2 translation{ 0.0F };
    float rotation{ 0.0F };
    glm::vec2 scale{ 1.0F };

    /**
     * Turns the joint's x and y axes on their own, after its rotation: x by shear.x and y by
     * shear.y.
     **/
    glm::vec2 shear{ 0.0F };
    Inherit inherit{ Inherit::Normal };

    /**
     * The joint's length along its x axis. Nothing here uses it. Constraints and an editor do.
     **/
    float length{ 0.0F };
};

};  // namespace v3d::animation::rig
