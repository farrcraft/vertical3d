/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <cstdint>

namespace v3d::animation::constraint {

/**
 * How a path constraint lays joints along its curve.
 **/
struct Layout final {
    /**
     * What a distance along the curve is given in.
     **/
    enum class Measure : std::uint8_t {
        Length,   /**< the units of the skeleton's or the rig's space **/
        Fraction  /**< a share of the curve's whole length **/
    };

    /**
     * How the joints stand on the curve and turn.
     **/
    enum class Turn : std::uint8_t {
        Tangent,  /**< evenly spaced along the curve, each turned the way the curve runs there **/
        Chain     /**< each from where the one before it ends, turned so that its own end is on the curve **/
    };

    Measure position{ Measure::Fraction };
    Measure spacing{ Measure::Length };
    Turn turn{ Turn::Tangent };
};

};  // namespace v3d::animation::constraint
