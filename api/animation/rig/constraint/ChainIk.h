/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/ChainIk.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/constraint/Solver.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace v3d::animation::rig::constraint {

/**
 * Inverse kinematics on a rig's chain of three joints or more, such as a tail. The joints bend to
 * put the tip of the last on a target. Ik bends one or two exactly.
 *
 * The chain bends to the side it is bent to already. A straight one turns its later joints
 * counter-clockwise, or clockwise when what the chain stands on is mirrored.
 *
 * Joints turn in the rig's space, so a joint under an unevenly scaled one keeps its shape and is
 * sheared relative to its parent. A joint with no length is passed over.
 **/
class ChainIk final : public Solver {
 public:
    /** The softness is in the place a skeleton's chain has it. **/
    static constexpr std::size_t SOFTNESS = animation::constraint::ChainIk::SOFTNESS;

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::vector<std::uint16_t> joints{};  /**< from the chain's start, each below the one before it **/
        std::uint16_t target{ 0 };            /**< the joint the tip reaches for **/

        /**
         * How far the tip stands along the last joint's x axis, in that joint's own space. It is
         * usually the joint's length.
         **/
        float length{ 0.0F };
        float weight{ 1.0F };

        /**
         * How soon the chain slows as it straightens, as a fraction of its full reach from 0 to 1.
         **/
        float softness{ 0.0F };
        bool on{ true };
    };

    explicit ChainIk(const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static animation::constraint::Constraint constraintOf(const Settings& settings);

    Settings settings_;
};

};  // namespace v3d::animation::rig::constraint
