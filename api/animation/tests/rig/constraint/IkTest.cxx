/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Ik.h>

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rig = v3d::animation::rig;
using Inherit = rig::Joint::Inherit;
using rig::constraint::Ik;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t ARM = 1;
constexpr std::uint16_t FOREARM = 2;
constexpr std::uint16_t HAND = 3;
constexpr std::uint16_t TARGET = 4;

constexpr float LENGTH = 1.5F;

/**
 * An arm of two joints on a turned and scaled body, with a hand at the tip of the forearm, and a
 * target apart from it. The forearm stands a little off the arm's x axis.
 **/
rig::Rig figure() {
    rig::Rig made;
    made.joints.resize(5);
    made.joints[BODY] = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 0.5F, .scale = glm::vec2(2.0F) };
    made.joints[ARM] = { .parent = BODY, .translation = glm::vec2(1.0F, 0.0F), .rotation = -0.8F, .length = 2.0F };
    made.joints[FOREARM] = { .parent = ARM, .translation = glm::vec2(2.0F, 0.2F), .rotation = 0.3F, .length = LENGTH };
    made.joints[HAND] = { .parent = FOREARM, .translation = glm::vec2(LENGTH, 0.0F) };
    return made;
}

Ik::Settings bending() {
    return { .name = "arm", .first = ARM, .second = FOREARM, .target = TARGET, .length = LENGTH };
}

Ik::Settings aiming() {
    return { .name = "aim", .first = FOREARM, .target = TARGET, .length = LENGTH };
}

rig::Solved unsolved(const rig::Rig& made) {
    rig::Solved out;
    rig::solve(made, rig::rest(made), 0, &out);
    return out;
}

rig::Solved solved(rig::Rig made, const Ik::Settings& settings) {
    made.constraints = { boost::make_shared<Ik>(settings) };
    return unsolved(made);
}

glm::vec2 at(const rig::Solved& pose, std::size_t joint) {
    return glm::vec2(pose.world(joint)[2]);
}

/**
 * How far the arm reaches when it is straight.
 **/
float reachOf(const rig::Rig& made) {
    const rig::Solved pose = unsolved(made);
    return glm::distance(at(pose, ARM), at(pose, FOREARM)) + glm::distance(at(pose, FOREARM), at(pose, HAND));
}

/**
 * The figure with its target a distance from its arm, given as a fraction of the arm's reach.
 **/
rig::Rig reaching(rig::Rig made, float fraction) {
    made.joints[TARGET].translation = at(unsolved(made), ARM) + (glm::normalize(glm::vec2(-1.0F, 2.0F)) * (reachOf(made) * fraction));
    return made;
}

/**
 * The turn from the arm to the forearm, counter-clockwise.
 **/
float elbowOf(const rig::Solved& pose) {
    const glm::vec2 upper = at(pose, FOREARM) - at(pose, ARM);
    const glm::vec2 lower = at(pose, HAND) - at(pose, FOREARM);
    return std::atan2((upper.x * lower.y) - (upper.y * lower.x), glm::dot(upper, lower));
}

void checkNear(const glm::vec2& actual, const glm::vec2& expected) {
    BOOST_CHECK_SMALL(actual.x - expected.x, 1e-4F);
    BOOST_CHECK_SMALL(actual.y - expected.y, 1e-4F);
}

void checkFinite(const rig::Solved& pose) {
    for (const glm::mat3& world : pose.worlds()) {
        for (glm::length_t column = 0; column < 3; column++) {
            BOOST_CHECK(std::isfinite(glm::length(world[column])));
        }
    }
}

BOOST_AUTO_TEST_SUITE(constraint_rig_ik_suite)

BOOST_AUTO_TEST_CASE(a_rig_joint_points_at_a_target) {
    rig::Rig made = figure();
    made.joints[TARGET].translation = glm::vec2(-6.0F, 1.0F);
    Ik::Settings settings = aiming();
    const rig::Solved pose = solved(made, settings);
    const rig::Solved before = unsolved(made);
    checkNear(at(pose, FOREARM), at(before, FOREARM));
    checkNear(glm::normalize(glm::vec2(pose.world(FOREARM)[0])), glm::normalize(at(pose, TARGET) - at(pose, FOREARM)));
    BOOST_CHECK_CLOSE(pose.local(FOREARM).scale.x, 1.0F, 1e-2F);

    // a joint of no length turns as well
    settings.length = 0.0F;
    settings.stretch = true;
    checkNear(at(solved(made, settings), HAND), at(pose, HAND));

    settings = aiming();
    settings.weight = 0.5F;
    BOOST_CHECK_CLOSE(solved(made, settings).local(FOREARM).rotation, (before.local(FOREARM).rotation + pose.local(FOREARM).rotation) * 0.5F, 1e-2F);
}

