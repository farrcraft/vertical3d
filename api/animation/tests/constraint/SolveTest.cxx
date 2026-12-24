/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <tuple>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include "Follow.h"

using v3d::animation::Pose;
using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::constraint::Follow;

namespace {

constexpr std::uint16_t HIP = 0;
constexpr std::uint16_t KNEE = 1;
constexpr std::uint16_t FOOT = 2;
constexpr std::uint16_t BALL = 3;

/**
 * A leg of three joints, turned and scaled, and a ball apart from it.
 **/
Skeleton leg() {
    Skeleton made;
    made.joints.resize(4);
    made.root = glm::scale(glm::mat4(1.0F), glm::vec3(2.0F));
    made.joints[HIP].translation = glm::vec3(1.0F, 4.0F, 0.0F);
    made.joints[HIP].rotation = glm::angleAxis(0.4F, glm::vec3(0.0F, 0.0F, 1.0F));
    made.joints[KNEE].parent = HIP;
    made.joints[KNEE].translation = glm::vec3(0.0F, -2.0F, 0.5F);
    made.joints[KNEE].rotation = glm::angleAxis(-0.7F, glm::normalize(glm::vec3(1.0F, 1.0F, 0.0F)));
    made.joints[KNEE].scale = glm::vec3(1.5F);
    made.joints[FOOT].parent = KNEE;
    made.joints[FOOT].translation = glm::vec3(0.0F, -1.0F, 0.0F);
    made.joints[FOOT].inverseBind = glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 2.0F, 3.0F));
    made.joints[BALL].translation = glm::vec3(5.0F, 6.0F, 7.0F);
    return made;
}

Solved solved(const Skeleton& skeleton, const Pose& pose) {
    Solved out;
    v3d::animation::solve(skeleton, pose, &out);
    return out;
}

glm::vec3 at(const Solved& pose, std::size_t joint) {
    return glm::vec3(pose.world(joint)[3]);
}

void checkNear(const glm::vec3& actual, const glm::vec3& expected) {
    BOOST_CHECK_SMALL(actual.x - expected.x, 1e-4F);
    BOOST_CHECK_SMALL(actual.y - expected.y, 1e-4F);
    BOOST_CHECK_SMALL(actual.z - expected.z, 1e-4F);
}

void checkNear(const glm::mat4& actual, const glm::mat4& expected) {
    for (glm::length_t column = 0; column < 4; column++) {
        checkNear(glm::vec3(actual[column]), glm::vec3(expected[column]));
    }
}

BOOST_AUTO_TEST_SUITE(constraint_solve_suite)

BOOST_AUTO_TEST_CASE(no_constraint_gives_the_same_palette) {
    const Skeleton skeleton = leg();
    Pose pose = v3d::animation::rest(skeleton);
    pose.joints[KNEE].translation.x = 3.0F;
    std::vector<glm::mat4> before;
    v3d::animation::palette(skeleton, pose, &before);
    std::vector<glm::mat4> after;
    v3d::animation::palette(skeleton, solved(skeleton, pose), &after);
    // to the bit, so that a figure with no constraint is drawn as before
    BOOST_CHECK(before == after);
    BOOST_CHECK_EQUAL(after.size(), 4U);
}

BOOST_AUTO_TEST_CASE(a_weight_of_nothing_changes_nothing) {
    Skeleton skeleton = leg();
    const Solved before = solved(skeleton, v3d::animation::rest(skeleton));
    skeleton.constraints = { Follow::make(FOOT, BALL, 0.0F) };
    BOOST_CHECK(solved(skeleton, v3d::animation::rest(skeleton)).worlds() == before.worlds());
}

BOOST_AUTO_TEST_CASE(a_weight_mixes_over_the_pose) {
    Skeleton skeleton = leg();
    const Solved before = solved(skeleton, v3d::animation::rest(skeleton));
    skeleton.constraints = { Follow::make(FOOT, BALL, 0.5F) };
    const Solved half = solved(skeleton, v3d::animation::rest(skeleton));
    checkNear(at(half, FOOT), (at(before, FOOT) + at(before, BALL)) * 0.5F);
}

BOOST_AUTO_TEST_CASE(a_constraint_turned_off_changes_nothing) {
    Skeleton skeleton = leg();
    skeleton.constraints = { Follow::make(FOOT, BALL) };
    Pose pose = v3d::animation::rest(skeleton);
    checkNear(at(solved(skeleton, pose), FOOT), at(solved(skeleton, pose), BALL));
    pose.constraints[0].switches[0] = false;
    BOOST_CHECK(solved(skeleton, pose).worlds() == solved(leg(), pose).worlds());
}

BOOST_AUTO_TEST_CASE(constraints_solve_in_the_order_listed) {
    Skeleton skeleton = leg();
    const glm::vec3 hip = at(solved(skeleton, v3d::animation::rest(skeleton)), HIP);
    const glm::vec3 ball = at(solved(skeleton, v3d::animation::rest(skeleton)), BALL);
    // the foot follows the ball, which follows the hip
    skeleton.constraints = { Follow::make(BALL, HIP), Follow::make(FOOT, BALL) };
    checkNear(at(solved(skeleton, v3d::animation::rest(skeleton)), FOOT), hip);
    skeleton.constraints = { Follow::make(FOOT, BALL), Follow::make(BALL, HIP) };
    checkNear(at(solved(skeleton, v3d::animation::rest(skeleton)), FOOT), ball);
}

