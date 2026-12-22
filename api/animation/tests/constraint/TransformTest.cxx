/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Space.h>
#include <api/animation/constraint/Transform.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

using v3d::animation::Pose;
using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::constraint::Space;
using v3d::animation::constraint::Transform;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t HAND = 1;
constexpr std::uint16_t STAND = 2;
constexpr std::uint16_t TARGET = 3;

/**
 * A hand on a turned and scaled body, and a target on a stand that is turned and scaled otherwise.
 **/
Skeleton figure() {
    Skeleton made;
    made.joints.resize(4);
    made.joints[BODY].translation = glm::vec3(1.0F, 5.0F, -2.0F);
    made.joints[BODY].rotation = glm::angleAxis(0.6F, glm::normalize(glm::vec3(1.0F, 2.0F, -1.0F)));
    made.joints[BODY].scale = glm::vec3(0.5F);
    made.joints[HAND].parent = BODY;
    made.joints[HAND].translation = glm::vec3(0.0F, 2.0F, 1.0F);
    made.joints[HAND].rotation = glm::angleAxis(-0.3F, glm::vec3(1.0F, 0.0F, 0.0F));
    made.joints[STAND].translation = glm::vec3(-3.0F, 0.0F, 1.0F);
    made.joints[STAND].rotation = glm::angleAxis(-0.4F, glm::vec3(0.0F, 1.0F, 0.0F));
    made.joints[STAND].scale = glm::vec3(3.0F);
    made.joints[TARGET].parent = STAND;
    made.joints[TARGET].translation = glm::vec3(1.0F, 1.0F, 0.0F);
    made.joints[TARGET].rotation = glm::angleAxis(0.9F, glm::normalize(glm::vec3(1.0F, 3.0F, -2.0F)));
    made.joints[TARGET].scale = glm::vec3(1.0F, 2.0F, 0.5F);
    return made;
}

Transform::Settings following() {
    return { .name = "follow", .joints = { HAND }, .target = TARGET };
}

Transform::Settings turning() {
    Transform::Settings settings = following();
    settings.translation = glm::vec3(0.0F);
    settings.scale = glm::vec3(0.0F);
    return settings;
}

Solved unsolved(const Skeleton& skeleton) {
    Solved out;
    v3d::animation::solve(skeleton, v3d::animation::rest(skeleton), &out);
    return out;
}

Solved solved(Skeleton skeleton, const Transform::Settings& settings) {
    skeleton.constraints = { boost::make_shared<Transform>(settings) };
    return unsolved(skeleton);
}

glm::quat turnOf(const Solved& pose, std::uint16_t joint) {
    return Transform::placeOf(pose, joint, Space::World).rotation;
}

/**
 * The angle between two turns.
 **/
float apart(const glm::quat& from, const glm::quat& to) {
    const glm::quat turn = glm::conjugate(from) * to;
    return 2.0F * std::atan2(glm::length(glm::vec3(turn.x, turn.y, turn.z)), std::abs(turn.w));
}

void checkNear(const glm::vec3& actual, const glm::vec3& expected) {
    BOOST_CHECK_SMALL(glm::distance(actual, expected), 1e-4F);
}

void checkNear(const glm::mat4& actual, const glm::mat4& expected) {
    for (glm::length_t column = 0; column < 4; column++) {
        BOOST_CHECK_SMALL(glm::distance(actual[column], expected[column]), 1e-4F);
    }
}

BOOST_AUTO_TEST_SUITE(constraint_transform_suite)

BOOST_AUTO_TEST_CASE(a_joint_takes_its_targets_place) {
    const Solved pose = solved(figure(), following());
    checkNear(pose.world(HAND), pose.world(TARGET));
    checkNear(pose.world(TARGET), unsolved(figure()).world(TARGET));
}

