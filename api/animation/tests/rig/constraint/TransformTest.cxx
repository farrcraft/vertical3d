/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/constraint/Space.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Transform.h>

#include <cmath>
#include <cstdint>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/matrix.hpp>
#include <glm/vec2.hpp>

namespace rig = v3d::animation::rig;
using Inherit = rig::Joint::Inherit;
using rig::constraint::Transform;
using v3d::animation::constraint::Space;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t HAND = 1;
constexpr std::uint16_t STAND = 2;
constexpr std::uint16_t TARGET = 3;

/**
 * A hand on a turned and scaled body, and a sheared target on a stand of its own.
 **/
rig::Rig figure() {
    rig::Rig made;
    made.joints.resize(4);
    made.joints[BODY] = { .translation = glm::vec2(1.0F, 2.0F), .rotation = 0.5F, .scale = glm::vec2(2.0F) };
    made.joints[HAND] = { .parent = BODY, .translation = glm::vec2(1.0F, 0.0F), .rotation = -0.8F };
    made.joints[STAND] = { .translation = glm::vec2(-3.0F, 1.0F), .rotation = 0.3F };
    made.joints[TARGET] = { .parent = STAND, .translation = glm::vec2(0.0F, 2.0F), .rotation = 1.1F, .scale = glm::vec2(1.5F, 0.5F), .shear = glm::vec2(0.0F, 0.4F) };
    return made;
}

Transform::Settings following() {
    return { .name = "follow", .joints = { HAND }, .target = TARGET };
}

rig::Solved unsolved(const rig::Rig& made) {
    rig::Solved out;
    rig::solve(made, rig::rest(made), 0, &out);
    return out;
}

rig::Solved solved(rig::Rig made, const Transform::Settings& settings) {
    made.constraints = { boost::make_shared<Transform>(settings) };
    return unsolved(made);
}

void checkNear(const glm::vec2& actual, const glm::vec2& expected) {
    BOOST_CHECK_SMALL(glm::distance(actual, expected), 1e-4F);
}

void checkNear(const glm::mat3& actual, const glm::mat3& expected) {
    for (glm::length_t column = 0; column < 3; column++) {
        BOOST_CHECK_SMALL(glm::distance(actual[column], expected[column]), 1e-4F);
    }
}

BOOST_AUTO_TEST_SUITE(constraint_rig_transform_suite)

