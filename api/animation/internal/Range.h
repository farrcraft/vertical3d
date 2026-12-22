/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

namespace v3d::animation::internal {

/**
 * Takes one range of numbers onto another. Either range can run downwards.
 **/
struct Range final {
    float inputStart{ 0.0F };
    float inputEnd{ 1.0F };
    float outputStart{ 0.0F };
    float outputEnd{ 1.0F };

    /**
     * @param value a number of the input range. An input range of no width gives the output's start
     * @param clamp whether a value outside the input range gives the nearer end of the output's
     **/
    float mapped(float value, bool clamp) const;

    /**
     * @return the angle that differs by whole turns and is nearest the middle of the input range
     **/
    float turned(float angle) const;
};

};  // namespace v3d::animation::internal
