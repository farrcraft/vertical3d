/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

/** Pictures moya.exe renders, as the OSL suite reads them back. **/
namespace v3d::moya::tracing::osl {

/** The colour channels of a picture moya writes. **/
inline constexpr std::array<const char *, 3> kChannels { "R", "G", "B" };

/** A picture's red, green and blue, three floats a pixel, by rows from the top. **/
struct Picture {
    std::size_t width { 0 };
    std::size_t height { 0 };
    std::vector<float> values;
    /** What moya.exe added to its log while it rendered the picture. **/
    std::string logged;

    /** One channel of the pixel at a column and a row. **/
    float at(std::size_t x, std::size_t y, std::size_t channel) const {
        return values[(((y * width) + x) * kChannels.size()) + channel];
    }
};

/**
 * The picture moya.exe renders of a scene file, run from the suite's directory with the arguments
 * given besides, as the EXR it writes reads back. A run that fails ends the case.
 **/
Picture rendered(const std::string & file, const std::string & arguments = {});

/**
 * The largest difference between two pictures' values in the columns from first to before last,
 * or in every column, or infinity for two sizes.
 **/
float apart(const Picture & one, const Picture & other, std::size_t first = 0, std::size_t last = SIZE_MAX);

};  // namespace v3d::moya::tracing::osl
