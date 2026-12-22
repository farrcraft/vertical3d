/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Pose.h>
#include <api/animation/Skeleton.h>
#include <api/animation/Solved.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Layout.h>
#include <api/animation/constraint/Path.h>
#include <api/curve/Bezier.h>
#include <api/curve/Curve.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <variant>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

using v3d::animation::Skeleton;
using v3d::animation::Solved;
using v3d::animation::constraint::Layout;
using v3d::animation::constraint::Path;

namespace {

constexpr std::uint16_t TRACK = 0;
constexpr std::uint16_t FIRST = 1;
constexpr std::uint16_t LINKS = 5;

constexpr float RADIUS = 4.0F;

/**
 * A track, and a chain of joints beside it that stands along y, each a unit above the last.
 **/
Skeleton tail() {
    Skeleton made;
    made.joints.resize(FIRST + LINKS);
    made.joints[FIRST].translation = glm::vec3(-3.0F, 0.0F, 0.0F);
    for (std::uint16_t link = 1; link < LINKS; link++) {
        made.joints[FIRST + link] = { .parent = FIRST + link - 1, .translation = glm::vec3(0.0F, 1.0F, 0.0F) };
    }
    return made;
}

/**
 * A quarter circle about the track from the x axis to the y axis.
 **/
v3d::curve::Curve quarter() {
    v3d::curve::Nurbs nurbs;
    nurbs.order = 3;
    nurbs.points = { { RADIUS, 0.0F, 0.0F }, { RADIUS, RADIUS, 0.0F }, { 0.0F, RADIUS, 0.0F } };
    nurbs.weights = { 1.0F, std::sqrt(0.5F), 1.0F };
    return { .shape = nurbs, .closed = false };
}

v3d::curve::Curve line() {
    return { .shape = v3d::curve::Poly{ .points = { glm::vec3(0.0F), { 10.0F, 0.0F, 0.0F } } }, .closed = false };
}

Path::Settings along(const v3d::curve::Curve& curve) {
    return { .name = "path", .joints = { 1, 2, 3, 4, 5 }, .target = TRACK, .curve = curve };
}

Solved solved(Skeleton made, const Path::Settings& settings) {
    made.constraints = { boost::make_shared<Path>(settings) };
    Solved out;
    v3d::animation::solve(made, v3d::animation::rest(made), &out);
    return out;
}

glm::vec3 at(const Solved& pose, std::size_t joint) {
    return glm::vec3(pose.world(joint)[3]);
}

/**
 * The way a joint's y axis points.
 **/
glm::vec3 heading(const Solved& pose, std::size_t joint) {
    return glm::normalize(glm::vec3(pose.world(joint)[1]));
}

void checkNear(const glm::vec3& actual, const glm::vec3& expected) {
    BOOST_CHECK_SMALL(glm::distance(actual, expected), 1e-3F);
}

void checkSame(const Solved& actual, const Solved& expected) {
    BOOST_REQUIRE(actual.size() == expected.size());
    for (std::size_t joint = 0; joint < actual.size(); joint++) {
        BOOST_TEST((actual.world(joint) == expected.world(joint)));
    }
}

BOOST_AUTO_TEST_SUITE(constraint_path_suite)

BOOST_AUTO_TEST_CASE(joints_lie_on_a_quarter_circle_evenly_turned_along_it) {
    Path::Settings settings = along(quarter());
    settings.spacing = 0.25F;
    settings.layout.spacing = Layout::Measure::Fraction;
    const Solved pose = solved(tail(), settings);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        const float angle = glm::half_pi<float>() * 0.25F * static_cast<float>(link);
        BOOST_TEST_CONTEXT("link " << link) {
            checkNear(at(pose, FIRST + link), glm::vec3(std::cos(angle), std::sin(angle), 0.0F) * RADIUS);
            checkNear(heading(pose, FIRST + link), glm::vec3(-std::sin(angle), std::cos(angle), 0.0F));
        }
    }
}

BOOST_AUTO_TEST_CASE(the_position_slides_the_joints_along) {
    Path::Settings settings = along(line());
    settings.spacing = 0.5F;
    settings.layout.position = Layout::Measure::Length;
    settings.position = 3.0F;
    const Solved lengths = solved(tail(), settings);
    settings.layout.position = Layout::Measure::Fraction;
    settings.position = 0.6F;
    const Solved fractions = solved(tail(), settings);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        checkNear(at(lengths, FIRST + link), glm::vec3(3.0F + (0.5F * static_cast<float>(link)), 0.0F, 0.0F));
        checkNear(at(fractions, FIRST + link), glm::vec3(6.0F + (0.5F * static_cast<float>(link)), 0.0F, 0.0F));
    }
}

