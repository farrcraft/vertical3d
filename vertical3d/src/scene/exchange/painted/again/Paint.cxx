/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Paint.h"

#include <api/image/Image.h>
#include <api/type/Failure.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/Frame.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/common.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor::scene::exchange::painted::again {

namespace {

using v3d::image::Image;

/** A place in a painting. It is wide enough that no corner and size can wrap. **/
using Place = glm::vec<2, std::int64_t>;

constexpr std::size_t CHANNELS = 4;
constexpr std::size_t ALPHA = 3;

/** The most pixels a frame that grew can have, which take 2 GB at 16 bits a channel. **/
constexpr std::int64_t MOST = std::int64_t{ 1 } << 28;

std::size_t indexOf(const Image& image, const Place& at) {
    return ((static_cast<std::size_t>(at.y) * image.width()) + static_cast<std::size_t>(at.x)) * CHANNELS;
}

/**
 * The first and the last pixel of the rectangle that holds an image's paint. The last is before the
 * first in an image with none.
 **/
template <typename Value>
std::pair<Place, Place> paintOf(const Image& image) {
    const std::span<const Value> values = image.values<Value>();
    Place least(image.width(), image.height());
    Place most(-1);
    for (Place at(0); at.y < image.height(); at.y++) {
        for (at.x = 0; at.x < image.width(); at.x++) {
            if (values[indexOf(image, at) + ALPHA] != 0) {
                least = glm::min(least, at);
                most = glm::max(most, at);
            }
        }
    }
    return { least, most };
}

template <typename Value>
std::vector<std::byte> trimmed(const Image& image) {
    const auto [least, most] = paintOf<Value>(image);
    if (most.x < least.x) {
        return {};
    }
    const Place size = most - least + Place(1);
    std::vector<std::byte> made;
    made.reserve(sizeof(size) + (static_cast<std::size_t>(size.x * size.y) * CHANNELS * sizeof(Value)) + 1);
    const auto add = [&made](const auto& values) {
        const std::span<const std::byte> bytes = std::as_bytes(std::span(values));
        made.insert(made.end(), bytes.begin(), bytes.end());
    };
    add(std::array{ size.x, size.y });
    made.push_back(static_cast<std::byte>(sizeof(Value)));
    const std::span<const Value> values = image.values<Value>();
    for (Place at = least; at.y <= most.y; at.y++) {
        for (at.x = least.x; at.x <= most.x; at.x++) {
            const std::span<const Value, CHANNELS> pixel = values.subspan(indexOf(image, at)).template first<CHANNELS>();
            if (pixel[ALPHA] == 0) {
                add(std::array<Value, CHANNELS>{});
            } else {
                add(pixel);
            }
        }
    }
    return made;
}

/**
 * Copy a layer into a larger image, whose first pixel is at a place measured from the layer's.
 **/
template <typename Value>
void copy(const Image& from, const Place& corner, Image* to) {
    const std::span<const Value> read = from.values<Value>();
    const std::span<Value> written = to->values<Value>();
    const Place last(static_cast<std::int64_t>(from.width()) - 1, static_cast<std::int64_t>(from.height()) - 1);
    for (Place at(0); at.y < to->height(); at.y++) {
        for (at.x = 0; at.x < to->width(); at.x++) {
            const Place wanted = corner + at;
            const Place nearest = glm::clamp(wanted, Place(0), last);
            const std::size_t into = indexOf(*to, at);
            std::ranges::copy(read.subspan(indexOf(from, nearest), CHANNELS), written.subspan(into, CHANNELS).begin());
            if (nearest != wanted) {
                written[into + ALPHA] = 0;
            }
        }
    }
}

};  // namespace

/**
 **/
std::vector<std::byte> paintIn(const Image& picture) {
    if (picture.format() != Image::Format::RGBA) {
        return {};
    }
    return picture.channelType() == Image::ChannelType::Integer8 ? trimmed<std::uint8_t>(picture) : trimmed<std::uint16_t>(picture);
}

/**
 **/
image::Frame joined(const image::Frame& one, const image::Frame& two) {
    const Place least = glm::min(Place(one.corner), Place(two.corner));
    const Place most = glm::max(Place(one.corner) + Place(one.size), Place(two.corner) + Place(two.size));
    return { .corner = glm::ivec2(least), .size = glm::uvec2(most - least) };
}

/**
 **/
std::expected<boost::shared_ptr<Image>, v3d::type::Failure> framed(const Layer& layer, const image::Frame& frame) {
    if (frame == layer.frame) {
        return layer.pixels;
    }
    if (static_cast<std::int64_t>(frame.size.x) * frame.size.y > MOST) {
        return v3d::type::fail("the layer " + layer.name + " moved too far. A picture of where it was and where it is would have " +
            std::to_string(frame.size.x) + " by " + std::to_string(frame.size.y) + " pixels");
    }
    boost::shared_ptr<Image> made = boost::make_shared<Image>(frame.size, layer.pixels->format(), layer.pixels->channelType());
    const Place corner = Place(frame.corner) - Place(layer.frame.corner);
    if (layer.pixels->channelType() == Image::ChannelType::Integer8) {
        copy<std::uint8_t>(*layer.pixels, corner, made.get());
    } else {
        copy<std::uint16_t>(*layer.pixels, corner, made.get());
    }
    return made;
}

};  // namespace v3d::editor::scene::exchange::painted::again
