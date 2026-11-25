/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <Imath/ImathBox.h>

#include <cstddef>
#include <cstdint>

namespace v3d::moya::internal {

/**
 * The base OpenEXR addresses a slice from, for pixels laid out row by row from the data window's
 * top left. OpenEXR finds a pixel at the base plus its place in the image times the strides, so
 * the base lies before the first pixel by the data window's corner.
 **/
inline char * based(char * first, const Imath::Box2i & data, std::size_t across, std::size_t down) {
    const std::size_t before = (static_cast<std::size_t>(data.min.x) * across) + (static_cast<std::size_t>(data.min.y) * down);
    // the base can lie outside the pixels, where pointer arithmetic is undefined, so the address
    // is offset as an integer, as OpenEXR's own Slice::Make offsets it
    // NOLINTNEXTLINE(performance-no-int-to-ptr) - the address is offset as OpenEXR offsets it
    return reinterpret_cast<char *>(reinterpret_cast<std::uintptr_t>(first) - before);
}

};  // namespace v3d::moya::internal
