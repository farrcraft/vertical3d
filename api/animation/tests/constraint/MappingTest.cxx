/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Mapping.h>
#include <api/animation/constraint/Space.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/vec3.hpp>

using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::constraint::Mapping;
using v3d::animation::constraint::Space;
using Property = Mapping::Property;

namespace {

constexpr std::uint16_t AXLE = 0;
constexpr std::uint16_t WHEEL = 1;
constexpr std::uint16_t LEVER = 2;

/**
 * The wheel's turn where its angle is 0.
 **/
glm::quat wheelRest() {
    return glm::angleAxis(0.5F, glm::vec3(0.0F, 1.0F, 0.0F));
}

/**
 * A wheel on an axle, and a lever apart from them.
 **/
Skeleton cart(float moved) {
    Skeleton made;
    made.joints.resize(3);
    made.joints[AXLE].translation = glm::vec3(moved, 1.0F, 0.0F);
    made.joints[WHEEL].parent = AXLE;
    made.joints[WHEEL].rotation = wheelRest();
    return made;
}

/**
 * A wheel that turns clockwise about its own z axis, by a radian for each unit its axle moves.
 **/
Mapping::Settings rolling() {
    return { .name = "roll", .source = AXLE, .joint = WHEEL, .to = Property::RotationZ, .jointRest = wheelRest(), .inputEnd = 2.0F, .outputEnd = -2.0F };
}

Solved solved(Skeleton skeleton, const Mapping::Settings& settings) {
    skeleton.constraints = { boost::make_shared<Mapping>(settings) };
    Solved out;
    v3d::animation::solve(skeleton, v3d::animation::rest(skeleton), &out);
    return out;
}

void checkTurn(const glm::quat& actual, const glm::quat& expected) {
    BOOST_CHECK_CLOSE(std::abs(glm::dot(actual, expected)), 1.0F, 1e-3F);
}

glm::quat about(float angle) {
    return glm::angleAxis(angle, glm::vec3(0.0F, 0.0F, 1.0F));
}

BOOST_AUTO_TEST_SUITE(constraint_mapping_suite)

BOOST_AUTO_TEST_CASE(a_wheel_turns_as_its_axle_moves_and_stops_at_its_limit) {
    Mapping::Settings settings = rolling();
    for (const float moved : { 0.0F, 0.4F, 1.5F, 2.0F }) {
        BOOST_TEST_CONTEXT("moved " << moved) {
            const Solved pose = solved(cart(moved), settings);
            checkTurn(pose.local(WHEEL).rotation, wheelRest() * about(-moved));
            BOOST_CHECK_SMALL(glm::length(pose.local(WHEEL).translation), 1e-6F);
        }
    }
    checkTurn(solved(cart(2.7F), settings).local(WHEEL).rotation, wheelRest() * about(-2.0F));
    checkTurn(solved(cart(-1.0F), settings).local(WHEEL).rotation, wheelRest());
    settings.clamp = false;
    checkTurn(solved(cart(9.0F), settings).local(WHEEL).rotation, wheelRest() * about(-9.0F));
    checkTurn(solved(cart(-1.0F), settings).local(WHEEL).rotation, wheelRest() * about(1.0F));
}

BOOST_AUTO_TEST_CASE(a_mapping_replaces_or_adds_by_its_weight) {
    Skeleton made = cart(1.0F);
    made.joints[WHEEL].rotation = wheelRest() * about(0.4F);
    Mapping::Settings settings = rolling();
    checkTurn(solved(made, settings).local(WHEEL).rotation, wheelRest() * about(-1.0F));
    settings.weight = 0.5F;
    checkTurn(solved(made, settings).local(WHEEL).rotation, wheelRest() * about(-0.3F));
    settings.add = true;
    checkTurn(solved(made, settings).local(WHEEL).rotation, wheelRest() * about(-0.1F));

    made.joints[WHEEL].scale = glm::vec3(1.0F, 4.0F, 1.0F);
    settings.to = Property::ScaleY;
    settings.outputStart = 3.0F;
    settings.outputEnd = 3.0F;
    BOOST_CHECK_CLOSE(solved(made, settings).local(WHEEL).scale.y, 8.0F, 1e-3F);
    settings.add = false;
    BOOST_CHECK_CLOSE(solved(made, settings).local(WHEEL).scale.y, 3.5F, 1e-3F);

    made.joints[WHEEL].translation.z = 1.0F;
    settings.to = Property::TranslationZ;
    BOOST_CHECK_CLOSE(solved(made, settings).local(WHEEL).translation.z, 2.0F, 1e-3F);
    settings.add = true;
    BOOST_CHECK_CLOSE(solved(made, settings).local(WHEEL).translation.z, 2.5F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_turn_is_read_about_one_axis_from_its_rest) {
    Mapping::Settings settings{ .name = "lever",
        .source = LEVER,
        .from = Property::RotationZ,
        .sourceRest = wheelRest(),
        .joint = WHEEL,
        .to = Property::TranslationY,
        .inputStart = -1.0F,
        .outputStart = -1.0F };
    Skeleton made = cart(0.0F);
    const glm::quat tilt = glm::angleAxis(0.3F, glm::vec3(1.0F, 0.0F, 0.0F));
    made.joints[LEVER].rotation = wheelRest() * tilt * about(0.7F);
    BOOST_CHECK_CLOSE(solved(made, settings).local(WHEEL).translation.y, 0.7F, 1e-2F);

    // a range past half a circle
    settings.inputStart = 2.0F;
    settings.inputEnd = 5.0F;
    settings.outputStart = 2.0F;
    settings.outputEnd = 5.0F;
    made.joints[LEVER].rotation = wheelRest() * about(4.0F);
    BOOST_CHECK_CLOSE(solved(made, settings).local(WHEEL).translation.y, 4.0F, 1e-2F);
}

BOOST_AUTO_TEST_CASE(a_mapping_reads_and_poses_in_either_space) {
    Skeleton made = cart(3.0F);
    made.joints[LEVER].parent = WHEEL;
    made.joints[LEVER].translation.x = 0.5F;
    made.joints[WHEEL].rotation = glm::identity<glm::quat>();
    Mapping::Settings settings{ .name = "copy", .source = WHEEL, .joint = LEVER, .to = Property::TranslationY, .inputEnd = 10.0F, .outputEnd = 10.0F };
    BOOST_CHECK_SMALL(solved(made, settings).local(LEVER).translation.y, 1e-5F);
    settings.sourceSpace = Space::World;
    BOOST_CHECK_CLOSE(solved(made, settings).local(LEVER).translation.y, 3.0F, 1e-3F);
    settings.jointSpace = Space::World;
    const Solved pose = solved(made, settings);
    BOOST_CHECK_CLOSE(pose.world(LEVER)[3].y, 3.0F, 1e-3F);
    BOOST_CHECK_CLOSE(pose.world(LEVER)[3].x, 3.5F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_range_with_no_width_gives_its_start) {
    Mapping::Settings settings = rolling();
    settings.inputEnd = settings.inputStart;
    settings.outputStart = 0.3F;
    checkTurn(solved(cart(1.0F), settings).local(WHEEL).rotation, wheelRest() * about(0.3F));
}

BOOST_AUTO_TEST_CASE(a_range_that_is_not_finite_changes_nothing) {
    Mapping::Settings settings = rolling();
    settings.outputEnd = std::numeric_limits<float>::quiet_NaN();
    checkTurn(solved(cart(1.0F), settings).local(WHEEL).rotation, wheelRest());
}

BOOST_AUTO_TEST_CASE(a_joint_can_drive_itself) {
    Mapping::Settings settings = rolling();
    BOOST_CHECK_EQUAL(Mapping(settings).constraint().reads.size(), std::size_t{ 1 });
    settings.joint = AXLE;
    settings.to = Property::ScaleY;
    settings.jointRest = glm::identity<glm::quat>();
    settings.outputEnd = 2.0F;
    BOOST_CHECK(Mapping(settings).constraint().reads.empty());
    BOOST_CHECK_CLOSE(solved(cart(1.5F), settings).local(AXLE).scale.y, 1.5F, 1e-3F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
