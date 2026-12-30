/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Unpack.h"

#include <api/image/production/layer/internal/Cursor.h>
#include <api/image/production/layer/internal/Extent.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <expected>
#include <limits>
#include <span>
#include <string>
#include <vector>

#define ZLIB_CONST
#include <zlib.h>  // NOLINT(build/include_order)

namespace v3d::image::production::layer::internal {

namespace {

using Samples = std::expected<std::vector<std::uint8_t>, v3d::type::Failure>;

/** How a channel is stored. **/
constexpr std::uint16_t RAW = 0;
constexpr std::uint16_t RUNS = 1;
constexpr std::uint16_t ZIP = 2;
constexpr std::uint16_t ZIP_DIFFERENCES = 3;

/**
 * The most bytes one byte of data unpacks to. A run of 128 takes two bytes, and deflate's longest
 * match, of 258, takes two bits.
 **/
constexpr std::uint64_t RUNS_RATIO = 64;
constexpr std::uint64_t ZIP_RATIO = 1032;

constexpr const char* TOO_SHORT = "a channel's data is too short for its size";

/** The value of samples stored with the largest byte first. **/
template <typename Value>
void toNative(std::vector<std::uint8_t> * bytes) {
    for (std::size_t i = 0; i + sizeof(Value) <= bytes->size(); i += sizeof(Value)) {
        Value value = 0;
        std::memcpy(&value, bytes->data() + i, sizeof(Value));
        value = std::byteswap(value);
        std::memcpy(bytes->data() + i, &value, sizeof(Value));
    }
}

void toNative(std::vector<std::uint8_t> * bytes, std::size_t sampleBytes) {
    if constexpr (std::endian::native == std::endian::little) {
        if (sampleBytes == sizeof(std::uint16_t)) {
            toNative<std::uint16_t>(bytes);
        } else if (sampleBytes == sizeof(std::uint32_t)) {
            toNative<std::uint32_t>(bytes);
        }
    }
}

/** Unpack one row of runs. False when it does not unpack to exactly the row. **/
bool unpackRow(std::span<const std::uint8_t> packed, std::span<std::uint8_t> row) {
    constexpr std::uint8_t nothing = 128;
    constexpr std::size_t repeats = 257;
    std::size_t at = 0;
    while (at < packed.size()) {
        const std::uint8_t lead = packed[at++];
        if (lead == nothing) {
            continue;
        }
        const bool literal = lead < nothing;
        const std::size_t length = literal ? std::size_t { lead } + 1 : repeats - lead;
        const std::size_t taken = literal ? length : 1;
        if (length > row.size() || taken > packed.size() - at) {
            return false;
        }
        if (literal) {
            std::ranges::copy(packed.subspan(at, taken), row.begin());
        } else {
            std::ranges::fill(row.first(length), packed[at]);
        }
        at += taken;
        row = row.subspan(length);
    }
    return row.empty();
}

Samples unpackRuns(Cursor cursor, const Extent & extent, bool wide) {
    const std::uint64_t row = extent.width * extent.sampleBytes;
    const std::uint64_t lengthBytes = wide ? 4 : 2;
    if (extent.height > cursor.left() / lengthBytes || row * extent.height > cursor.left() * RUNS_RATIO) {
        return v3d::type::fail(TOO_SHORT);
    }
    Cursor lengths(cursor.take(extent.height * lengthBytes));
    std::vector<std::uint8_t> out(static_cast<std::size_t>(row * extent.height));
    for (std::uint64_t y = 0; y < extent.height; ++y) {
        const std::span<const std::uint8_t> packed = cursor.take(wide ? lengths.u32() : lengths.u16());
        if (!cursor.good() || !unpackRow(packed, std::span(out).subspan(static_cast<std::size_t>(y * row), static_cast<std::size_t>(row)))) {
            return v3d::type::fail("a channel's row does not unpack to its width");
        }
    }
    return out;
}

/** Inflate a whole zlib stream into exactly the bytes given. **/
bool inflateInto(std::span<const std::uint8_t> packed, std::span<std::uint8_t> out) {
    z_stream stream {};
    if (inflateInit(&stream) != Z_OK) {
        return false;
    }
    // zlib counts in unsigned int, which a channel's bytes can pass
    const auto part = [](std::size_t size) { return static_cast<uInt>(std::min<std::size_t>(size, std::numeric_limits<uInt>::max())); };
    int state = Z_OK;
    while (state == Z_OK) {
        const uInt in = part(packed.size());
        const uInt room = part(out.size());
        stream.next_in = packed.data();
        stream.avail_in = in;
        stream.next_out = out.data();
        stream.avail_out = room;
        // a call that can neither read nor write returns Z_BUF_ERROR, which ends the loop
        state = inflate(&stream, Z_NO_FLUSH);
        packed = packed.subspan(in - stream.avail_in);
        out = out.subspan(room - stream.avail_out);
    }
    inflateEnd(&stream);
    return state == Z_STREAM_END && out.empty();
}

/** Turn rows that each hold the difference from the sample before into the samples. **/
void undoDifferences(const Extent & extent, std::vector<std::uint8_t> * bytes) {
    const auto width = static_cast<std::size_t>(extent.width);
    const std::size_t row = width * extent.sampleBytes;
    std::vector<std::uint8_t> planes(extent.sampleBytes == sizeof(float) ? row : 0);
    for (std::span<std::uint8_t> left(*bytes); !left.empty(); left = left.subspan(row)) {
        const std::span<std::uint8_t> line = left.first(row);
        if (extent.sampleBytes == sizeof(std::uint16_t)) {
            std::uint16_t value = 0;
            for (std::size_t x = 0; x < row; x += 2) {
                value = static_cast<std::uint16_t>(value + ((line[x] << 8) | line[x + 1]));
                line[x] = static_cast<std::uint8_t>(value >> 8);
                line[x + 1] = static_cast<std::uint8_t>(value & 0xFF);
            }
            continue;
        }
        std::uint8_t value = 0;
        for (std::uint8_t & byte : line) {
            value = static_cast<std::uint8_t>(value + byte);
            byte = value;
        }
        if (extent.sampleBytes != sizeof(float)) {
            continue;
        }
        // a row of floats holds the first byte of every sample, then the second of every one
        std::ranges::copy(line, planes.begin());
        for (std::size_t i = 0; i < row; ++i) {
            line[((i % width) * sizeof(float)) + (i / width)] = planes[i];
        }
    }
}

};  // namespace

std::expected<std::vector<std::uint8_t>, v3d::type::Failure> unpack(std::span<const std::uint8_t> data, const Extent & extent, bool wide) {
    Cursor cursor(data);
    const std::uint16_t compression = cursor.u16();
    if (!cursor.good()) {
        return v3d::type::fail(TOO_SHORT);
    }
    const std::uint64_t size = extent.width * extent.height * extent.sampleBytes;
    Samples out;
    switch (compression) {
    case RAW: {
        const std::span<const std::uint8_t> held = cursor.take(size);
        if (!cursor.good()) {
            return v3d::type::fail(TOO_SHORT);
        }
        out->assign(held.begin(), held.end());
        break;
    }
    case RUNS:
        out = unpackRuns(cursor, extent, wide);
        break;
    case ZIP:
    case ZIP_DIFFERENCES:
        if (size > cursor.left() * ZIP_RATIO) {
            return v3d::type::fail(TOO_SHORT);
        }
        out->resize(static_cast<std::size_t>(size));
        if (!inflateInto(cursor.take(cursor.left()), *out)) {
            return v3d::type::fail("a channel's ZIP data does not unpack to its size");
        }
        if (compression == ZIP_DIFFERENCES) {
            undoDifferences(extent, &*out);
        }
        break;
    default:
        return v3d::type::fail("a channel has the unknown compression " + std::to_string(compression));
    }
    if (out) {
        toNative(&*out, extent.sampleBytes);
    }
    return out;
}

};  // namespace v3d::image::production::layer::internal
