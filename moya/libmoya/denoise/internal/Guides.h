/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <moya/libmoya/denoise/internal/Picture.h>

#include <optional>

namespace v3d::moya::denoise::internal {

/** A film's albedo and normal, where OIDN reads them, each empty when the film holds none. **/
struct Guides {
    std::optional<Picture> albedo;
    std::optional<Picture> normal;

    /** Whether the guides are given to a filter, which they are not once cleaning them failed. **/
    bool usable { true };

    /** Whether they were cleaned before the filters that read them. **/
    bool clean { false };
};

};  // namespace v3d::moya::denoise::internal
