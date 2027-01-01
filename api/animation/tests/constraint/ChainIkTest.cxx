/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/ChainIk.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::constraint::ChainIk;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t TARGET = 1;
constexpr std::uint16_t POLE = 2;
constexpr std::uint16_t FIRST = 3;

/**
 * How far from its target a chain's tip may stand, as a fraction of the chain's reach.
 **/
constexpr float TOLERANCE = 1e-5F;

/**
 * Where a target stands from a chain's start, away from the line the chain stands on.
 **/
constexpr glm::vec3 ASIDE(1.0F, -2.0F, 0.5F);

/**
 * A tail of joints on a turned and scaled body, each bent from the one before it, with an end at
 * the tip of the last. A target and a pole stand apart from it. The joints' lengths differ.
 **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - how many, then how far each is bent
Skeleton tail(std::size_t joints, float bend) {
    Skeleton made;
    made.joints.resize(FIRST + joints + 1);
    made.joints[BODY].translation = glm::vec3(1.0F, 5.0F, -2.0F);
    made.joints[BODY].rotation = glm::angleAxis(0.6F, glm::normalize(glm::vec3(1.0F, 2.0F, -1.0F)));
    made.joints[BODY].scale = glm::vec3(0.5F);
    made.joints[POLE].translation = glm::vec3(1.0F, 4.0F, 9.0F);
    for (std::size_t index = 0; index <= joints; index++) {
        Skeleton::Joint& joint = made.joints[FIRST + index];
        joint.parent = index == 0 ? BODY : static_cast<std::int32_t>(FIRST + index - 1);
        joint.rotation = glm::angleAxis(index == 0 ? 0.3F : bend, glm::normalize(glm::vec3(1.0F, 0.0F, 0.3F)));
        joint.translation = glm::vec3(0.0F, index == 0 ? 0.0F : 1.0F + (0.5F * std::sin(static_cast<float>(index))), 0.0F);
    }
    return made;
}

ChainIk::Settings reachingWith(const Skeleton& skeleton) {
    ChainIk::Settings settings{ .name = "tail", .target = TARGET, .tip = skeleton.joints.back().translation };
    for (std::size_t joint = FIRST; joint + 1 < skeleton.joints.size(); joint++) {
        settings.joints.push_back(static_cast<std::uint16_t>(joint));
    }
    return settings;
}

Solved unsolved(const Skeleton& skeleton) {
    Solved out;
    v3d::animation::solve(skeleton, v3d::animation::rest(skeleton), &out);
    return out;
}

Solved solved(Skeleton skeleton, const ChainIk::Settings& settings) {
    skeleton.constraints = { boost::make_shared<ChainIk>(settings) };
    return unsolved(skeleton);
}

glm::vec3 at(const Solved& pose, std::size_t joint) {
    return glm::vec3(pose.world(joint)[3]);
}

glm::vec3 endOf(const Solved& pose) {
    return at(pose, pose.size() - 1);
}

float reachOf(const Skeleton& skeleton) {
    const Solved pose = unsolved(skeleton);
    float reach = 0.0F;
    for (std::size_t joint = FIRST; joint + 1 < pose.size(); joint++) {
        reach += glm::distance(at(pose, joint), at(pose, joint + 1));
    }
    return reach;
}

/**
 * A skeleton with its target a fraction of the tail's reach from the tail's start.
 **/
Skeleton towards(Skeleton skeleton, const glm::vec3& direction, float fraction) {
    skeleton.joints[TARGET].translation = at(unsolved(skeleton), FIRST) + (glm::normalize(direction) * (fraction * reachOf(skeleton)));
    return skeleton;
}

/**
 * The side of the line from the tail's start to its end that the tail stands on.
 **/
glm::vec3 bulge(const Solved& pose) {
    const glm::vec3 line = glm::normalize(endOf(pose) - at(pose, FIRST));
    glm::vec3 sum(0.0F);
    for (std::size_t joint = FIRST; joint < pose.size(); joint++) {
        const glm::vec3 from = at(pose, joint) - at(pose, FIRST);
        sum += from - (line * glm::dot(line, from));
    }
    return sum;
}

