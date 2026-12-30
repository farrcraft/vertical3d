/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>
#include <span>
#include <string>

namespace v3d::image::production::layer::internal {

/**
 * Big-endian UTF-16 as UTF-8, up to the zero some programs end a name with. Half of a surrogate
 * pair becomes the replacement character.
 **/
std::string fromUtf16(std::span<const std::uint8_t> units);

/**
 * A name of single bytes as UTF-8. The file does not say what encoding they are in, so bytes that
 * are not UTF-8 are read as Latin-1.
 **/
std::string fromBytes(std::span<const std::uint8_t> bytes);

};  // namespace v3d::image::production::layer::internal
