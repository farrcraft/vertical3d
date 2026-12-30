/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <vector>

namespace v3d::interchange::internal {

/**
 * The two keys a time is between, how far along it is from the first to the second, from zero to
 * one, and the seconds between them. Before the first key and from the last on, both are that key.
 **/
struct Span {
    std::size_t before = 0;
    std::size_t after = 0;
    float along = 0.0F;
    float seconds = 0.0F;
};

/**
 * @param times the keys' times, rising, of which there is at least one
 **/
Span spanAt(const std::vector<float>& times, float time);

/**
 * The value on the cubic Hermite curve between two keys, whose tangents are in value per second.
 *
 * @param span where the time is between the keys
 * @param from the first key's value
 * @param out the tangent out of the first key
 * @param to the second key's value
 * @param in the tangent into the second key
 **/
template <typename T>
T hermite(const Span& span, const T& from, const T& out, const T& to, const T& in) {
    constexpr float DEGREE = 3.0F;
    const float squared = span.along * span.along;
    const float cubed = squared * span.along;
    const float reached = (DEGREE * squared) - (2.0F * cubed);
    return ((1.0F - reached) * from) + ((cubed - (2.0F * squared) + span.along) * span.seconds * out) + (reached * to) +
        ((cubed - squared) * span.seconds * in);
}

};  // namespace v3d::interchange::internal
