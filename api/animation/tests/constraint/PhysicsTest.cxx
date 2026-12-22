/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/Springs.h>
#include <api/animation/constraint/Physics.h>
#include <api/animation/constraint/Values.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "Follow.h"

using v3d::animation::Pose;
using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::Springs;
using v3d::animation::constraint::Follow;
using v3d::animation::constraint::Physics;
using v3d::animation::constraint::Values;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t TAIL = 1;
constexpr std::uint16_t STAND = 2;
constexpr float STEP = 1.0F / 60.0F;
constexpr glm::vec3 UP(0.0F, 1.0F, 0.0F);

/**
 * One figure, stepped with where it stands and the pose its clips give.
 **/
struct Figure final {
    explicit Figure(const Skeleton& from) :
        skeleton(from),
        pose(v3d::animation::rest(from)) {
    }

    void step(int count = 1) {
        for (int index = 0; index < count; index++) {
            v3d::animation::step(skeleton, pose, motion, &springs, &out);
        }
    }

    /**
     * Where the tail is.
     **/
    glm::vec3 at() const {
        return glm::vec3(out.world(TAIL)[3]);
    }

    /**
     * Which way the tail points.
     **/
    glm::vec3 facing() const {
        return glm::normalize(glm::vec3(out.world(TAIL)[1]));
    }

    Skeleton skeleton;
    Pose pose;
    Springs::Motion motion{ .seconds = STEP };
    Springs springs;
    Solved out;
};

/**
 * A tail that points up from a body, and a stand apart from them.
 **/
Skeleton creature(const Physics::Settings& settings) {
    Skeleton made;
    made.joints.resize(3);
    made.joints[TAIL].parent = BODY;
    made.joints[TAIL].translation = glm::vec3(0.0F, 2.0F, 0.0F);
    made.joints[STAND].translation = glm::vec3(4.0F, 0.0F, 0.0F);
    made.constraints = { boost::make_shared<Physics>(settings) };
    return made;
}

Physics::Settings swinging() {
    return { .name = "swing", .joint = TAIL };
}

/**
 * A tail that is moved by its spring, and not turned.
 **/
Physics::Settings bobbing() {
    Physics::Settings settings = swinging();
    settings.translation = glm::vec3(1.0F);
    settings.rotation = 0.0F;
    return settings;
}

glm::mat4 placed(const glm::vec3& position) {
    return glm::translate(glm::mat4(1.0F), position);
}

void checkNear(const glm::vec3& actual, const glm::vec3& expected, float tolerance = 1e-4F) {
    BOOST_CHECK_SMALL(actual.x - expected.x, tolerance);
    BOOST_CHECK_SMALL(actual.y - expected.y, tolerance);
    BOOST_CHECK_SMALL(actual.z - expected.z, tolerance);
}

/**
 * How many steps a tail takes to stay close to its rest, once its body has jumped a unit aside.
 **/
int stepsToSettle(float damping) {
    Physics::Settings settings = swinging();
    settings.tuning.damping = damping;
    Figure figure(creature(settings));
    figure.step();
    figure.pose.joints[BODY].translation.x = 1.0F;
    int last = 0;
    for (int count = 1; count <= 600; count++) {
        figure.step();
        if (glm::distance(figure.facing(), UP) > 0.01F) {
            last = count;
        }
    }
    return last;
}

BOOST_AUTO_TEST_SUITE(constraint_physics_suite)

