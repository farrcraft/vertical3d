/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Channels.h"

#include <algorithm>
#include <cstddef>

#include "Image.h"

namespace v3d::image {

namespace {

/** The bytes of one RGBA texel, and where its alpha is among them. **/
constexpr std::size_t TEXEL = 4;
constexpr std::size_t ALPHA = 3;
constexpr unsigned int WHOLE = 255;

/** @return how many texels the image holds **/
std::size_t texels(const Image& image) {
    return static_cast<std::size_t>(image.width()) * image.height();
}

};  // namespace

void swapRedBlue(const unsigned char* from, unsigned char* to, const Run& run) {
    const std::size_t pixels = run.pixels;
    const unsigned int channels = run.channels;
    for (std::size_t pixel = 0; pixel < pixels; ++pixel) {
        const unsigned char* source = from + (pixel * channels);
        unsigned char* target = to + (pixel * channels);
        // read both ends before writing either, so a swap in place does not read what it wrote
        const unsigned char first = source[0];
        const unsigned char third = source[2];
        target[0] = third;
        target[1] = source[1];
        target[2] = first;
        for (unsigned int channel = 3; channel < channels; ++channel) {
            target[channel] = source[channel];
        }
    }
}

void premultiply(Image* image) {
    if (image == nullptr || image->format() != Image::Format::RGBA || image->alpha() == Image::Alpha::Premultiplied) {
        return;
    }
    unsigned char* data = image->data();
    const std::size_t count = texels(*image);
    for (std::size_t texel = 0; texel < count; ++texel) {
        unsigned char* bytes = data + (texel * TEXEL);
        const unsigned int alpha = bytes[ALPHA];
        for (std::size_t channel = 0; channel < ALPHA; ++channel) {
            bytes[channel] = static_cast<unsigned char>(((bytes[channel] * alpha) + (WHOLE / 2)) / WHOLE);
        }
    }
    image->alpha(Image::Alpha::Premultiplied);
}

void unpremultiply(Image* image) {
    if (image == nullptr || image->format() != Image::Format::RGBA || image->alpha() == Image::Alpha::Straight) {
        return;
    }
    unsigned char* data = image->data();
    const std::size_t count = texels(*image);
    for (std::size_t texel = 0; texel < count; ++texel) {
        unsigned char* bytes = data + (texel * TEXEL);
        const unsigned int alpha = bytes[ALPHA];
        for (std::size_t channel = 0; channel < ALPHA; ++channel) {
            // a colour above its alpha was not premultiplied, and is held at white
            bytes[channel] = alpha == 0 ? 0 : static_cast<unsigned char>(std::min(WHOLE, ((bytes[channel] * WHOLE) + (alpha / 2)) / alpha));
        }
    }
    image->alpha(Image::Alpha::Straight);
}

};  // namespace v3d::image
