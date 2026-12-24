/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

using v3d::animation::Pose;

namespace {

/**
 * A turn about an axis.
 **/
glm::quat turn(float angle, const glm::vec3& axis) {
    return glm::angleAxis(angle, axis);
}

/**
 * Three joints standing a unit apart along +y, as a strip at rest.
 **/
Pose rested() {
    Pose pose;
    pose.joints.resize(3);
    pose.joints[1].translation = glm::vec3(0.0F, 1.0F, 0.0F);
    pose.joints[2].translation = glm::vec3(0.0F, 1.0F, 0.0F);
    return pose;
}

/**
 * The strip with every joint moved, turned and scaled, each differently.
 **/
Pose moved() {
    Pose pose = rested();
    for (std::size_t joint = 0; joint < pose.joints.size(); joint++) {
        const float step = static_cast<float>(joint + 1);
        pose.joints[joint].translation += glm::vec3(0.5F * step, -0.25F, step);
        pose.joints[joint].rotation = turn(0.3F * step, glm::normalize(glm::vec3(1.0F, step, 0.5F)));
        pose.joints[joint].scale = glm::vec3(1.0F + (0.5F * step), 2.0F, 0.5F);
    }
    return pose;
}

void checkNear(const glm::vec3& actual, const glm::vec3& expected) {
    BOOST_CHECK_SMALL(actual.x - expected.x, 1e-5F);
    BOOST_CHECK_SMALL(actual.y - expected.y, 1e-5F);
    BOOST_CHECK_SMALL(actual.z - expected.z, 1e-5F);
}

/**
 * Two rotations are near when they turn a vector alike, whichever sign each quaternion has.
 **/
void checkNear(const glm::quat& actual, const glm::quat& expected) {
    BOOST_CHECK_SMALL(1.0F - std::abs(glm::dot(actual, expected)), 1e-5F);
}

void checkNear(const Pose::Joint& actual, const Pose::Joint& expected) {
    checkNear(actual.translation, expected.translation);
    checkNear(actual.rotation, expected.rotation);
    checkNear(actual.scale, expected.scale);
}

bool same(const Pose::Joint& actual, const Pose::Joint& expected) {
    return actual.translation == expected.translation && actual.rotation == expected.rotation && actual.scale == expected.scale;
}

BOOST_AUTO_TEST_SUITE(pose_test)

/**
 * A mask that names only the middle joint moves only that joint, and the joint past the mask's end
 * stays as it was.
 **/
BOOST_AUTO_TEST_CASE(pose_a_masked_blend_leaves_the_joints_outside_the_mask_test) {
    const Pose from = rested();
    const Pose to = moved();
    const std::vector<float> mask = { 0.0F, 1.0F };

    const Pose mixed = v3d::animation::blend(from, to, mask, 1.0F);
    BOOST_CHECK(same(mixed.joints[0], from.joints[0]));
    BOOST_CHECK(same(mixed.joints[1], to.joints[1]));
    BOOST_CHECK(same(mixed.joints[2], from.joints[2]));
}

/**
 * A joint's weight is the weight times its weight in the mask, so a mask of halves at full weight
 * is the unmasked blend at half.
 **/
BOOST_AUTO_TEST_CASE(pose_a_mask_weighs_each_joint_test) {
    const Pose from = rested();
    const Pose to = moved();
    const std::vector<float> halves = { 0.5F, 0.5F, 0.5F };
    const std::vector<float> whole = { 1.0F, 1.0F, 1.0F };

    const Pose masked = v3d::animation::blend(from, to, halves, 1.0F);
    const Pose half = v3d::animation::blend(from, to, 0.5F);
    const Pose weighted = v3d::animation::blend(from, to, whole, 0.5F);
    for (std::size_t joint = 0; joint < from.joints.size(); joint++) {
        checkNear(masked.joints[joint], half.joints[joint]);
        checkNear(weighted.joints[joint], half.joints[joint]);
    }
}

/**
 * A weight that is not finite, and a mask weight that is not, leave the joint as it was, and a
 * weight past 1 is 1.
 **/
BOOST_AUTO_TEST_CASE(pose_a_masked_weight_is_held_test) {
    const Pose from = rested();
    const Pose to = moved();
    const std::vector<float> whole = { 1.0F, std::numeric_limits<float>::quiet_NaN(), 1.0F };

    const Pose unknown = v3d::animation::blend(from, to, whole, std::numeric_limits<float>::quiet_NaN());
    const Pose beyond = v3d::animation::blend(from, to, whole, 2.0F);
    for (std::size_t joint = 0; joint < from.joints.size(); joint++) {
        BOOST_CHECK(same(unknown.joints[joint], from.joints[joint]));
    }
    BOOST_CHECK(same(beyond.joints[0], to.joints[0]));
    BOOST_CHECK(same(beyond.joints[1], from.joints[1]));
    BOOST_CHECK(same(beyond.joints[2], to.joints[2]));
}

/**
 * The difference of a pose from its reference, added at full weight to the reference, gives the
 * pose back.
 **/
BOOST_AUTO_TEST_CASE(pose_a_difference_added_to_its_reference_test) {
    const Pose reference = moved();
    Pose pose = rested();
    pose.joints[0].rotation = turn(1.2F, glm::vec3(0.0F, 1.0F, 0.0F));
    pose.joints[1].translation = glm::vec3(2.0F, 3.0F, -1.0F);
    pose.joints[2].scale = glm::vec3(3.0F, 0.25F, 1.0F);

    const Pose change = v3d::animation::difference(pose, reference);
    const Pose back = v3d::animation::add(reference, change, 1.0F);
    BOOST_REQUIRE_EQUAL(back.joints.size(), pose.joints.size());
    for (std::size_t joint = 0; joint < pose.joints.size(); joint++) {
        checkNear(back.joints[joint], pose.joints[joint]);
    }
}

/**
 * A pose's difference from itself is no change, and adding no change leaves a base as it was.
 **/
BOOST_AUTO_TEST_CASE(pose_a_pose_differs_from_itself_by_nothing_test) {
    const Pose pose = moved();
    const Pose change = v3d::animation::difference(pose, pose);
    for (const Pose::Joint& joint : change.joints) {
        checkNear(joint, Pose::Joint{});
    }
    const Pose base = rested();
    const Pose sum = v3d::animation::add(base, change, 1.0F);
    for (std::size_t joint = 0; joint < base.joints.size(); joint++) {
        checkNear(sum.joints[joint], base.joints[joint]);
    }
}

/**
 * A quarter turn added at half weight turns an eighth, moves half the way and grows by half the
 * factor.
 **/
BOOST_AUTO_TEST_CASE(pose_adding_at_half_weight_test) {
    const Pose reference = rested();
    Pose pose = reference;
    pose.joints[1].rotation = turn(glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F));
    pose.joints[1].translation += glm::vec3(2.0F, 0.0F, 0.0F);
    pose.joints[1].scale = glm::vec3(3.0F, 1.0F, 1.0F);

