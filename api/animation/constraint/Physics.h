/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Spring.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Values.h>

#include <cstddef>
#include <cstdint>
#include <string>

#include <glm/vec3.hpp>

namespace v3d::animation::constraint {

/**
 * A joint of a skeleton that springs towards where its clips and the constraints before put it, so
 * that it swings as the figure moves, falls under gravity and is blown by the wind.
 *
 * Its translation, its rotation and its scale spring apart, each shown by a weight of its own. A
 * spring moves the same whatever the weights are, but its turn follows the joint from where it is
 * shown. The figure's state is in its Springs.
 **/
class Physics final : public Solver {
 public:
    static constexpr std::size_t INERTIA = 1;
    static constexpr std::size_t STRENGTH = 2;
    static constexpr std::size_t DAMPING = 3;
    static constexpr std::size_t MASS = 4;
    static constexpr std::size_t WIND = 5;
    static constexpr std::size_t GRAVITY = 6;
    static constexpr std::size_t LIMIT = 7;
    static constexpr std::size_t TRANSLATION = 8;  /**< the first of three numbers, the weight on x, y and z **/
    static constexpr std::size_t ROTATION = 11;    /**< the number that weighs the rotation **/
    static constexpr std::size_t SCALE = 12;       /**< the number that weighs the scale along the joint's length **/

    /**
     * How a joint springs. Distances are in the skeleton's or the rig's own units, and rates are a
     * second. A number that is negative or not finite is 0.
     **/
    struct Tuning final {
        static constexpr float USUAL_DAMPING = 10.0F;  /**< half what stops a joint swinging past its place, at the usual strength **/

        /**
         * How much of the joint's movement the spring feels, from 0 to 1. At 1 the joint stays
         * behind where it was, and at 0 only gravity and wind move it.
         **/
        float inertia{ 1.0F };
        float strength{ 100.0F };  /**< the pull back, for each unit or radian the joint is away **/
        float damping{ USUAL_DAMPING };  /**< the pull against its speed, for each unit or radian a second **/
        float mass{ 1.0F };        /**< divides the strength, the damping and the wind. At least 0.0001 **/
        float wind{ 0.0F };        /**< the push along the wind the figure is given **/
        float gravity{ 0.0F };     /**< the speed gained in a second along the gravity the figure is given **/

        /**
         * The fastest movement the spring feels. A joint that moves faster is felt as moving at
         * this speed.
         **/
        float limit{ 100.0F };
    };

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::uint16_t joint{ 0 };           /**< the joint that springs **/

        /**
         * The end of the joint, in its own space, which is left behind as the joint moves and
         * turns. A joint whose end is on its origin does not turn or stretch.
         **/
        glm::vec3 tip{ 0.0F, 1.0F, 0.0F };
        float weight{ 1.0F };               /**< multiplies each of the weights below **/
        Tuning tuning{};
        glm::vec3 translation{ 0.0F };      /**< the weight on each axis of the skeleton's space **/
        float rotation{ 1.0F };
        float scale{ 0.0F };                /**< the weight on the joint's length **/
        bool on{ true };
    };

    explicit Physics(const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const Values& values, const Subject& subject, Solved* pose) const override;

    void advance(const Values& values, const Subject& subject, const Spring::Step& step, const Solved& pose, Spring* spring) const override;

 private:
    static Constraint constraintOf(const Settings& settings);

    Settings settings_;
};

};  // namespace v3d::animation::constraint
