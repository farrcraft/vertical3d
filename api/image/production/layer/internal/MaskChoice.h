/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/Omission.h>
#include <api/image/production/layer/internal/Bounds.h>
#include <api/image/production/layer/internal/Record.h>

#include <cstdint>
#include <optional>
#include <vector>

namespace v3d::image::production::layer::internal {

/**
 * The mask of a record that is given as the layer's, and how much of it is applied: at a density of
 * zero the mask hides nothing.
 **/
struct MaskChoice {
    std::int16_t channel { 0 };
    Bounds bounds;
    std::uint8_t outside { 0 };
    bool enabled { true };
    std::uint8_t density { 255 };
};

/**
 * Choose the mask to give of a record.
 *
 * A layer can have a painted mask and a path that masks it. A file then holds the two drawn as one,
 * and the painted one apart. The one drawn from both is chosen. A shape layer's pixels already have
 * its path's edge, so for one the painted mask alone is chosen.
 *
 * @param record what the file says of the layer
 * @param omissions gains what is not given of the layer's masks
 * @return the mask, or nothing when the layer has none, or only a path its pixels already show
 **/
std::optional<MaskChoice> chooseMask(const Record & record, std::vector<Omission> * omissions);

};  // namespace v3d::image::production::layer::internal
