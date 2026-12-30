/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Passes each input to the layer reader as the bytes of a PSD or PSB file. The reader rejects
// what it cannot decode, so the target checks only that no input makes it misbehave.

#include <api/image/production/layer/Read.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    std::ignore = v3d::image::production::layer::decode(std::span(data, size));
    return 0;
}
