/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/type/Failure.h>

#include <cstdint>
#include <expected>

/**
 * A brush that paints a mesh's weights: how it reaches the points along a stroke, and what it does
 * to their weights.
 **/
namespace v3d::brep::weight::brush {

/**
 * What a brush does to the weights of the points it reaches, and how far it reaches.
 *
 * A point's share is how much of the brush reaches it, from 0 to 1, as the falloff gives it. The
 * brush changes a point's weight by its strength times that share.
 **/
struct Brush {
    /**
     * Add raises the weight and Remove lowers it. Replace moves it toward the brush's weight, and
     * Smooth toward the average of the points an edge joins the point to.
     **/
    enum class Kind : std::uint8_t { Add, Remove, Replace, Smooth };

    /**
     * How a point's share falls from 1 at the middle of the brush to 0 at its edge: along a smooth
     * curve, along a straight line, or not at all.
     **/
    enum class Falloff : std::uint8_t { Smooth, Linear, Constant };

    Kind kind = Kind::Add;
    Falloff falloff = Falloff::Smooth;
    float radius = 1.0F;        /**< how far the brush reaches, above 0, in the space of the stroke **/
    float strength = 0.5F;      /**< from 0 to 1 **/
    float weight = 1.0F;        /**< the weight Replace moves toward, from 0 to 1 **/

    /**
     * Whether the brush reaches every point within its radius. Otherwise it reaches those the
     * surface joins to the middle of the brush without leaving its radius.
     **/
    bool through = false;

    /**
     * @return nothing, or which setting is out of its range
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> check() const;

    /**
     * @param distance how far a point is from the middle of the brush
     * @return the point's share, which is 0 outside the radius
     **/
    float share(float distance) const noexcept;
};

};  // namespace v3d::brep::weight::brush
