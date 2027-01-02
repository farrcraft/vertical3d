/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/internal/Extent.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <span>
#include <vector>

namespace v3d::image::production::layer::internal {

/**
 * Unpack one channel of a layer or a mask.
 *
 * A channel whose data is too short to unpack to its extent is refused before anything of that size
 * is allocated, whatever the compression. The memory used is therefore in proportion to the file's.
 *
 * @param data the channel's compression and what follows it, as the file holds them
 * @param extent the samples the channel is to hold
 * @param wide whether a row's packed length takes four bytes, as in a PSB, and not two
 * @return the samples row by row, each in the machine's byte order, or why they are not unpacked
 **/
std::expected<std::vector<std::uint8_t>, v3d::type::Failure> unpack(std::span<const std::uint8_t> data, const Extent & extent, bool wide);

};  // namespace v3d::image::production::layer::internal
