/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Crop.h"

#include <cstddef>
#include <cstring>

#include "Image.h"

namespace v3d::image {

/**
 **/
boost::shared_ptr<Image> crop(const Image & source, unsigned int x, unsigned int y, unsigned int width, unsigned int height) {
    boost::shared_ptr<Image> cut;

    const unsigned int depth = source.bpp() / 8;
    // compare against the source size minus the offset, not the offset plus the size, so
    // that a large x or width cannot wrap around and appear to fit
    if (depth == 0 || width == 0 || height == 0 ||
        x > source.width() || width > source.width() - x ||
        y > source.height() || height > source.height() - y) {
        return cut;
    }

    if (source.channelType() == Image::ChannelType::Integer8) {
        cut.reset(new Image(glm::uvec2(width, height), source.bpp()));
    } else {
        cut.reset(new Image(glm::uvec2(width, height), source.format(), source.channelType()));
    }
    cut->alpha(source.alpha());
    const std::size_t run = static_cast<std::size_t>(width) * depth;
    for (std::size_t row = 0; row < height; ++row) {
        const std::size_t from = (((y + row) * source.width()) + x) * depth;
        std::memcpy(cut->data() + (row * run), source.data() + from, run);
    }
    return cut;
}

};  // namespace v3d::image
