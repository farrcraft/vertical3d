/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Read.h"

#include <api/image/production/layer/Painting.h>
#include <api/image/production/layer/internal/Reader.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <span>
#include <string>
#include <vector>

namespace v3d::image::production::layer {

std::expected<Painting, v3d::type::Failure> read(const std::string & filename) {
    const std::string refused = filename + " cannot be read as layers: ";
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    const std::streamoff length = file ? static_cast<std::streamoff>(file.tellg()) : -1;
    if (length < 0) {
        return v3d::type::fail(refused + "it could not be opened");
    }
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(bytes.data()), length)) {
        return v3d::type::fail(refused + "it could not be read to the end");
    }
    std::expected<Painting, v3d::type::Failure> out = decode(bytes);
    if (!out) {
        out.error().reason = refused + out.error().reason;
    }
    return out;
}

std::expected<Painting, v3d::type::Failure> decode(std::span<const std::uint8_t> bytes) {
    internal::Reader reader(bytes);
    return reader.read();
}

};  // namespace v3d::image::production::layer
