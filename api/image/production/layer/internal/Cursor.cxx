/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Cursor.h"

#include <api/image/production/layer/internal/Bounds.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace v3d::image::production::layer::internal {

Cursor::Cursor(std::span<const std::uint8_t> bytes) : bytes_(bytes) {
}

std::uint8_t Cursor::u8() {
    const std::span<const std::uint8_t> held = take(1);
    return held.empty() ? std::uint8_t { 0 } : held[0];
}

std::uint16_t Cursor::u16() {
    const std::span<const std::uint8_t> held = take(2);
    return held.empty() ? std::uint16_t { 0 } : static_cast<std::uint16_t>((held[0] << 8) | held[1]);
}

std::uint32_t Cursor::u32() {
    const std::span<const std::uint8_t> held = take(4);
    std::uint32_t out = 0;
    for (const std::uint8_t byte : held) {
        out = (out << 8) | byte;
    }
    return out;
}

std::uint64_t Cursor::u64() {
    const std::span<const std::uint8_t> held = take(8);
    std::uint64_t out = 0;
    for (const std::uint8_t byte : held) {
        out = (out << 8) | byte;
    }
    return out;
}

std::int16_t Cursor::i16() {
    return static_cast<std::int16_t>(u16());
}

std::int32_t Cursor::i32() {
    return static_cast<std::int32_t>(u32());
}

Bounds Cursor::bounds() {
    Bounds out;
    out.top = i32();
    out.left = i32();
    out.bottom = i32();
    out.right = i32();
    return out;
}

std::string_view Cursor::key() {
    const std::span<const std::uint8_t> held = take(4);
    return { reinterpret_cast<const char*>(held.data()), held.size() };
}

std::span<const std::uint8_t> Cursor::take(std::uint64_t count) {
    if (!good_ || count > bytes_.size()) {
        good_ = false;
        return {};
    }
    const std::span<const std::uint8_t> out = bytes_.first(static_cast<std::size_t>(count));
    bytes_ = bytes_.subspan(out.size());
    return out;
}

std::size_t Cursor::left() const {
    return bytes_.size();
}

bool Cursor::good() const {
    return good_;
}

};  // namespace v3d::image::production::layer::internal
