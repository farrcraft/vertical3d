/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>

/**
 * The names of a texture's choices, each in the order of its enum, as a document stores them and a
 * script gives them.
 **/
namespace v3d::editor::scene::look {

inline constexpr std::array<std::string_view, 3> WRAPS{ "repeat", "clamp", "mirror" };
inline constexpr std::array<std::string_view, 3> FILTERS{ "linear", "closest", "cubic" };
inline constexpr std::array<std::string_view, 5> CHANNELS{ "all", "red", "green", "blue", "alpha" };
inline constexpr std::array<std::string_view, 2> GREENS{ "up", "down" };

/**
 * The name of a choice.
 **/
template <typename E, std::size_t N>
std::string nameOf(const std::array<std::string_view, N>& names, E choice) {
    return std::string(names.at(static_cast<std::size_t>(choice)));
}

/**
 * Read a choice by its name.
 * @return false for a name that is none of them, which leaves the choice as it was
 **/
template <typename E, std::size_t N>
bool choose(const std::array<std::string_view, N>& names, std::string_view named, E* choice) {
    for (std::size_t index = 0; index < N; index++) {
        if (names.at(index) == named) {
            *choice = static_cast<E>(index);
            return true;
        }
    }
    return false;
}

};  // namespace v3d::editor::scene::look
