/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Text.h"

#include <api/image/production/layer/internal/Cursor.h>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace v3d::image::production::layer::internal {

namespace {

constexpr char32_t REPLACEMENT = 0xFFFD;
constexpr char32_t HIGH_SURROGATE = 0xD800;
constexpr char32_t LOW_SURROGATE = 0xDC00;
constexpr char32_t PAST_SURROGATES = 0xE000;
constexpr char32_t PAST_POINTS = 0x110000;

/** The first point that takes two, three and four bytes. **/
constexpr char32_t TWO_BYTES = 0x80;
constexpr char32_t THREE_BYTES = 0x800;
constexpr char32_t FOUR_BYTES = 0x10000;

constexpr int CONTINUATION_BITS = 6;
constexpr std::uint8_t CONTINUATION_MASK = 0x3F;
constexpr unsigned int ASCII_MASK = 0x7F;

/** How many bits of a point each half of a surrogate pair holds. **/
constexpr int SURROGATE_BITS = 10;

/** How many bytes the UTF-8 of a point takes. **/
int bytesOf(char32_t point) {
    if (point < TWO_BYTES) {
        return 1;
    }
    if (point < THREE_BYTES) {
        return 2;
    }
    return point < FOUR_BYTES ? 3 : 4;
}

void append(char32_t point, std::string * out) {
    if (point < TWO_BYTES) {
        out->push_back(static_cast<char>(point));
        return;
    }
    const int following = bytesOf(point) - 1;
    // a leading byte starts with a set bit for each byte of the point, then a clear one
    const unsigned int lead = 0xFF00U >> static_cast<unsigned int>(following + 1);
    out->push_back(static_cast<char>((lead & 0xFFU) | (point >> (following * CONTINUATION_BITS))));
    for (int i = following - 1; i >= 0; --i) {
        out->push_back(static_cast<char>(0x80U | ((point >> (i * CONTINUATION_BITS)) & CONTINUATION_MASK)));
    }
}

/** How many bytes the UTF-8 point at the start of some bytes takes, or 0 when it is not valid. **/
std::size_t lengthAt(std::span<const std::uint8_t> bytes) {
    const int ones = std::countl_one(bytes[0]);
    if (ones == 0) {
        return 1;
    }
    const auto length = static_cast<std::size_t>(ones);
    if (length < 2 || length > 4 || bytes.size() < length) {
        return 0;
    }
    char32_t point = bytes[0] & (ASCII_MASK >> length);
    for (const std::uint8_t byte : bytes.subspan(1, length - 1)) {
        if (std::countl_one(byte) != 1) {
            return 0;
        }
        point = (point << CONTINUATION_BITS) | (byte & CONTINUATION_MASK);
    }
    const bool surrogate = point >= HIGH_SURROGATE && point < PAST_SURROGATES;
    // a point written in more bytes than it needs is not valid either
    const bool longer = static_cast<std::size_t>(bytesOf(point)) != length;
    return longer || point >= PAST_POINTS || surrogate ? 0 : length;
}

bool isUtf8(std::span<const std::uint8_t> bytes) {
    while (!bytes.empty()) {
        const std::size_t length = lengthAt(bytes);
        if (length == 0) {
            return false;
        }
        bytes = bytes.subspan(length);
    }
    return true;
}

};  // namespace

std::string fromUtf16(std::span<const std::uint8_t> units) {
    std::string out;
    Cursor cursor(units);
    while (cursor.left() >= 2) {
        char32_t point = cursor.u16();
        if (point == 0) {
            break;
        }
        if (point >= HIGH_SURROGATE && point < LOW_SURROGATE) {
            Cursor ahead = cursor;
            const char32_t low = ahead.u16();
            if (low >= LOW_SURROGATE && low < PAST_SURROGATES) {
                point = FOUR_BYTES + ((point - HIGH_SURROGATE) << SURROGATE_BITS) + (low - LOW_SURROGATE);
                cursor = ahead;
            }
        }
        append(point >= HIGH_SURROGATE && point < PAST_SURROGATES ? REPLACEMENT : point, &out);
    }
    return out;
}

std::string fromBytes(std::span<const std::uint8_t> bytes) {
    const std::span<const std::uint8_t> named = bytes.first(static_cast<std::size_t>(std::ranges::find(bytes, 0) - bytes.begin()));
    if (isUtf8(named)) {
        return { named.begin(), named.end() };
    }
    std::string out;
    for (const std::uint8_t byte : named) {
        append(byte, &out);
    }
    return out;
}

};  // namespace v3d::image::production::layer::internal
