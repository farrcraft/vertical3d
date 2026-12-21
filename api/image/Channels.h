/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>

#include <boost/shared_ptr.hpp>

#include "Image.h"

namespace v3d::image {

/**
 * Copy pixels with the first and third bytes of each exchanged: RGB to BGR and back. BGR is
 * the order BMP and TGA keep on disk. Any bytes after the third, an alpha, are copied as they
 * are. The two buffers may be one, for a swap in place. Each channel is one byte, so this takes
 * the data of an image of 8 bit channels only.
 *
 * The run is how many pixels there are, and how many bytes each takes, at least three.
 **/
struct Run {
    std::size_t pixels = 0;
    unsigned int channels = 3;
};

void swapRedBlue(const unsigned char* from, unsigned char* to, const Run& run);


/**
 * Multiply each colour channel of a straight image by its alpha, rounded to the nearest
 * value, and mark the image premultiplied. A texel with no alpha becomes black. An image
 * already premultiplied, or with no alpha channel, is left as it is. It takes every channel type.
 *
 * @param image the image to change in place
 **/
void premultiply(Image* image);

/**
 * Divide each colour channel of a premultiplied image by its alpha, rounded to the nearest
 * value, and mark the image straight. A texel with no alpha stays black. The colour of a
 * texel with little alpha comes back to a few values, since premultiplying kept only that
 * many. An image already straight, or with no alpha channel, is left as it is.
 *
 * It takes every channel type. An integer colour above its alpha becomes white. A half or a float
 * colour above its alpha becomes a value above 1, and a half is held to 65504, its largest value.
 *
 * @param image the image to change in place
 **/
void unpremultiply(Image* image);

/**
 * Copy an image with its channels at 8 bits, each 16 bit channel rounded to the nearest value.
 * The copy keeps the format and the alpha mark.
 *
 * @return the copy, or null for channels of half or float, whose values may lie outside 0 to 1
 **/
boost::shared_ptr<Image> toBytes(const Image & source);

/**
 * Copy an image with a grey channel repeated as red, green and blue, of any channel type.
 *
 * @return the copy. An image that is not grey is copied as it is
 **/
boost::shared_ptr<Image> toColour(const Image & source);

};  // namespace v3d::image
