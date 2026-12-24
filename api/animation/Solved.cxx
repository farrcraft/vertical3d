/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Solved.h"

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Spring.h>
#include <api/animation/Springs.h>
#include <api/animation/constraint/Solver.h>
#include <api/animation/constraint/Subject.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Constraints.h>
#include <api/animation/internal/Local.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>

namespace v3d::animation {

void Solved::start(const Skeleton& skeleton, const Pose& pose) {
    const std::size_t count = skeleton.joints.size();
    root_ = skeleton.root;
    parents_.resize(count);
    locals_.resize(count);
    matrices_.resize(count);
    worlds_.resize(count);
    // a parent precedes its children, so its matrix is ready by the time a child needs it
    for (std::size_t joint = 0; joint < count; joint++) {
        parents_[joint] = skeleton.joints[joint].parent;
        locals_[joint] = internal::localOf(skeleton, pose, joint);
        matrices_[joint] = internal::matrixOf(locals_[joint]);
        worlds_[joint] = above(joint) * matrices_[joint];
    }
}

std::size_t Solved::size() const noexcept {
    return locals_.size();
}

const Pose::Joint& Solved::local(std::size_t joint) const {
    return locals_.at(joint);
}

const glm::mat4& Solved::world(std::size_t joint) const {
    return worlds_.at(joint);
}

const glm::mat4& Solved::above(std::size_t joint) const {
    const std::int32_t parent = parents_.at(joint);
    return parent < 0 ? root_ : worlds_[static_cast<std::size_t>(parent)];
}

void Solved::place(std::size_t joint, const Pose::Joint& local) {
    locals_.at(joint) = local;
    matrices_[joint] = internal::matrixOf(local);
    worlds_[joint] = above(joint) * matrices_[joint];
    carry(joint);
}

void Solved::place(std::size_t joint, const glm::mat4& world) {
    const glm::mat4& parent = above(joint);
    if (std::abs(glm::determinant(glm::mat3(parent))) > std::numeric_limits<float>::min()) {
        matrices_[joint] = glm::inverse(parent) * world;
        locals_[joint] = internal::nearest(matrices_[joint], locals_[joint]);
    }
    worlds_[joint] = world;
    carry(joint);
}

const std::vector<glm::mat4>& Solved::worlds() const noexcept {
    return worlds_;
}

void Solved::carry(std::size_t joint) {
    moved_.assign(size(), false);
    moved_[joint] = true;
    for (std::size_t below = joint + 1; below < size(); below++) {
        if (parents_[below] >= 0 && moved_[static_cast<std::size_t>(parents_[below])]) {
            moved_[below] = true;
            worlds_[below] = above(below) * matrices_[below];
        }
    }
}

void solve(const Skeleton& skeleton, const Pose& pose, Solved* out) {
    solve(skeleton, pose, Springs{}, out);
}

void solve(const Skeleton& skeleton, const Pose& pose, const Springs& springs, Solved* out) {
    out->start(skeleton, pose);
    for (std::size_t index = 0; index < skeleton.constraints.size(); index++) {
        const constraint::Solver& solver = *skeleton.constraints[index];
        constraint::Values setup;
        const constraint::Values& values = internal::fitting(solver.constraint(), pose.constraints, index, &setup);
        internal::solveOne(solver, values, constraint::Subject{ .skeleton = skeleton, .pose = pose, .spring = springs.at(index) }, out);
    }
}

void step(const Skeleton& skeleton, const Pose& pose, const Springs::Motion& motion, Springs* springs, Solved* out) {
    const Spring::Step seen = springs->begin(motion, skeleton.constraints.size());
    if (seen.seconds <= 0.0F) {
        solve(skeleton, pose, *springs, out);
        return;
    }
    out->start(skeleton, pose);
    for (std::size_t index = 0; index < skeleton.constraints.size(); index++) {
        const constraint::Solver& solver = *skeleton.constraints[index];
        constraint::Values setup;
        const constraint::Values& values = internal::fitting(solver.constraint(), pose.constraints, index, &setup);
        Spring* spring = springs->hold(index);
        const constraint::Subject subject{ .skeleton = skeleton, .pose = pose, .spring = *spring };
        internal::advanceOne(solver, values, subject, seen, *out, spring);
        internal::solveOne(solver, values, subject, out);
    }
}

void palette(const Skeleton& skeleton, const Solved& solved, std::vector<glm::mat4>* out) {
    if (solved.size() != skeleton.joints.size()) {
        throw std::invalid_argument("a solved pose has another number of joints than its skeleton");
    }
    out->resize(solved.size());
    for (std::size_t joint = 0; joint < solved.size(); joint++) {
        (*out)[joint] = solved.world(joint) * skeleton.joints[joint].inverseBind;
    }
}

};  // namespace v3d::animation
