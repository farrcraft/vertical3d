/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Values.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

namespace v3d::animation::constraint {

/**
 * Inverse kinematics on a skeleton's chain of three joints or more, such as a tail, a spine or the
 * hind leg of a cat. The joints bend to put the tip of the last on a target. Ik bends one or two
 * exactly.
 *
 * Joints turn in the skeleton's space, so a joint under an unevenly scaled one keeps its shape.
 * Each keeps its twist about its own length. A joint with no length is passed over.
 **/
class ChainIk final : public Solver {
 public:
    static constexpr std::size_t SOFTNESS = 1;  /**< the number that holds the softness **/

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::vector<std::uint16_t> joints{};  /**< from the chain's start, each below the one before it **/
        std::uint16_t target{ 0 };            /**< the joint the tip reaches for **/

        /**
         * The joint the chain's bend turns towards. Without one, the bend turns with the chain the
         * shortest way to the target.
         **/
        std::optional<std::uint16_t> pole{};

        glm::vec3 tip{ 0.0F, 1.0F, 0.0F };  /**< the end of the last joint, in that joint's own space **/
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

    void solve(const Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static Constraint constraintOf(const Settings& settings);

    Settings settings_;
};

};  // namespace v3d::animation::constraint
