/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Trace.h"

#include <api/image/Image.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <span>
#include <utility>
#include <vector>

#include <glm/gtc/packing.hpp>

#include "Settings.h"
#include "internal/Loop.h"
#include "internal/Mask.h"
#include "internal/Point.h"
#include "internal/Simplifier.h"
#include "internal/Walk.h"

namespace v3d::image::outline {

namespace {

/** The longest side whose points a float holds exactly, in steps of a part of a pixel. **/
constexpr std::uint32_t LARGEST_SIDE = (1U << 24U) / internal::UNITS_PER_PIXEL;

/**
 * An alpha as a number from 0 to 1. A half is stored in 16 bits, so the image says which it is.
 **/
float unit(std::uint8_t value, Image::ChannelType /*type*/) {
    return static_cast<float>(value) / static_cast<float>(std::numeric_limits<std::uint8_t>::max());
}

float unit(std::uint16_t value, Image::ChannelType type) {
    if (type == Image::ChannelType::Half) {
        return glm::unpackHalf1x16(value);
    }
    return static_cast<float>(value) / static_cast<float>(std::numeric_limits<std::uint16_t>::max());
}

float unit(float value, Image::ChannelType /*type*/) {
    return value;
}

/** Paint the cell of each pixel whose alpha is above the threshold. **/
template <typename Value>
void paint(const Image& image, float threshold, internal::Mask* mask) {
    const std::span<const Value> values = image.values<Value>();
    const auto channels = static_cast<std::size_t>(image.format());
    std::size_t at = channels - 1;
    for (int y = 0; y < mask->size().y; ++y) {
        for (int x = 0; x < mask->size().x; ++x, at += channels) {
            if (unit(values[at], image.channelType()) > threshold) {
                mask->paint({x, y});
            }
        }
    }
}

internal::Mask painted(const Image& image, float threshold) {
    internal::Mask mask({image.width(), image.height()});
    if (image.format() != Image::Format::RGBA) {
        mask.paintAll();
        return mask;
    }
    switch (image.channelType()) {
        case Image::ChannelType::Integer8:
            paint<std::uint8_t>(image, threshold, &mask);
            break;
        case Image::ChannelType::Integer16:
        case Image::ChannelType::Half:
            paint<std::uint16_t>(image, threshold, &mask);
            break;
        case Image::ChannelType::Float:
            paint<float>(image, threshold, &mask);
            break;
    }
    return mask;
}

};  // namespace

/**
 **/
std::expected<std::vector<Polygon>, v3d::type::Failure> trace(const Image& image, const Settings& settings) {
    // a NaN is in no range
    const bool thresholdInRange = settings.threshold >= 0.0F && settings.threshold <= 1.0F;
    if (!thresholdInRange) {
        return v3d::type::fail(std::format("Could not trace the image: the threshold is {}, expected 0 to 1", settings.threshold));
    }
    const bool toleranceInRange = settings.tolerance >= 0.0F && std::isfinite(settings.tolerance);
    if (!toleranceInRange) {
        return v3d::type::fail(std::format("Could not trace the image: the tolerance is {}, expected 0 or more", settings.tolerance));
    }
    if (std::max(image.width(), image.height()) > LARGEST_SIDE) {
        return v3d::type::fail(std::format("Could not trace the image: it is {} by {} pixels, expected at most {} a side",
            image.width(), image.height(), LARGEST_SIDE));
    }
    if (image.width() == 0 || image.height() == 0) {
        return std::vector<Polygon>{};
    }

    internal::Mask mask = painted(image, settings.threshold);
    if (settings.padding < 0) {
        mask.shrink(-static_cast<std::int64_t>(settings.padding));
        mask.dropIslands(settings.speck);
    } else {
        mask.dropIslands(settings.speck);
        mask.grow(settings.padding);
    }
    mask.fillHoles();

    const std::vector<internal::Loop> loops = internal::walk(mask);
    internal::Simplifier simplifier(loops, mask.size(), settings.tolerance);
    simplifier.run();

    std::vector<Polygon> outlines;
    outlines.reserve(loops.size());
    for (std::size_t i = 0; i < loops.size(); ++i) {
        Polygon outline;
        for (const internal::Point& point : simplifier.outline(i)) {
            outline.push_back(glm::vec2(point) / static_cast<float>(internal::UNITS_PER_PIXEL));
        }
        outlines.push_back(std::move(outline));
    }
    return outlines;
}

};  // namespace v3d::image::outline
