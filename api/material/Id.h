/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace v3d::material {

/**
 * A material's identity: a UUID of RFC 9562's version 4, made when the material is and kept
 * through every save and publish, so another document can name the material by it. A copy of a
 * material is another material, with an id of its own. The nil UUID, all zeros, names no material.
 **/
struct Id {
    std::array<std::uint8_t, 16> bytes {};

    /** A new id, from 122 random bits. **/
    static Id make();

    /**
     * The id a UUID's text names, in its 8-4-4-4-12 form of hexadecimal digits of either case, or
     * none for text that is not one.
     **/
    static std::optional<Id> parse(std::string_view text);

    /** The id as RFC 9562's text, in lower case. **/
    std::string text() const;

    /** Whether this is the nil UUID. **/
    bool nil() const;

    auto operator<=>(const Id&) const = default;
};

};  // namespace v3d::material
