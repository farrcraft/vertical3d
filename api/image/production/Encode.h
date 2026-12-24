/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>
#include <api/image/Writer.h>

#include <string>
#include <string_view>

namespace v3d::image::production {

/**
 * Whether encode() writes the format a key names: bmp, exr, hdr, jpg, jpeg, png, tga, tif or tiff.
 **/
bool writes(std::string_view kind);

/**
 * Encode an image in a format, for the caller to write through asset::writeFile.
 *
 * - The values are written as they are. No colour is converted.
 * - An exr is written as halves from an 8 bit image and as floats from a 16 bit one, and an hdr as
 *   its shared exponent. A 16 bit image is rounded to 8 bits for a format of no more. An image of
 *   halves or floats is refused by a format of integers, since its values may lie outside 0 to 1.
 * - An exr is written premultiplied, and a tif as the image is marked. Every other format is
 *   written straight, and jpg and hdr without the alpha.
 *
 * @param image the image, which is not changed
 * @param kind the format's key
 * @param colourSpace the Color Interop Forum ID of the space the image is in, or empty to state
 *        none. An exr holds any, a png the ones it has a code for, and a tif sRGB alone. The other
 *        formats state nothing they are given
 * @return the encoded file, or why the image was not encoded
 **/
[[nodiscard]] Encoded encode(const Image & image, std::string_view kind, const std::string & colourSpace);

};  // namespace v3d::image::production
