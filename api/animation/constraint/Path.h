/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Values.h>
#include <api/curve/Basis.h>
#include <api/curve/Curve.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::animation::constraint {

/**
 * Lays joints of a skeleton along a curve that moves with a joint.
 *
 * Each joint is put on the curve and turned the shortest way to point along it, so it keeps its
 * roll. A curve that curve::validate() refuses, or that has no length, changes nothing.
 **/
class Path final : public Solver {
 public:
    static constexpr std::size_t POSITION = 1;     /**< the number that says where the first joint stands **/
    static constexpr std::size_t SPACING = 2;      /**< the number that says how far apart the joints stand **/
    static constexpr std::size_t TRANSLATION = 3;  /**< the first of three numbers, the weight on x, y and z **/
    static constexpr std::size_t ROTATION = 6;     /**< the number that weighs the rotation **/

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::vector<std::uint16_t> joints{};  /**< the joints along the curve, each after any joint above it **/
        std::uint16_t target{ 0 };            /**< the joint the curve moves with, which stands below none of them **/
        curve::Curve curve{};                 /**< in the target's own space **/

        /**
         * How the joints stand on the curve. In a chain each joint's length is the distance to the
         * next, and the last turns the way the curve runs.
         **/
        Layout layout{};
        glm::vec3 axis{ 0.0F, 1.0F, 0.0F };  /**< the direction in each joint's own space that points along the curve **/
        float weight{ 1.0F };                /**< multiplies each of the weights below **/
        float position{ 0.0F };              /**< where along the curve the first joint stands **/

        /**
         * How far along the curve each joint stands past the one before it. In a chain, past where
         * the one before it ends.
         **/
        float spacing{ 0.0F };
        glm::vec3 translation{ 1.0F };       /**< the weight on each axis of the skeleton's space **/
        float rotation{ 1.0F };
        bool on{ true };
    };

    explicit Path(const Settings& settings);

    /**
     * A Bezier curve for the settings, from the points a file gives for a path.
     *
     * @param points the handle before each point, the point, and the handle after it
     * @param closed whether the curve joins its last point back to its first
     * @return the curve, or why not: the points are not in threes, or curve::validate() refuses it
     **/
    static std::expected<curve::Curve, v3d::type::Failure> through(std::span<const glm::vec3> points, bool closed);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static Constraint constraintOf(const Settings& settings);

    /**
     * How far each joint stands from the next, and 0 for the last.
     **/
    std::vector<float> lengths(const Solved& pose) const;

    Settings settings_;
    std::optional<curve::BasisCurve> shape_;  /**< the curve, or none for one that cannot be evaluated **/
};

};  // namespace v3d::animation::constraint
