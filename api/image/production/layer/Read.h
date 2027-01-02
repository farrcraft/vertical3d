/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/Painting.h>
#include <api/type/Failure.h>

#include <cstdint>
#include <expected>
#include <span>
#include <string>

/**
 * The layers of a painted file, read from PSD and PSB files of RGB or grey.
 **/
namespace v3d::image::production::layer {

/**
 * Read a file's layers, with their groups, masks and pixels.
 *
 * Channels of 8 bits read as Integer8, of 16 as Integer16 and of 32 as Float. No colour is
 * converted.
 *
 * @param filename the file, as UTF-8
 * @return the painting, or why the file is not read, which names the file. A file is not read when
 *         it is damaged, is neither a PSD nor a PSB, or is of a colour mode other than RGB and grey
 **/
[[nodiscard]] std::expected<Painting, v3d::type::Failure> read(const std::string & filename);

/**
 * Read the layers of a file held in memory, as read() does.
 *
 * @param bytes the whole file
 * @return the painting, or why the file is not read
 **/
[[nodiscard]] std::expected<Painting, v3d::type::Failure> decode(std::span<const std::uint8_t> bytes);

};  // namespace v3d::image::production::layer
