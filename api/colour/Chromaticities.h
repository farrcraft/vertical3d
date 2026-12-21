/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cmath>
#include <cstddef>
#include <string>

namespace v3d::colour {

/** How many linear spaces a file's chromaticities can name. **/
inline constexpr std::size_t LINEAR_SPACES = 6;

/** The Color Interop Forum IDs of those spaces. **/
inline constexpr const char * const LINEAR_IDS[LINEAR_SPACES] = {
    "lin_ap0_scene", "lin_ap1_scene", "lin_rec709_scene", "lin_p3d65_scene", "lin_rec2020_scene", "lin_adobergb_scene",
};

/** Each of LINEAR_IDS' chromaticities, x and y: the red, green and blue primaries, then white. **/
inline constexpr float LINEAR_PRIMARIES[LINEAR_SPACES][4][2] = {
    { { 0.7347F, 0.2653F }, { 0.0F, 1.0F }, { 0.0001F, -0.077F }, { 0.32168F, 0.33767F } },
    { { 0.713F, 0.293F }, { 0.165F, 0.830F }, { 0.128F, 0.044F }, { 0.32168F, 0.33767F } },
    { { 0.64F, 0.33F }, { 0.30F, 0.60F }, { 0.15F, 0.06F }, { 0.3127F, 0.3290F } },
    { { 0.680F, 0.320F }, { 0.265F, 0.690F }, { 0.150F, 0.060F }, { 0.3127F, 0.3290F } },
    { { 0.708F, 0.292F }, { 0.170F, 0.797F }, { 0.131F, 0.046F }, { 0.3127F, 0.3290F } },
    { { 0.64F, 0.33F }, { 0.21F, 0.71F }, { 0.15F, 0.06F }, { 0.3127F, 0.3290F } },
};

/** The place among LINEAR_IDS of ACEScg, whose primaries are AP1. **/
inline constexpr std::size_t AP1 = 1;

/**
 * The place among LINEAR_IDS of linear Rec. 709, which an EXR file with no chromaticities is in.
 **/
inline constexpr std::size_t REC709 = 2;

/**
 * The ID among LINEAR_IDS whose chromaticities are the ones given, each within 0.001, or empty for
 * chromaticities of any other space.
 *
 * @param given x and y of the red, green and blue primaries, then of white
 **/
inline std::string linearIdOf(const float (&given)[4][2]) {
    constexpr float within = 1.0e-3F;
    for (std::size_t i = 0; i < LINEAR_SPACES; ++i) {
        bool same = true;
        for (std::size_t point = 0; point < 4; ++point) {
            same = same && std::fabs(given[point][0] - LINEAR_PRIMARIES[i][point][0]) <= within &&
                std::fabs(given[point][1] - LINEAR_PRIMARIES[i][point][1]) <= within;
        }
        if (same) {
            return LINEAR_IDS[i];
        }
    }
    return {};
}

};  // namespace v3d::colour
