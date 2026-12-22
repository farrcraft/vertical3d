/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/internal/Pixels.h>

#include <api/image/Image.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

#include <glm/gtc/packing.hpp>

namespace v3d::material::textures::internal {

namespace {

using v3d::image::Image;

/** The place of an alpha among the channels of a pixel. **/
constexpr std::size_t ALPHA = 3;

template <typename Value>
float unit(Value value) {
    return static_cast<float>(value) / static_cast<float>(std::numeric_limits<Value>::max());
}

template <typename Value>
Value stored(float value) {
    // a value that is not a number has no nearest one, and is held to zero
    const float held = std::isfinite(value) ? std::clamp(value, 0.0F, 1.0F) : 0.0F;
    return static_cast<Value>(std::lround(held * static_cast<float>(std::numeric_limits<Value>::max())));  // checked: held is finite and within 0 to 1
}

template <typename Value, typename Read>
void read(const Image& image, std::size_t channel, std::span<float> into, std::size_t stride, const Read& to) {
    const std::span<const Value> values = image.values<Value>();
    const auto channels = static_cast<std::size_t>(image.format());
    for (std::size_t from = channel, at = 0; from < values.size(); from += channels, at += stride) {
        into[at] = to(values[from]);
    }
}

template <typename Value, typename Write>
void write(std::span<const float> from, const Plane& plane, Image* image, const Write& to) {
    const std::span<Value> values = image->values<Value>();
    const auto channels = static_cast<std::size_t>(image->format());
    for (std::size_t into = plane.channel, at = 0; into < values.size(); into += channels, at += plane.stride) {
        values[into] = to(from[at]);
    }
}

};  // namespace

void readChannel(const Image& image, std::size_t channel, std::span<float> into, std::size_t stride) {
    if (channel == ALPHA && image.format() != Image::Format::RGBA) {
        for (std::size_t at = 0; at < into.size(); at += stride) {
            into[at] = 1.0F;
        }
        return;
    }
    const std::size_t held = image.format() == Image::Format::Grey ? 0 : channel;
    switch (image.channelType()) {
        case Image::ChannelType::Integer8:
            read<std::uint8_t>(image, held, into, stride, unit<std::uint8_t>);
            break;
        case Image::ChannelType::Integer16:
            read<std::uint16_t>(image, held, into, stride, unit<std::uint16_t>);
            break;
        case Image::ChannelType::Half:
            read<std::uint16_t>(image, held, into, stride, [](std::uint16_t bits) { return glm::unpackHalf1x16(bits); });
            break;
        case Image::ChannelType::Float:
            read<float>(image, held, into, stride, [](float value) { return value; });
            break;
    }
}

void writeChannel(std::span<const float> from, const Plane& plane, Image* image) {
    switch (image->channelType()) {
        case Image::ChannelType::Integer8:
            write<std::uint8_t>(from, plane, image, stored<std::uint8_t>);
            break;
        case Image::ChannelType::Integer16:
            write<std::uint16_t>(from, plane, image, stored<std::uint16_t>);
            break;
        case Image::ChannelType::Half:
            write<std::uint16_t>(from, plane, image, [](float value) { return glm::packHalf1x16(value); });
            break;
        case Image::ChannelType::Float:
            write<float>(from, plane, image, [](float value) { return value; });
            break;
    }
}

};  // namespace v3d::material::textures::internal