BOOST_AUTO_TEST_CASE(a_joint_matches_a_turn_by_its_weight) {
    const Solved before = unsolved(figure());
    const float whole = apart(turnOf(before, HAND), turnOf(before, TARGET));
    BOOST_CHECK_GT(whole, 0.4F);
    Transform::Settings settings = turning();
    BOOST_CHECK_SMALL(apart(turnOf(solved(figure(), settings), HAND), turnOf(before, TARGET)), 1e-3F);
    settings.rotation = 0.5F;
    const Solved half = solved(figure(), settings);
    BOOST_CHECK_CLOSE(apart(turnOf(half, HAND), turnOf(before, TARGET)), whole * 0.5F, 0.1F);
    BOOST_CHECK_CLOSE(apart(turnOf(half, HAND), turnOf(before, HAND)), whole * 0.5F, 0.1F);

    // the constraint's own weight multiplies the rotation's
    settings.weight = 0.5F;
    BOOST_CHECK_CLOSE(apart(turnOf(solved(figure(), settings), HAND), turnOf(before, HAND)), whole * 0.25F, 0.1F);
}

BOOST_AUTO_TEST_CASE(each_channel_is_weighed_alone) {
    const Solved before = unsolved(figure());
    const Pose::Joint own = Transform::placeOf(before, HAND, Space::World);
    const Pose::Joint wanted = Transform::placeOf(before, TARGET, Space::World);

    const Pose::Joint turned = Transform::placeOf(solved(figure(), turning()), HAND, Space::World);
    checkNear(turned.translation, own.translation);
    checkNear(turned.scale, own.scale);

    Transform::Settings settings = following();
    settings.rotation = 0.0F;
    settings.translation = glm::vec3(0.0F, 1.0F, 0.5F);
    settings.scale = glm::vec3(0.5F, 0.0F, 1.0F);
    const Pose::Joint moved = Transform::placeOf(solved(figure(), settings), HAND, Space::World);
    BOOST_CHECK_SMALL(apart(moved.rotation, own.rotation), 1e-3F);
    checkNear(moved.translation,
        glm::vec3(own.translation.x, wanted.translation.y, (own.translation.z + wanted.translation.z) * 0.5F));
    checkNear(moved.scale, glm::vec3((own.scale.x + wanted.scale.x) * 0.5F, own.scale.y, wanted.scale.z));
}

BOOST_AUTO_TEST_CASE(a_joint_keeps_its_shear_as_it_turns) {
    Skeleton made = figure();
    made.joints[BODY].scale = glm::vec3(0.5F, 1.5F, 1.0F);
    const glm::mat4 was = unsolved(made).world(HAND);
    const glm::mat4 now = solved(made, turning()).world(HAND);
    BOOST_CHECK_GT(std::abs(glm::dot(was[1], was[2])), 0.1F);
    for (glm::length_t one = 0; one < 3; one++) {
        for (glm::length_t other = 0; other < 3; other++) {
            BOOST_CHECK_SMALL(glm::dot(now[one], now[other]) - glm::dot(was[one], was[other]), 1e-4F);
        }
    }
}