/**
 * The furthest any joint of the tail turns from one pose to another, as the distance its axes move.
 **/
float furthest(const Solved& from, const Solved& to) {
    float most = 0.0F;
    for (std::size_t joint = FIRST; joint + 1 < from.size(); joint++) {
        for (glm::length_t axis = 0; axis < 3; axis++) {
            most = std::max(most, glm::distance(glm::normalize(glm::vec3(from.world(joint)[axis])), glm::normalize(glm::vec3(to.world(joint)[axis]))));
        }
    }
    return most;
}

void checkNear(const glm::vec3& actual, const glm::vec3& expected, float within) {
    BOOST_CHECK_SMALL(glm::distance(actual, expected), within);
}

void checkReaches(const Skeleton& skeleton, const ChainIk::Settings& settings) {
    const Solved pose = solved(skeleton, settings);
    checkNear(endOf(pose), at(pose, TARGET), TOLERANCE * reachOf(skeleton));
    checkNear(at(pose, FIRST), at(unsolved(skeleton), FIRST), 1e-6F);
}

/**
 * Check that a joint has turned and moved without changing shape.
 **/
void checkRigid(const Solved& actual, const Solved& expected, std::size_t joint) {
    const glm::mat3 is(actual.world(joint));
    const glm::mat3 was(expected.world(joint));
    for (glm::length_t one = 0; one < 3; one++) {
        for (glm::length_t other = 0; other < 3; other++) {
            BOOST_CHECK_SMALL(glm::dot(is[one], is[other]) - glm::dot(was[one], was[other]), 1e-4F);
        }
    }
}

void checkFinite(const Solved& pose) {
    for (const glm::mat4& world : pose.worlds()) {
        for (glm::length_t column = 0; column < 4; column++) {
            BOOST_CHECK(std::isfinite(glm::length(world[column])));
        }
    }
}

BOOST_AUTO_TEST_SUITE(constraint_chain_ik_suite)

BOOST_AUTO_TEST_CASE(a_long_chain_puts_its_tip_on_a_target) {
    for (const std::size_t joints : { std::size_t{ 3 }, std::size_t{ 5 }, std::size_t{ 20 } }) {
        for (const float bend : { 0.0F, 0.001F, 0.02F, 0.2F, -0.6F }) {
            for (const float fraction : { 0.05F, 0.3F, 0.6F, 0.9F, 0.98F }) {
                for (const bool poled : { false, true }) {
                    BOOST_TEST_CONTEXT(joints << " joints bent by " << bend << ", fraction " << fraction << ", pole " << poled) {
                        const Skeleton skeleton = towards(tail(joints, bend), ASIDE, fraction);
                        ChainIk::Settings settings = reachingWith(skeleton);
                        if (poled) {
                            settings.pole = POLE;
                        }
                        checkReaches(skeleton, settings);
                    }
                }
            }
        }
    }
}

// passes of FABRIK alone need hundreds here
BOOST_AUTO_TEST_CASE(a_long_chain_reaches_a_target_near_its_full_reach) {
    for (const std::size_t joints : { std::size_t{ 3 }, std::size_t{ 5 }, std::size_t{ 10 }, std::size_t{ 20 } }) {
        for (const float bend : { 0.0F, 0.1F, 0.4F }) {
            for (const float fraction : { 0.99F, 0.999F, 0.9999F, 0.99999F, 1.0F }) {
                BOOST_TEST_CONTEXT(joints << " joints bent by " << bend << ", fraction " << fraction) {
                    const Skeleton skeleton = towards(tail(joints, bend), ASIDE, fraction);
                    checkReaches(skeleton, reachingWith(skeleton));
                }
            }
        }
    }
}

