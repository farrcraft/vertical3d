/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/ChainIk.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rig = v3d::animation::rig;
using Inherit = rig::Joint::Inherit;
using rig::constraint::ChainIk;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t TARGET = 1;
constexpr std::uint16_t FIRST = 2;

/**
 * How far from its target a chain's tip may stand, as a fraction of the chain's reach.
 **/
constexpr float TOLERANCE = 1e-5F;

/**
 * Where a target stands from a chain's start, away from the line the chain stands on.
 **/
constexpr glm::vec2 ASIDE(-1.0F, 2.0F);

/**
 * A tail of joints on a turned and scaled body, each turned from the one before it, with an end at
 * the tip of the last, and a target apart from it. The joints' lengths differ.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - how many, then how far each is turned
rig::Rig tail(std::size_t joints, float bend) {
    rig::Rig made;
    made.joints.resize(FIRST + joints + 1);
    made.joints[BODY] = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 0.5F, .scale = glm::vec2(2.0F) };
    for (std::size_t index = 0; index <= joints; index++) {
        rig::Joint& joint = made.joints[FIRST + index];
        joint.parent = index == 0 ? BODY : static_cast<std::int32_t>(FIRST + index - 1);
        joint.rotation = index == 0 ? -0.8F : bend;
        joint.translation = glm::vec2(index == 0 ? 0.0F : 1.0F + (0.5F * std::sin(static_cast<float>(index))), 0.0F);
    }
    return made;
}

ChainIk::Settings reachingWith(const rig::Rig& made) {
    ChainIk::Settings settings{ .name = "tail", .target = TARGET, .length = made.joints.back().translation.x };
    for (std::size_t joint = FIRST; joint + 1 < made.joints.size(); joint++) {
        settings.joints.push_back(static_cast<std::uint16_t>(joint));
    }
    return settings;
}

rig::Solved unsolved(const rig::Rig& made) {
    rig::Solved out;
    rig::solve(made, rig::rest(made), 0, &out);
    return out;
}

rig::Solved solved(rig::Rig made, const ChainIk::Settings& settings) {
    made.constraints = { boost::make_shared<ChainIk>(settings) };
    return unsolved(made);
}

glm::vec2 at(const rig::Solved& pose, std::size_t joint) {
    return glm::vec2(pose.world(joint)[2]);
}

glm::vec2 endOf(const rig::Solved& pose) {
    return at(pose, pose.size() - 1);
}

float reachOf(const rig::Rig& made) {
    const rig::Solved pose = unsolved(made);
    float reach = 0.0F;
    for (std::size_t joint = FIRST; joint + 1 < pose.size(); joint++) {
        reach += glm::distance(at(pose, joint), at(pose, joint + 1));
    }
    return reach;
}

/**
 * A figure with its target a fraction of the tail's reach from the tail's start.
 **/
rig::Rig towards(rig::Rig made, const glm::vec2& direction, float fraction) {
    made.joints[TARGET].translation = at(unsolved(made), FIRST) + (glm::normalize(direction) * (fraction * reachOf(made)));
    return made;
}

/**
 * How far the tail bends from its first joint to its last, counter-clockwise.
 **/
float bendOf(const rig::Solved& pose) {
    float sum = 0.0F;
    for (std::size_t joint = FIRST; joint + 2 < pose.size(); joint++) {
        const glm::vec2 upper = at(pose, joint + 1) - at(pose, joint);
        const glm::vec2 lower = at(pose, joint + 2) - at(pose, joint + 1);
        sum += std::atan2((upper.x * lower.y) - (upper.y * lower.x), glm::dot(upper, lower));
    }
    return sum;
}

void checkNear(const glm::vec2& actual, const glm::vec2& expected, float within) {
    BOOST_CHECK_SMALL(glm::distance(actual, expected), within);
}

void checkReaches(const rig::Rig& made, const ChainIk::Settings& settings) {
    const rig::Solved pose = solved(made, settings);
    checkNear(endOf(pose), at(pose, TARGET), TOLERANCE * reachOf(made));
    checkNear(at(pose, FIRST), at(unsolved(made), FIRST), 1e-6F);
}

BOOST_AUTO_TEST_SUITE(constraint_rig_chain_ik_suite)

