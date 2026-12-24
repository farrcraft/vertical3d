/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Spring.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/constraint/Solver.h>

#include <cstddef>
#include <cstdint>
#include <string>

#include <glm/vec2.hpp>

namespace v3d::animation::rig::constraint {

/**
 * A joint of a rig that springs towards where its clips and the constraints before put it, so that
 * it swings as the figure moves, falls under gravity and is blown by the wind.
 *
 * Its end, as far along its x axis as the joint is long, is left behind as the joint moves and
 * turns. Movement, wind and gravity do not turn or stretch a joint of no length, which swings only
 * from its own turns.
 *
 * Its translation, its turn and its scale spring apart, each shown by a weight of its own. A spring
 * moves the same whatever the weights are, but its turn follows the joint from where it is shown.
 * The figure's state is in its Springs.
 **/
class Physics final : public Solver {
 public:
    using Tuning = animation::constraint::Physics::Tuning;

    static constexpr std::size_t INERTIA = animation::constraint::Physics::INERTIA;
    static constexpr std::size_t STRENGTH = animation::constraint::Physics::STRENGTH;
    static constexpr std::size_t DAMPING = animation::constraint::Physics::DAMPING;
    static constexpr std::size_t MASS = animation::constraint::Physics::MASS;
    static constexpr std::size_t WIND = animation::constraint::Physics::WIND;
    static constexpr std::size_t GRAVITY = animation::constraint::Physics::GRAVITY;
    static constexpr std::size_t LIMIT = animation::constraint::Physics::LIMIT;
    static constexpr std::size_t TRANSLATION = 8;  /**< the first of two numbers, the weight on x and y **/
    static constexpr std::size_t ROTATION = 10;    /**< the number that weighs the turn of both axes **/
    static constexpr std::size_t SCALE = 11;       /**< the number that weighs the scale along the joint's x axis **/
    static constexpr std::size_t SHEAR = 12;       /**< the number that weighs the turn of the x axis alone **/

    /**
     * The limit on the movement felt, for a rig whose units are about a pixel.
     **/
    static constexpr float USUAL_LIMIT = 5000.0F;

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::uint16_t joint{ 0 };       /**< the joint that springs **/
        float weight{ 1.0F };           /**< multiplies each of the weights below **/
        Tuning tuning{ .limit = USUAL_LIMIT };
        glm::vec2 translation{ 0.0F };  /**< the weight on each axis of the rig's space **/
        float rotation{ 1.0F };
        float scale{ 0.0F };            /**< the weight on the scale of the joint's x axis **/

        /**
         * The weight on the turn of the joint's x axis alone, which shears the joint. It adds to
         * the rotation's.
         **/
        float shear{ 0.0F };
        bool on{ true };
    };

    explicit Physics(const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const override;

    void advance(const animation::constraint::Values& values, const Subject& subject, const Spring::Step& step, const Solved& pose,
        Spring* spring) const override;

 private:
    static animation::constraint::Constraint constraintOf(const Settings& settings);

    Settings settings_;
};

};  // namespace v3d::animation::rig::constraint
