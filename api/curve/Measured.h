/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <array>
#include <cstddef>
#include <vector>

#include "Basis.h"
#include "Curve.h"

#include <glm/vec3.hpp>

namespace v3d::curve {

/**
 * A curve measured along its length, so that a point can be found at a distance along it.
 *
 * Distances are in the units of the curve's points, from its start. A closed curve goes round
 * again past its end. An open one goes on in a straight line past either end.
 **/
class Measured final {
 public:
    /**
     * How many Bezier segments a span of a curve that is approximated is measured as, enough that a
     * quarter circle keeps its shape.
     **/
    static constexpr unsigned int SPLIT = 8;

    /**
     * A point on the curve and the way the curve runs there.
     **/
    struct Place final {
        glm::vec3 position{ 0.0F };
        glm::vec3 direction{ 0.0F };  /**< of unit length, or zero on a curve that has no length **/
    };

    /**
     * Measure a curve as toBasis() gives it, so a rational NURBS curve or one of order 5 or more
     * is approximated.
     *
     * @param curve one that validate() accepts
     **/
    explicit Measured(const Curve& curve);

    /**
     * @param curve one with at least two points, and for Bezier the count its periodic flag needs
     **/
    explicit Measured(const BasisCurve& curve);

    /**
     * @return the length of the whole curve
     **/
    float length(void) const noexcept;

    /**
     * @return how many segments the curve has, as a basis curve
     **/
    std::size_t segments(void) const noexcept;

    /**
     * @return whether the curve's end meets its start
     **/
    bool closed(void) const noexcept;

    /**
     * The point at a distance along the curve.
     *
     * @param distance from the curve's start. One that is not finite is taken as 0
     **/
    Place at(float distance) const;

    /**
     * How far along the curve a point of one segment is.
     *
     * @param segment below segments()
     * @param t the segment's parameter, from 0 to 1
     **/
    float along(std::size_t segment, float t) const;

    /**
     * Find where the curve first gets a straight distance away from one of its points.
     *
     * @param from how far along the curve the point is
     * @param span the straight distance, which is not measured along the curve
     * @return how far along the curve it does, past from. A closed curve that never gets that far
     *         away gives the place that distance along it
     **/
    float reach(float from, float span) const;

 private:
    using Segment = std::array<glm::vec3, 4>;  /**< a cubic Bezier's start, two handles and end **/

    static constexpr std::size_t PIECES = 8;   /**< each segment is measured in this many **/

    static std::vector<Segment> segmentsOf(const BasisCurve& curve);

    /**
     * The length of a segment between two values of its parameter.
     **/
    static float between(const Segment& segment, float from, float to);

    /**
     * How fast the point moves per unit of the segment's parameter.
     **/
    static glm::vec3 derivative(const Segment& segment, float t);

    /**
     * The point at a distance that is on the curve.
     **/
    Place on(float distance) const;

    std::vector<Segment> segments_;
    std::vector<float> lengths_;  /**< the length up to the start of each piece, then the whole **/
    bool periodic_;
};

};  // namespace v3d::curve
