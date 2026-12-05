/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstddef>
#include <string>

namespace v3d::type {

/**
 * Where in its input a failure was found.
 **/
struct Place final {
    std::string source;         /**< the file or other named input, or empty when the caller knows which **/
    std::size_t line = 0;       /**< from 1, or 0 when the input has no lines **/
    std::size_t column = 0;     /**< from 1, in bytes, or 0 when only the line is known **/
};

};  // namespace v3d::type
