/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Pose.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Values.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

namespace v3d::animation::constraint {

/**
 * Joints of a skeleton that follow a target joint's translation, rotation and scale, each by a
 * weight of its own.
 *
 * What they follow is the target with an offset, which moves and turns with the target as a joint
 * below it would.
 * They either take its place, or add the change in it since the target's rest to their own.
 **/
class Transform final : public Solver {
 public:
    static constexpr std::size_t TRANSLATION = 1;          /**< the first of three numbers, the weight on x, y and z **/
    static constexpr std::size_t ROTATION = 4;             /**< the number that weighs the rotation **/
    static constexpr std::size_t SCALE = 5;                /**< the first of three numbers, the weight on x, y and z **/
    static constexpr std::size_t OFFSET_TRANSLATION = 8;   /**< the first of three numbers, the offset on x, y and z **/
    static constexpr std::size_t OFFSET_ROTATION = 11;     /**< the first of four numbers, a quaternion's x, y, z and w **/
    static constexpr std::size_t OFFSET_SCALE = 15;        /**< the first of three numbers, the factor on x, y and z **/
    static constexpr std::size_t ADD = 1;                  /**< the switch that adds the target's change **/

    /**
     * What the constraint is set up with. A clip can key every value from the weight down.
     **/
    struct Settings final {
        std::string name{};
        std::vector<std::uint16_t> joints{};  /**< the joints that follow, solved in this order **/
        std::uint16_t target{ 0 };            /**< the joint they follow, which stands below none of them **/
        Space from{ Space::World };           /**< what the target's place is measured from **/
        Space to{ Space::World };             /**< what the joints are posed relative to **/

        /**
         * Where the target adds nothing, as placeOf() gives it for a skeleton at rest. Only adding
         * uses it.
         **/
        Pose::Joint rest{};
        float weight{ 1.0F };              /**< multiplies each of the weights below **/
        glm::vec3 translation{ 1.0F };     /**< the weight on each axis of the space the joints are posed in **/
        float rotation{ 1.0F };
        glm::vec3 scale{ 1.0F };           /**< the weight on each of the joint's own axes **/

        /**
         * Moves, turns and scales what the joints follow, along the target's own axes.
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

    void solve(const Values& values, const Subject& subject, Solved* pose) const override;

    /**
     * @param pose the joints, such as a skeleton's at rest
     * @param joint which of them
     * @param space what its place is measured from
     * @return the joint's place, without any shear
     **/
    static Pose::Joint placeOf(const Solved& pose, std::uint16_t joint, Space space);

 private:
    static Constraint constraintOf(const Settings& settings);

    /**
     * The target's place with the offset.
     **/
    Pose::Joint followed(const Values& values, const Solved& pose) const;

    Settings settings_;
};

};  // namespace v3d::animation::constraint
