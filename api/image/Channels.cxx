/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Channels.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

#include <boost/make_shared.hpp>

#include <glm/gtc/packing.hpp>
#include <glm/vec2.hpp>

#include "Image.h"

namespace v3d::image {

namespace {

/** The channels of one RGBA texel, and where its alpha is among them. **/
constexpr std::size_t TEXEL = 4;
constexpr std::size_t ALPHA = 3;

/** The largest value a half holds. **/
constexpr float LARGEST_HALF = 65504.0F;

/** How many steps of a 16 bit channel one step of an 8 bit channel is. **/
constexpr std::uint32_t STEPS = 257;

/** Call a change with each texel of an RGBA image whose channels are held as Value. **/
template <typename Value>
void eachTexel(Image* image, void (*change)(std::span<Value, TEXEL>)) {
    const std::span<Value> values = image->values<Value>();
    for (std::size_t at = 0; at + TEXEL <= values.size(); at += TEXEL) {
        change(values.subspan(at).template first<TEXEL>());
    }
}

/** Multiply an integer texel's colour by its alpha. The widest product fits in 32 bits. **/
template <typename Value>
void multiplyIntegers(std::span<Value, TEXEL> texel) {
    constexpr std::uint32_t whole = std::numeric_limits<Value>::max();
    const std::uint32_t alpha = texel[ALPHA];
    for (Value& colour : texel.template first<ALPHA>()) {
        colour = static_cast<Value>(((colour * alpha) + (whole / 2)) / whole);
    }
}

/** Divide an integer texel's colour by its alpha. **/
template <typename Value>
void divideIntegers(std::span<Value, TEXEL> texel) {
    constexpr std::uint32_t whole = std::numeric_limits<Value>::max();
    const std::uint32_t alpha = texel[ALPHA];
    for (Value& colour : texel.template first<ALPHA>()) {
        // a colour above its alpha was not premultiplied, and is held at white
        colour = alpha == 0 ? Value{0} : static_cast<Value>(std::min(whole, ((colour * whole) + (alpha / 2)) / alpha));
    }
}

void multiplyFloats(std::span<float, TEXEL> texel) {
    for (float& colour : texel.first<ALPHA>()) {
        colour *= texel[ALPHA];
    }
}

/** Divide a float texel's colour by its alpha. A colour above its alpha gives a value above 1. **/
void divideFloats(std::span<float, TEXEL> texel) {
    for (float& colour : texel.first<ALPHA>()) {
        colour = texel[ALPHA] == 0.0F ? 0.0F : colour / texel[ALPHA];
    }
}

/** Change a texel of halves as floats, and hold each colour to what a half can store. **/
void asFloats(std::span<std::uint16_t, TEXEL> texel, void (*change)(std::span<float, TEXEL>)) {
    std::array<float, TEXEL> wide{};
    std::ranges::transform(texel, wide.begin(), [](std::uint16_t bits) { return glm::unpackHalf1x16(bits); });
    change(wide);
    // the alpha is not changed, so its bits are left as they are
    for (std::size_t channel = 0; channel < ALPHA; ++channel) {
        texel[channel] = glm::packHalf1x16(std::clamp(wide[channel], -LARGEST_HALF, LARGEST_HALF));
    }
}

void multiplyHalves(std::span<std::uint16_t, TEXEL> texel) {
    asFloats(texel, multiplyFloats);
}

void divideHalves(std::span<std::uint16_t, TEXEL> texel) {
    asFloats(texel, divideFloats);
}

boost::shared_ptr<Image> copied(const Image & source) {
    const auto out = boost::make_shared<Image>(glm::uvec2(source.width(), source.height()), source.format(), source.channelType());
    std::copy_n(source.data(), source.size(), out->data());
    out->alpha(source.alpha());
    return out;
}

/** Write each grey channel three times. **/
template <typename Value>
void repeat(std::span<const Value> from, std::span<Value> into) {
    constexpr std::size_t colours = 3;
    for (std::size_t pixel = 0; pixel < from.size(); ++pixel) {
        std::ranges::fill(into.subspan(pixel * colours, colours), from[pixel]);
    }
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
    switch (image->channelType()) {
    case Image::ChannelType::Integer8:
        eachTexel<std::uint8_t>(image, multiplyIntegers<std::uint8_t>);
        break;
    case Image::ChannelType::Integer16:
        eachTexel<std::uint16_t>(image, multiplyIntegers<std::uint16_t>);
        break;
    case Image::ChannelType::Half:
        eachTexel<std::uint16_t>(image, multiplyHalves);
        break;
    case Image::ChannelType::Float:
        eachTexel<float>(image, multiplyFloats);
        break;
    }
    image->alpha(Image::Alpha::Premultiplied);
}

void unpremultiply(Image* image) {
    if (image == nullptr || image->format() != Image::Format::RGBA || image->alpha() == Image::Alpha::Straight) {
        return;
    }
    switch (image->channelType()) {
    case Image::ChannelType::Integer8:
        eachTexel<std::uint8_t>(image, divideIntegers<std::uint8_t>);
        break;
    case Image::ChannelType::Integer16:
        eachTexel<std::uint16_t>(image, divideIntegers<std::uint16_t>);
        break;
    case Image::ChannelType::Half:
        eachTexel<std::uint16_t>(image, divideHalves);
        break;
    case Image::ChannelType::Float:
        eachTexel<float>(image, divideFloats);
        break;
    }
    image->alpha(Image::Alpha::Straight);
}

boost::shared_ptr<Image> toBytes(const Image & source) {
    switch (source.channelType()) {
    case Image::ChannelType::Integer8:
        return copied(source);
    case Image::ChannelType::Integer16:
        break;
    case Image::ChannelType::Half:
    case Image::ChannelType::Float:
        return nullptr;
    }
    const auto out = boost::make_shared<Image>(glm::uvec2(source.width(), source.height()), source.format(), Image::ChannelType::Integer8);
    out->alpha(source.alpha());
    std::ranges::transform(source.values<std::uint16_t>(), out->values<std::uint8_t>().begin(),
        [](std::uint16_t value) { return static_cast<std::uint8_t>((value + (STEPS / 2)) / STEPS); });
    return out;
}

boost::shared_ptr<Image> toColour(const Image & source) {
    if (source.format() != Image::Format::Grey) {
        return copied(source);
    }
    const auto out = boost::make_shared<Image>(glm::uvec2(source.width(), source.height()), Image::Format::RGB, source.channelType());
    switch (source.channelType()) {
    case Image::ChannelType::Integer8:
        repeat(source.values<std::uint8_t>(), out->values<std::uint8_t>());
        break;
    case Image::ChannelType::Integer16:
    case Image::ChannelType::Half:
        repeat(source.values<std::uint16_t>(), out->values<std::uint16_t>());
        break;
    case Image::ChannelType::Float:
        repeat(source.values<float>(), out->values<float>());
        break;
    }
    return out;
}

};  // namespace v3d::image
