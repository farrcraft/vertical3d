/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <string>

#include "Image.h"

namespace v3d::image {

/**
 * What comparing two images found.
 *
 * The worst pixel is recorded whether or not the images matched, so a comparison that
 * passed still says how close it came. A pair that could not be compared at all - a
 * different size, a different format, channels of half or float - has a reason instead and no
 * worst pixel.
 **/
struct Difference final {
    bool match = true;
    unsigned int column = 0;
    unsigned int row = 0;
    unsigned int channel = 0;
    unsigned int delta = 0;
    unsigned int tolerance = 0;
    std::string reason;

    /**
     * One line saying what was wrong and where. A reference test that reports only
     * that two images differ is hard to diagnose.
     **/
    std::string description() const;
};

/**
 * Compare two images channel by channel. Both have 8 bit channels or both have 16 bit integer
 * channels, and a difference is counted in steps of the channel's own type.
 *
 * The tolerance covers float rounding across compilers, not "close enough". A test that
 * needs a loose tolerance is checking the wrong thing.
 *
 * @param expected the reference image
 * @param actual the image being checked against it
 * @param tolerance the largest per channel difference that still counts as a match
 **/
Difference compare(const Image & expected, const Image & actual, unsigned int tolerance);

};  // namespace v3d::image
