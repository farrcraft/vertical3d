/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/BlendMode.h>

#include <algorithm>
#include <string_view>

namespace v3d::image::production::layer::internal {

/** A blend mode and the four characters a file names it by. **/
struct Blend {
    std::string_view key;
    BlendMode mode;
};

inline constexpr Blend BLENDS[] = {
    { .key = "pass", .mode = BlendMode::PassThrough },
    { .key = "norm", .mode = BlendMode::Normal },
    { .key = "diss", .mode = BlendMode::Dissolve },
    { .key = "dark", .mode = BlendMode::Darken },
    { .key = "mul ", .mode = BlendMode::Multiply },
    { .key = "idiv", .mode = BlendMode::ColourBurn },
    { .key = "lbrn", .mode = BlendMode::LinearBurn },
    { .key = "dkCl", .mode = BlendMode::DarkerColour },
    { .key = "lite", .mode = BlendMode::Lighten },
    { .key = "scrn", .mode = BlendMode::Screen },
    { .key = "div ", .mode = BlendMode::ColourDodge },
    { .key = "lddg", .mode = BlendMode::LinearDodge },
    { .key = "lgCl", .mode = BlendMode::LighterColour },
    { .key = "over", .mode = BlendMode::Overlay },
    { .key = "sLit", .mode = BlendMode::SoftLight },
    { .key = "hLit", .mode = BlendMode::HardLight },
    { .key = "vLit", .mode = BlendMode::VividLight },
    { .key = "lLit", .mode = BlendMode::LinearLight },
    { .key = "pLit", .mode = BlendMode::PinLight },
    { .key = "hMix", .mode = BlendMode::HardMix },
    { .key = "diff", .mode = BlendMode::Difference },
    { .key = "smud", .mode = BlendMode::Exclusion },
    { .key = "fsub", .mode = BlendMode::Subtract },
    { .key = "fdiv", .mode = BlendMode::Divide },
    { .key = "hue ", .mode = BlendMode::Hue },
    { .key = "sat ", .mode = BlendMode::Saturation },
    { .key = "colr", .mode = BlendMode::Colour },
    { .key = "lum ", .mode = BlendMode::Luminosity },
};

/** The blend mode a key names, or BlendMode::Unknown. **/
inline BlendMode blendOf(std::string_view key) {
    const Blend * const found = std::ranges::find(BLENDS, key, &Blend::key);
    return found == std::ranges::end(BLENDS) ? BlendMode::Unknown : found->mode;
}

};  // namespace v3d::image::production::layer::internal
