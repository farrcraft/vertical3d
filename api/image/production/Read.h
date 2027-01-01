/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/Header.h>
#include <api/image/production/Picture.h>
#include <api/type/Failure.h>

#include <expected>
#include <string>
#include <string_view>

/**
 * Images in the formats production tools exchange, read and written through OpenImageIO, each
 * with the colour space its file states. No game links it.
 **/
namespace v3d::image::production {

/**
 * Whether read() reads the format a key names. A key is a file name's extension as
 * image::Factory::kind() gives it: bmp, dds, exr, hdr, jpg, jpeg, png, psb, psd, tga, tif or tiff.
 **/
bool reads(std::string_view kind);

/**
 * Read what a file says of its image, and none of its pixels.
 *
 * @param filename the file, as UTF-8
 * @return the header, or why the file is not read, which names the file
 **/
[[nodiscard]] std::expected<Header, v3d::type::Failure> readHeader(const std::string & filename);

/**
 * Read a file's image at the depth the file stores.
 *
 * - The format is told from the file's contents when its extension does not name it.
 * - Integer channels of 8 bits or fewer read as Integer8, and wider ones up to 16 bits as
 *   Integer16. Halves read as Half, and every other type as Float.
 * - The channels read are the red, green and blue, or the grey, and the alpha. A file of layers
 *   or of several images gives its first image and the channels in no layer. A PSD or a PSB gives
 *   its merged picture, and a fault in one of its layers does not stop it.
 * - The colour stands to the alpha as the file stores it, and the image's alpha mark says how.
 *
 * @param filename the file, as UTF-8
 * @return the image and its header, or why the file is not read, which names the file. A file is
 *         not read when it cannot be opened or decoded, or is of a format reads() does not name. A
 *         deep image, or one with neither colour nor grey, is not read either
 **/
[[nodiscard]] std::expected<Picture, v3d::type::Failure> read(const std::string & filename);

};  // namespace v3d::image::production
