/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <boost/shared_ptr.hpp>

#include "Image.h"

namespace v3d::image {

/**
 * Take a rectangle out of an image.
 *
 * This is the counterpart of `TextureAtlas::region(area, data, stride)`, which blits a
 * rectangle *into* an image. Use it to cut a sprite back out of a packed sheet.
 *
 * The cut image carries the source's bits per pixel and its alpha mark; nothing is converted.
 *
 * @param source the image to cut from, which is not modified
 * @param x the rectangle's left edge in the source's pixels
 * @param y its top edge
 * @param width the rectangle's width in pixels
 * @param height the rectangle's height in pixels
 * @return the cut image, or null when the rectangle is empty, the source has no depth, or
 *         the rectangle is not wholly inside the source. A partly outside crop would read
 *         whatever follows a row and return wrong pixels instead of failing
 **/
boost::shared_ptr<Image> crop(const Image & source, unsigned int x, unsigned int y, unsigned int width, unsigned int height);

};  // namespace v3d::image
