/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Springs.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Skin.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/constraint/Physics.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace rig = v3d::animation::rig;
using rig::constraint::Physics;
using v3d::animation::Springs;

namespace {

constexpr std::uint16_t HEAD = 0;
constexpr std::uint16_t HAIR = 1;
constexpr float STEP = 1.0F / 60.0F;

/**
 * One figure, stepped with where it stands and the pose its clips give.
 **/
struct Figure final {
    explicit Figure(const rig::Rig& from) :
        shared(from),
        pose(rig::rest(from)) {
    }

    void step(int count = 1) {
        for (int index = 0; index < count; index++) {
            rig::step(shared, pose, skin, motion, &springs, &out);
        }
    }

    float angle() const {
        const glm::vec3& axis = out.world(HAIR)[0];
        return std::atan2(axis.y, axis.x);
    }

    glm::vec2 at() const {
        return glm::vec2(out.world(HAIR)[2]);
    }

    rig::Rig shared;
    rig::Pose pose;
    std::size_t skin{ 0 };
    Springs::Motion motion{ .seconds = STEP };
    Springs springs;
    rig::Solved out;
};

/**
 * Hair a hundred units long that points along x from a head.
 **/
rig::Rig person(const Physics::Settings& settings) {
    rig::Rig made;
    made.joints.resize(2);
    made.joints[HAIR] = { .parent = HEAD, .translation = glm::vec2(0.0F, 200.0F), .length = 100.0F };
    made.constraints = { boost::make_shared<Physics>(settings) };
    return made;
}

Physics::Settings swinging() {
    return { .name = "swing", .joint = HAIR };
}

float angleOf(const glm::vec3& axis) {
    return std::atan2(axis.y, axis.x);
}

BOOST_AUTO_TEST_SUITE(constraint_rig_physics_suite)

BOOST_AUTO_TEST_CASE(a_joint_at_rest_stays_at_rest) {
    Physics::Settings settings = swinging();
    settings.translation = glm::vec2(1.0F);
    settings.scale = 1.0F;
    Figure figure(person(settings));
    figure.pose.joints[HEAD].rotation = 0.6F;
    figure.step(120);
    BOOST_CHECK_CLOSE(figure.angle(), 0.6F, 1e-3F);
    BOOST_CHECK_CLOSE(glm::length(figure.at()), 200.0F, 1e-3F);
    BOOST_CHECK_CLOSE(glm::length(glm::vec2(figure.out.world(HAIR)[0])), 1.0F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_joint_whose_parent_moves_swings_and_settles) {
    Figure figure(person(swinging()));
    figure.step();
    figure.pose.joints[HEAD].translation.y = 50.0F;
    figure.step();
    // its end stays nearly where it was, half its length below
    BOOST_CHECK_LT(figure.angle(), -0.4F);
    BOOST_CHECK_GT(figure.angle(), -std::atan(0.5F));
    float furthest = 0.0F;
    for (int count = 0; count < 60; count++) {
        figure.step();
        furthest = std::max(furthest, figure.angle());
    }
    BOOST_CHECK_GT(furthest, 0.02F);
    figure.step(300);
    BOOST_CHECK_SMALL(figure.angle(), 1e-4F);
}

BOOST_AUTO_TEST_CASE(gravity_pulls_down_and_wind_pushes_across) {
    Physics::Settings settings = swinging();
    settings.translation = glm::vec2(1.0F);
    settings.tuning.gravity = 1000.0F;
    settings.tuning.wind = 500.0F;
    Figure figure(person(settings));
    figure.step(600);
    BOOST_CHECK_CLOSE(figure.at().x, 5.0F, 0.01F);
    BOOST_CHECK_CLOSE(figure.at().y, 190.0F, 0.01F);
    const float angle = figure.angle();
    BOOST_CHECK_LT(angle, -0.05F);
    BOOST_CHECK_CLOSE(angle * 100.0F, ((-1000.0F * std::cos(angle)) - (500.0F * std::sin(angle))) / 100.0F, 0.1F);

    // a space with y down gives its own gravity
    figure.motion.place = glm::scale(glm::mat4(1.0F), glm::vec3(1.0F, -1.0F, 1.0F));
    figure.motion.gravity = glm::vec3(0.0F, 1.0F, 0.0F);
    figure.step(600);
    BOOST_CHECK_CLOSE(figure.angle(), angle, 0.1F);
}

BOOST_AUTO_TEST_CASE(figures_that_share_a_rig_swing_apart_the_same_way_each_time) {
    const rig::Rig shared = person(swinging());
    const auto run = [&shared](float across) {
        Figure figure(shared);
        figure.step();
        figure.motion.place = glm::translate(glm::mat4(1.0F), glm::vec3(0.0F, across, 0.0F));
        figure.step(5);
        return figure.angle();
    };
    const float up = run(30.0F);
    const float down = run(-30.0F);
    BOOST_CHECK_LT(up, -0.05F);
    BOOST_CHECK_CLOSE(down, -up, 0.01F);
    BOOST_CHECK_EQUAL(run(30.0F), up);
}

BOOST_AUTO_TEST_CASE(shear_turns_the_x_axis_alone) {
    Physics::Settings settings = swinging();
    settings.rotation = 0.0F;
    settings.shear = 1.0F;
    Figure sheared(person(settings));
    Figure turned(person(swinging()));
    for (Figure* figure : { &sheared, &turned }) {
        figure->step();
        figure->pose.joints[HEAD].translation.y = 50.0F;
        figure->step();
    }
    BOOST_CHECK_CLOSE(sheared.angle(), turned.angle(), 1e-3F);
    BOOST_CHECK_CLOSE(angleOf(sheared.out.world(HAIR)[1]), glm::half_pi<float>(), 1e-3F);
    BOOST_CHECK_CLOSE(angleOf(turned.out.world(HAIR)[1]), glm::half_pi<float>() + turned.angle(), 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_joint_stretches_along_its_length_alone) {
    Physics::Settings settings = swinging();
    settings.scale = 0.5F;
    Figure figure(person(settings));
    figure.step();
    figure.pose.joints[HEAD].translation.x = -20.0F;
    figure.step();
    const float width = glm::length(glm::vec2(figure.out.world(HAIR)[0]));
    BOOST_CHECK_GT(width, 1.095F);
    BOOST_CHECK_LT(width, 1.1F);
    BOOST_CHECK_CLOSE(glm::length(glm::vec2(figure.out.world(HAIR)[1])), 1.0F, 1e-3F);
    BOOST_CHECK_SMALL(figure.angle(), 1e-4F);
}

BOOST_AUTO_TEST_CASE(a_mirrored_joint_swings_as_its_mirror_image) {
    Figure plain(person(swinging()));
    Figure mirrored(person(swinging()));
    mirrored.pose.joints[HEAD].scale.x = -1.0F;
    for (Figure* figure : { &plain, &mirrored }) {
        figure->step();
        figure->pose.joints[HEAD].translation.y = 50.0F;
        figure->step(3);
    }
    BOOST_CHECK_LT(plain.angle(), -0.2F);
    BOOST_CHECK_CLOSE(mirrored.out.world(HAIR)[0].x, -plain.out.world(HAIR)[0].x, 1e-2F);
    BOOST_CHECK_CLOSE(mirrored.out.world(HAIR)[0].y, plain.out.world(HAIR)[0].y, 1e-2F);

    // without inertia the swing turns over with the joint
    Physics::Settings settings = swinging();
    settings.tuning.gravity = 5000.0F;
    settings.tuning.inertia = 0.0F;
    Figure turned(person(settings));
    turned.step(600);
    const glm::vec3 before = turned.out.world(HAIR)[0];
    BOOST_CHECK_LT(before.y, -0.2F);
    turned.pose.joints[HEAD].scale.x = -1.0F;
    turned.step();
    BOOST_CHECK_CLOSE(turned.out.world(HAIR)[0].x, -before.x, 0.1F);
    BOOST_CHECK_CLOSE(turned.out.world(HAIR)[0].y, before.y, 0.1F);
}

BOOST_AUTO_TEST_CASE(a_joint_of_no_length_feels_only_its_turns) {
    Physics::Settings settings = swinging();
    settings.tuning.gravity = 5000.0F;
    settings.scale = 1.0F;
    rig::Rig made = person(settings);
    made.joints[HAIR].length = 0.0F;
    Figure figure(made);
    figure.step();
    figure.pose.joints[HEAD].translation = glm::vec2(30.0F, 50.0F);
    figure.step(3);
    BOOST_CHECK_SMALL(figure.angle(), 1e-5F);
    figure.pose.joints[HEAD].rotation = 1.0F;
    figure.step();
    BOOST_CHECK_LT(figure.angle(), 0.1F);
    BOOST_CHECK_GT(figure.angle(), 0.0F);
}

BOOST_AUTO_TEST_CASE(a_spring_starts_at_rest_when_its_skin_is_shown_again) {
    rig::Rig made = person(swinging());
    made.skins = { rig::Skin{ .name = "default", .attachments = {}, .joints = {} },
        rig::Skin{ .name = "long hair", .attachments = {}, .joints = {}, .constraints = { 0 } } };
    Figure figure(made);
    figure.skin = 1;
    figure.step();
    figure.pose.joints[HEAD].translation.y = 50.0F;
    figure.step();
    BOOST_CHECK_LT(figure.angle(), -0.4F);
    figure.skin = 0;
    figure.step();
    BOOST_CHECK_SMALL(figure.angle(), 1e-5F);
    figure.skin = 1;
    figure.pose.joints[HEAD].translation.y = 0.0F;
    figure.step(2);
    BOOST_CHECK_SMALL(figure.angle(), 1e-5F);
}

BOOST_AUTO_TEST_CASE(a_figure_is_drawn_between_steps) {
    Figure figure(person(swinging()));
    figure.step();
    figure.pose.joints[HEAD].translation.y = 50.0F;
    figure.step();
    const Springs before = figure.springs;
    const float from = figure.angle();
    figure.step();
    const float to = figure.angle();
    BOOST_CHECK_GT(std::abs(to - from), 0.005F);
    rig::solve(figure.shared, figure.pose, figure.skin, interpolate(before, figure.springs, 0.5F), &figure.out);
    BOOST_CHECK_CLOSE(figure.angle(), (from + to) * 0.5F, 0.01F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
