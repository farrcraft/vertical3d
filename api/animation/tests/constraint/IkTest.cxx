/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Ik.h>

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

using v3d::animation::Pose;
using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::constraint::Ik;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t THIGH = 1;
constexpr std::uint16_t SHIN = 2;
constexpr std::uint16_t FOOT = 3;
constexpr std::uint16_t TARGET = 4;
constexpr std::uint16_t POLE = 5;

/**
 * How far the straight leg reaches.
 **/
constexpr float REACH = 3.5F;

/**
 * A leg hanging from a turned and scaled body, its knee bent a little forwards along z, with a foot
 * at the tip of the shin. A target and a pole stand apart from it.
 **/
Skeleton leg() {
    Skeleton made;
    made.joints.resize(6);
    made.joints[BODY].translation = glm::vec3(1.0F, 5.0F, -2.0F);
    made.joints[BODY].rotation = glm::angleAxis(0.6F, glm::normalize(glm::vec3(1.0F, 2.0F, -1.0F)));
    made.joints[BODY].scale = glm::vec3(0.5F);
    made.joints[THIGH].parent = BODY;
    made.joints[THIGH].rotation = glm::angleAxis(-0.2F, glm::vec3(1.0F, 0.0F, 0.0F));
    made.joints[SHIN].parent = THIGH;
    made.joints[SHIN].translation = glm::vec3(0.0F, -4.0F, 0.0F);
    made.joints[SHIN].rotation = glm::angleAxis(0.4F, glm::vec3(1.0F, 0.0F, 0.0F));
    made.joints[FOOT].parent = SHIN;
    made.joints[FOOT].translation = glm::vec3(0.0F, -3.0F, 0.0F);
    made.joints[TARGET].translation = glm::vec3(2.0F, 3.0F, -1.0F);
    made.joints[POLE].translation = glm::vec3(1.0F, 4.0F, 9.0F);
    return made;
}

Ik::Settings bending() {
    return { .name = "leg", .first = THIGH, .second = SHIN, .target = TARGET, .tip = glm::vec3(0.0F, -3.0F, 0.0F) };
}

Ik::Settings aiming() {
    return { .name = "aim", .first = SHIN, .target = TARGET, .tip = glm::vec3(0.0F, -3.0F, 0.0F) };
}

Solved solved(Skeleton skeleton, const Ik::Settings& settings) {
    skeleton.constraints = { boost::make_shared<Ik>(settings) };
    Solved out;
    v3d::animation::solve(skeleton, v3d::animation::rest(skeleton), &out);
    return out;
}

Solved unsolved(const Skeleton& skeleton) {
    Solved out;
    v3d::animation::solve(skeleton, v3d::animation::rest(skeleton), &out);
    return out;
}

glm::vec3 at(const Solved& pose, std::size_t joint) {
    return glm::vec3(pose.world(joint)[3]);
}

/**
 * The knee's distance from the line between the hip and the foot, as a direction.
 **/
glm::vec3 bulge(const Solved& pose) {
    const glm::vec3 line = glm::normalize(at(pose, FOOT) - at(pose, THIGH));
    const glm::vec3 knee = at(pose, SHIN) - at(pose, THIGH);
    return knee - (line * glm::dot(line, knee));
}

/**
 * The leg with its target a distance from its hip, along one line.
 **/
Skeleton reaching(float distance) {
    Skeleton skeleton = leg();
    skeleton.joints[TARGET].translation = at(unsolved(skeleton), THIGH) + (glm::normalize(glm::vec3(1.0F, -2.0F, 0.5F)) * distance);
    return skeleton;
}

/**
 * The angle between the thigh and the shin, 0 when the leg is straight.
 **/
float kneeOf(const Solved& pose) {
    const glm::vec3 upper = at(pose, SHIN) - at(pose, THIGH);
    const glm::vec3 lower = at(pose, FOOT) - at(pose, SHIN);
    return std::atan2(glm::length(glm::cross(upper, lower)), glm::dot(upper, lower));
}

