/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Swing.h"

#include <api/animation/Spring.h>
#include <api/animation/constraint/Physics.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Damped.h"
#include "Numbers.h"
#include "Turn.h"

namespace v3d::animation::internal {

namespace {

/**
 * The least mass a joint has.
 **/
constexpr float LEAST_MASS = 0.0001F;

/**
 * A number, or 0 for one that is negative or not finite.
 **/
float positive(float number) {
    return std::max(finiteOr(number, 0.0F), 0.0F);
}

/**
 * A movement no longer than a limit.
 **/
glm::vec3 within(const glm::vec3& movement, float most) {
    const float length = glm::length(movement);
    return length > most ? movement * (most / length) : movement;
}

bool finite(const glm::vec3& value) {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool finite(const Spring& spring) {
    return finite(spring.offset) && finite(spring.velocity) && finite(spring.turn) && finite(spring.turning) && std::isfinite(spring.stretch) &&
        std::isfinite(spring.stretching) && finite(spring.shown);
}

};  // namespace

Swing::Swing(const Joint& joint, const constraint::Physics::Tuning& tuning, const glm::vec3& translation) :
    joint_(joint),
    tuning_(tuning),
    translation_(translation) {
}

constraint::Physics::Tuning Swing::tuningOf(const std::vector<float>& numbers) {
    using constraint::Physics;
    return { .inertia = held(numbers[Physics::INERTIA]),
        .strength = positive(numbers[Physics::STRENGTH]),
        .damping = positive(numbers[Physics::DAMPING]),
        .mass = std::max(positive(numbers[Physics::MASS]), LEAST_MASS),
        .wind = finiteOr(numbers[Physics::WIND], 0.0F),
        .gravity = finiteOr(numbers[Physics::GRAVITY], 0.0F),
        .limit = positive(numbers[Physics::LIMIT]) };
}

glm::vec3 Swing::unit(const glm::vec3& direction) {
    const float length = glm::length(direction);
    return std::isfinite(length) && length > std::numeric_limits<float>::min() ? direction / length : glm::vec3(0.0F);
}

bool Swing::moves(const Spring& spring) {
    return spring.offset != glm::vec3(0.0F) || spring.turn != glm::vec3(0.0F) || spring.stretch != 0.0F;
}

void Swing::advance(const Spring::Step& step, Spring* spring) const {
    Spring moved = *spring;
    if (spring->state != Spring::State::Rest) {
        const float most = tuning_.limit * step.seconds;
        const glm::vec3 push = (step.wind * (tuning_.wind / tuning_.mass)) + (step.gravity * tuning_.gravity);
        // the offset and its speed keep their direction in the world as the figure turns
        const glm::mat3 turned(step.moved);
        const glm::vec3 behind = within(glm::vec3(step.moved * glm::vec4(spring->joint, 1.0F)) - joint_.origin, most);
        moved.offset = (turned * spring->offset) + (behind * tuning_.inertia);
        moved.velocity = turned * spring->velocity;
        Damped(tuning_, step.seconds).advance(push, &moved.offset, &moved.velocity);
        moved.shown = joint_.origin + (moved.offset * translation_);
        turn(step, within(glm::vec3(step.moved * glm::vec4(spring->shown, 1.0F)) - moved.shown, most), push, &moved);
        moved.state = Spring::State::Moving;
    }
    if (spring->state == Spring::State::Rest || !finite(moved)) {
        moved = Spring{};
        moved.shown = joint_.origin;
        moved.direction = joint_.along;
        moved.state = Spring::State::Started;
    }
    moved.joint = joint_.origin;
    *spring = moved;
}

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - how far it is behind, then what pushes it
void Swing::turn(const Spring::Step& step, const glm::vec3& behind, const glm::vec3& push, Spring* spring) const {
    if (joint_.along == glm::vec3(0.0F)) {
        return;
    }
    const glm::quat toFrame = glm::conjugate(joint_.frame);
    const glm::vec3 own = glm::normalize(toFrame * joint_.along);
    glm::vec3 now = glm::normalize(turnOf(spring->turn) * own);
    // its end stays where it was, as far as the joint's length lets it
    glm::vec3 wanted = unit(glm::mat3(step.moved) * spring->direction);
    if (joint_.length > 0.0F) {
        wanted = unit((wanted * joint_.length) + behind);
    }
    if (wanted != glm::vec3(0.0F)) {
        now = glm::normalize(shortestTurn(now, glm::normalize(toFrame * wanted), squareTo(now), tuning_.inertia) * now);
    }
    spring->turn = vectorOf(shortestTurn(own, now, squareTo(own), 1.0F));

    glm::vec3 torque(0.0F);
    float pull = 0.0F;
    if (joint_.length > 0.0F) {
        spring->stretch += glm::dot(behind, joint_.frame * now) * tuning_.inertia / joint_.length;
        const glm::vec3 felt = glm::conjugate(turnOf(spring->turn)) * (toFrame * push);
        torque = glm::cross(own, felt) / joint_.length;
        pull = glm::dot(own, felt) / joint_.length;
    }
    const Damped damped(tuning_, step.seconds);
    damped.advance(torque, &spring->turn, &spring->turning);
    damped.advance(pull, &spring->stretch, &spring->stretching);
    spring->direction = unit(joint_.frame * (turnOf(spring->turn) * own));
}

};  // namespace v3d::animation::internal
