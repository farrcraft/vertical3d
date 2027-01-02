/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Function.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <string_view>
#include <utility>

namespace v3d::script::expression::internal {

namespace {

/**
 * @return the nearest whole number, and the greater of two as near. A zero keeps the sign of x
 **/
double round(double x) {
    const double below = std::floor(x);
    return std::copysign(x - below >= 0.5 ? below + 1.0 : below, x);
}

/**
 * @return -1 or 1, or x itself when it is a zero or NaN
 **/
double sign(double x) {
    if (x == 0.0 || std::isnan(x)) {
        return x;
    }
    return x < 0.0 ? -1.0 : 1.0;
}

/**
 * @return a number to a power. TypeScript gives NaN for 1 or -1 to a power that is not finite,
 *         where C++ gives 1
 **/
double power(double base, double exponent) {
    if (!std::isfinite(exponent) && std::fabs(base) == 1.0) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return std::pow(base, exponent);
}

/**
 * @return the greater of two numbers, where 0 is greater than -0, or NaN when either is NaN
 **/
double greatest(double x, double y) {
    if (std::isnan(x) || std::isnan(y)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (x == y) {
        return std::signbit(x) ? y : x;
    }
    return x > y ? x : y;
}

/**
 * @return the lesser of two numbers, where -0 is less than 0, or NaN when either is NaN
 **/
double least(double x, double y) {
    return -greatest(-x, -y);
}

};  // namespace

/**
 **/
const Function* Function::named(std::string_view name) noexcept {
    static constexpr std::array<Function, 31> FUNCTIONS{ {
        { .name = "abs", .arguments = 1, .one = [](double x) { return std::fabs(x); } },
        { .name = "acos", .arguments = 1, .one = [](double x) { return std::acos(x); } },
        { .name = "acosh", .arguments = 1, .one = [](double x) { return std::acosh(x); } },
        { .name = "asin", .arguments = 1, .one = [](double x) { return std::asin(x); } },
        { .name = "asinh", .arguments = 1, .one = [](double x) { return std::asinh(x); } },
        { .name = "atan", .arguments = 1, .one = [](double x) { return std::atan(x); } },
        // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - in the order of Math.atan2
        { .name = "atan2", .arguments = 2, .two = [](double y, double x) { return std::atan2(y, x); } },
        { .name = "atanh", .arguments = 1, .one = [](double x) { return std::atanh(x); } },
        { .name = "cbrt", .arguments = 1, .one = [](double x) { return std::cbrt(x); } },
        { .name = "ceil", .arguments = 1, .one = [](double x) { return std::ceil(x); } },
        { .name = "cos", .arguments = 1, .one = [](double x) { return std::cos(x); } },
        { .name = "cosh", .arguments = 1, .one = [](double x) { return std::cosh(x); } },
        { .name = "exp", .arguments = 1, .one = [](double x) { return std::exp(x); } },
        { .name = "expm1", .arguments = 1, .one = [](double x) { return std::expm1(x); } },
        { .name = "floor", .arguments = 1, .one = [](double x) { return std::floor(x); } },
        // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - either order gives one length
        { .name = "hypot", .arguments = Function::ANY, .one = [](double x) { return std::fabs(x); }, .two = [](double x, double y) { return std::hypot(x, y); } },
        { .name = "log", .arguments = 1, .one = [](double x) { return std::log(x); } },
        { .name = "log10", .arguments = 1, .one = [](double x) { return std::log10(x); } },
        { .name = "log1p", .arguments = 1, .one = [](double x) { return std::log1p(x); } },
        { .name = "log2", .arguments = 1, .one = [](double x) { return std::log2(x); } },
        { .name = "max", .arguments = Function::ANY, .two = &greatest, .none = -std::numeric_limits<double>::infinity() },
        { .name = "min", .arguments = Function::ANY, .two = &least, .none = std::numeric_limits<double>::infinity() },
        { .name = "pow", .arguments = 2, .two = &power },
        { .name = "round", .arguments = 1, .one = &round },
        { .name = "sign", .arguments = 1, .one = &sign },
        { .name = "sin", .arguments = 1, .one = [](double x) { return std::sin(x); } },
        { .name = "sinh", .arguments = 1, .one = [](double x) { return std::sinh(x); } },
        { .name = "sqrt", .arguments = 1, .one = [](double x) { return std::sqrt(x); } },
        { .name = "tan", .arguments = 1, .one = [](double x) { return std::tan(x); } },
        { .name = "tanh", .arguments = 1, .one = [](double x) { return std::tanh(x); } },
        { .name = "trunc", .arguments = 1, .one = [](double x) { return std::trunc(x); } },
    } };
    const auto found = std::ranges::find(FUNCTIONS, name, &Function::name);
    return found == FUNCTIONS.end() ? nullptr : &*found;
}

/**
 **/
std::optional<double> Function::constant(std::string_view name) noexcept {
    static constexpr std::array<std::pair<std::string_view, double>, 8> CONSTANTS{ {
        { "E", std::numbers::e },
        { "LN10", std::numbers::ln10 },
        { "LN2", std::numbers::ln2 },
        { "LOG10E", std::numbers::log10e },
        { "LOG2E", std::numbers::log2e },
        { "PI", std::numbers::pi },
        { "SQRT1_2", std::numbers::sqrt2 / 2.0 },
        { "SQRT2", std::numbers::sqrt2 },
    } };
    const auto found = std::ranges::find(CONSTANTS, name, &std::pair<std::string_view, double>::first);
    return found == CONSTANTS.end() ? std::nullopt : std::optional(found->second);
}

};  // namespace v3d::script::expression::internal