void checkNear(const glm::vec3& actual, const glm::vec3& expected) {
    BOOST_CHECK_SMALL(actual.x - expected.x, 1e-4F);
    BOOST_CHECK_SMALL(actual.y - expected.y, 1e-4F);
    BOOST_CHECK_SMALL(actual.z - expected.z, 1e-4F);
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

BOOST_AUTO_TEST_SUITE(constraint_ik_suite)

BOOST_AUTO_TEST_CASE(a_joint_points_its_tip_at_a_target) {
    const Solved pose = solved(leg(), aiming());
    const Solved before = unsolved(leg());
    checkNear(at(pose, SHIN), at(before, SHIN));
    checkNear(glm::normalize(at(pose, FOOT) - at(pose, SHIN)), glm::normalize(at(pose, TARGET) - at(pose, SHIN)));
    // it neither grows nor shrinks unless it may
    checkRigid(pose, before, SHIN);
}

BOOST_AUTO_TEST_CASE(a_joint_turns_half_way_at_half_weight) {
    Ik::Settings settings = aiming();
    const Solved before = unsolved(leg());
    const Solved whole = solved(leg(), settings);
    settings.weight = 0.5F;
    const Solved half = solved(leg(), settings);
    const glm::vec3 middle = glm::normalize(at(before, FOOT) - at(before, SHIN)) + glm::normalize(at(whole, FOOT) - at(whole, SHIN));
    checkNear(glm::normalize(at(half, FOOT) - at(half, SHIN)), glm::normalize(middle));
}

BOOST_AUTO_TEST_CASE(a_joint_turns_to_a_target_behind_it) {
    Skeleton skeleton = leg();
    const Solved before = unsolved(skeleton);
    skeleton.joints[TARGET].translation = at(before, SHIN) - ((at(before, FOOT) - at(before, SHIN)) * 2.0F);
    const Solved pose = solved(skeleton, aiming());
    checkNear(at(pose, FOOT) - at(pose, SHIN), at(before, SHIN) - at(before, FOOT));
}

BOOST_AUTO_TEST_CASE(a_joint_turns_to_a_target_almost_behind_it) {
    Skeleton skeleton = leg();
    const Solved before = unsolved(skeleton);
    const glm::vec3 length = at(before, FOOT) - at(before, SHIN);
    for (const float aside : { 1e-7F, 3e-7F, 1e-6F, 3e-6F, 1e-5F, 1e-4F }) {
        for (const glm::vec3& direction : { glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F), glm::vec3(0.0F, 0.0F, 1.0F) }) {
            BOOST_TEST_CONTEXT("aside by " << aside) {
                skeleton.joints[TARGET].translation = at(before, SHIN) - length + (direction * aside);
                const Solved pose = solved(skeleton, aiming());
                checkNear(glm::normalize(at(pose, FOOT) - at(pose, SHIN)), glm::normalize(at(pose, TARGET) - at(pose, SHIN)));
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_joints_side_faces_its_pole_as_it_aims) {
    Ik::Settings settings = aiming();
    settings.side = glm::vec3(0.3F, 0.5F, 1.0F);
    const Solved without = solved(leg(), settings);
    settings.pole = POLE;
    for (const bool stretch : { false, true }) {
        BOOST_TEST_CONTEXT("stretch " << stretch) {
            settings.stretch = stretch;
            const Solved pose = solved(leg(), settings);
            const glm::vec3 line = glm::normalize(at(pose, TARGET) - at(pose, SHIN));
            checkNear(glm::normalize(at(pose, FOOT) - at(pose, SHIN)), line);
            // both seen square to the line to the target
            const glm::vec3 side = glm::mat3(pose.world(SHIN)) * *settings.side;
            const glm::vec3 pole = at(pose, POLE) - at(pose, SHIN);
            checkNear(glm::normalize(side - (line * glm::dot(line, side))), glm::normalize(pole - (line * glm::dot(line, pole))));
            BOOST_CHECK_GT(glm::distance(glm::vec3(pose.world(SHIN)[0]), glm::vec3(without.world(SHIN)[0])), 0.01F);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_joint_aims_as_before_without_a_side_that_can_face_its_pole) {
    Ik::Settings settings = aiming();
    const Solved without = solved(leg(), settings);
    // a pole alone is not used
    settings.pole = POLE;
    BOOST_CHECK(solved(leg(), settings).worlds() == without.worlds());
    // a side that runs along the joint faces nothing
    settings.side = settings.tip;
    BOOST_CHECK(solved(leg(), settings).worlds() == without.worlds());
}

BOOST_AUTO_TEST_CASE(a_joint_stretches_to_a_far_target) {
    Skeleton skeleton = leg();
    skeleton.joints[TARGET].translation = glm::vec3(20.0F, 3.0F, -1.0F);
    Ik::Settings settings = aiming();
    settings.compress = true;
    checkRigid(solved(skeleton, settings), unsolved(skeleton), SHIN);
    settings.stretch = true;
    const Solved pose = solved(skeleton, settings);
    checkNear(at(pose, FOOT), at(pose, TARGET));
    BOOST_CHECK_CLOSE(glm::length(pose.world(SHIN)[0]), 0.5F, 1e-2F);
    BOOST_CHECK_CLOSE(glm::length(pose.world(SHIN)[2]), 0.5F, 1e-2F);

    settings.uniform = true;
    const Solved wide = solved(skeleton, settings);
    checkNear(at(wide, FOOT), at(wide, TARGET));
    BOOST_CHECK_CLOSE(glm::length(wide.world(SHIN)[0]), glm::length(wide.world(SHIN)[1]), 1e-2F);

    // half the weight gives half the growth
    settings.weight = 0.5F;
    const float grown = glm::length(wide.world(SHIN)[0]);
    BOOST_CHECK_CLOSE(glm::length(solved(skeleton, settings).world(SHIN)[0]), (grown + 0.5F) * 0.5F, 1e-2F);
}

BOOST_AUTO_TEST_CASE(a_joint_compresses_to_a_near_target) {
    Skeleton skeleton = leg();
    skeleton.joints[TARGET].translation = at(unsolved(skeleton), SHIN) + glm::vec3(0.3F, 0.2F, 0.1F);
    Ik::Settings settings = aiming();
    settings.stretch = true;
    checkRigid(solved(skeleton, settings), unsolved(skeleton), SHIN);
    settings.compress = true;
    const Solved pose = solved(skeleton, settings);
    checkNear(at(pose, FOOT), at(pose, TARGET));
}

BOOST_AUTO_TEST_CASE(a_chain_puts_its_tip_on_a_target) {
    for (const float distance : { 0.6F, 1.0F, 2.0F, 3.0F, 3.4F, 3.499F }) {
        for (const bool poled : { false, true }) {
            for (const bool bend : { false, true }) {
                BOOST_TEST_CONTEXT("distance " << distance << ", pole " << poled << ", bend " << bend) {
                    Ik::Settings settings = bending();
                    settings.bend = bend;
                    if (poled) {
                        settings.pole = POLE;
                    }
                    const Skeleton skeleton = reaching(distance);
                    const Solved pose = solved(skeleton, settings);
                    checkNear(at(pose, FOOT), at(pose, TARGET));
                    checkNear(at(pose, THIGH), at(unsolved(skeleton), THIGH));
                    checkRigid(pose, unsolved(skeleton), THIGH);
                    checkRigid(pose, unsolved(skeleton), SHIN);
                }
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_chain_is_straight_towards_a_target_out_of_reach) {
    for (const bool poled : { false, true }) {
        Ik::Settings settings = bending();
        if (poled) {
            settings.pole = POLE;
        }
        const Solved pose = solved(reaching(10.0F), settings);
        const glm::vec3 direction = glm::normalize(at(pose, TARGET) - at(pose, THIGH));
        checkNear(at(pose, SHIN), at(pose, THIGH) + (direction * 2.0F));
        checkNear(at(pose, FOOT), at(pose, THIGH) + (direction * REACH));
    }
}

BOOST_AUTO_TEST_CASE(a_chain_folds_towards_a_target_too_near) {
    const Solved pose = solved(reaching(0.1F), bending());
    const glm::vec3 direction = glm::normalize(at(pose, TARGET) - at(pose, THIGH));
    checkNear(at(pose, SHIN), at(pose, THIGH) + (direction * 2.0F));
    checkNear(at(pose, FOOT), at(pose, THIGH) + (direction * 0.5F));
}

BOOST_AUTO_TEST_CASE(a_chain_bends_in_the_plane_it_stands_in) {
    // the target stands in the leg's own plane
    Skeleton skeleton = leg();
    const Solved before = unsolved(skeleton);
    skeleton.joints[TARGET].translation = at(before, THIGH) + ((at(before, FOOT) - at(before, THIGH)) * 0.7F);
    const Solved pose = solved(skeleton, bending());
    checkNear(at(pose, FOOT), at(pose, TARGET));
    checkNear(glm::normalize(bulge(pose)), glm::normalize(bulge(before)));

    Ik::Settings settings = bending();
    settings.bend = false;
    const Solved flipped = solved(skeleton, settings);
    checkNear(at(flipped, FOOT), at(pose, FOOT));
    checkNear(bulge(flipped), -bulge(pose));
}

BOOST_AUTO_TEST_CASE(a_chain_bends_towards_its_pole) {
    Skeleton skeleton = reaching(2.5F);
    Ik::Settings settings = bending();
    settings.pole = POLE;
    const glm::vec3 hip = at(unsolved(skeleton), THIGH);
    const glm::vec3 line = glm::normalize(skeleton.joints[TARGET].translation - hip);
    for (const float side : { 1.0F, -1.0F }) {
        BOOST_TEST_CONTEXT("side " << side) {
            const glm::vec3 across = glm::normalize(glm::cross(line, glm::vec3(1.0F, 0.0F, 0.0F))) * side;
            // where the pole stands along the line does not matter
            skeleton.joints[POLE].translation = hip + (line * 4.0F) + (across * 3.0F);
            settings.bend = true;
            checkNear(glm::normalize(bulge(solved(skeleton, settings))), across);
            settings.bend = false;
            checkNear(glm::normalize(bulge(solved(skeleton, settings))), -across);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_pole_in_line_with_the_target_is_not_used) {
    Skeleton skeleton = reaching(2.5F);
    const glm::vec3 hip = at(unsolved(skeleton), THIGH);
    skeleton.joints[POLE].translation = hip + ((skeleton.joints[TARGET].translation - hip) * 3.0F);
    Ik::Settings settings = bending();
    const Solved without = solved(skeleton, settings);
    settings.pole = POLE;
    checkNear(at(solved(skeleton, settings), SHIN), at(without, SHIN));
}

BOOST_AUTO_TEST_CASE(a_straight_chain_bends_the_same_way_however_its_body_turns) {
    Skeleton skeleton = leg();
    skeleton.joints[SHIN].rotation = glm::identity<glm::quat>();
    std::vector<glm::vec3> knees;
    for (const float angle : { 0.0F, 0.9F, 2.5F }) {
        skeleton.joints[BODY].rotation = glm::angleAxis(angle, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F)));
        const Solved before = unsolved(skeleton);
        skeleton.joints[TARGET].translation = at(before, THIGH) + ((at(before, FOOT) - at(before, THIGH)) * 0.6F);
        const Solved pose = solved(skeleton, bending());
        checkNear(at(pose, FOOT), at(pose, TARGET));
        knees.push_back(glm::inverse(skeleton.joints[BODY].rotation) * bulge(pose));
    }
    BOOST_CHECK_GT(glm::length(knees[0]), 0.5F);
    checkNear(knees[1], knees[0]);
    checkNear(knees[2], knees[0]);
}

BOOST_AUTO_TEST_CASE(softness_slows_a_chain_as_it_straightens) {
    constexpr float STEP = 0.01F;
    const auto steepest = [](float softness) {
        Ik::Settings settings = bending();
        settings.softness = softness;
        float most = 0.0F;
        float last = kneeOf(solved(reaching(2.0F), settings));
        for (int step = 1; step <= 200; step++) {
            const float knee = kneeOf(solved(reaching(2.0F + (static_cast<float>(step) * STEP)), settings));
            BOOST_CHECK_LE(knee, last + 1e-3F);
            most = std::fmax(most, last - knee);
            last = knee;
        }
        BOOST_CHECK_SMALL(last, 1e-3F);
        return most;
    };
    // a hard limit snaps the last of the bend straight in one step
    BOOST_CHECK_GT(steepest(0.0F), 0.1F);
    BOOST_CHECK_LT(steepest(0.1F), 0.04F);
}

BOOST_AUTO_TEST_CASE(softness_leaves_a_near_target_alone) {
    Ik::Settings settings = bending();
    settings.softness = 0.1F;
    const Solved near = solved(reaching(REACH * 0.89F), settings);
    checkNear(at(near, FOOT), at(near, TARGET));
    // at the full reach the tip falls short by a quarter of the softness
    const Solved edge = solved(reaching(REACH), settings);
    BOOST_CHECK_CLOSE(glm::distance(at(edge, FOOT), at(edge, TARGET)), REACH * 0.025F, 0.1F);
}

BOOST_AUTO_TEST_CASE(a_chain_at_half_weight_stands_between) {
    for (const bool poled : { false, true }) {
        BOOST_TEST_CONTEXT("pole " << poled) {
            Ik::Settings settings = bending();
            if (poled) {
                settings.pole = POLE;
            }
            const Skeleton skeleton = reaching(2.0F);
            const Solved before = unsolved(skeleton);
            const Solved whole = solved(skeleton, settings);
            settings.weight = 0.5F;
            const Solved half = solved(skeleton, settings);
            // each joint is half way through its turn relative to its parent
            for (const std::size_t joint : { std::size_t{ THIGH }, std::size_t{ SHIN } }) {
                const glm::quat middle = glm::slerp(before.local(joint).rotation, whole.local(joint).rotation, 0.5F);
                BOOST_CHECK_SMALL(std::abs(glm::dot(half.local(joint).rotation, middle)) - 1.0F, 1e-5F);
                checkNear(half.local(joint).translation, before.local(joint).translation);
            }
            BOOST_CHECK_CLOSE(kneeOf(half), (kneeOf(before) + kneeOf(whole)) * 0.5F, 0.1F);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_chain_under_an_uneven_scale_keeps_its_shape) {
    Skeleton skeleton = leg();
    skeleton.joints[BODY].scale = glm::vec3(0.5F, 1.5F, 0.8F);
    const Solved before = unsolved(skeleton);
    skeleton.joints[TARGET].translation = at(before, THIGH) + glm::vec3(2.0F, -3.0F, 1.0F);
    const Solved pose = solved(skeleton, bending());
    checkNear(at(pose, FOOT), at(pose, TARGET));
    checkRigid(pose, before, SHIN);
}

BOOST_AUTO_TEST_CASE(a_chain_that_cannot_bend_is_left_alone) {
    Ik::Settings settings = bending();
    settings.tip = glm::vec3(0.0F);
    BOOST_CHECK(solved(leg(), settings).worlds() == unsolved(leg()).worlds());
    settings.second.reset();
    BOOST_CHECK(solved(leg(), settings).worlds() == unsolved(leg()).worlds());
    Skeleton skeleton = leg();
    skeleton.joints[SHIN].translation = glm::vec3(0.0F);
    BOOST_CHECK(solved(skeleton, bending()).worlds() == unsolved(skeleton).worlds());
}

BOOST_AUTO_TEST_CASE(a_target_on_the_joint_gives_a_finite_pose) {
    Skeleton skeleton = reaching(0.0F);
    checkFinite(solved(skeleton, bending()));
    Ik::Settings settings = bending();
    settings.pole = POLE;
    checkFinite(solved(skeleton, settings));
    skeleton.joints[SHIN].translation = glm::vec3(0.0F, -3.0F, 0.0F);
    const Solved folded = solved(skeleton, bending());
    checkFinite(folded);
    checkNear(at(folded, FOOT), at(folded, THIGH));
    skeleton.joints[TARGET].translation = at(unsolved(skeleton), SHIN);
    settings = aiming();
    settings.compress = true;
    checkFinite(solved(skeleton, settings));
    settings = bending();
    settings.softness = std::numeric_limits<float>::quiet_NaN();
    checkFinite(solved(leg(), settings));
}

BOOST_AUTO_TEST_CASE(the_settings_are_the_constraints_values) {
    Ik::Settings settings = bending();
    settings.pole = POLE;
    settings.weight = 0.25F;
    settings.softness = 0.5F;
    settings.stretch = true;
    const Ik made(settings);
    const std::vector<std::uint16_t> reads{ TARGET, POLE };
    const std::vector<std::uint16_t> writes{ THIGH, SHIN };
    BOOST_CHECK(made.constraint().reads == reads);
    BOOST_CHECK(made.constraint().writes == writes);
    BOOST_CHECK_EQUAL(made.constraint().name, "leg");
    BOOST_CHECK_EQUAL(made.constraint().rest().weight(), 0.25F);
    BOOST_CHECK_EQUAL(made.constraint().numbers[Ik::SOFTNESS], 0.5F);
    BOOST_CHECK(made.constraint().rest().on());
    BOOST_CHECK(made.constraint().switches[Ik::BEND]);
    BOOST_CHECK(!made.constraint().switches[Ik::COMPRESS]);
    BOOST_CHECK(made.constraint().switches[Ik::STRETCH]);
    BOOST_CHECK(!made.constraint().switches[Ik::UNIFORM]);
    BOOST_CHECK_EQUAL(made.settings().tip.y, -3.0F);
}

BOOST_AUTO_TEST_CASE(a_poses_values_steer_a_chain) {
    Skeleton skeleton = reaching(2.0F);
    Ik::Settings settings = bending();
    skeleton.constraints = { boost::make_shared<Ik>(settings) };
    Pose pose = v3d::animation::rest(skeleton);
    pose.constraints[0].switches[Ik::BEND] = false;
    Solved out;
    v3d::animation::solve(skeleton, pose, &out);
    settings.bend = false;
    checkNear(at(out, SHIN), at(solved(skeleton, settings), SHIN));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