BOOST_AUTO_TEST_CASE(a_rig_joint_stretches_and_compresses) {
    for (const glm::vec2 target : { glm::vec2(-20.0F, 1.0F), glm::vec2(5.0F, 0.0F) }) {
        rig::Rig made = figure();
        made.joints[TARGET].translation = target;
        const bool far = glm::distance(target, at(unsolved(made), FOREARM)) > LENGTH * 2.0F;
        BOOST_TEST_CONTEXT("far " << far) {
            Ik::Settings settings = aiming();
            settings.stretch = !far;
            settings.compress = far;
            BOOST_CHECK_CLOSE(solved(made, settings).local(FOREARM).scale.x, 1.0F, 1e-2F);
            settings.stretch = far;
            settings.compress = !far;
            const rig::Solved pose = solved(made, settings);
            checkNear(at(pose, HAND), target);
            BOOST_CHECK_CLOSE(pose.local(FOREARM).scale.y, 1.0F, 1e-2F);
            settings.uniform = true;
            const rig::Solved wide = solved(made, settings);
            checkNear(at(wide, HAND), target);
            BOOST_CHECK_CLOSE(wide.local(FOREARM).scale.y, wide.local(FOREARM).scale.x, 1e-2F);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_rig_chain_puts_its_tip_on_a_target) {
    for (const float fraction : { 0.2F, 0.5F, 0.9F, 0.999F }) {
        for (const bool bend : { false, true }) {
            BOOST_TEST_CONTEXT("fraction " << fraction << ", bend " << bend) {
                Ik::Settings settings = bending();
                settings.bend = bend;
                const rig::Solved pose = solved(reaching(figure(), fraction), settings);
                checkNear(at(pose, HAND), at(pose, TARGET));
                checkNear(at(pose, ARM), at(unsolved(figure()), ARM));
                BOOST_CHECK_EQUAL(elbowOf(pose) > 0.0F, bend);
                BOOST_CHECK_CLOSE(pose.local(ARM).scale.x, 1.0F, 1e-2F);
                BOOST_CHECK_SMALL(pose.local(FOREARM).shear.y, 1e-4F);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_rig_chain_is_straight_towards_a_target_out_of_reach) {
    const rig::Rig made = reaching(figure(), 2.0F);
    const rig::Solved pose = solved(made, bending());
    BOOST_CHECK_SMALL(elbowOf(pose), 1e-3F);
    checkNear(at(pose, HAND), (at(pose, ARM) + at(pose, TARGET)) * 0.5F);
}

BOOST_AUTO_TEST_CASE(a_mirrored_figure_bends_as_its_mirror_image) {
    const rig::Rig made = reaching(figure(), 0.6F);
    rig::Rig mirrored = made;
    // turned over across the y axis
    mirrored.joints[BODY].translation.x = -made.joints[BODY].translation.x;
    mirrored.joints[BODY].rotation = -made.joints[BODY].rotation;
    mirrored.joints[BODY].scale.x = -made.joints[BODY].scale.x;
    mirrored.joints[TARGET].translation.x = -made.joints[TARGET].translation.x;
    const rig::Solved pose = solved(made, bending());
    const rig::Solved mirror = solved(mirrored, bending());
    for (const std::size_t joint : { std::size_t{ FOREARM }, std::size_t{ HAND } }) {
        checkNear(at(mirror, joint), glm::vec2(-at(pose, joint).x, at(pose, joint).y));
    }
}

BOOST_AUTO_TEST_CASE(a_rig_chain_reaches_whatever_it_inherits) {
    for (const Inherit inherit :
        { Inherit::Normal, Inherit::OnlyTranslation, Inherit::NoRotationOrReflection, Inherit::NoScale, Inherit::NoScaleOrReflection }) {
        BOOST_TEST_CONTEXT("inherit " << static_cast<int>(inherit)) {
            rig::Rig made = figure();
            made.joints[BODY].scale = glm::vec2(2.0F, 0.7F);
            made.joints[FOREARM].inherit = inherit;
            const rig::Solved pose = solved(reaching(made, 0.7F), bending());
            checkNear(at(pose, HAND), at(pose, TARGET));
        }
    }
}

BOOST_AUTO_TEST_CASE(a_rig_chain_at_half_weight_stands_between) {
    for (const Inherit inherit : { Inherit::Normal, Inherit::OnlyTranslation }) {
        BOOST_TEST_CONTEXT("inherit " << static_cast<int>(inherit)) {
            rig::Rig made = reaching(figure(), 0.7F);
            made.joints[FOREARM].inherit = inherit;
            const rig::Solved before = unsolved(made);
            Ik::Settings settings = bending();
            const rig::Solved whole = solved(made, settings);
            settings.weight = 0.5F;
            const rig::Solved half = solved(made, settings);
            for (const std::size_t joint : { std::size_t{ ARM }, std::size_t{ FOREARM } }) {
                // half of a turn made the short way round
                const float turn = std::remainder(whole.local(joint).rotation - before.local(joint).rotation, 6.2831853F);
                BOOST_CHECK_SMALL(half.local(joint).rotation - before.local(joint).rotation - (turn * 0.5F), 1e-4F);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(softness_slows_a_rig_chain) {
    Ik::Settings settings = bending();
    const auto snap = [&settings]() {
        return elbowOf(solved(reaching(figure(), 0.99F), settings)) - elbowOf(solved(reaching(figure(), 1.0F), settings));
    };
    BOOST_CHECK_GT(snap(), 0.2F);
    settings.softness = 0.2F;
    BOOST_CHECK_LT(snap(), 0.04F);
    BOOST_CHECK_GT(snap(), 0.0F);
    BOOST_CHECK_SMALL(elbowOf(solved(reaching(figure(), 1.2F), settings)), 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_rig_chain_that_cannot_bend_is_left_alone) {
    Ik::Settings settings = bending();
    settings.length = 0.0F;
    BOOST_CHECK(solved(figure(), settings).worlds() == unsolved(figure()).worlds());
}

BOOST_AUTO_TEST_CASE(a_target_on_a_rig_joint_gives_a_finite_pose) {
    checkFinite(solved(reaching(figure(), 0.0F), bending()));
    rig::Rig made = figure();
    made.joints[TARGET].translation = at(unsolved(made), FOREARM);
    Ik::Settings settings = aiming();
    settings.compress = true;
    checkFinite(solved(made, settings));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
