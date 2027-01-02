/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "Step.h"

namespace v3d::script::expression::internal {

/**
 * A parsed expression: the steps that leave its value as the one number held.
 **/
struct Program final {
    /**
     * How deep an expression may nest: its brackets, calls, signs, powers and the middles of its
     * choices.
     **/
    static constexpr std::size_t NESTING = 32;

    /**
     * The most numbers a program holds at once. A level of nesting holds at most the left side of
     * an operator of each of the five precedences, and what a call has made of its arguments so
     * far.
     **/
    static constexpr std::size_t SLOTS = (NESTING + 1) * 6;

    std::vector<Step> steps{};
    std::vector<std::string> reads{};   /**< the inputs named, in the order they are first named **/
    std::size_t inputs = 0;             /**< how many values a run is given **/
};

};  // namespace v3d::script::expression::internal