BOOST_AUTO_TEST_CASE(a_chain_keeps_each_joints_length_on_the_curve) {
    Skeleton made = tail();
    made.joints[FIRST + 2].translation.y = 1.5F;
    Path::Settings settings = along(quarter());
    settings.layout.turn = Layout::Turn::Chain;
    const Solved pose = solved(made, settings);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        BOOST_TEST_CONTEXT("link " << link) {
            BOOST_CHECK_CLOSE(glm::length(at(pose, FIRST + link)), RADIUS, 1e-1F);
            if (link + 1 < LINKS) {
                const glm::vec3 across = at(pose, FIRST + link + 1) - at(pose, FIRST + link);
                BOOST_CHECK_CLOSE(glm::length(across), link == 1 ? 1.5F : 1.0F, 1e-1F);
                checkNear(heading(pose, FIRST + link), glm::normalize(across));
                // the joint above alone puts the next where it stands
                checkNear(pose.local(FIRST + link + 1).translation, made.joints[FIRST + link + 1].translation);
            }
        }
    }
    // the last turns the way the curve runs
    const glm::vec3 end = at(pose, FIRST + LINKS - 1) / RADIUS;
    checkNear(heading(pose, FIRST + LINKS - 1), glm::vec3(-end.y, end.x, 0.0F));
}

BOOST_AUTO_TEST_CASE(a_spacing_leaves_a_gap_between_a_chains_joints) {
    Path::Settings settings = along(line());
    settings.layout.turn = Layout::Turn::Chain;
    settings.spacing = 0.25F;
    const Solved pose = solved(tail(), settings);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        checkNear(at(pose, FIRST + link), glm::vec3(1.25F * static_cast<float>(link), 0.0F, 0.0F));
    }
}

BOOST_AUTO_TEST_CASE(the_curve_moves_with_its_joint) {
    Skeleton made = tail();
    made.joints[TRACK] = { .translation = glm::vec3(0.0F, 0.0F, 5.0F), .rotation = glm::angleAxis(glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F)), .scale = glm::vec3(2.0F) };
    Path::Settings settings = along(line());
    settings.position = 0.5F;
    settings.spacing = 1.0F;
    const Solved pose = solved(made, settings);
    // the line runs up from the track, and is twice as long in the skeleton's space
    for (std::uint16_t link = 0; link < LINKS; link++) {
        checkNear(at(pose, FIRST + link), glm::vec3(0.0F, 10.0F + static_cast<float>(link), 5.0F));
        checkNear(heading(pose, FIRST + link), glm::vec3(0.0F, 1.0F, 0.0F));
    }
}

BOOST_AUTO_TEST_CASE(a_weight_lands_each_joint_between_the_two_poses) {
    Path::Settings settings = along(line());
    settings.spacing = 1.0F;
    settings.weight = 0.5F;
    const Solved pose = solved(tail(), settings);
    const float half = std::sqrt(0.5F);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        const float step = static_cast<float>(link);
        BOOST_TEST_CONTEXT("link " << link) {
            checkNear(at(pose, FIRST + link), glm::vec3((step - 3.0F) * 0.5F, step * 0.5F, 0.0F));
            checkNear(heading(pose, FIRST + link), glm::vec3(half, half, 0.0F));
        }
    }
}

