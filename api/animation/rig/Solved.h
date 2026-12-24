/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Springs.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/mat3x3.hpp>

namespace v3d::animation::rig {

/**
 * A figure as its rig's constraints pose it: each joint relative to its parent and in the rig's
 * space, what its slots show, the order they are drawn in, and the constraints' values. Drawing
 * reads it.
 *
 * It is worked out from a Pose each time and holds nothing from one time to the next. A joint that
 * is placed carries every joint below it, which keep their places relative to their parents. A
 * joint past the end throws std::out_of_range.
 **/
class Solved final {
 public:
    /**
     * Take everything a pose holds.
     *
     * @param rig the joints, their parents and the constraints
     * @param pose the figure's. A joint past its end uses its setup transform, and a constraint
     *        whose values are missing or do not match it uses the ones it is set up with.
     **/
    void start(const Rig& rig, const Pose& pose);

    /**
     * @return how many joints there are
     **/
    std::size_t size() const noexcept;

    /**
     * @return the figure as it is posed so far, with each joint relative to its parent
     **/
    const Pose& pose() const noexcept;

    /**
     * @return the joint relative to its parent
     **/
    const Pose::Joint& local(std::size_t joint) const;

    /**
     * @return the joint in the rig's space, as world() gives it
     **/
    const glm::mat3& world(std::size_t joint) const;

    /**
     * @return the joint's parent in the rig's space, or the identity for a joint with none
     **/
    const glm::mat3& above(std::size_t joint) const;

    /**
     * Place a joint relative to its parent.
     **/
    void place(std::size_t joint, const Pose::Joint& local);

    /**
     * Place a joint in the rig's space. What it inherits stays, and the rest of its local
     * transform is worked out: the turn of its x axis becomes its angle, and a shear turns its y
     * axis alone. A joint whose parent is scaled to nothing keeps its local transform, and still
     * stands where it is put.
     **/
    void place(std::size_t joint, const glm::mat3& world);

    /**
     * @return each joint in the rig's space, in the rig's order
     **/
    const std::vector<glm::mat3>& worlds() const noexcept;

    /**
     * Change what a slot shows. A slot past the end throws std::out_of_range.
     **/
    void show(std::size_t slot, const Pose::Slot& shown);

    /**
     * Change the order the slots are drawn in.
     *
     * @param order every slot once, the back first
     **/
    void reorder(const std::vector<std::uint16_t>& order);

    /**
     * Change what a constraint solves with, for one listed after the constraint that calls this. A
     * constraint past the end throws std::out_of_range.
     *
     * @param constraint an index into the rig's constraints
     * @param values as many numbers and switches as the constraint has
     **/
    void steer(std::size_t constraint, const animation::constraint::Values& values);

 private:
    /**
     * @return the joint's parent in the rig's space, or null for a joint with none
     **/
    const glm::mat3* parentOf(std::size_t joint) const;

    /**
     * Carry every joint below one that has moved.
     **/
    void carry(std::size_t joint);

    glm::mat3 root_{ 1.0F };            /**< what a joint with no parent is relative to **/
    std::vector<std::int32_t> parents_;
    Pose pose_;
    std::vector<glm::mat3> worlds_;
    std::vector<bool> moved_;           /**< kept so that carrying joints allocates nothing **/
};

/**
 * Pose a figure by its rig's constraints, in the order it lists them, over the pose its clips gave.
 *
 * It changes nothing but the solved pose, so it can run in a step and again when drawing.
 *
 * A constraint that is off, has a weight of 0 or names a joint the rig lacks changes nothing, and
 * neither does one that another skin owns and this one does not. A constraint past the end of the
 * pose's, or whose values there do not match it, solves with the values it is set up with.
 *
 * @param rig the joints, the constraints and the skins that own them
 * @param pose the joints and the constraints' values, from the clips
 * @param skin the skin shown, an index into the rig's
 * @param out written to, so a caller can reuse one across frames
 **/
void solve(const Rig& rig, const Pose& pose, std::size_t skin, Solved* out);

/**
 * Solve with a figure's springs as they stand, without moving them on. Drawing calls it with
 * springs interpolated between two steps.
 *
 * @param rig the joints, the constraints and the skins that own them
 * @param pose the joints and the constraints' values, from the clips
 * @param skin the skin shown, an index into the rig's
 * @param springs the figure's own. A figure without any solves as if every spring were at rest
 * @param out written to, so a caller can reuse one across frames
 **/
void solve(const Rig& rig, const Pose& pose, std::size_t skin, const Springs& springs, Solved* out);

/**
 * Move a figure's springs on by one step and solve with them. Call it from simulate(), once in each
 * step.
 *
 * Each spring moves as its constraint's turn comes, so it follows the constraints listed before it.
 * One whose constraint is off, or left out by the skin, is put at rest.
 *
 * @param rig the joints, the constraints and the skins that own them
 * @param pose the joints and the constraints' values at the end of the step, from the clips
 * @param skin the skin shown, an index into the rig's
 * @param motion how long the step is, where the figure stands and what blows on it
 * @param springs the figure's own, written to
 * @param out written to, so a caller can reuse one across steps
 **/
void step(const Rig& rig, const Pose& pose, std::size_t skin, const Springs::Motion& motion, Springs* springs, Solved* out);

};  // namespace v3d::animation::rig
