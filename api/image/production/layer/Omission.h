/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string_view>

namespace v3d::image::production::layer {

/**
 * Something a file says of a layer or a group that the reader does not give. A picture made from
 * what it does give then differs from the one the paint program shows.
 *
 * - Clipping: it is drawn only where the layer below it is.
 * - Adjustment: it holds no paint, and changes the colour of what lies below it.
 * - Fill: it is filled with a colour, a gradient or a pattern, and the file holds no pixels for it.
 * - Artboard: it is an artboard, whose background and edges are not given.
 * - Effects: it has effects, such as a shadow or a stroke, which are not in its pixels. A file
 *   also keeps effects that are each turned off, and they are reported too.
 * - VectorMask: it is masked by a path, and the file holds no pixels for the mask.
 * - MaskSettings: its mask is feathered, or it has two masks and their density is reduced.
 **/
enum class Omission : std::uint8_t {
    Clipping,
    Adjustment,
    Fill,
    Artboard,
    Effects,
    VectorMask,
    MaskSettings
};

/** What an omission is called in a message to a person, such as "layer effects". **/
constexpr std::string_view nameOf(Omission omission) {
    switch (omission) {
    case Omission::Clipping:
        return "a clipping group";
    case Omission::Adjustment:
        return "an adjustment layer";
    case Omission::Fill:
        return "a fill layer";
    case Omission::Artboard:
        return "an artboard";
    case Omission::Effects:
        return "layer effects";
    case Omission::VectorMask:
        return "a vector mask";
    case Omission::MaskSettings:
        break;
    }
    return "a mask's feather or density";
}

};  // namespace v3d::image::production::layer
