/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Operator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace v3d::script::expression::internal {

namespace {

double equal(double left, double right) { return left == right ? 1.0 : 0.0; }
double differs(double left, double right) { return left != right ? 1.0 : 0.0; }
double less(double left, double right) { return left < right ? 1.0 : 0.0; }
double greater(double left, double right) { return left > right ? 1.0 : 0.0; }
double atMost(double left, double right) { return left <= right ? 1.0 : 0.0; }
double atLeast(double left, double right) { return left >= right ? 1.0 : 0.0; }
double add(double left, double right) { return left + right; }
double subtract(double left, double right) { return left - right; }
double multiply(double left, double right) { return left * right; }
double divide(double left, double right) { return left / right; }
double remainder(double left, double right) { return std::fmod(left, right); }

};  // namespace

/**
 **/
const Operator* Operator::named(std::string_view text) noexcept {
    static constexpr std::array<Operator, 13> OPERATORS{ {
        { .text = "===", .level = 0, .compares = true, .equates = true, .apply = &equal },
        { .text = "!==", .level = 0, .compares = true, .equates = true, .apply = &differs },
        { .text = "==", .level = 0, .compares = true, .equates = true, .apply = &equal },
        { .text = "!=", .level = 0, .compares = true, .equates = true, .apply = &differs },
        { .text = "<", .level = 1, .compares = true, .equates = false, .apply = &less },
        { .text = ">", .level = 1, .compares = true, .equates = false, .apply = &greater },
        { .text = "<=", .level = 1, .compares = true, .equates = false, .apply = &atMost },
        { .text = ">=", .level = 1, .compares = true, .equates = false, .apply = &atLeast },
        { .text = "+", .level = 2, .compares = false, .equates = false, .apply = &add },
        { .text = "-", .level = 2, .compares = false, .equates = false, .apply = &subtract },
        { .text = "*", .level = 3, .compares = false, .equates = false, .apply = &multiply },
        { .text = "/", .level = 3, .compares = false, .equates = false, .apply = &divide },
        { .text = "%", .level = 3, .compares = false, .equates = false, .apply = &remainder },
    } };
    const auto found = std::ranges::find(OPERATORS, text, &Operator::text);
    return found == OPERATORS.end() ? nullptr : &*found;
}

};  // namespace v3d::script::expression::internal
