/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/BlendMode.h>
#include <api/image/production/layer/Mask.h>
#include <api/image/production/layer/Omission.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace v3d::image::production::layer {

/**
 * What a file says of a layer or of a group.
 *
 * - id tells it from every other of the file. A program that keeps ids writes the same one at each
 *   save. It is absent when the file gives none.
 * - name is in UTF-8, and is the whole name where the file also has a shortened one.
 * - visible is its own setting. A visible layer in a hidden group does not show.
 * - opacity is from 0 to 1, with the fill opacity multiplied in. It is not in the pixels.
 * - group is the place in Painting::groups of the group it is in, or absent at the top level.
 * - omissions is what the file says of it that is not given, each once.
 **/
struct Attributes {
    std::optional<std::uint32_t> id;
    std::string name;
    bool visible { true };
    float opacity { 1.0F };
    BlendMode blend { BlendMode::Normal };
    std::optional<Mask> mask;
    std::optional<std::size_t> group;
    std::vector<Omission> omissions;
};

};  // namespace v3d::image::production::layer
