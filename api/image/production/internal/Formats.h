/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <algorithm>
#include <string_view>

namespace v3d::image::production::internal {

/**
 * One format the library reads: the key it is known by here, OpenImageIO's name for it, another
 * extension its files have, or empty, and whether it is written as well as read.
 **/
struct Format {
    std::string_view kind;
    std::string_view name;
    std::string_view other;
    bool written;
};

inline constexpr Format FORMATS[] = {
    { .kind = "bmp", .name = "bmp", .other = {}, .written = true },
    { .kind = "dds", .name = "dds", .other = {}, .written = false },
    { .kind = "exr", .name = "openexr", .other = {}, .written = true },
    { .kind = "hdr", .name = "hdr", .other = {}, .written = true },
    { .kind = "jpg", .name = "jpeg", .other = "jpeg", .written = true },
    { .kind = "png", .name = "png", .other = {}, .written = true },
    { .kind = "psd", .name = "psd", .other = "psb", .written = false },
    { .kind = "tga", .name = "targa", .other = {}, .written = true },
    { .kind = "tif", .name = "tiff", .other = "tiff", .written = true },
};

/** The format a key names, or null. **/
inline const Format * formatOf(std::string_view key) {
    const Format * const found = std::ranges::find_if(FORMATS, [key](const Format & format) {
        return !key.empty() && (key == format.kind || key == format.other);
    });
    return found == std::ranges::end(FORMATS) ? nullptr : found;
}

/** The format OpenImageIO names so, or null for one the library does not read. **/
inline const Format * formatNamed(std::string_view name) {
    const Format * const found = std::ranges::find(FORMATS, name, &Format::name);
    return found == std::ranges::end(FORMATS) ? nullptr : found;
}

};  // namespace v3d::image::production::internal
