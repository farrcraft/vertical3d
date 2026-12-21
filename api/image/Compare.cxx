/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Compare.h"

#include "Image.h"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string>

namespace v3d::image {

namespace {

/**
 * Find the channel that differs most between two images' channels, which are equal in number.
 *
 * @param delta set to how much that channel differs by, or to 0 when none differs
 * @return the channel's index among all the channels of the image
 **/
template <typename Value>
std::size_t findWorst(std::span<const Value> wanted, std::span<const Value> found, unsigned int* delta) {
    std::size_t worst = 0;
    *delta = 0;
    for (std::size_t at = 0; at < wanted.size(); ++at) {
        const unsigned int apart = static_cast<unsigned int>(std::abs(static_cast<int>(wanted[at]) - static_cast<int>(found[at])));
        if (apart > *delta) {
            *delta = apart;
            worst = at;
        }
    }
    return worst;
}

};  // namespace

std::string Difference::description() const {
    if (!reason.empty()) {
        return reason;
    }
    const std::string where = "worst pixel at column " + std::to_string(column) +
        ", row " + std::to_string(row) +
        ", channel " + std::to_string(channel) +
        " differs by " + std::to_string(delta) +
        " against a tolerance of " + std::to_string(tolerance);
    return match ? "images match - " + where : "images differ - " + where;
}

Difference compare(const Image & expected, const Image & actual, unsigned int tolerance) {
    Difference difference;
    difference.tolerance = tolerance;

    if (expected.width() != actual.width() || expected.height() != actual.height()) {
        difference.match = false;
        difference.reason = "dimensions differ - " +
            std::to_string(expected.width()) + "x" + std::to_string(expected.height()) + " against " +
            std::to_string(actual.width()) + "x" + std::to_string(actual.height());
        return difference;
    }
    if (expected.bpp() != actual.bpp()) {
        difference.match = false;
        difference.reason = "formats differ - " +
            std::to_string(expected.bpp()) + " bits per pixel against " + std::to_string(actual.bpp());
        return difference;
    }

    if (expected.channelType() != actual.channelType()) {
        difference.match = false;
        difference.reason = "formats differ - the channels of the two images are of different types";
        return difference;
    }

    std::size_t worst = 0;
    switch (expected.channelType()) {
    case Image::ChannelType::Integer8:
        worst = findWorst(expected.values<std::uint8_t>(), actual.values<std::uint8_t>(), &difference.delta);
        break;
    case Image::ChannelType::Integer16:
        worst = findWorst(expected.values<std::uint16_t>(), actual.values<std::uint16_t>(), &difference.delta);
        break;
    default:
        difference.match = false;
        difference.reason = "only images of 8 or 16 bit integer channels can be compared";
        return difference;
    }

    // an image with no pixels has no worst one, and its width of 0 cannot divide
    if (difference.delta > 0) {
        const std::size_t channels = expected.bpp() / 8U / expected.channelBytes();
        const std::size_t pixel = worst / channels;
        difference.column = static_cast<unsigned int>(pixel % expected.width());
        difference.row = static_cast<unsigned int>(pixel / expected.width());
        difference.channel = static_cast<unsigned int>(worst % channels);
    }

    difference.match = difference.delta <= tolerance;
    return difference;
}

};  // namespace v3d::image
