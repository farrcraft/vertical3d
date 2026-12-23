/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/material/textures/internal/Pixels.h>

#include <api/image/Image.h>
#include <api/material/Texture.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include <glm/gtc/packing.hpp>

namespace v3d::material::textures::internal {

namespace {

using v3d::image::Image;

/** The place of an alpha among the channels of a pixel. **/
constexpr std::size_t ALPHA = 3;

/** The floats of a normal. **/
constexpr std::size_t THREE = 3;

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

std::size_t placeOf(Texture::Channel part) {
    switch (part) {
        case Texture::Channel::All:
        case Texture::Channel::Red:
            return 0;
        case Texture::Channel::Green:
            return 1;
        case Texture::Channel::Blue:
            return 2;
        case Texture::Channel::Alpha:
            return ALPHA;
    }
    return 0;
}

std::vector<float> readTexture(const Texture& texture, const Image& image, std::size_t width) {
    const std::size_t pixels = static_cast<std::size_t>(image.width()) * image.height();
    std::vector<float> values(pixels * width);
    for (std::size_t component = 0; component < width; component++) {
        const std::size_t from = width == 1 ? placeOf(texture.channel) : component;
        readChannel(image, from, std::span(values).subspan(component), width);
        const auto place = static_cast<int>(component);
        // a value neither scaled nor moved is kept to the bit
        if (texture.scale[place] != 1.0F || texture.bias[place] != 0.0F) {
            for (std::size_t at = component; at < values.size(); at += width) {
                values[at] = (values[at] * texture.scale[place]) + texture.bias[place];
            }
        }
    }
    return values;
}

void turnNormals(const Texture& texture, Texture::Green green, std::vector<float>* normals) {
    const float turned = texture.green == green ? texture.normalScale : -texture.normalScale;
    for (std::size_t at = 0; at + 1 < normals->size(); at += THREE) {
        (*normals)[at] = 0.5F + (((*normals)[at] - 0.5F) * texture.normalScale);
        (*normals)[at + 1] = 0.5F + (((*normals)[at + 1] - 0.5F) * turned);
    }
}

};  // namespace v3d::material::textures::internal
