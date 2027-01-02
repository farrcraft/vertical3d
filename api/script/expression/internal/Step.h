/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <cstdint>

namespace v3d::script::expression::internal {

/**
 * What one step of a program does with the numbers held.
 **/
enum class Operation : std::uint8_t {
    Number,     /**< hold a number **/
    Input,      /**< hold the value of an input **/
    One,        /**< replace the last number held with a function of it **/
    Two,        /**< replace the last two numbers held with a function of them **/
    Unless,     /**< take the last number held, and go to another step when it is 0 or NaN **/
    Jump,       /**< go to another step **/
};

using One = double (*)(double);
using Two = double (*)(double, double);

/**
 * One step of a program. A comparison gives 1 when it is true and 0 when it is false.
 **/
struct Step final {
    Operation operation = Operation::Number;
    double number = 0.0;
    std::size_t index = 0;  /**< the input read, or the step gone to, which is always a later one **/
    One one = nullptr;
    Two two = nullptr;
};

};  // namespace v3d::script::expression::internal