BOOST_AUTO_TEST_CASE(a_joint_at_rest_stays_at_rest) {
    Physics::Settings settings = swinging();
    settings.translation = glm::vec3(1.0F);
    settings.scale = 1.0F;
    Figure figure(creature(settings));
    figure.motion.place = glm::rotate(placed(glm::vec3(30.0F, 5.0F, -2.0F)), 0.7F, glm::vec3(0.0F, 1.0F, 0.0F));
    figure.step(120);
    checkNear(figure.at(), glm::vec3(0.0F, 2.0F, 0.0F), 1e-5F);
    checkNear(figure.facing(), UP, 1e-5F);
    BOOST_CHECK_CLOSE(glm::length(glm::vec3(figure.out.world(TAIL)[1])), 1.0F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_joint_whose_parent_moves_swings_and_settles) {
    Figure figure(creature(swinging()));
    figure.step();
    figure.pose.joints[BODY].translation.x = 0.5F;
    figure.step();
    // its end is left behind, and it stands on its parent still
    BOOST_CHECK_LT(figure.facing().x, -0.2F);
    checkNear(figure.at(), glm::vec3(0.5F, 2.0F, 0.0F));
    // it swings past its rest to the other side
    float furthest = 0.0F;
    for (int count = 0; count < 60; count++) {
        figure.step();
        furthest = std::max(furthest, figure.facing().x);
    }
    BOOST_CHECK_GT(furthest, 0.01F);
    figure.step(300);
    checkNear(figure.facing(), UP);
}

BOOST_AUTO_TEST_CASE(a_joint_swings_in_any_direction) {
    Figure figure(creature(swinging()));
    figure.step();
    figure.pose.joints[BODY].translation = glm::vec3(0.3F, 0.0F, -0.4F);
    figure.step();
    const glm::vec3 facing = figure.facing();
    BOOST_CHECK_LT(facing.x, -0.1F);
    BOOST_CHECK_CLOSE(facing.z / facing.x, -4.0F / 3.0F, 0.1F);
}

BOOST_AUTO_TEST_CASE(the_figure_itself_moves_its_springs) {
    Figure moved(creature(swinging()));
    Figure posed(creature(swinging()));
    moved.step();
    posed.step();
    moved.motion.place = placed(glm::vec3(0.5F, 0.0F, 0.0F));
    posed.pose.joints[BODY].translation.x = 0.5F;
    for (int count = 0; count < 20; count++) {
        moved.step();
        posed.step();
        checkNear(moved.facing(), posed.facing());
    }
    BOOST_CHECK_GT(glm::distance(moved.facing(), UP), 0.01F);
}

BOOST_AUTO_TEST_CASE(a_figure_that_turns_drags_its_tail) {
    Physics::Settings settings = swinging();
    settings.tip = glm::vec3(1.0F, 0.0F, 0.0F);
    Figure figure(creature(settings));
    figure.step();
    figure.motion.place = glm::rotate(glm::mat4(1.0F), 0.5F, glm::vec3(0.0F, 1.0F, 0.0F));
    figure.step();
    // the tail points nearly the way it did in the world, which is a turn back in the figure
    const glm::vec3 facing(figure.out.world(TAIL)[0]);
    const float turned = std::atan2(-facing.z, facing.x);
    BOOST_CHECK_LT(turned, -0.45F);
    BOOST_CHECK_GT(turned, -0.5F);
}

BOOST_AUTO_TEST_CASE(more_damping_settles_sooner) {
    const int loose = stepsToSettle(2.0F);
    const int firm = stepsToSettle(8.0F);
    BOOST_CHECK_GT(firm, 5);
    BOOST_CHECK_LT(firm * 2, loose);
    BOOST_CHECK_LT(loose, 600);
}

BOOST_AUTO_TEST_CASE(gravity_pulls_down_and_wind_pushes_across) {
    Physics::Settings settings = bobbing();
    settings.tuning.gravity = 20.0F;
    settings.tuning.wind = 30.0F;
    settings.tuning.mass = 2.0F;
    Figure figure(creature(settings));
    figure.motion.wind = glm::vec3(0.0F, 0.0F, 0.5F);
    figure.step(600);
    // it hangs where the strength holds its weight and the wind
    checkNear(figure.at(), glm::vec3(0.0F, 2.0F - (20.0F * 2.0F / 100.0F), 30.0F * 0.5F / 100.0F));

    // a turned figure still falls down the world
    figure.motion.wind = glm::vec3(0.0F);
    figure.motion.place = glm::rotate(glm::mat4(1.0F), glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F));
    figure.step(600);
    checkNear(figure.at(), glm::vec3(-0.4F, 2.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(gravity_turns_a_joint_down) {
    Physics::Settings settings = swinging();
    settings.tip = glm::vec3(2.0F, 0.0F, 0.0F);
    settings.tuning.gravity = 60.0F;
    Figure figure(creature(settings));
    figure.step(600);
    const glm::vec3 facing(figure.out.world(TAIL)[0]);
    const float fallen = std::atan2(-facing.y, facing.x);
    // the strength balances the pull on a joint two units long
    BOOST_CHECK_GT(fallen, 0.2F);
    BOOST_CHECK_CLOSE(fallen * 100.0F, 60.0F * std::cos(fallen) / 2.0F, 0.1F);
}

BOOST_AUTO_TEST_CASE(a_step_and_two_halves_agree) {
    struct Case {
        float strength;
        float damping;
    };
    // swinging, just settling, creeping, only slowed, falling free, and nearly loose
    for (const Case& each : { Case{ 100.0F, 5.0F }, Case{ 100.0F, 20.0F }, Case{ 100.0F, 90.0F }, Case{ 0.0F, 4.0F }, Case{ 0.0F, 0.0F },
        Case{ 0.001F, 0.001F } }) {
        Physics::Settings settings = bobbing();
        settings.tuning.strength = each.strength;
        settings.tuning.damping = each.damping;
        settings.tuning.gravity = 10.0F;
        Figure whole(creature(settings));
        Figure halves(creature(settings));
        whole.step();
        halves.step();
        whole.motion.seconds = 0.1F;
        halves.motion.seconds = 0.05F;
        whole.step(5);
        halves.step(10);
        BOOST_CHECK_LT(whole.at().y, 1.99F);
        checkNear(whole.at(), halves.at(), 1e-3F * (2.0F - whole.at().y));
    }
}

BOOST_AUTO_TEST_CASE(figures_that_share_a_skeleton_swing_apart) {
    const Skeleton shared = creature(swinging());
    Figure still(shared);
    Figure moving(shared);
    still.step();
    moving.step();
    moving.motion.place = placed(glm::vec3(1.0F, 0.0F, 0.0F));
    still.step();
    moving.step();
    checkNear(still.facing(), UP);
    BOOST_CHECK_GT(glm::distance(moving.facing(), UP), 0.3F);
}

BOOST_AUTO_TEST_CASE(the_same_steps_give_the_same_pose) {
    const auto run = [] {
        Physics::Settings settings = swinging();
        settings.translation = glm::vec3(0.5F);
        settings.scale = 0.5F;
        settings.tuning.gravity = 10.0F;
        Figure figure(creature(settings));
        for (int count = 0; count < 200; count++) {
            const float time = static_cast<float>(count) * STEP;
            figure.pose.joints[BODY].translation = glm::vec3(std::sin(time * 3.0F), std::cos(time * 5.0F), time);
            figure.motion.place = glm::rotate(glm::mat4(1.0F), time, UP);
            figure.step();
        }
        return figure.out.worlds();
    };
    BOOST_CHECK(run() == run());
}

BOOST_AUTO_TEST_CASE(a_reset_leaves_no_swing) {
    Figure figure(creature(swinging()));
    figure.step();
    figure.pose.joints[BODY].translation.x = 1.0F;
    figure.step(3);
    figure.springs.reset();
    v3d::animation::solve(figure.skeleton, figure.pose, figure.springs, &figure.out);
    checkNear(figure.facing(), UP);
    // a jump just after it is not felt, and it had no velocity to go on with
    figure.motion.place = placed(glm::vec3(100.0F, 0.0F, 0.0F));
    figure.step(5);
    checkNear(figure.facing(), UP);
}

BOOST_AUTO_TEST_CASE(a_carry_keeps_the_swing_and_forgets_the_movement) {
    Figure stayed(creature(swinging()));
    Figure carried(creature(swinging()));
    for (Figure* figure : { &stayed, &carried }) {
        figure->step();
        figure->pose.joints[BODY].translation.x = 1.0F;
        figure->step(3);
    }
    carried.springs.carry();
    carried.motion.place = glm::rotate(placed(glm::vec3(100.0F, 7.0F, 0.0F)), 2.0F, UP);
    BOOST_CHECK_GT(glm::distance(stayed.facing(), UP), 0.1F);
    for (int count = 0; count < 10; count++) {
        stayed.step();
        carried.step();
        checkNear(carried.facing(), stayed.facing(), 1e-3F);
    }
}

BOOST_AUTO_TEST_CASE(a_stiff_spring_stays_stable) {
    Physics::Settings settings = swinging();
    settings.translation = glm::vec3(1.0F);
    settings.tuning.damping = 0.0F;
    settings.tuning.strength = 1e8F;
    Figure figure(creature(settings));
    figure.step();
    figure.pose.joints[BODY].translation.x = 1.0F;
    for (int count = 0; count < 2000; count++) {
        figure.step();
        BOOST_REQUIRE_LT(glm::distance(figure.at(), glm::vec3(1.0F, 2.0F, 0.0F)), 1.1F);
    }
}

BOOST_AUTO_TEST_CASE(drawing_moves_no_spring) {
    Figure drawn(creature(swinging()));
    Figure plain(creature(swinging()));
    for (Figure* figure : { &drawn, &plain }) {
        figure->step();
        figure->pose.joints[BODY].translation.x = 1.0F;
    }
    for (int count = 0; count < 10; count++) {
        const Springs before = drawn.springs;
        drawn.step();
        plain.step();
        const Solved stepped = drawn.out;
        for (const float alpha : { 0.0F, 0.5F, 1.0F }) {
            v3d::animation::solve(drawn.skeleton, drawn.pose, interpolate(before, drawn.springs, alpha), &drawn.out);
        }
        // the end of the step is drawn as it was stepped
        checkNear(drawn.facing(), glm::normalize(glm::vec3(stepped.world(TAIL)[1])), 1e-5F);
    }
    drawn.step();
    plain.step();
    BOOST_CHECK(drawn.out.worlds() == plain.out.worlds());
}

BOOST_AUTO_TEST_CASE(springs_are_drawn_between_steps) {
    Physics::Settings settings = swinging();
    settings.translation = glm::vec3(1.0F);
    Figure figure(creature(settings));
    figure.step();
    figure.pose.joints[BODY].translation.x = 1.0F;
    figure.step();
    const Springs before = figure.springs;
    const glm::vec3 from = figure.at();
    figure.step();
    const glm::vec3 to = figure.at();
    BOOST_CHECK_GT(glm::distance(from, to), 0.01F);
    v3d::animation::solve(figure.skeleton, figure.pose, interpolate(before, figure.springs, 0.25F), &figure.out);
    checkNear(figure.at(), glm::mix(from, to, 0.25F));

    // a reset is a cut, not a movement
    const Springs swung = figure.springs;
    figure.springs.reset();
    figure.step();
    v3d::animation::solve(figure.skeleton, figure.pose, interpolate(swung, figure.springs, 0.25F), &figure.out);
    checkNear(figure.at(), glm::vec3(1.0F, 2.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(a_spring_steps_at_a_weight_of_nothing) {
    Figure hidden(creature(swinging()));
    Figure shown(creature(swinging()));
    hidden.pose.constraints[0].numbers[Values::WEIGHT] = 0.0F;
    for (Figure* figure : { &hidden, &shown }) {
        figure->step();
        figure->pose.joints[BODY].translation.x = 1.0F;
        figure->step(3);
    }
    checkNear(hidden.facing(), UP);
    hidden.pose.constraints[0].numbers[Values::WEIGHT] = 1.0F;
    hidden.step();
    shown.step();
    checkNear(hidden.facing(), shown.facing());
    BOOST_CHECK_GT(glm::distance(shown.facing(), UP), 0.1F);
}

BOOST_AUTO_TEST_CASE(a_weight_shows_part_of_the_swing) {
    Physics::Settings settings = bobbing();
    settings.translation = glm::vec3(0.5F, 1.0F, 1.0F);
    settings.weight = 0.5F;
    Figure figure(creature(settings));
    Figure whole(creature(bobbing()));
    for (Figure* each : { &figure, &whole }) {
        each->step();
        each->pose.joints[BODY].translation = glm::vec3(1.0F, 1.0F, 0.0F);
        each->step();
    }
    const glm::vec3 rest(1.0F, 3.0F, 0.0F);
    checkNear(figure.at() - rest, (whole.at() - rest) * glm::vec3(0.25F, 0.5F, 0.5F));
}

BOOST_AUTO_TEST_CASE(a_constraint_turned_on_starts_at_rest) {
    Figure figure(creature(swinging()));
    figure.step();
    figure.pose.constraints[0].switches[Values::ON] = false;
    figure.pose.joints[BODY].translation.x = 1.0F;
    figure.step();
    checkNear(figure.facing(), UP);
    figure.pose.constraints[0].switches[Values::ON] = true;
    figure.step(3);
    checkNear(figure.facing(), UP);
}

BOOST_AUTO_TEST_CASE(inertia_is_how_much_of_a_movement_is_felt) {
    const auto behind = [](float inertia) {
        Physics::Settings settings = bobbing();
        settings.tuning.inertia = inertia;
        Figure figure(creature(settings));
        figure.step();
        figure.pose.joints[BODY].translation.x = 1.0F;
        figure.step();
        return 1.0F - figure.at().x;
    };
    BOOST_CHECK_SMALL(behind(0.0F), 1e-6F);
    BOOST_CHECK_GT(behind(1.0F), 0.9F);
    BOOST_CHECK_CLOSE(behind(0.5F), behind(1.0F) * 0.5F, 0.01F);
}

BOOST_AUTO_TEST_CASE(a_joint_without_inertia_keeps_its_swing_as_it_turns) {
    Physics::Settings settings = swinging();
    settings.tuning.inertia = 0.0F;
    settings.tuning.gravity = 0.0F;
    Figure figure(creature(settings));
    figure.step();
    figure.pose.joints[BODY].rotation = glm::angleAxis(1.0F, glm::vec3(0.0F, 0.0F, 1.0F));
    figure.step();
    checkNear(figure.facing(), glm::vec3(-std::sin(1.0F), std::cos(1.0F), 0.0F));
}

BOOST_AUTO_TEST_CASE(the_limit_bounds_the_movement_felt) {
    Physics::Settings settings = bobbing();
    settings.tuning.limit = 6.0F;
    settings.tuning.strength = 0.0F;
    settings.tuning.damping = 0.0F;
    Figure figure(creature(settings));
    figure.step();
    figure.motion.place = placed(glm::vec3(300.0F, -400.0F, 0.0F));
    figure.step();
    // a tenth of a unit is as far as the limit goes in a step
    checkNear(figure.at(), glm::vec3(-0.06F, 2.08F, 0.0F));
}

BOOST_AUTO_TEST_CASE(a_joint_stretches_along_its_length_alone) {
    Physics::Settings settings = swinging();
    settings.rotation = 0.0F;
    settings.scale = 1.0F;
    settings.tip = glm::vec3(0.0F, 2.0F, 0.0F);
    Figure figure(creature(settings));
    figure.step();
    figure.pose.joints[BODY].translation.y = -1.0F;
    figure.step();
    const glm::mat4& world = figure.out.world(TAIL);
    // its end stays nearly where it was, half as far away again
    BOOST_CHECK_GT(glm::length(glm::vec3(world[1])), 1.45F);
    BOOST_CHECK_LT(glm::length(glm::vec3(world[1])), 1.5F);
    BOOST_CHECK_CLOSE(glm::length(glm::vec3(world[0])), 1.0F, 1e-3F);
    BOOST_CHECK_CLOSE(figure.out.local(TAIL).scale.y, glm::length(glm::vec3(world[1])), 1e-3F);
    figure.step(300);
    BOOST_CHECK_CLOSE(glm::length(glm::vec3(world[1])), 1.0F, 1e-2F);
}

BOOST_AUTO_TEST_CASE(a_spring_follows_the_constraints_before_it) {
    Skeleton made = creature(bobbing());
    made.constraints.insert(made.constraints.begin(), Follow::make(TAIL, STAND));
    Figure figure(made);
    figure.step();
    checkNear(figure.at(), glm::vec3(4.0F, 0.0F, 0.0F));
    figure.pose.joints[STAND].translation.x = 5.0F;
    figure.step();
    BOOST_CHECK_LT(figure.at().x, 4.1F);
    figure.step(300);
    checkNear(figure.at(), glm::vec3(5.0F, 0.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(solving_without_springs_leaves_a_joint_at_rest) {
    const Skeleton made = creature(swinging());
    Solved out;
    v3d::animation::solve(made, v3d::animation::rest(made), &out);
    Skeleton bare = made;
    bare.constraints.clear();
    Solved plain;
    v3d::animation::solve(bare, v3d::animation::rest(bare), &plain);
    BOOST_CHECK(out.worlds() == plain.worlds());
}

BOOST_AUTO_TEST_CASE(a_step_of_no_length_moves_no_spring) {
    Figure figure(creature(swinging()));
    figure.step();
    figure.pose.joints[BODY].translation.x = 1.0F;
    for (const float seconds : { 0.0F, -1.0F, std::numeric_limits<float>::quiet_NaN() }) {
        figure.motion.seconds = seconds;
        figure.step();
        checkNear(figure.facing(), UP);
    }
    // the movement is felt by the next step that has a length
    figure.motion.seconds = STEP;
    figure.step();
    BOOST_CHECK_LT(figure.facing().x, -0.3F);
}

BOOST_AUTO_TEST_CASE(values_that_are_not_finite_leave_the_pose_finite) {
    Figure figure(creature(swinging()));
    figure.step();
    for (float& number : figure.pose.constraints[0].numbers) {
        number = std::numeric_limits<float>::quiet_NaN();
    }
    figure.pose.constraints[0].numbers[Values::WEIGHT] = 1.0F;
    figure.pose.joints[BODY].translation.x = 1.0F;
    figure.step(3);
    checkNear(figure.facing(), UP);
    figure.pose.constraints = v3d::animation::rest(figure.skeleton).constraints;
    figure.motion.place = glm::scale(glm::mat4(1.0F), glm::vec3(0.0F));
    figure.step(3);
    checkNear(figure.facing(), UP);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