    const Pose change = v3d::animation::difference(pose, reference);
    const Pose half = v3d::animation::add(reference, change, 0.5F);
    checkNear(half.joints[1].rotation, turn(glm::quarter_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F)));
    checkNear(half.joints[1].translation, glm::vec3(1.0F, 1.0F, 0.0F));
    checkNear(half.joints[1].scale, glm::vec3(2.0F, 1.0F, 1.0F));
    checkNear(half.joints[0], reference.joints[0]);
}

/**
 * Three quarters of a turn one way is a quarter turn the other, so half of it turns an eighth the
 * other way.
 **/
BOOST_AUTO_TEST_CASE(pose_a_change_turns_the_short_way_test) {
    const Pose reference = rested();
    Pose pose = reference;
    pose.joints[0].rotation = turn(1.5F * glm::pi<float>(), glm::vec3(1.0F, 0.0F, 0.0F));

    const Pose change = v3d::animation::difference(pose, reference);
    BOOST_CHECK_GE(change.joints[0].rotation.w, 0.0F);
    const Pose half = v3d::animation::add(reference, change, 0.5F);
    checkNear(half.joints[0].rotation, turn(-glm::quarter_pi<float>(), glm::vec3(1.0F, 0.0F, 0.0F)));
}

/**
 * Two changes added in either order give one pose: a breath that moves and grows the chest, and a
 * lean that turns it about the same axis.
 **/
