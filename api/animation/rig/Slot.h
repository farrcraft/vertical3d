/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::animation::rig {

/**
 * A place in the draw order that shows one attachment at a time, or none.
 **/
struct Slot final {
    /**
     * How a slot's parts are blended over what is drawn behind them.
     **/
    enum class Blend : std::uint8_t {
        Normal,
        Additive,
        Multiply,
        Screen
    };

    std::string name;
    std::uint16_t joint{ 0 };  /**< the joint a region on the slot stands on, and an unweighted mesh moves with **/

    /**
     * The names of the attachments the slot can show. A skin gives each name an attachment, and
     * a pose and an attachment track name one by its index here.
     **/
    std::vector<std::string> names;

    /**
     * The index into names of the attachment shown in the setup pose, or -1 for none.
     **/
    std::int32_t attachment{ -1 };

    /**
     * Multiplies the colour of every part the slot shows, in straight RGBA.
     **/
    glm::vec4 colour{ 1.0F };

    /**
     * The colour the darkest texel becomes, for a two-colour tint, or none for a slot tinted by
     * colour alone.
     **/
    std::optional<glm::vec3> dark;
    Blend blend{ Blend::Normal };
};

};  // namespace v3d::animation::rig
