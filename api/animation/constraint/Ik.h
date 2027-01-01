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

#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::constraint {

/**
 * Inverse kinematics on a skeleton: one joint turns to point its tip at a target, or two bend to
 * put the tip of the second on it. ChainIk bends a longer chain.
 *
 * Joints turn in the skeleton's space, so a joint under an unevenly scaled one keeps its shape. A
 * chain of two does not solve when either joint has no length, and neither does a single joint
 * whose tip stands on it.
 **/
class Ik final : public Solver {
 public:
    static constexpr std::size_t SOFTNESS = 1;  /**< the number that holds the softness **/
    static constexpr std::size_t BEND = 1;      /**< the switch that picks the way two joints bend **/
    static constexpr std::size_t COMPRESS = 2;  /**< the switch that lets a single joint shrink **/
    static constexpr std::size_t STRETCH = 3;   /**< the switch that lets a single joint grow **/
    static constexpr std::size_t UNIFORM = 4;   /**< the switch that scales a single joint's width as its length **/

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::uint16_t first{ 0 };               /**< the joint that aims, or the start of a chain of two **/
        std::optional<std::uint16_t> second{};  /**< the joint that bends, which stands below the first **/
        std::uint16_t target{ 0 };              /**< the joint the tip reaches for **/

        /**
         * The joint a chain of two bends towards. Without one, the chain bends in the plane it
         * stands in before it solves. A single joint uses it only with a side.
         **/
        std::optional<std::uint16_t> pole{};

        /**
         * The direction in a single joint's own space that turns to face the pole as the joint
         * aims, such as the top of a camera. Without one the joint makes the shortest turn. A chain
         * of two does not use it.
         **/
        std::optional<glm::vec3> side{};

        glm::vec3 tip{ 0.0F, 1.0F, 0.0F };  /**< the end of the last joint, in that joint's own space **/
        float weight{ 1.0F };

        /**
         * How soon a chain of two slows as it straightens, as a fraction of its full reach from 0
         * to 1. A single joint does not use it.
         **/
        float softness{ 0.0F };
        bool on{ true };

        /**
         * Whether a chain of two bends towards its pole, or without one the way it is bent already.
         * When false it bends the other way.
         **/
        bool bend{ true };
        bool compress{ false };  /**< whether a single joint shrinks to a target nearer than its tip **/
        bool stretch{ false };   /**< whether a single joint grows to a target past its tip **/
        bool uniform{ false };   /**< whether a joint that shrinks or grows does so on every axis **/
    };

    explicit Ik(const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const Values& values, const Subject& subject, Solved* pose) const override;

 private:
    static Constraint constraintOf(const Settings& settings);

    /**
     * Turn, and shrink or grow, a chain of one.
     **/
    void aim(const Values& values, Solved* pose) const;

    /**
     * The turn that aims a single joint, with its side towards the pole when it has both.
     *
     * @param world the joint in the skeleton's space
     * @param from the direction of its length
     * @param onto the direction to the target
     **/
    glm::quat aimed(const glm::mat4& world, const glm::vec3& from, const glm::vec3& onto, const Solved& pose, float weight) const;

    /**
     * Bend a chain of two.
     **/
    void reach(std::uint16_t second, const Values& values, Solved* pose) const;

    /**
     * The axis a chain bends about, square to its first joint's length. A straight chain has no
     * plane of its own, and takes one from an axis of its first joint.
     *
     * @param world the first joint in the skeleton's space
     * @param along the direction of the first joint's length
     * @param across the direction of the second's
     **/
    static glm::vec3 hinge(const glm::mat4& world, const glm::vec3& along, const glm::vec3& across);

    Settings settings_;
};

};  // namespace v3d::animation::constraint