BOOST_AUTO_TEST_CASE(pose_two_changes_add_in_either_order_test) {
    const Pose base = moved();
    const Pose reference = rested();
    Pose breath = reference;
    breath.joints[1].translation += glm::vec3(0.0F, 0.2F, 0.1F);
    breath.joints[1].scale = glm::vec3(1.1F, 1.0F, 1.2F);
    breath.joints[1].rotation = turn(0.2F, glm::vec3(0.0F, 0.0F, 1.0F));
    Pose lean = reference;
    lean.joints[1].translation += glm::vec3(0.3F, 0.0F, 0.0F);
    lean.joints[1].scale = glm::vec3(0.9F, 1.3F, 1.0F);
    lean.joints[1].rotation = turn(-0.5F, glm::vec3(0.0F, 0.0F, 1.0F));
    const Pose breathing = v3d::animation::difference(breath, reference);
    const Pose leaning = v3d::animation::difference(lean, reference);

    const Pose first = v3d::animation::add(v3d::animation::add(base, breathing, 0.5F), leaning, 0.75F);
    const Pose second = v3d::animation::add(v3d::animation::add(base, leaning, 0.75F), breathing, 0.5F);
    for (std::size_t joint = 0; joint < base.joints.size(); joint++) {
        checkNear(first.joints[joint], second.joints[joint]);
    }
}

/**
 * A masked add moves only the joints its mask weighs, each by its own weight.
 **/
BOOST_AUTO_TEST_CASE(pose_a_masked_add_test) {
    const Pose reference = rested();
    Pose pose = reference;
    for (Pose::Joint& joint : pose.joints) {
        joint.translation += glm::vec3(2.0F, 0.0F, 0.0F);
    }
    const Pose change = v3d::animation::difference(pose, reference);
    const std::vector<float> mask = { 0.0F, 0.5F };

    const Pose sum = v3d::animation::add(reference, change, mask, 1.0F);
    BOOST_CHECK(same(sum.joints[0], reference.joints[0]));
    checkNear(sum.joints[1].translation, glm::vec3(1.0F, 1.0F, 0.0F));
    BOOST_CHECK(same(sum.joints[2], reference.joints[2]));
}

/**
 * A weight that is not finite or not above 0 adds nothing, and a weight past 1 adds the whole
 * change.
 **/
BOOST_AUTO_TEST_CASE(pose_an_add_weight_is_held_test) {
    const Pose reference = rested();
    const Pose pose = moved();
    const Pose change = v3d::animation::difference(pose, reference);

    const Pose unknown = v3d::animation::add(reference, change, std::numeric_limits<float>::infinity());
    const Pose none = v3d::animation::add(reference, change, -1.0F);
    const Pose beyond = v3d::animation::add(reference, change, 3.0F);
    for (std::size_t joint = 0; joint < reference.joints.size(); joint++) {
        BOOST_CHECK(same(unknown.joints[joint], reference.joints[joint]));
        BOOST_CHECK(same(none.joints[joint], reference.joints[joint]));
        checkNear(beyond.joints[joint], pose.joints[joint]);
    }
}

/**
 * A reference scale of 0 on an axis gives a factor of 1 there, so the change grows nothing on it.
 **/
BOOST_AUTO_TEST_CASE(pose_a_reference_scale_of_zero_test) {
    Pose reference = rested();
    reference.joints[0].scale = glm::vec3(0.0F, 2.0F, 1.0F);
    Pose pose = reference;
    pose.joints[0].scale = glm::vec3(5.0F, 4.0F, 1.0F);

    const Pose change = v3d::animation::difference(pose, reference);
    checkNear(change.joints[0].scale, glm::vec3(1.0F, 2.0F, 1.0F));
}

/**
 * Poses of different sizes differ by a change of nothing as long as the pose, and a change of a
 * different size from the base adds nothing.
 **/
BOOST_AUTO_TEST_CASE(pose_poses_of_different_sizes_test) {
    const Pose pose = moved();
    Pose shorter = rested();
    shorter.joints.pop_back();

    const Pose change = v3d::animation::difference(pose, shorter);
    BOOST_REQUIRE_EQUAL(change.joints.size(), pose.joints.size());
    for (const Pose::Joint& joint : change.joints) {
        BOOST_CHECK(same(joint, Pose::Joint{}));
    }

    const Pose sum = v3d::animation::add(shorter, change, 1.0F);
    BOOST_REQUIRE_EQUAL(sum.joints.size(), shorter.joints.size());
    for (std::size_t joint = 0; joint < shorter.joints.size(); joint++) {
        BOOST_CHECK(same(sum.joints[joint], shorter.joints[joint]));
    }
    const std::vector<float> whole = { 1.0F, 1.0F, 1.0F };
    const Pose mixed = v3d::animation::blend(shorter, pose, whole, 1.0F);
    BOOST_REQUIRE_EQUAL(mixed.joints.size(), shorter.joints.size());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