BOOST_AUTO_TEST_CASE(a_long_rig_chain_puts_its_tip_on_a_target) {
    for (const std::size_t joints : { std::size_t{ 3 }, std::size_t{ 5 }, std::size_t{ 20 } }) {
        for (const float bend : { 0.0F, 0.001F, 0.1F, -0.3F }) {
            for (const float fraction : { 0.05F, 0.5F, 0.9F, 0.999F, 0.99999F, 1.0F }) {
                BOOST_TEST_CONTEXT(joints << " joints bent by " << bend << ", fraction " << fraction) {
                    const rig::Rig made = towards(tail(joints, bend), ASIDE, fraction);
                    checkReaches(made, reachingWith(made));
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_long_rig_chain_bends_the_way_it_is_bent) {
    for (const float bend : { 0.1F, -0.1F }) {
        const rig::Rig made = towards(tail(5, bend), ASIDE, 0.6F);
        BOOST_CHECK_EQUAL(bendOf(solved(made, reachingWith(made))) > 0.0F, bend > 0.0F);
    }
}

BOOST_AUTO_TEST_CASE(a_straight_rig_chain_bends_counter_clockwise) {
    for (const bool mirrored : { false, true }) {
        BOOST_TEST_CONTEXT("mirrored " << mirrored) {
            rig::Rig made = tail(5, 0.0F);
            if (mirrored) {
                made.joints[BODY].scale.y = -made.joints[BODY].scale.y;
            }
            // on the line the tail stands on
            const rig::Solved before = unsolved(made);
            made = towards(made, endOf(before) - at(before, FIRST), 0.6F);
            checkReaches(made, reachingWith(made));
            const float bent = bendOf(solved(made, reachingWith(made)));
            BOOST_CHECK_GT(std::abs(bent), 1.0F);
            BOOST_CHECK_EQUAL(bent > 0.0F, !mirrored);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_long_rig_chain_is_straight_towards_a_target_out_of_reach) {
    const rig::Rig made = towards(tail(5, 0.3F), ASIDE, 2.0F);
    const rig::Solved pose = solved(made, reachingWith(made));
    BOOST_CHECK_SMALL(bendOf(pose), 1e-5F);
    checkNear(endOf(pose), (at(pose, FIRST) + at(pose, TARGET)) * 0.5F, 1e-4F);
}

BOOST_AUTO_TEST_CASE(a_long_rig_chain_reaches_whatever_it_inherits) {
    for (const Inherit inherit :
        { Inherit::Normal, Inherit::OnlyTranslation, Inherit::NoRotationOrReflection, Inherit::NoScale, Inherit::NoScaleOrReflection }) {
        BOOST_TEST_CONTEXT("inherit " << static_cast<int>(inherit)) {
            rig::Rig made = tail(5, 0.3F);
            made.joints[BODY].scale = glm::vec2(2.0F, 0.7F);
            made.joints[FIRST + 2].inherit = inherit;
            made = towards(made, ASIDE, 0.7F);
            checkReaches(made, reachingWith(made));
        }
    }
}

BOOST_AUTO_TEST_CASE(a_long_rig_chain_at_half_weight_turns_each_joint_half_way) {
    for (const Inherit inherit : { Inherit::Normal, Inherit::OnlyTranslation }) {
        BOOST_TEST_CONTEXT("inherit " << static_cast<int>(inherit)) {
            rig::Rig made = tail(5, 0.3F);
            made.joints[FIRST + 2].inherit = inherit;
            made = towards(made, ASIDE, 0.7F);
            const rig::Solved before = unsolved(made);
            ChainIk::Settings settings = reachingWith(made);
            const rig::Solved whole = solved(made, settings);
            settings.weight = 0.5F;
            const rig::Solved half = solved(made, settings);
            for (const std::uint16_t joint : settings.joints) {
                const float turn = std::remainder(whole.local(joint).rotation - before.local(joint).rotation, 6.2831853F);
                BOOST_CHECK_SMALL(half.local(joint).rotation - before.local(joint).rotation - (turn * 0.5F), 1e-4F);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_small_step_of_the_target_turns_a_rigs_joints_a_little) {
    constexpr int STEPS = 400;
    const rig::Rig made = tail(8, 0.0F);
    ChainIk::Settings settings = reachingWith(made);
    settings.softness = 0.2F;
    rig::Solved last = solved(towards(made, ASIDE, 0.8F), settings);
    for (int step = 1; step <= STEPS; step++) {
        const rig::Solved pose = solved(towards(made, ASIDE, 0.8F + (static_cast<float>(step) * 0.5F / STEPS)), settings);
        for (const std::uint16_t joint : settings.joints) {
            BOOST_CHECK_LT(glm::distance(glm::normalize(glm::vec2(last.world(joint)[0])), glm::normalize(glm::vec2(pose.world(joint)[0]))), 0.04F);
        }
        last = pose;
    }
}

BOOST_AUTO_TEST_CASE(a_rig_joint_of_no_length_in_a_chain_is_passed_over) {
    rig::Rig made = tail(5, 0.3F);
    made.joints[FIRST + 3].translation = glm::vec2(0.0F);
    made = towards(made, ASIDE, 0.6F);
    const ChainIk::Settings settings = reachingWith(made);
    checkReaches(made, settings);
    BOOST_CHECK_CLOSE(solved(made, settings).local(FIRST + 2).rotation, 0.3F, 1e-2F);
}

BOOST_AUTO_TEST_CASE(a_rig_pose_solved_twice_gives_the_same_bytes) {
    rig::Rig made = towards(tail(10, 0.1F), ASIDE, 0.6F);
    made.constraints = { boost::make_shared<ChainIk>(reachingWith(made)) };
    const rig::Solved first = unsolved(made);
    rig::Solved reused = unsolved(towards(made, -ASIDE, 0.95F));
    BOOST_CHECK(reused.worlds() != first.worlds());
    rig::solve(made, rig::rest(made), 0, &reused);
    BOOST_CHECK(reused.worlds() == first.worlds());
}

BOOST_AUTO_TEST_CASE(a_target_on_a_long_rig_chains_start_gives_a_finite_pose) {
    for (const float bend : { 0.0F, 0.3F }) {
        const rig::Rig made = towards(tail(5, bend), ASIDE, 0.0F);
        const rig::Solved pose = solved(made, reachingWith(made));
        for (const glm::mat3& world : pose.worlds()) {
            for (glm::length_t column = 0; column < 3; column++) {
                BOOST_CHECK(std::isfinite(glm::length(world[column])));
            }
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
