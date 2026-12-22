/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Solved.h"

#include <api/animation/Spring.h>
#include <api/animation/Springs.h>
#include <api/animation/constraint/Values.h>
#include <api/animation/internal/Constraints.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/constraint/Solver.h>
#include <api/animation/rig/constraint/Subject.h>
#include <api/animation/rig/internal/Compose.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <glm/mat3x3.hpp>

namespace v3d::animation::rig {

namespace {

/**
 * Whether a constraint belongs to other skins than the one shown.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the constraint then the skin
bool leftOut(const Rig& rig, std::size_t constraint, std::size_t skin) {
    const auto owns = [constraint](const Skin& owner) { return std::ranges::find(owner.constraints, constraint) != owner.constraints.end(); };
    const bool ownedHere = skin < rig.skins.size() && owns(rig.skins[skin]);
    return !ownedHere && std::ranges::any_of(rig.skins, owns);
}

};  // namespace

void Solved::start(const Rig& rig, const Pose& pose) {
    rig::world(rig, pose, &worlds_);
    parents_.resize(rig.joints.size());
    locals_.resize(rig.joints.size());
    for (std::size_t index = 0; index < rig.joints.size(); index++) {
        const Joint& joint = rig.joints[index];
        // a parent that does not come before its child is no parent, as world() has it
        parents_[index] = joint.parent >= 0 && static_cast<std::size_t>(joint.parent) < index ? joint.parent : -1;
        locals_[index] = internal::localOf(rig, pose, index);
    }
}

std::size_t Solved::size() const noexcept {
    return locals_.size();
}

const Pose::Joint& Solved::local(std::size_t joint) const {
    return locals_.at(joint);
}

const glm::mat3& Solved::world(std::size_t joint) const {
    return worlds_.at(joint);
}

const glm::mat3& Solved::above(std::size_t joint) const {
    const glm::mat3* parent = parentOf(joint);
    return parent == nullptr ? root_ : *parent;
}

void Solved::place(std::size_t joint, const Pose::Joint& local) {
    locals_.at(joint) = local;
    worlds_[joint] = internal::compose(local, parentOf(joint));
    carry(joint);
}

void Solved::place(std::size_t joint, const glm::mat3& world) {
    internal::localise(world, parentOf(joint), &locals_.at(joint));
    worlds_[joint] = world;
    carry(joint);
}

const std::vector<glm::mat3>& Solved::worlds() const noexcept {
    return worlds_;
}

const glm::mat3* Solved::parentOf(std::size_t joint) const {
    const std::int32_t parent = parents_.at(joint);
    return parent < 0 ? nullptr : &worlds_[static_cast<std::size_t>(parent)];
}

void Solved::carry(std::size_t joint) {
    moved_.assign(size(), false);
    moved_[joint] = true;
    for (std::size_t below = joint + 1; below < size(); below++) {
        if (parents_[below] >= 0 && moved_[static_cast<std::size_t>(parents_[below])]) {
            moved_[below] = true;
            worlds_[below] = internal::compose(locals_[below], parentOf(below));
        }
    }
}

void solve(const Rig& rig, const Pose& pose, std::size_t skin, Solved* out) {
    solve(rig, pose, skin, Springs{}, out);
}

void solve(const Rig& rig, const Pose& pose, std::size_t skin, const Springs& springs, Solved* out) {
    out->start(rig, pose);
    for (std::size_t index = 0; index < rig.constraints.size(); index++) {
        if (leftOut(rig, index, skin)) {
            continue;
        }
        const constraint::Solver& solver = *rig.constraints[index];
        animation::constraint::Values setup;
        const animation::constraint::Values& values = animation::internal::fitting(solver.constraint(), pose.constraints, index, &setup);
        const constraint::Subject subject{ .rig = rig, .pose = pose, .skin = skin, .spring = springs.at(index) };
        animation::internal::solveOne(solver, values, subject, out);
    }
}

void step(const Rig& rig, const Pose& pose, std::size_t skin, const Springs::Motion& motion, Springs* springs, Solved* out) {
    const Spring::Step seen = springs->begin(motion, rig.constraints.size());
    if (seen.seconds <= 0.0F) {
        solve(rig, pose, skin, *springs, out);
        return;
    }
    out->start(rig, pose);
    for (std::size_t index = 0; index < rig.constraints.size(); index++) {
        Spring* spring = springs->hold(index);
        if (leftOut(rig, index, skin)) {
            *spring = Spring{};
            continue;
        }
        const constraint::Solver& solver = *rig.constraints[index];
        animation::constraint::Values setup;
        const animation::constraint::Values& values = animation::internal::fitting(solver.constraint(), pose.constraints, index, &setup);
        const constraint::Subject subject{ .rig = rig, .pose = pose, .skin = skin, .spring = *spring };
        animation::internal::advanceOne(solver, values, subject, seen, *out, spring);
        animation::internal::solveOne(solver, values, subject, out);
    }
}

};  // namespace v3d::animation::rig
