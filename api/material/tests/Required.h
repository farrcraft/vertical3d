/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <optional>
#include <stdexcept>

namespace v3d::material::test {

/**
 * The value an optional holds. An optional that holds none throws, which fails the test case
 * that reads it.
 **/
template <typename T>
T& required(std::optional<T>& value) {
    if (!value.has_value()) {
        throw std::logic_error("a value the test reads is missing");
    }
    return *value;
}

template <typename T>
const T& required(const std::optional<T>& value) {
    if (!value.has_value()) {
        throw std::logic_error("a value the test reads is missing");
    }
    return *value;
}

};  // namespace v3d::material::test
