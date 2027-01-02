/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <optional>
#include <string_view>

#include "Step.h"

namespace v3d::script::expression::internal {

/**
 * A function of Math that an expression may call.
 **/
struct Function final {
    static constexpr std::size_t ANY = 0;

    std::string_view name;
    std::size_t arguments = 1;  /**< how many numbers it takes, or ANY **/
    One one = nullptr;          /**< its value for one number. Null gives the number itself **/
    Two two = nullptr;          /**< its value for two. ANY applies it again with each number after **/
    double none = 0.0;          /**< its value for no numbers, when it takes ANY **/

    /**
     * @return the function of Math of some name, or null when an expression may not call it
     **/
    static const Function* named(std::string_view name) noexcept;

    /**
     * @return the constant of Math of some name, such as PI, or nothing when there is none
     **/
    static std::optional<double> constant(std::string_view name) noexcept;
};

};  // namespace v3d::script::expression::internal