BOOST_AUTO_TEST_CASE(a_rig_joint_takes_its_targets_place_whatever_it_inherits) {
    for (const Inherit inherit :
        { Inherit::Normal, Inherit::OnlyTranslation, Inherit::NoRotationOrReflection, Inherit::NoScale, Inherit::NoScaleOrReflection }) {
        for (const float side : { 1.0F, -1.0F }) {
            BOOST_TEST_CONTEXT("inherit " << static_cast<int>(inherit) << ", side " << side) {
                rig::Rig made = figure();
                made.joints[HAND].inherit = inherit;
                made.joints[BODY].scale = glm::vec2(2.0F * side, 0.7F);
                const rig::Solved pose = solved(made, following());
                checkNear(pose.world(HAND), pose.world(TARGET));
                BOOST_CHECK(pose.local(HAND).inherit == inherit);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(each_rig_channel_is_weighed_alone) {
    const rig::Rig made = figure();
    const rig::Solved before = unsolved(made);
    const rig::Pose::Joint own = Transform::placeOf(before, HAND, Space::World);
    const rig::Pose::Joint wanted = Transform::placeOf(before, TARGET, Space::World);
    Transform::Settings settings = following();
    settings.translation = glm::vec2(1.0F, 0.5F);
    settings.rotation = 0.5F;
    settings.scale = glm::vec2(0.0F, 0.5F);
    settings.shear = 0.25F;
    const rig::Pose::Joint place = Transform::placeOf(solved(made, settings), HAND, Space::World);
    checkNear(place.translation, glm::vec2(wanted.translation.x, (own.translation.y + wanted.translation.y) * 0.5F));
    BOOST_CHECK_CLOSE(place.rotation, (own.rotation + wanted.rotation) * 0.5F, 1e-2F);
    checkNear(place.scale, glm::vec2(own.scale.x, (own.scale.y + wanted.scale.y) * 0.5F));
    BOOST_CHECK_CLOSE(place.shear.y, 0.1F, 1e-2F);
}

BOOST_AUTO_TEST_CASE(a_rig_joint_matches_a_turn_the_short_way) {
    rig::Rig made = figure();
    made.joints[BODY] = {};
    made.joints[STAND] = {};
    made.joints[HAND].rotation = 3.0F;
    made.joints[TARGET].rotation = -3.0F;
    Transform::Settings settings = following();
    settings.rotation = 0.5F;
    BOOST_CHECK_CLOSE(std::cos(solved(made, settings).local(HAND).rotation), -1.0F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_rig_offset_holds_as_the_target_moves) {
    Transform::Settings settings = following();
    settings.offset = { .translation = glm::vec2(0.5F, -1.0F), .rotation = 0.7F, .scale = glm::vec2(2.0F) };
    rig::Rig made = figure();
    made.joints[TARGET].scale = glm::vec2(1.5F);
    made.joints[TARGET].shear = glm::vec2(0.0F);
    const rig::Solved first = solved(made, settings);
    const glm::mat3 held = glm::inverse(first.world(TARGET)) * first.world(HAND);
    checkNear(glm::vec2(held[2]), settings.offset.translation);
    made.joints[TARGET].translation = glm::vec2(-4.0F, 2.0F);
    made.joints[TARGET].rotation = 2.5F;
    const rig::Solved second = solved(made, settings);
    checkNear(glm::inverse(second.world(TARGET)) * second.world(HAND), held);

    // a sheared offset as well, and on a mirrored target
    settings.offset.shear = glm::vec2(0.0F, 0.3F);
    const rig::Solved sheared = solved(made, settings);
    made.joints[STAND].scale.x = -1.0F;
    const rig::Solved mirrored = solved(made, settings);
    checkNear(glm::inverse(mirrored.world(TARGET)) * mirrored.world(HAND), glm::inverse(sheared.world(TARGET)) * sheared.world(HAND));
}

BOOST_AUTO_TEST_CASE(a_rig_joint_adds_its_targets_change) {
    for (const Space space : { Space::World, Space::Local }) {
        BOOST_TEST_CONTEXT("space " << static_cast<int>(space)) {
            rig::Rig made = figure();
            made.joints[STAND] = {};
            const rig::Solved before = unsolved(made);
            Transform::Settings settings = following();
            settings.from = space;
            settings.to = space;
            settings.add = true;
            settings.rest = Transform::placeOf(before, TARGET, space);
            checkNear(solved(made, settings).world(HAND), before.world(HAND));

            made.joints[TARGET].translation += glm::vec2(1.0F, -2.0F);
            made.joints[TARGET].rotation += 0.6F;
            made.joints[TARGET].scale *= 3.0F;
            made.joints[TARGET].shear.y += 0.2F;
            settings.weight = 0.5F;
            const rig::Pose::Joint own = Transform::placeOf(before, HAND, space);
            const rig::Pose::Joint half = Transform::placeOf(solved(made, settings), HAND, space);
            checkNear(half.translation, own.translation + glm::vec2(0.5F, -1.0F));
            BOOST_CHECK_SMALL(half.rotation - own.rotation - 0.3F, 1e-4F);
            checkNear(half.scale, own.scale * 2.0F);
            BOOST_CHECK_CLOSE(half.shear.y, 0.1F, 1e-2F);
        }
    }
}

BOOST_AUTO_TEST_CASE(whole_turns_are_added_only_relative_to_a_parent) {
    rig::Rig made = figure();
    made.joints[STAND] = {};
    Transform::Settings settings = following();
    settings.add = true;
    settings.to = Space::Local;
    settings.weight = 0.5F;
    settings.from = Space::Local;
    settings.rest = Transform::placeOf(unsolved(made), TARGET, Space::Local);
    const float own = made.joints[HAND].rotation;
    made.joints[TARGET].rotation += 8.0F;
    BOOST_CHECK_CLOSE(solved(made, settings).local(HAND).rotation, own + 4.0F, 1e-2F);
    settings.from = Space::World;
    BOOST_CHECK_CLOSE(solved(made, settings).local(HAND).rotation, own + ((8.0F - 6.2831853F) * 0.5F), 1e-2F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