BOOST_AUTO_TEST_CASE(translation_and_rotation_are_weighed_alone) {
    Path::Settings settings = along(line());
    settings.joints = { FIRST };
    settings.position = 0.5F;
    settings.translation = glm::vec3(0.0F, 1.0F, 1.0F);
    const Solved turned = solved(tail(), settings);
    checkNear(at(turned, FIRST), glm::vec3(-3.0F, 0.0F, 0.0F));
    checkNear(heading(turned, FIRST), glm::vec3(1.0F, 0.0F, 0.0F));
    settings.translation = glm::vec3(1.0F);
    settings.rotation = 0.0F;
    const Solved moved = solved(tail(), settings);
    checkNear(at(moved, FIRST), glm::vec3(5.0F, 0.0F, 0.0F));
    checkNear(heading(moved, FIRST), glm::vec3(0.0F, 1.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(joints_keep_their_scale_and_do_not_twist_along_a_curve_in_space) {
    Skeleton made = tail();
    made.joints[FIRST].scale = glm::vec3(2.0F, 1.0F, 0.5F);
    // up, then across, then towards the viewer, so each joint turns about another axis
    const v3d::curve::Poly steps{ .points = { glm::vec3(0.0F), { 0.0F, 2.0F, 0.0F }, { 2.0F, 2.0F, 0.0F }, { 2.0F, 2.0F, 2.0F } } };
    Path::Settings settings = along({ .shape = steps, .closed = false });
    settings.joints = { 1, 2, 3 };
    settings.position = 1.0F;
    settings.layout.position = Layout::Measure::Length;
    settings.spacing = 2.0F;
    const Solved pose = solved(made, settings);
    checkNear(heading(pose, 1), glm::vec3(0.0F, 1.0F, 0.0F));
    checkNear(heading(pose, 2), glm::vec3(1.0F, 0.0F, 0.0F));
    checkNear(heading(pose, 3), glm::vec3(0.0F, 0.0F, 1.0F));
    // turning about z leaves z, and turning from x to z then takes z to minus x
    checkNear(glm::vec3(pose.world(2)[2]), glm::vec3(0.0F, 0.0F, 0.5F));
    checkNear(glm::vec3(pose.world(3)[2]), glm::vec3(-0.5F, 0.0F, 0.0F));
    BOOST_CHECK_CLOSE(glm::length(glm::vec3(pose.world(3)[0])), 2.0F, 1e-2F);
}

BOOST_AUTO_TEST_CASE(a_curve_that_cannot_be_followed_changes_nothing) {
    const Skeleton made = tail();
    Path::Settings settings = along(line());
    settings.weight = 0.0F;
    const Solved unsolved = solved(made, settings);
    checkSame(solved(made, along({})), unsolved);
    const glm::vec3 spot(1.0F);
    checkSame(solved(made, along({ .shape = v3d::curve::Poly{ .points = { spot, spot } }, .closed = false })), unsolved);
}

BOOST_AUTO_TEST_CASE(numbers_that_are_not_finite_are_taken_as_nothing) {
    Path::Settings settings = along(line());
    settings.position = std::numeric_limits<float>::quiet_NaN();
    settings.spacing = std::numeric_limits<float>::infinity();
    const Solved pose = solved(tail(), settings);
    for (std::uint16_t link = 0; link < LINKS; link++) {
        checkNear(at(pose, FIRST + link), glm::vec3(0.0F));
    }
}

BOOST_AUTO_TEST_CASE(a_path_lists_its_values_and_its_joints) {
    Path::Settings settings = along(line());
    settings.position = 0.25F;
    settings.spacing = 2.0F;
    settings.translation = glm::vec3(0.1F, 0.2F, 0.3F);
    settings.rotation = 0.4F;
    const Path path(settings);
    const v3d::animation::constraint::Constraint& held = path.constraint();
    BOOST_TEST((held.reads == std::vector<std::uint16_t>{ TRACK }));
    BOOST_TEST((held.writes == settings.joints));
    BOOST_REQUIRE(held.numbers.size() == 7U);
    BOOST_TEST(held.numbers[Path::POSITION] == 0.25F);
    BOOST_TEST(held.numbers[Path::SPACING] == 2.0F);
    BOOST_TEST(held.numbers[Path::TRANSLATION + 2] == 0.3F);
    BOOST_TEST(held.numbers[Path::ROTATION] == 0.4F);
}

BOOST_AUTO_TEST_CASE(a_curve_goes_through_the_points_a_file_gives) {
    // a handle, a point and a handle each, along x and then up
    const std::vector<glm::vec3> points{ { -1.0F, 0.0F, 0.0F }, { 0.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F },
        { 3.0F, 1.0F, 0.0F }, { 3.0F, 2.0F, 0.0F }, { 3.0F, 3.0F, 0.0F } };
    const auto made = Path::through(points, true);
    BOOST_REQUIRE(made.has_value());
    BOOST_TEST(made->closed);
    const auto* bezier = std::get_if<v3d::curve::Bezier>(&made->shape);
    BOOST_REQUIRE(bezier != nullptr);
    BOOST_REQUIRE(bezier->points.size() == 2U);
    checkNear(bezier->points[0].left, points[0]);
    checkNear(bezier->points[0].position, points[1]);
    checkNear(bezier->points[0].right, points[2]);
    checkNear(bezier->points[1].left, points[3]);
    checkNear(bezier->points[1].position, points[4]);
    checkNear(bezier->points[1].right, points[5]);
}

BOOST_AUTO_TEST_CASE(points_that_make_no_curve_are_refused) {
    const std::vector<glm::vec3> points(6, glm::vec3(1.0F));
    BOOST_TEST(Path::through(points, false).has_value());
    BOOST_TEST(!Path::through(std::span(points).first(5), false).has_value());
    BOOST_TEST(!Path::through(std::span(points).first(3), false).has_value());
    BOOST_TEST(!Path::through({}, false).has_value());
    std::vector<glm::vec3> broken = points;
    broken[1].x = std::numeric_limits<float>::quiet_NaN();
    BOOST_TEST(!Path::through(broken, false).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
