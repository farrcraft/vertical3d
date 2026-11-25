/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Passes each input to the BMP reader as the bytes of a file. The reader rejects what it
// cannot decode, so the target checks only that no input makes it misbehave.

#include <api/image/reader/Bmp.h>

#include <cstddef>
#include <cstdint>
#include <tuple>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    v3d::image::reader::Bmp reader;
    std::ignore = reader.read(data, size);
    return 0;
}
