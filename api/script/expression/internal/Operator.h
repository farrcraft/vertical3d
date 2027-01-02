/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string_view>

#include "Step.h"

namespace v3d::script::expression::internal {

/**
 * An operator between two values, other than **, which the parser reads with the signs.
 **/
struct Operator final {
    std::string_view text;
    std::size_t level = 0;      /**< a higher level is applied first **/
    bool compares = false;      /**< whether it gives a condition rather than a number **/
    bool equates = false;       /**< whether it takes two conditions as well as two numbers **/
    Two apply = nullptr;

    /**
     * @return the operator written as some text, or null when there is none
     **/
    static const Operator* named(std::string_view text) noexcept;
};

};  // namespace v3d::script::expression::internal
