/*
 * Vertical3D
 * Copyright(c) 2027 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/Section.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace v3d::image::production::layer {

/**
 * Gives a file's bytes from an offset, as many as asked for, or as many as there are before the
 * file's end.
 **/
using ReadBytes = std::function<std::vector<std::uint8_t>(std::uint64_t offset, std::size_t count)>;

/**
 * Find the section of a PSD or a PSB that holds its layers.
 *
 * It asks for a few bytes at a time and for none of the layers' pixels, and reads no layer's
 * record, so a fault in a layer does not stop it. It reads a file of any colour mode.
 *
 * @param read gives the file's bytes
 * @param size how many bytes the file has
 * @return the section, or nothing for a file that is neither a PSD nor a PSB, that ends before the
 *         section does, or whose section is damaged
 **/
std::optional<Section> locate(const ReadBytes & read, std::uint64_t size);

};  // namespace v3d::image::production::layer