BOOST_AUTO_TEST_CASE(an_offset_holds_as_the_target_moves) {
    Transform::Settings settings = following();
    settings.offset = { .translation = glm::vec3(0.5F, -1.0F, 2.0F),
        .rotation = glm::angleAxis(0.7F, glm::vec3(0.0F, 0.0F, 1.0F)),
        .scale = glm::vec3(2.0F) };
    Skeleton made = figure();
    made.joints[TARGET].scale = glm::vec3(1.5F);
    const Solved first = solved(made, settings);
    const glm::mat4 held = glm::inverse(first.world(TARGET)) * first.world(HAND);
    checkNear(glm::vec3(held[3]), settings.offset.translation);
    made.joints[TARGET].translation = glm::vec3(-4.0F, 2.0F, 7.0F);
    made.joints[TARGET].rotation = glm::angleAxis(2.0F, glm::vec3(1.0F, 0.0F, 0.0F));
    const Solved second = solved(made, settings);
    checkNear(glm::inverse(second.world(TARGET)) * second.world(HAND), held);

    // and when the target is mirrored, on any axis
    for (glm::length_t axis = 0; axis < 3; axis++) {
        BOOST_TEST_CONTEXT("axis " << axis) {
            Skeleton mirrored = made;
            mirrored.joints[TARGET].scale[axis] = -1.5F;
            const Solved third = solved(mirrored, settings);
            checkNear(glm::inverse(third.world(TARGET)) * third.world(HAND), held);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_joint_adds_its_targets_change) {
    for (const Space space : { Space::World, Space::Local }) {
        BOOST_TEST_CONTEXT("space " << static_cast<int>(space)) {
            Skeleton made = figure();
            const Solved before = unsolved(made);
            Transform::Settings settings = following();
            settings.from = space;
            settings.to = space;
            settings.add = true;
            settings.rest = Transform::placeOf(before, TARGET, space);
            // a target at rest adds nothing
            checkNear(solved(made, settings).world(HAND), before.world(HAND));

            const glm::quat turn = glm::angleAxis(0.8F, glm::vec3(0.0F, 0.0F, 1.0F));
            made.joints[STAND] = {};
            const Pose::Joint rest = Transform::placeOf(unsolved(made), TARGET, space);
            settings.rest = rest;
            made.joints[TARGET].translation += glm::vec3(1.0F, 0.0F, -2.0F);
            made.joints[TARGET].rotation = turn * made.joints[TARGET].rotation;
            made.joints[TARGET].scale *= 3.0F;
            const Pose::Joint own = Transform::placeOf(before, HAND, space);
            const Pose::Joint whole = Transform::placeOf(solved(made, settings), HAND, space);
            checkNear(whole.translation, own.translation + glm::vec3(1.0F, 0.0F, -2.0F));
            BOOST_CHECK_SMALL(apart(whole.rotation, turn * own.rotation), 1e-3F);
            checkNear(whole.scale, own.scale * 3.0F);

            settings.weight = 0.5F;
            const Pose::Joint half = Transform::placeOf(solved(made, settings), HAND, space);
            checkNear(half.translation, own.translation + glm::vec3(0.5F, 0.0F, -1.0F));
            BOOST_CHECK_CLOSE(apart(half.rotation, own.rotation), 0.4F, 0.1F);
            checkNear(half.scale, own.scale * 2.0F);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_joint_follows_relative_to_its_parent) {
    Transform::Settings settings = following();
    settings.from = Space::Local;
    settings.to = Space::Local;
    const Solved pose = solved(figure(), settings);
    checkNear(pose.local(HAND).translation, pose.local(TARGET).translation);
    BOOST_CHECK_SMALL(apart(pose.local(HAND).rotation, pose.local(TARGET).rotation), 1e-3F);
    checkNear(pose.local(HAND).scale, pose.local(TARGET).scale);

    settings.from = Space::World;
    checkNear(solved(figure(), settings).local(HAND).translation, glm::vec3(pose.world(TARGET)[3]));
}

BOOST_AUTO_TEST_CASE(every_joint_follows_one_place) {
    Transform::Settings settings = following();
    settings.joints = { BODY, HAND };
    Skeleton made = figure();
    // an even scale, as an uneven one on the body would shear the hand below it
    made.joints[TARGET].scale = glm::vec3(1.5F);
    const Solved pose = solved(made, settings);
    checkNear(pose.world(BODY), pose.world(TARGET));
    checkNear(pose.world(HAND), pose.world(TARGET));
    BOOST_CHECK(Transform(settings).constraint().writes == settings.joints);
}

BOOST_AUTO_TEST_CASE(a_joint_with_no_size_grows_the_way_its_parent_turns) {
    Skeleton made = figure();
    Transform::Settings settings = following();
    settings.translation = glm::vec3(0.0F);
    settings.rotation = 0.0F;
    settings.scale = glm::vec3(1.0F);
    const Solved expected = solved(made, settings);
    made.joints[HAND].scale = glm::vec3(0.0F);
    checkNear(solved(made, settings).world(HAND), expected.world(HAND));
}

BOOST_AUTO_TEST_CASE(an_offset_that_is_not_finite_is_no_offset) {
    Transform::Settings settings = following();
    const float bad = std::numeric_limits<float>::quiet_NaN();
    settings.offset = { .translation = glm::vec3(bad), .rotation = glm::quat(0.0F, 0.0F, 0.0F, 0.0F), .scale = glm::vec3(bad) };
    const Solved pose = solved(figure(), settings);
    checkNear(pose.world(HAND), pose.world(TARGET));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