// passes of FABRIK alone leave it straight
BOOST_AUTO_TEST_CASE(a_straight_chain_bends_to_a_target_on_its_own_line) {
    for (const std::size_t joints : { std::size_t{ 3 }, std::size_t{ 10 } }) {
        for (const float fraction : { 0.1F, 0.6F, 0.999F }) {
            for (const bool poled : { false, true }) {
                BOOST_TEST_CONTEXT(joints << " joints, fraction " << fraction << ", pole " << poled) {
                    Skeleton skeleton = tail(joints, 0.0F);
                    const Solved before = unsolved(skeleton);
                    skeleton = towards(skeleton, endOf(before) - at(before, FIRST), fraction);
                    ChainIk::Settings settings = reachingWith(skeleton);
                    if (poled) {
                        settings.pole = POLE;
                    }
                    checkReaches(skeleton, settings);
                    const Solved pose = solved(skeleton, settings);
                    // without a pole it bends to the side its first joint's x axis faces
                    const glm::vec3 side = poled ? at(pose, POLE) - at(pose, FIRST) : glm::vec3(before.world(FIRST)[0]);
                    const glm::vec3 line = glm::normalize(at(pose, TARGET) - at(pose, FIRST));
                    checkNear(glm::normalize(bulge(pose)), glm::normalize(side - (line * glm::dot(line, side))), 1e-3F);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_chain_folded_onto_its_own_line_unfolds) {
    Skeleton skeleton = tail(3, 0.0F);
    skeleton.joints[FIRST + 1].rotation = glm::angleAxis(3.14159265F, glm::vec3(1.0F, 0.0F, 0.0F));
    skeleton.joints[FIRST + 2].rotation = skeleton.joints[FIRST + 1].rotation;
    const Solved before = unsolved(skeleton);
    skeleton = towards(skeleton, endOf(before) - at(before, FIRST), 0.7F);
    checkReaches(skeleton, reachingWith(skeleton));
}

BOOST_AUTO_TEST_CASE(a_long_chain_is_straight_towards_a_target_out_of_reach) {
    const Skeleton skeleton = towards(tail(5, 0.3F), ASIDE, 3.0F);
    const Solved pose = solved(skeleton, reachingWith(skeleton));
    const Solved before = unsolved(skeleton);
    const glm::vec3 line = glm::normalize(ASIDE);
    for (std::size_t joint = FIRST; joint + 1 < pose.size(); joint++) {
        checkNear(at(pose, joint + 1), at(pose, joint) + (line * glm::distance(at(before, joint), at(before, joint + 1))), 1e-5F);
    }
}

BOOST_AUTO_TEST_CASE(a_chain_with_one_long_joint_folds_towards_a_target_too_near) {
    for (const std::size_t longer : { std::size_t{ 1 }, std::size_t{ 2 }, std::size_t{ 3 } }) {
        for (const float bend : { 0.0F, 0.3F }) {
            BOOST_TEST_CONTEXT("the joint " << longer << " bent by " << bend) {
                Skeleton skeleton = tail(3, bend);
                skeleton.joints[FIRST + longer].translation.y = 10.0F;
                const float reach = reachOf(skeleton);
                // the long joint less the others
                const float nearest = 10.0F - reach;
                for (const float distance : { nearest * 0.5F, nearest, nearest * 1.001F, nearest * 1.1F }) {
                    skeleton = towards(skeleton, ASIDE, distance / reach);
                    const Solved pose = solved(skeleton, reachingWith(skeleton));
                    checkNear(endOf(pose), at(pose, FIRST) + (glm::normalize(ASIDE) * std::max(distance, nearest)), TOLERANCE * reach);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_small_step_of_the_target_turns_each_joint_a_little) {
    constexpr int STEPS = 400;
    for (const std::size_t joints : { std::size_t{ 3 }, std::size_t{ 5 }, std::size_t{ 20 } }) {
        for (const float bend : { 0.0F, 0.2F }) {
            for (const float softness : { 0.0F, 0.2F }) {
                BOOST_TEST_CONTEXT(joints << " joints bent by " << bend << ", softness " << softness) {
                    const Skeleton skeleton = tail(joints, bend);
                    ChainIk::Settings settings = reachingWith(skeleton);
                    settings.softness = softness;
                    // out through the full reach and back again
                    const auto distanceAt = [](int step) {
                        return 1.2F - (std::abs(static_cast<float>(step) - (STEPS * 0.5F)) * (0.4F * 2.0F / STEPS));
                    };
                    float most = 0.0F;
                    Solved last = solved(towards(skeleton, ASIDE, distanceAt(0)), settings);
                    const Solved first = last;
                    for (int step = 1; step <= STEPS; step++) {
                        const Solved pose = solved(towards(skeleton, ASIDE, distanceAt(step)), settings);
                        most = std::max(most, furthest(last, pose));
                        last = pose;
                    }
                    // without softness the last of the bend goes as the root of the distance left
                    BOOST_CHECK_LT(most, softness > 0.0F ? 0.04F : 0.13F);
                    BOOST_CHECK_SMALL(furthest(first, last), 1e-3F);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_target_that_goes_round_a_chain_turns_it_as_far) {
    constexpr int STEPS = 300;
    constexpr float STEP = 2.4F / STEPS;
    for (const std::size_t joints : { std::size_t{ 3 }, std::size_t{ 20 } }) {
        // across the line a straight chain stands on
        for (const float bend : { 0.0F, 0.1F }) {
            BOOST_TEST_CONTEXT(joints << " joints bent by " << bend) {
                const Skeleton skeleton = tail(joints, bend);
                const Solved before = unsolved(skeleton);
                const glm::vec3 line = glm::normalize(endOf(before) - at(before, FIRST));
                const glm::vec3 across = glm::normalize(glm::cross(line, glm::vec3(0.3F, 1.0F, 0.2F)));
                const auto poseAt = [&](int step) {
                    const float angle = (static_cast<float>(step) * STEP) - 1.2F;
                    const Skeleton turned = towards(skeleton, (line * std::cos(angle)) + (across * std::sin(angle)), 0.7F);
                    return solved(turned, reachingWith(turned));
                };
                Solved last = poseAt(0);
                for (int step = 1; step <= STEPS; step++) {
                    const Solved pose = poseAt(step);
                    BOOST_CHECK_LT(furthest(last, pose), STEP * 1.1F);
                    last = pose;
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_long_chain_on_its_target_stays) {
    for (const float bend : { 0.0F, 0.01F, 0.3F }) {
        BOOST_TEST_CONTEXT("bent by " << bend) {
            Skeleton skeleton = tail(7, bend);
            const Solved before = unsolved(skeleton);
            skeleton.joints[TARGET].translation = endOf(before);
            // the bend of a straight chain follows the root of a rounding error in its target
            BOOST_CHECK_SMALL(furthest(solved(skeleton, reachingWith(skeleton)), before), bend > 0.1F ? 1e-5F : 2e-3F);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_weight_of_none_leaves_a_long_chain_as_it_was) {
    const Skeleton skeleton = towards(tail(5, 0.3F), ASIDE, 0.5F);
    ChainIk::Settings settings = reachingWith(skeleton);
    settings.weight = 0.0F;
    BOOST_CHECK(solved(skeleton, settings).worlds() == unsolved(skeleton).worlds());
}

BOOST_AUTO_TEST_CASE(a_long_chain_at_half_weight_turns_each_joint_half_way) {
    for (const bool poled : { false, true }) {
        BOOST_TEST_CONTEXT("pole " << poled) {
            const Skeleton skeleton = towards(tail(5, 0.3F), ASIDE, 0.5F);
            ChainIk::Settings settings = reachingWith(skeleton);
            if (poled) {
                settings.pole = POLE;
            }
            const Solved before = unsolved(skeleton);
            const Solved whole = solved(skeleton, settings);
            settings.weight = 0.5F;
            const Solved half = solved(skeleton, settings);
            for (const std::uint16_t joint : settings.joints) {
                const glm::quat middle = glm::slerp(before.local(joint).rotation, whole.local(joint).rotation, 0.5F);
                BOOST_CHECK_SMALL(std::abs(glm::dot(half.local(joint).rotation, middle)) - 1.0F, 1e-5F);
                checkNear(half.local(joint).translation, before.local(joint).translation, 1e-5F);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_long_chains_joints_keep_their_twist) {
    const Skeleton skeleton = towards(tail(6, 0.3F), ASIDE, 0.5F);
    const ChainIk::Settings settings = reachingWith(skeleton);
    const Solved before = unsolved(skeleton);
    const Solved pose = solved(skeleton, settings);
    for (std::size_t index = 1; index < settings.joints.size(); index++) {
        // each joint's length runs along its y axis
        const std::uint16_t joint = settings.joints[index];
        const glm::quat turn = glm::conjugate(before.local(joint).rotation) * pose.local(joint).rotation;
        BOOST_CHECK_SMALL(turn.y, 1e-5F);
    }
}

BOOST_AUTO_TEST_CASE(a_pose_solved_twice_gives_the_same_bytes) {
    const Skeleton skeleton = towards(tail(10, 0.1F), ASIDE, 0.6F);
    const ChainIk solver(reachingWith(skeleton));
    Skeleton held = skeleton;
    held.constraints = { boost::make_shared<ChainIk>(solver.settings()) };
    const Solved first = unsolved(held);
    Solved reused = first;
    for (const float fraction : { 0.1F, 1.0F, 0.95F, 2.0F }) {
        held.joints[TARGET].translation = towards(skeleton, -ASIDE, fraction).joints[TARGET].translation;
        v3d::animation::solve(held, v3d::animation::rest(held), &reused);
        BOOST_CHECK(reused.worlds() != first.worlds());
    }
    held.joints[TARGET] = skeleton.joints[TARGET];
    v3d::animation::solve(held, v3d::animation::rest(held), &reused);
    BOOST_CHECK(reused.worlds() == first.worlds());
}

BOOST_AUTO_TEST_CASE(a_long_chain_bends_towards_its_pole) {
    for (const float bend : { 0.0F, 0.2F }) {
        for (const float side : { 1.0F, -1.0F }) {
            BOOST_TEST_CONTEXT("bent by " << bend << ", side " << side) {
                // the tail bends in one plane
                Skeleton skeleton = towards(tail(6, bend), ASIDE, 0.6F);
                const glm::vec3 line = glm::normalize(ASIDE);
                const glm::vec3 across = glm::normalize(glm::cross(line, glm::vec3(1.0F, 0.0F, 0.0F))) * side;
                // where the pole stands along the line does not matter
                skeleton.joints[POLE].translation = at(unsolved(skeleton), FIRST) + (line * 4.0F) + (across * 3.0F);
                ChainIk::Settings settings = reachingWith(skeleton);
                settings.pole = POLE;
                checkNear(glm::normalize(bulge(solved(skeleton, settings))), across, 1e-3F);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_pole_in_line_with_a_long_chains_target_is_not_used) {
    Skeleton skeleton = towards(tail(4, 0.3F), ASIDE, 0.6F);
    const glm::vec3 start = at(unsolved(skeleton), FIRST);
    skeleton.joints[POLE].translation = start + ((skeleton.joints[TARGET].translation - start) * 3.0F);
    ChainIk::Settings settings = reachingWith(skeleton);
    const Solved without = solved(skeleton, settings);
    settings.pole = POLE;
    BOOST_CHECK_SMALL(furthest(solved(skeleton, settings), without), 1e-5F);
}

BOOST_AUTO_TEST_CASE(a_long_chain_under_an_uneven_scale_keeps_its_shape) {
    Skeleton skeleton = tail(5, 0.3F);
    skeleton.joints[BODY].scale = glm::vec3(0.5F, 1.5F, 0.8F);
    skeleton = towards(skeleton, ASIDE, 0.6F);
    const ChainIk::Settings settings = reachingWith(skeleton);
    checkReaches(skeleton, settings);
    const Solved pose = solved(skeleton, settings);
    for (const std::uint16_t joint : settings.joints) {
        checkRigid(pose, unsolved(skeleton), joint);
    }
}

BOOST_AUTO_TEST_CASE(a_joint_of_no_length_in_a_chain_is_passed_over) {
    for (const std::size_t empty : { std::size_t{ 0 }, std::size_t{ 2 }, std::size_t{ 4 } }) {
        BOOST_TEST_CONTEXT("the joint " << empty) {
            Skeleton skeleton = tail(5, 0.3F);
            skeleton.joints[FIRST + empty + 1].translation = glm::vec3(0.0F);
            skeleton = towards(skeleton, ASIDE, 0.6F);
            const ChainIk::Settings settings = reachingWith(skeleton);
            checkReaches(skeleton, settings);
            const std::size_t joint = FIRST + empty;
            checkNear(solved(skeleton, settings).local(joint).translation, unsolved(skeleton).local(joint).translation, 1e-6F);
            const float same = std::abs(glm::dot(solved(skeleton, settings).local(joint).rotation, unsolved(skeleton).local(joint).rotation));
            BOOST_CHECK_SMALL(same - 1.0F, 1e-5F);
        }
    }
    // and a chain with no length at all is left alone
    Skeleton skeleton = tail(3, 0.3F);
    for (std::size_t joint = FIRST + 1U; joint < skeleton.joints.size(); joint++) {
        skeleton.joints[joint].translation = glm::vec3(0.0F);
    }
    BOOST_CHECK(solved(skeleton, reachingWith(skeleton)).worlds() == unsolved(skeleton).worlds());
}

BOOST_AUTO_TEST_CASE(softness_holds_a_long_chain_back_as_it_straightens) {
    Skeleton skeleton = tail(5, 0.3F);
    ChainIk::Settings settings = reachingWith(skeleton);
    settings.softness = 0.1F;
    checkReaches(towards(skeleton, ASIDE, 0.89F), settings);
    // at the full reach the tip falls short by a quarter of the softness
    const Solved edge = solved(towards(skeleton, ASIDE, 1.0F), settings);
    BOOST_CHECK_CLOSE(glm::distance(endOf(edge), at(edge, TARGET)), reachOf(skeleton) * 0.025F, 0.1F);
}

BOOST_AUTO_TEST_CASE(a_target_on_a_long_chains_start_gives_a_finite_pose) {
    for (const float bend : { 0.0F, 0.3F }) {
        const Skeleton skeleton = towards(tail(5, bend), ASIDE, 0.0F);
        ChainIk::Settings settings = reachingWith(skeleton);
        checkFinite(solved(skeleton, settings));
        checkReaches(skeleton, settings);
        settings.pole = POLE;
        checkFinite(solved(skeleton, settings));
    }
    const Skeleton skeleton = towards(tail(5, 0.3F), ASIDE, 0.5F);
    ChainIk::Settings settings = reachingWith(skeleton);
    settings.softness = std::numeric_limits<float>::quiet_NaN();
    checkFinite(solved(skeleton, settings));
}

BOOST_AUTO_TEST_CASE(a_long_chains_settings_are_the_constraints_values) {
    ChainIk::Settings settings = reachingWith(tail(3, 0.0F));
    settings.pole = POLE;
    settings.weight = 0.25F;
    settings.softness = 0.5F;
    const ChainIk made(settings);
    const std::vector<std::uint16_t> reads{ TARGET, POLE };
    BOOST_CHECK(made.constraint().reads == reads);
    BOOST_CHECK(made.constraint().writes == settings.joints);
    BOOST_CHECK_EQUAL(made.constraint().name, "tail");
    BOOST_CHECK_EQUAL(made.constraint().rest().weight(), 0.25F);
    BOOST_CHECK_EQUAL(made.constraint().numbers[ChainIk::SOFTNESS], 0.5F);
    BOOST_CHECK(made.constraint().rest().on());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
