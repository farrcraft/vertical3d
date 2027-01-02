/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/type/Failure.h>

#include <expected>
#include <vector>

#include <glm/vec2.hpp>

#include "Settings.h"

/**
 * Outlines traced around the painted parts of an image.
 **/
namespace v3d::image::outline {

/**
 * A closed outline: its corners in order, in pixels from the top left corner of the image, with y
 * down. Seen as the picture is, it runs anticlockwise. The last corner joins the first.
 **/
using Polygon = std::vector<glm::vec2>;

/**
 * Trace an outline around each island of painted pixels, with as few points as the tolerance
 * allows.
 *
 * - Pixels that touch at a side or a corner are one island. Islands whose padding meets are one.
 * - A hole inside an island is filled.
 * - With a padding of 0 or more, every pixel of an island is wholly inside its outline. Only the
 *   islands under Settings::speck are left out. Specks are counted before padding is added, and
 *   after a padding below 0 has shrunk the islands.
 * - No outline crosses or touches itself or another, and none leaves the image. The padding is cut
 *   off at the image's sides.
 *
 * An image with no alpha channel is painted all over. It takes every channel type.
 *
 * @param image the image to trace
 * @param settings what counts as painted, and how closely to follow it
 * @return the outlines, in the order their first pixels are met from the top left. There are none
 *         when nothing is painted. It fails when a setting is out of range, or when the image is
 *         longer than 524288 pixels a side
 **/
[[nodiscard]] std::expected<std::vector<Polygon>, v3d::type::Failure> trace(const Image& image, const Settings& settings);

};  // namespace v3d::image::outline
