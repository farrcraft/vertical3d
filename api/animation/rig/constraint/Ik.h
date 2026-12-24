/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Ik.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/constraint/Solver.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace v3d::animation::rig::constraint {

/**
 * Inverse kinematics on a rig: one joint turns to point its x axis at a target, or two bend to put
 * the tip of the second on it.
 *
 * Joints turn in the rig's space, so a joint under an unevenly scaled one keeps its shape and is
 * sheared relative to its parent. A chain of two does not solve when either joint has no length.
 **/
class Ik final : public Solver {
 public:
    /** Its numbers and switches are in the places a skeleton's IK has them. **/
    static constexpr std::size_t SOFTNESS = animation::constraint::Ik::SOFTNESS;
    static constexpr std::size_t BEND = animation::constraint::Ik::BEND;
    static constexpr std::size_t COMPRESS = animation::constraint::Ik::COMPRESS;
    static constexpr std::size_t STRETCH = animation::constraint::Ik::STRETCH;
    static constexpr std::size_t UNIFORM = animation::constraint::Ik::UNIFORM;

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::uint16_t first{ 0 };               /**< the joint that aims, or the start of a chain of two **/
        std::optional<std::uint16_t> second{};  /**< the joint that bends, which stands below the first **/
        std::uint16_t target{ 0 };              /**< the joint the tip reaches for **/

        /**
         * How far the tip stands along the last joint's x axis, in that joint's own space. It is
         * usually the joint's length. A single joint with a length of 0 turns, and does not shrink
         * or grow.
         **/
        float length{ 0.0F };
        float weight{ 1.0F };

        /**
         * How soon a chain of two slows as it straightens, as a fraction of its full reach from 0
         * to 1. A single joint does not use it.
         **/
        float softness{ 0.0F };
        bool on{ true };

        /**
         * Whether the second joint of a chain bends counter-clockwise from the first, and clockwise
         * when false. The two swap when what the chain stands on is mirrored.
         **/
        bool bend{ true };
        bool compress{ false };  /**< whether a single joint shrinks to a target nearer than its tip **/
        bool stretch{ false };   /**< whether a single joint grows to a target past its tip **/
        bool uniform{ false };   /**< whether a joint that shrinks or grows does so on both axes **/
    };

    explicit Ik(const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static animation::constraint::Constraint constraintOf(const Settings& settings);

    /**
     * Turn, and shrink or grow, a chain of one.
     **/
    void aim(const animation::constraint::Values& values, Solved* pose) const;

    /**
     * Bend a chain of two.
     **/
    void reach(std::uint16_t second, const animation::constraint::Values& values, Solved* pose) const;

    Settings settings_;
};

};  // namespace v3d::animation::rig::constraint
