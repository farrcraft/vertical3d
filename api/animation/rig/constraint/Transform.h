/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/constraint/Solver.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

namespace v3d::animation::rig::constraint {

/**
 * Joints of a rig that follow a target joint's translation, rotation, scale and shear, each by a
 * weight of its own.
 *
 * What they follow is the target with an offset, which moves and turns with the target as a joint
 * below it would.
 * They either take its place, or add the change in it since the target's rest to their own. What
 * a joint inherits stays its own.
 **/
class Transform final : public Solver {
 public:
    static constexpr std::size_t TRANSLATION = 1;         /**< the first of two numbers, the weight on x and y **/
    static constexpr std::size_t ROTATION = 3;            /**< the number that weighs the rotation **/
    static constexpr std::size_t SCALE = 4;               /**< the first of two numbers, the weight on x and y **/
    static constexpr std::size_t SHEAR = 6;               /**< the number that weighs the shear **/
    static constexpr std::size_t OFFSET_TRANSLATION = 7;  /**< the first of two numbers, the offset on x and y **/
    static constexpr std::size_t OFFSET_ROTATION = 9;     /**< the number that holds the offset's angle, in radians **/
    static constexpr std::size_t OFFSET_SCALE = 10;       /**< the first of two numbers, the factor on x and y **/
    static constexpr std::size_t OFFSET_SHEAR = 12;       /**< the first of two numbers, the shear of x and y in radians **/
    static constexpr std::size_t ADD = 1;                 /**< the switch that adds the target's change **/

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        using Space = animation::constraint::Space;

        std::string name{};
        std::vector<std::uint16_t> joints{};  /**< the joints that follow, solved in this order **/
        std::uint16_t target{ 0 };            /**< the joint they follow, which stands below none of them **/
        Space from{ Space::World };           /**< what the target's place is measured from **/
        Space to{ Space::World };             /**< what the joints are posed relative to **/

        /**
         * Where the target adds nothing, as placeOf() gives it for a rig in its setup pose. Only
         * adding uses it.
         **/
        Pose::Joint rest{};
        float weight{ 1.0F };           /**< multiplies each of the weights below **/
        glm::vec2 translation{ 1.0F };  /**< the weight on each axis of the space the joints are posed in **/
        float rotation{ 1.0F };
        glm::vec2 scale{ 1.0F };        /**< the weight on each of the joint's own axes **/
        float shear{ 1.0F };

        /**
         * Moves, turns, scales and shears what the joints follow, along the target's own axes. What
         * it inherits is not used.
         **/
        Pose::Joint offset{};
        bool on{ true };

        /**
         * Whether the target's change since its rest is added to each joint, rather than the
         * joint taking the target's place.
         **/
        bool add{ false };
    };

    explicit Transform(const Settings& settings);

    /**
     * @return what it is set up with
     **/
    const Settings& settings() const noexcept;

    void solve(const animation::constraint::Values& values, const Subject& subject, Solved* pose) const override;

    /**
     * @param pose the joints, such as a rig's in its setup pose
     * @param joint which of them
     * @param space what its place is measured from
     * @return the joint's place. In the rig's space its shear turns its y axis alone, and a
     *         mirroring is a negative scale of y
     **/
    static Pose::Joint placeOf(const Solved& pose, std::uint16_t joint, animation::constraint::Space space);

 private:
    static animation::constraint::Constraint constraintOf(const Settings& settings);

    /**
     * The target's place with the offset.
     **/
    Pose::Joint followed(const animation::constraint::Values& values, const Solved& pose) const;

    Settings settings_;
};

};  // namespace v3d::animation::rig::constraint
