/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/Image.h>

#include <cstdint>
#include <string>

#include <glm/vec2.hpp>

namespace v3d::image::production {

/**
 * What a file says of the image it holds.
 *
 * - format, type and alpha are those of the image read() gives. An image with an alpha is RGBA,
 *   so the grey of a file of grey and alpha is repeated as red, green and blue.
 * - channels is how many of the file's channels the image is read from: 1 for grey, 2 for grey
 *   and alpha, 3 for a colour, and 4 for a colour and alpha.
 * - kind is the format's key: bmp, dds, exr, hdr, jpg, png, psd, tga or tif, whatever the file's
 *   extension.
 * - colourSpace is the Color Interop Forum ID of the space the file states, such as
 *   srgb_rec709_scene, or data for values that are not colours. It is empty when the
 *   file states none, and each format states its space in its own way.
 * - unnamedSpace is whether the file gives the chromaticities of a linear space that has no ID in
 *   colour::LINEAR_IDS, which leaves colourSpace empty.
 **/
struct Header {
    glm::uvec2 size { 0U };
    Image::Format format { Image::Format::RGB };
    Image::ChannelType type { Image::ChannelType::Integer8 };
    Image::Alpha alpha { Image::Alpha::Straight };
    std::uint32_t channels { 0 };
    std::string kind;
    std::string colourSpace;
    bool unnamedSpace { false };
};

};  // namespace v3d::image::production
