/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/Frame.h>

#include <cstddef>
#include <expected>
#include <vector>

#include <boost/shared_ptr.hpp>

namespace v3d::editor::scene::exchange::painted::again {

/**
 * The paint of a picture, in a form that is equal for two pictures with the same paint. It leaves
 * out the clear pixels around the paint, and the color of any clear one within it.
 *
 * @param picture four channels of 8 or 16 bits each
 * @return the paint's size, its channel type and its pixels, or nothing for a picture with none
 **/
std::vector<std::byte> paintIn(const v3d::image::Image& picture);

/**
 * The smallest frame that holds two.
 **/
image::Frame joined(const image::Frame& one, const image::Frame& two);

/**
 * A layer's pixels in a frame that holds its own, with clear pixels around them. A clear pixel has
 * the color of the nearest pixel of the layer, so a filtered edge does not darken.
 *
 * @return the picture, which is the layer's own when the frames are alike, or why the frame is too
 *         large to have one
 **/
[[nodiscard]] std::expected<boost::shared_ptr<v3d::image::Image>, v3d::type::Failure> framed(const Layer& layer, const image::Frame& frame);

};  // namespace v3d::editor::scene::exchange::painted::again
