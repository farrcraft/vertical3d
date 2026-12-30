/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/rig/Joint.h>
#include <api/animation/rig/Pose.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/rig/Solved.h>
#include <api/animation/rig/attachment/Path.h>
#include <api/animation/rig/attachment/Point.h>
#include <api/animation/rig/constraint/Path.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec2.hpp>

namespace rig = v3d::animation::rig;
using rig::constraint::Path;
using v3d::animation::constraint::Layout;

namespace {

constexpr std::uint16_t BODY = 0;
constexpr std::uint16_t END = 1;
constexpr std::uint16_t FIRST = 2;
constexpr std::uint16_t LINKS = 4;

constexpr float RADIUS = 4.0F;

/**
 * How far a Bezier quarter circle's handles stand from its ends, as a share of the radius.
 **/
constexpr float HANDLE = 0.5522847F;

/**
 * A quarter circle about the origin from the x axis to the y axis.
 **/
rig::attachment::Path quarter() {
    rig::attachment::Path path;
    path.vertices.positions = { { RADIUS, -1.0F }, { RADIUS, 0.0F }, { RADIUS, RADIUS * HANDLE }, { RADIUS * HANDLE, RADIUS }, { 0.0F, RADIUS }, { -1.0F, RADIUS } };
    path.lengths = { RADIUS * glm::half_pi<float>() };
    return path;
}

/**
 * A line of 10 units along x, whose handles bunch its parameter up at the start.
 **/
rig::attachment::Path line() {
    rig::attachment::Path path;
    path.vertices.positions = { { 0.0F, 0.0F }, { 0.0F, 0.0F }, { 0.0F, 0.0F }, { 0.0F, 0.0F }, { 10.0F, 0.0F }, { 10.0F, 0.0F } };
    path.lengths = { 10.0F };
    return path;
}

/**
 * A square of 2 units a side from the origin, as a closed path of straight curves.
 **/
rig::attachment::Path square() {
    rig::attachment::Path path;
    const std::vector<glm::vec2> corners{ { 0.0F, 0.0F }, { 2.0F, 0.0F }, { 2.0F, 2.0F }, { 0.0F, 2.0F } };
    for (std::size_t corner = 0; corner < corners.size(); corner++) {
        const glm::vec2 at = corners[corner];
        path.vertices.positions.push_back(at + ((corners[(corner + 3) % 4] - at) / 3.0F));
        path.vertices.positions.push_back(at);
        path.vertices.positions.push_back(at + ((corners[(corner + 1) % 4] - at) / 3.0F));
    }
    path.lengths = { 2.0F, 2.0F, 2.0F, 2.0F };
    path.closed = true;
    return path;
}

/**
 * A body whose slot shows a path, a joint that can bend the path's end, and a chain of joints apart
 * from both that stands along x.
 **/
rig::Rig figure(const rig::attachment::Path& path) {
    rig::Rig made;
    made.joints.resize(FIRST + LINKS);
    made.joints[END].parent = BODY;
    made.joints[FIRST] = { .translation = glm::vec2(-6.0F, -1.0F), .length = 1.0F };
    for (std::uint16_t link = 1; link < LINKS; link++) {
        made.joints[FIRST + link] = { .parent = FIRST + link - 1, .translation = glm::vec2(1.0F, 0.0F), .length = 1.0F };
    }
    made.attachments = { path, rig::attachment::Point{} };
    made.slots.resize(1);
    made.slots[0] = { .joint = BODY, .names = { "path", "point" }, .attachment = 0 };
    made.skins.resize(1);
    made.skins[0].attachments = { { { std::uint16_t{ 0 }, std::uint16_t{ 0 } }, 0U }, { { std::uint16_t{ 0 }, std::uint16_t{ 1 } }, 1U } };
    return made;
}

Path::Settings along() {
    return { .name = "path", .joints = { 2, 3, 4, 5 }, .slot = 0 };
}

rig::Solved unsolved(const rig::Rig& made, const rig::Pose& pose) {
    rig::Solved out;
    rig::solve(made, pose, 0, &out);
    return out;
}

rig::Solved solved(rig::Rig made, const Path::Settings& settings) {
    made.constraints = { boost::make_shared<Path>(made, settings) };
    return unsolved(made, rig::rest(made));
}

glm::vec2 at(const rig::Solved& pose, std::size_t joint) {
    return glm::vec2(pose.world(joint)[2]);
}

/**
 * The way a joint's x axis points.
 **/
glm::vec2 heading(const rig::Solved& pose, std::size_t joint) {
    return glm::normalize(glm::vec2(pose.world(joint)[0]));
}

void checkNear(const glm::vec2& actual, const glm::vec2& expected) {
    BOOST_CHECK_SMALL(glm::distance(actual, expected), 2e-3F);
}

void checkSame(const rig::Solved& actual, const rig::Solved& expected) {
    BOOST_REQUIRE(actual.size() == expected.size());
    for (std::size_t joint = 0; joint < actual.size(); joint++) {
        BOOST_TEST((actual.world(joint) == expected.world(joint)));
    }
}

BOOST_AUTO_TEST_SUITE(constraint_rig_path_suite)

BOOST_AUTO_TEST_CASE(rig_joints_lie_on_a_quarter_circle_evenly_turned_along_it) {
    Path::Settings settings = along();
    settings.spacing = 1.0F / 3.0F;
    settings.layout.spacing = Layout::Measure::Fraction;
    const rig::Solved pose = solved(figure(quarter()), settings);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        const float angle = glm::half_pi<float>() * static_cast<float>(link) / 3.0F;
        BOOST_TEST_CONTEXT("link " << link) {
            checkNear(at(pose, FIRST + link), glm::vec2(std::cos(angle), std::sin(angle)) * RADIUS);
            checkNear(heading(pose, FIRST + link), glm::vec2(-std::sin(angle), std::cos(angle)));
        }
    }
}