BOOST_AUTO_TEST_CASE(a_later_constraint_mixes_over_an_earlier_one) {
    Skeleton skeleton = leg();
    const Solved before = solved(skeleton, v3d::animation::rest(skeleton));
    skeleton.constraints = { Follow::make(FOOT, BALL), Follow::make(FOOT, HIP, 0.25F) };
    checkNear(at(solved(skeleton, v3d::animation::rest(skeleton)), FOOT), glm::mix(at(before, BALL), at(before, HIP), 0.25F));
}

BOOST_AUTO_TEST_CASE(solving_again_gives_the_same_pose) {
    Skeleton skeleton = leg();
    skeleton.constraints = { Follow::make(FOOT, BALL, 0.5F) };
    const Pose pose = v3d::animation::rest(skeleton);
    Solved out;
    v3d::animation::solve(skeleton, pose, &out);
    const std::vector<glm::mat4> once = out.worlds();
    v3d::animation::solve(skeleton, pose, &out);
    BOOST_CHECK(out.worlds() == once);
}

BOOST_AUTO_TEST_CASE(a_constraint_on_a_missing_joint_is_skipped) {
    Skeleton skeleton = leg();
    skeleton.constraints = { Follow::make(FOOT, 9), Follow::make(9, BALL) };
    const Pose pose = v3d::animation::rest(skeleton);
    BOOST_CHECK(solved(skeleton, pose).worlds() == solved(leg(), pose).worlds());
}

BOOST_AUTO_TEST_CASE(a_pose_without_values_solves_with_the_setup) {
    Skeleton skeleton = leg();
    skeleton.constraints = { Follow::make(FOOT, BALL) };
    Pose pose = v3d::animation::rest(skeleton);
    pose.constraints.clear();
    const Solved bare = solved(skeleton, pose);
    checkNear(at(bare, FOOT), at(bare, BALL));
    // values that do not match the constraint are not used
    pose.constraints.resize(1);
    const Solved wrong = solved(skeleton, pose);
    checkNear(at(wrong, FOOT), at(wrong, BALL));
}

BOOST_AUTO_TEST_CASE(a_placed_joint_carries_those_below_it) {
    const Skeleton skeleton = leg();
    Solved pose;
    pose.start(skeleton, v3d::animation::rest(skeleton));
    const glm::mat4 below = glm::inverse(pose.world(HIP)) * pose.world(FOOT);
    const glm::vec3 ball = at(pose, BALL);
    const glm::mat4 moved = glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 2.0F, 3.0F)) * pose.world(HIP);
    pose.place(HIP, moved);
    BOOST_CHECK(pose.world(HIP) == moved);
    checkNear(pose.world(FOOT), moved * below);
    checkNear(at(pose, BALL), ball);

    // placing it by what it is relative to its parent gives the same
    Solved again;
    again.start(skeleton, v3d::animation::rest(skeleton));
    again.place(HIP, pose.local(HIP));
    checkNear(again.world(FOOT), pose.world(FOOT));
}

BOOST_AUTO_TEST_CASE(a_place_in_the_world_gives_the_local_transform) {
    const Skeleton skeleton = leg();
    Solved pose;
    pose.start(skeleton, v3d::animation::rest(skeleton));
    // mirrored on x
    const Pose::Joint wanted{ glm::vec3(1.0F, -2.0F, 3.0F), glm::angleAxis(1.2F, glm::normalize(glm::vec3(1.0F, 2.0F, 3.0F))), glm::vec3(-2.0F, 3.0F, 0.5F) };
    pose.place(FOOT, wanted);
    const glm::mat4 world = pose.world(FOOT);
    pose.start(skeleton, v3d::animation::rest(skeleton));
    pose.place(FOOT, world);
    checkNear(pose.local(FOOT).translation, wanted.translation);
    checkNear(pose.local(FOOT).scale, wanted.scale);
    BOOST_CHECK_SMALL(std::abs(glm::dot(pose.local(FOOT).rotation, wanted.rotation)) - 1.0F, 1e-5F);
}

BOOST_AUTO_TEST_CASE(a_shear_is_kept_in_the_world) {
    const Skeleton skeleton = leg();
    Solved pose;
    pose.start(skeleton, v3d::animation::rest(skeleton));
    const glm::mat4 below = glm::inverse(pose.world(KNEE)) * pose.world(FOOT);
    glm::mat4 sheared(1.0F);
    sheared[1] = glm::vec4(0.8F, 1.0F, 0.0F, 0.0F);
    pose.place(KNEE, sheared);
    BOOST_CHECK(pose.world(KNEE) == sheared);
    // the joint above it moves, and it keeps its shear
    const glm::mat4 across = glm::translate(glm::mat4(1.0F), glm::vec3(5.0F, 0.0F, 0.0F));
    pose.place(HIP, across * pose.world(HIP));
    checkNear(pose.world(KNEE), across * sheared);
    checkNear(pose.world(FOOT), across * sheared * below);
}

BOOST_AUTO_TEST_CASE(a_joint_under_a_flat_parent_stands_where_it_is_put) {
    Skeleton skeleton = leg();
    skeleton.joints[HIP].scale = glm::vec3(0.0F);
    Solved pose;
    pose.start(skeleton, v3d::animation::rest(skeleton));
    const glm::mat4 there = glm::translate(glm::mat4(1.0F), glm::vec3(1.0F, 2.0F, 3.0F));
    pose.place(KNEE, there);
    BOOST_CHECK(pose.world(KNEE) == there);
    checkNear(pose.local(KNEE).translation, skeleton.joints[KNEE].translation);
}

BOOST_AUTO_TEST_CASE(a_solved_pose_of_another_skeleton_is_refused) {
    std::vector<glm::mat4> out;
    BOOST_CHECK_THROW(v3d::animation::palette(leg(), Solved(), &out), std::invalid_argument);
    BOOST_CHECK_THROW(std::ignore = Solved().world(0), std::out_of_range);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
