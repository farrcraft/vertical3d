/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

// Passes each input to the layer reader, and to what finds the layers, as the bytes of a PSD or PSB
// file. Each rejects what it cannot decode, so the target checks only that no input makes one
// misbehave.

#include <api/image/production/layer/Locate.h>
#include <api/image/production/layer/Read.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const std::span<const std::uint8_t> bytes(data, size);
    std::ignore = v3d::image::production::layer::decode(bytes);
    const auto read = [bytes](std::uint64_t offset, std::size_t count) {
        const std::span<const std::uint8_t> rest = bytes.subspan(static_cast<std::size_t>(std::min<std::uint64_t>(offset, bytes.size())));
        const std::span<const std::uint8_t> held = rest.first(std::min(count, rest.size()));
        return std::vector<std::uint8_t>(held.begin(), held.end());
    };
    std::ignore = v3d::image::production::layer::locate(read, bytes.size());
    return 0;
}
