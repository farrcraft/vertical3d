/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Springs.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/mat4x4.hpp>

namespace v3d::animation {

/**
 * A skeleton's joints as its constraints pose them, each relative to its parent and in the
 * skeleton's space. Drawing reads it.
 *
 * It is worked out from a Pose each time and holds nothing from one time to the next. A joint that
 * is placed carries every joint below it, which keep their places relative to their parents. A
 * joint past the end throws std::out_of_range.
 **/
class Solved final {
 public:
    /**
     * Put every joint where a pose has it.
     *
     * @param skeleton the joints and their parents
     * @param pose the local transforms. A joint past its end uses the skeleton's rest transform.
     **/
    void start(const Skeleton& skeleton, const Pose& pose);

    /**
     * @return how many joints there are
     **/
    std::size_t size() const noexcept;

    /**
     * @return the joint relative to its parent. A joint placed by a transform with a shear has the
     *         nearest translation, turn and scale
     **/
    const Pose::Joint& local(std::size_t joint) const;

    /**
     * @return the joint in the skeleton's space, with any shear it has
     **/
    const glm::mat4& world(std::size_t joint) const;

    /**
     * @return what the joint is relative to: its parent in the skeleton's space, or the skeleton's
     *         root
     **/
    const glm::mat4& above(std::size_t joint) const;

    /**
     * Place a joint relative to its parent.
     **/
    void place(std::size_t joint, const Pose::Joint& local);

    /**
     * Place a joint in the skeleton's space. A joint whose parent is scaled to nothing keeps its
     * place relative to the parent, and still stands where it is put.
     **/
    void place(std::size_t joint, const glm::mat4& world);

    /**
     * @return each joint in the skeleton's space, in the skeleton's order
     **/
    const std::vector<glm::mat4>& worlds() const noexcept;

 private:
    /**
     * Carry every joint below one that has moved.
     **/
    void carry(std::size_t joint);

    glm::mat4 root_{ 1.0F };
    std::vector<std::int32_t> parents_;
    std::vector<Pose::Joint> locals_;
    std::vector<glm::mat4> matrices_;   /**< each joint relative to its parent, with any shear **/
    std::vector<glm::mat4> worlds_;
    std::vector<bool> moved_;           /**< kept so that carrying joints allocates nothing **/
};

/**
 * Pose a skeleton by its constraints, in the order it lists them, over the pose its clips gave.
 *
 * It changes nothing but the solved pose, so it can run in a step and again when drawing.
 *
 * A constraint that is off, has a weight of 0 or names a joint the skeleton lacks changes nothing.
 * A constraint past the end of the pose's, or whose values there do not match it, solves with the
 * values it is set up with.
 *
 * @param skeleton the joints and the constraints
 * @param pose the joints and the constraints' values, from the clips
 * @param out written to, so a caller can reuse one across frames
 **/
void solve(const Skeleton& skeleton, const Pose& pose, Solved* out);

/**
 * Solve with a figure's springs as they stand, without moving them on. Drawing calls it with
 * springs interpolated between two steps.
 *
 * @param skeleton the joints and the constraints
 * @param pose the joints and the constraints' values, from the clips
 * @param springs the figure's own. A figure without any solves as if every spring were at rest
 * @param out written to, so a caller can reuse one across frames
 **/
void solve(const Skeleton& skeleton, const Pose& pose, const Springs& springs, Solved* out);

/**
 * Move a figure's springs on by one step and solve with them. Call it from simulate(), once in each
 * step.
 *
 * Each spring moves as its constraint's turn comes, so it follows the constraints listed before it.
 * One whose constraint is off is put at rest.
 *
 * @param skeleton the joints and the constraints
 * @param pose the joints and the constraints' values at the end of the step, from the clips
 * @param motion how long the step is, where the figure stands and what blows on it
 * @param springs the figure's own, written to
 * @param out written to, so a caller can reuse one across steps
 **/
void step(const Skeleton& skeleton, const Pose& pose, const Springs::Motion& motion, Springs* springs, Solved* out);

/**
 * The matrices a vertex is skinned by, from a solved pose: each joint times its inverse bind.
 *
 * @param skeleton the inverse binds
 * @param solved the skeleton's own solved pose
 * @param out resized to the skeleton's joints, so a caller can reuse one across frames
 * @throw std::invalid_argument for a pose with another number of joints
 **/
void palette(const Skeleton& skeleton, const Solved& solved, std::vector<glm::mat4>* out);

};  // namespace v3d::animation
