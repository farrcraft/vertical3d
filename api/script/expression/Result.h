/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::script::expression {

/**
 * What an expression comes to for one set of numbers.
 **/
struct Result final {
    double value = 0.0;     /**< the number TypeScript gives, which can be NaN or an infinity **/
    bool finite = false;    /**< whether the value is neither NaN nor an infinity **/
};

};  // namespace v3d::script::expression
