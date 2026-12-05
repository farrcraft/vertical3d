/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <string>

namespace v3d::moya::denoise::internal {

/** What one picture is filtered from. **/
struct Filtering {
    /** Where the noisy picture starts in a pixel of the snapshot and of the film. **/
    std::uint32_t offset { 0 };

    /** Whether to filter at OIDN's fast quality. **/
    bool fast { false };

    /** The picture's name, for the log. **/
    std::string what;
};

};  // namespace v3d::moya::denoise::internal
