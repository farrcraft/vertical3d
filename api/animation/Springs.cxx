/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Springs.h"

#include <api/animation/constraint/Keys.h>
#include <api/animation/internal/Turn.h>
#include <api/animation/rig/Clip.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <span>
#include <vector>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/matrix.hpp>
#include <glm/vec3.hpp>

#include "Clip.h"
#include "Mixer.h"
#include "Spring.h"

namespace v3d::animation {

namespace {

/**
 * A direction of the world in a figure's space, with the length it has in the world.
 **/
glm::vec3 seen(const glm::dmat4& toFigure, const glm::vec3& direction) {
    const glm::vec3 turned(glm::dmat3(toFigure) * glm::dvec3(direction));
    const float length = glm::length(turned);
    return std::isfinite(length) && length > std::numeric_limits<float>::min() ? turned * (glm::length(direction) / length) : glm::vec3(0.0F);
}

/**
 * Put at rest what the clips of a skeleton or a rig reset in a mixer's last step.
 **/
template <typename Played>
void resetBy(const Mixer& mixer, std::span<const Played> clips, Springs* springs) {
    for (const Mixer::Notice& notice : mixer.notices()) {
        if (notice.kind != Mixer::Notice::Kind::Reset || notice.clip >= clips.size()) {
            continue;
        }
        const std::vector<constraint::Keys::Reset>& resets = clips[notice.clip].constraints.resets;
        if (notice.key >= resets.size()) {
            continue;
        }
        if (resets[notice.key].constraint.has_value()) {
            springs->reset(*resets[notice.key].constraint);
        } else {
            springs->reset();
        }
    }
}

/**
 * One spring part of the way from one step to the next.
 **/
Spring between(const Spring& from, const Spring& to, float alpha) {
    if (from.state == Spring::State::Rest || to.state != Spring::State::Moving) {
        return to;
    }
    Spring drawn = to;
    drawn.offset = glm::mix(from.offset, to.offset, alpha);
    drawn.turn = internal::vectorOf(glm::slerp(internal::turnOf(from.turn), internal::turnOf(to.turn), alpha));
    drawn.stretch = glm::mix(from.stretch, to.stretch, alpha);
    return drawn;
}

};  // namespace

void Springs::reset() {
    std::ranges::fill(springs_, Spring{});
}

void Springs::reset(std::size_t constraint) {
    if (constraint < springs_.size()) {
        springs_[constraint] = Spring{};
    }
}

void Springs::reset(const Mixer& mixer, std::span<const Clip> clips) {
    resetBy(mixer, clips, this);
}

void Springs::reset(const Mixer& mixer, std::span<const rig::Clip> clips) {
    resetBy(mixer, clips, this);
}

void Springs::carry() {
    place_.reset();
}

const Spring& Springs::at(std::size_t constraint) const {
    static const Spring rest;
    return constraint < springs_.size() ? springs_[constraint] : rest;
}

Spring* Springs::hold(std::size_t constraint) {
    return &springs_.at(constraint);
}

Spring::Step Springs::begin(const Motion& motion, std::size_t constraints) {
    springs_.resize(constraints);
    Spring::Step step;
    if (!std::isfinite(motion.seconds) || motion.seconds <= 0.0F) {
        return step;
    }
    step.seconds = motion.seconds;
    // in doubles, so that a figure far from the origin does not shake
    const glm::dmat4 toFigure = glm::inverse(glm::dmat4(motion.place));
    const double size = glm::determinant(glm::dmat3(motion.place));
    if (std::isfinite(size) && size != 0.0) {
        if (place_.has_value()) {
            step.moved = glm::mat4(toFigure * glm::dmat4(*place_));
        }
        step.wind = seen(toFigure, motion.wind);
        step.gravity = seen(toFigure, motion.gravity);
        place_ = motion.place;
    } else {
        // a figure scaled to nothing has no space to move in
        place_.reset();
    }
    return step;
}

Springs interpolate(const Springs& from, const Springs& to, float alpha) {
    Springs drawn = to;
    const std::size_t count = std::min(from.springs_.size(), to.springs_.size());
    for (std::size_t index = 0; index < count; index++) {
        drawn.springs_[index] = between(from.springs_[index], to.springs_[index], alpha);
    }
    return drawn;
}

};  // namespace v3d::animation
