/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::image::production::layer {

/**
 * How a layer or a group is mixed with what lies below it, by the names Photoshop gives its modes.
 *
 * PassThrough is a group's alone: its layers are mixed with what lies below the group, each by its
 * own mode. Unknown is a mode the file names by a key the reader does not have.
 **/
enum class BlendMode : std::uint8_t {
    PassThrough,
    Normal,
    Dissolve,
    Darken,
    Multiply,
    ColourBurn,
    LinearBurn,
    DarkerColour,
    Lighten,
    Screen,
    ColourDodge,
    LinearDodge,
    LighterColour,
    Overlay,
    SoftLight,
    HardLight,
    VividLight,
    LinearLight,
    PinLight,
    HardMix,
    Difference,
    Exclusion,
    Subtract,
    Divide,
    Hue,
    Saturation,
    Colour,
    Luminosity,
    Unknown
};

};  // namespace v3d::image::production::layer