BOOST_AUTO_TEST_CASE(a_rig_chain_keeps_each_joints_length_on_the_path) {
    Path::Settings settings = along();
    settings.layout.turn = Layout::Turn::Chain;
    const rig::Solved pose = solved(figure(quarter()), settings);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        const glm::vec2 tip = at(pose, FIRST + link) + glm::vec2(pose.world(FIRST + link)[0]);
        BOOST_TEST_CONTEXT("link " << link) {
            BOOST_CHECK_CLOSE(glm::length(at(pose, FIRST + link)), RADIUS, 1e-1F);
            // the last joint's own length aims it too
            BOOST_CHECK_CLOSE(glm::length(tip), RADIUS, 1e-1F);
            if (link + 1 < LINKS) {
                checkNear(at(pose, FIRST + link + 1), tip);
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(the_position_slides_rig_joints_along) {
    Path::Settings settings = along();
    settings.spacing = 0.5F;
    for (const float position : { 0.0F, 0.2F, 0.6F }) {
        settings.position = position;
        const rig::Solved pose = solved(figure(line()), settings);
        for (std::uint16_t link = 0; link < LINKS; link++) {
            checkNear(at(pose, FIRST + link), glm::vec2((position * 10.0F) + (0.5F * static_cast<float>(link)), 0.0F));
        }
    }
}

BOOST_AUTO_TEST_CASE(a_path_without_constant_speed_is_measured_by_its_own_lengths) {
    rig::attachment::Path path = line();
    path.constantSpeed = false;
    Path::Settings settings = along();
    settings.position = 0.5F;
    settings.spacing = 10.0F;
    const rig::Solved pose = solved(figure(path), settings);
    // half the parameter with both handles at the start is an eighth of the way
    checkNear(at(pose, FIRST), glm::vec2(1.25F, 0.0F));
    // past the end the distance is a true one
    checkNear(at(pose, FIRST + 1), glm::vec2(15.0F, 0.0F));

    path = square();
    path.constantSpeed = false;
    path.lengths = { 1.0F, 1.0F, 1.0F, 1.0F };
    settings.layout.position = Layout::Measure::Length;
    settings.position = -0.5F;
    settings.spacing = 1.0F;
    const rig::Solved round = solved(figure(path), settings);
    checkNear(at(round, FIRST), glm::vec2(0.0F, 1.0F));
    checkNear(at(round, FIRST + 1), glm::vec2(1.0F, 0.0F));
    checkNear(at(round, FIRST + 2), glm::vec2(2.0F, 1.0F));
}

BOOST_AUTO_TEST_CASE(rig_joints_go_round_a_closed_path) {
    Path::Settings settings = along();
    settings.position = 0.875F;
    settings.spacing = 2.0F;
    const rig::Solved pose = solved(figure(square()), settings);
    checkNear(at(pose, FIRST), glm::vec2(0.0F, 1.0F));
    checkNear(heading(pose, FIRST), glm::vec2(0.0F, -1.0F));
    checkNear(at(pose, FIRST + 1), glm::vec2(1.0F, 0.0F));
    checkNear(heading(pose, FIRST + 1), glm::vec2(1.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(a_path_follows_the_joints_that_move_it) {
    rig::attachment::Path path = line();
    path.vertices.influences.resize(6);
    for (std::size_t point = 0; point < 6; point++) {
        path.vertices.influences[point] = { { .joint = point < 3 ? BODY : END, .weight = 1.0F } };
    }
    path.vertices.positions[3] = glm::vec2(10.0F, 0.0F);
    rig::Rig made = figure(path);
    made.constraints = { boost::make_shared<Path>(made, along()) };
    BOOST_TEST((made.constraints[0]->constraint().reads == std::vector<std::uint16_t>{ BODY, END }));
    rig::Pose pose = rig::rest(made);
    pose.constraints[0].numbers[Path::POSITION] = 1.0F;
    pose.joints[END].translation = glm::vec2(-10.0F, 8.0F);
    const rig::Solved out = unsolved(made, pose);
    checkNear(at(out, FIRST), glm::vec2(0.0F, 8.0F));
    checkNear(heading(out, FIRST), glm::vec2(0.0F, 1.0F));
}

/**
 * The slot's joint moves a point of a weighted path that no joint has weight on.
 **/
BOOST_AUTO_TEST_CASE(a_path_reads_its_slots_joint_for_a_point_without_weight) {
    rig::attachment::Path path = square();
    path.vertices.influences.assign(path.vertices.positions.size(), { { .joint = END, .weight = 1.0F } });
    BOOST_TEST((Path(figure(path), along()).constraint().reads == std::vector<std::uint16_t>{ END }));
    path.vertices.influences[2] = {};
    BOOST_TEST((Path(figure(path), along()).constraint().reads == std::vector<std::uint16_t>{ BODY, END }));
}

BOOST_AUTO_TEST_CASE(a_path_reads_the_joints_that_move_it_but_those_it_poses) {
    rig::Rig made = figure(line());
    BOOST_TEST((Path(made, along()).constraint().reads == std::vector<std::uint16_t>{ BODY }));
    made.slots[0].joint = FIRST;
    BOOST_TEST(Path(made, along()).constraint().reads.empty());
}

BOOST_AUTO_TEST_CASE(an_offset_turns_each_joint_and_mirrors_with_the_path) {
    Path::Settings settings = along();
    settings.offset = glm::half_pi<float>();
    rig::Rig made = figure(line());
    checkNear(heading(solved(made, settings), FIRST), glm::vec2(0.0F, 1.0F));
    // turned over, the path runs the other way and the joint still stands on its upper side
    made.constraints = { boost::make_shared<Path>(made, settings) };
    rig::Pose pose = rig::rest(made);
    pose.joints[BODY].scale.x = -1.0F;
    checkNear(heading(unsolved(made, pose), FIRST), glm::vec2(0.0F, 1.0F));
}

BOOST_AUTO_TEST_CASE(a_rig_weight_lands_between_the_two_poses) {
    Path::Settings settings = along();
    settings.weight = 0.5F;
    settings.offset = glm::half_pi<float>();
    settings.spacing = 1.0F;
    const rig::Solved pose = solved(figure(line()), settings);
    const float half = std::sqrt(0.5F);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        checkNear(at(pose, FIRST + link), glm::vec2(static_cast<float>(link) - 3.0F, -0.5F));
        checkNear(heading(pose, FIRST + link), glm::vec2(half, half));
    }
    settings.weight = 1.0F;
    settings.translation = glm::vec2(0.0F, 1.0F);
    settings.rotation = 0.0F;
    const rig::Solved risen = solved(figure(line()), settings);
    checkNear(at(risen, FIRST), glm::vec2(-6.0F, 0.0F));
    checkNear(heading(risen, FIRST), glm::vec2(1.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(a_slot_that_shows_no_path_changes_nothing) {
    rig::Rig made = figure(line());
    const rig::Solved before = unsolved(made, rig::rest(made));
    made.constraints = { boost::make_shared<Path>(made, along()) };
    rig::Pose pose = rig::rest(made);
    for (const std::int32_t shown : { -1, 1 }) {
        pose.slots[0].attachment = shown;
        checkSame(unsolved(made, pose), before);
    }
    Path::Settings missing = along();
    missing.slot = 7;
    checkSame(solved(figure(line()), missing), before);

    // a joint only another skin owns takes the slot and its path with it
    pose.slots[0].attachment = 0;
    made.skins.resize(2);
    made.skins[1].joints = { BODY };
    checkSame(unsolved(made, pose), before);
}

BOOST_AUTO_TEST_CASE(a_path_that_makes_no_curve_changes_nothing) {
    const rig::Rig sound = figure(line());
    const rig::Solved before = unsolved(sound, rig::rest(sound));
    rig::attachment::Path path = line();
    path.vertices.positions.resize(3);
    checkSame(solved(figure(path), along()), before);
    path.vertices.positions.assign(6, glm::vec2(1.0F));
    checkSame(solved(figure(path), along()), before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
