/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Id.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <string_view>

namespace v3d::material {

namespace {

/** The length of a UUID's text, and where its four hyphens are. **/
constexpr std::size_t kTextLength = 36;
constexpr std::array<std::size_t, 4> kHyphens { 8, 13, 18, 23 };

/** The hexadecimal digits in order of their values, in lower case and in upper case. **/
constexpr std::string_view kDigits = "0123456789abcdef";
constexpr std::string_view kUpperDigits = "0123456789ABCDEF";

/** The bits of a nibble, and how far the high one of a byte is shifted. **/
constexpr std::uint8_t kNibble = 0x0FU;
constexpr unsigned kHighNibble = 4U;

/**
 * The byte whose high nibble holds the version, and the one whose two high bits hold the
 * variant, with the bits each keeps and the bits each is given.
 **/
constexpr std::size_t kVersionByte = 6;
constexpr std::uint8_t kVersionKept = 0x0FU;
constexpr std::uint8_t kVersion4 = 0x40U;
constexpr std::size_t kVariantByte = 8;
constexpr std::uint8_t kVariantKept = 0x3FU;
constexpr std::uint8_t kVariantRfc = 0x80U;

/** The value of a hexadecimal digit of either case, or none. **/
std::optional<std::uint8_t> digitOf(char digit) {
    std::size_t at = kDigits.find(digit);
    if (at == std::string_view::npos) {
        at = kUpperDigits.find(digit);
    }
    if (at == std::string_view::npos) {
        return std::nullopt;
    }
    return static_cast<std::uint8_t>(at);
}

bool isHyphen(std::size_t at) {
    return std::ranges::find(kHyphens, at) != kHyphens.end();
}

};  // namespace

Id Id::make() {
    std::random_device device;
    std::uniform_int_distribution<unsigned> byte(0, std::numeric_limits<std::uint8_t>::max());
    Id out;
    for (std::uint8_t& each : out.bytes) {
        each = static_cast<std::uint8_t>(byte(device));
    }
    out.bytes.at(kVersionByte) = static_cast<std::uint8_t>((out.bytes.at(kVersionByte) & kVersionKept) | kVersion4);
    out.bytes.at(kVariantByte) = static_cast<std::uint8_t>((out.bytes.at(kVariantByte) & kVariantKept) | kVariantRfc);
    return out;
}

std::optional<Id> Id::parse(std::string_view text) {
    if (text.size() != kTextLength) {
        return std::nullopt;
    }
    Id out;
    std::size_t nibble = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (isHyphen(i)) {
            if (text[i] != '-') {
                return std::nullopt;
            }
            continue;
        }
        const std::optional<std::uint8_t> digit = digitOf(text[i]);
        if (!digit) {
            return std::nullopt;
        }
        std::uint8_t& byte = out.bytes.at(nibble / 2);
        byte = static_cast<std::uint8_t>(nibble % 2 == 0 ? *digit << kHighNibble : byte | *digit);
        ++nibble;
    }
    return out;
}

std::string Id::text() const {
    std::string out;
    out.reserve(kTextLength);
    for (const std::uint8_t byte : bytes) {
        if (isHyphen(out.size())) {
            out.push_back('-');
        }
        out.push_back(kDigits.at(byte >> kHighNibble));
        out.push_back(kDigits.at(byte & kNibble));
    }
    return out;
}

bool Id::nil() const {
    return std::ranges::all_of(bytes, [](std::uint8_t byte) {
        return byte == 0;
    });
}

};  // namespace v3d::material
