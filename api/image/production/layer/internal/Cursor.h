/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/image/production/layer/internal/Bounds.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace v3d::image::production::layer::internal {

/**
 * A place in a run of big-endian bytes, moved on by each read.
 *
 * A read past the end gives zero, or no bytes, and moves nothing. good() is false from then on, so
 * a caller can read several values and check once.
 **/
class Cursor final {
 public:
    explicit Cursor(std::span<const std::uint8_t> bytes);

    std::uint8_t u8();
    std::uint16_t u16();
    std::uint32_t u32();
    std::uint64_t u64();
    std::int16_t i16();
    std::int32_t i32();

    /** Four edges, in the order top, left, bottom and right. **/
    Bounds bounds();

    /** The four characters of a signature or a key. **/
    std::string_view key();

    /** The next bytes, as many as asked for, or none when fewer are left. **/
    std::span<const std::uint8_t> take(std::uint64_t count);

    std::size_t left() const;
    bool good() const;

 private:
    std::span<const std::uint8_t> bytes_;
    bool good_ { true };
};

};  // namespace v3d::image::production::layer::internal
