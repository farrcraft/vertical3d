/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/curve/Bezier.h>
#include <api/curve/CatmullRom.h>
#include <api/curve/Curve.h>
#include <api/curve/Measured.h>
#include <api/curve/Nurbs.h>
#include <api/curve/Poly.h>

#include <cmath>
#include <limits>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/gtc/constants.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::curve::Bezier;
using v3d::curve::CatmullRom;
using v3d::curve::Curve;
using v3d::curve::Measured;
using v3d::curve::Nurbs;
using v3d::curve::Poly;

constexpr float CLOSE = 1e-4F;

void checkNear(const glm::vec3& actual, const glm::vec3& expected) {
    BOOST_CHECK_SMALL(glm::distance(actual, expected), CLOSE);
}

/**
 * A quarter circle about the origin from the x axis to the y axis.
 **/
Curve quarter(float radius) {
    Nurbs nurbs;
    nurbs.order = 3;
    nurbs.points = { { radius, 0.0F, 0.0F }, { radius, radius, 0.0F }, { 0.0F, radius, 0.0F } };
    nurbs.weights = { 1.0F, std::sqrt(0.5F), 1.0F };
    return { .shape = nurbs, .closed = false };
}

Curve square() {
    return { .shape = Poly{ .points = { glm::vec3(0.0F), { 2.0F, 0.0F, 0.0F }, { 2.0F, 2.0F, 0.0F }, { 0.0F, 2.0F, 0.0F } } }, .closed = true };
}

BOOST_AUTO_TEST_SUITE(measured_suite)

BOOST_AUTO_TEST_CASE(a_length_along_a_straight_curve_gives_the_point_there) {
    // the handles bunch the parameter up at the start, which a length does not see
    Bezier bezier;
    bezier.points = { { .position = glm::vec3(1.0F, 0.0F, 0.0F), .left = glm::vec3(1.0F, 0.0F, 0.0F), .right = glm::vec3(1.0F, 0.0F, 0.0F) },
        { .position = glm::vec3(1.0F, 10.0F, 0.0F), .left = glm::vec3(1.0F, 3.0F, 0.0F), .right = glm::vec3(1.0F, 10.0F, 0.0F) } };
    const Measured measured({ .shape = bezier, .closed = false });
    BOOST_CHECK_CLOSE(measured.length(), 10.0F, 1e-3F);
    for (const float distance : { 0.0F, 0.5F, 2.5F, 5.0F, 9.0F, 10.0F }) {
        BOOST_TEST_CONTEXT("distance " << distance) {
            checkNear(measured.at(distance).position, glm::vec3(1.0F, distance, 0.0F));
            checkNear(measured.at(distance).direction, glm::vec3(0.0F, 1.0F, 0.0F));
        }
    }
}

BOOST_AUTO_TEST_CASE(a_length_along_a_quarter_circle_is_its_angle) {
    constexpr float RADIUS = 3.0F;
    const Measured measured(quarter(RADIUS));
    BOOST_CHECK_CLOSE(measured.length(), RADIUS * glm::half_pi<float>(), 1e-3F);
    for (int step = 0; step <= 10; step++) {
        const float angle = glm::half_pi<float>() * static_cast<float>(step) / 10.0F;
        BOOST_TEST_CONTEXT("angle " << angle) {
            const Measured::Place place = measured.at(angle * RADIUS);
            checkNear(place.position, glm::vec3(std::cos(angle), std::sin(angle), 0.0F) * RADIUS);
            // the cubic pieces that stand for the arc miss its direction by more than its place
            BOOST_CHECK_SMALL(glm::distance(place.direction, glm::vec3(-std::sin(angle), std::cos(angle), 0.0F)), 5e-4F);
        }
    }
}

BOOST_AUTO_TEST_CASE(every_type_of_curve_is_measured) {
    const std::vector<glm::vec3> points{ glm::vec3(0.0F), { 1.0F, 0.0F, 0.0F }, { 2.0F, 0.0F, 0.0F }, { 3.0F, 0.0F, 0.0F } };
    checkNear(Measured({ .shape = Poly{ .points = points }, .closed = false }).at(1.25F).position, glm::vec3(1.25F, 0.0F, 0.0F));
    checkNear(Measured({ .shape = CatmullRom{ .points = points }, .closed = false }).at(1.25F).position, glm::vec3(1.25F, 0.0F, 0.0F));
    Nurbs nurbs;
    nurbs.order = 4;
    nurbs.points = points;
    checkNear(Measured({ .shape = nurbs, .closed = false }).at(1.25F).position, glm::vec3(1.25F, 0.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(a_closed_catmull_rom_curve_is_measured_from_its_first_point) {
    const CatmullRom round{ .points = { { 1.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { -1.0F, 0.0F, 0.0F }, { 0.0F, -1.0F, 0.0F } } };
    const Measured measured({ .shape = round, .closed = true });
    BOOST_TEST(measured.segments() == 4U);
    checkNear(measured.at(0.0F).position, round.points[0]);
    checkNear(measured.at(measured.length() * 0.25F).position, round.points[1]);
    checkNear(measured.at(measured.length() * 0.75F).position, round.points[3]);
}

BOOST_AUTO_TEST_CASE(an_open_curve_goes_on_straight_past_its_ends) {
    const Measured measured(quarter(1.0F));
    checkNear(measured.at(-2.0F).position, glm::vec3(1.0F, -2.0F, 0.0F));
    checkNear(measured.at(measured.length() + 2.0F).position, glm::vec3(-2.0F, 1.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(a_closed_curve_goes_round_again) {
    const Measured measured(square());
    BOOST_TEST(measured.closed());
    BOOST_CHECK_CLOSE(measured.length(), 8.0F, 1e-3F);
    checkNear(measured.at(7.0F).position, glm::vec3(0.0F, 1.0F, 0.0F));
    checkNear(measured.at(9.0F).position, glm::vec3(1.0F, 0.0F, 0.0F));
    checkNear(measured.at(-1.0F).position, glm::vec3(0.0F, 1.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(points_on_top_of_each_other_are_passed_over) {
    const Poly doubled{ .points = { glm::vec3(0.0F), glm::vec3(0.0F), { 1.0F, 0.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F }, { 1.0F, 1.0F, 0.0F } } };
    const Measured measured({ .shape = doubled, .closed = false });
    checkNear(measured.at(0.0F).direction, glm::vec3(1.0F, 0.0F, 0.0F));
    checkNear(measured.at(1.5F).position, glm::vec3(1.0F, 0.5F, 0.0F));
    checkNear(measured.at(2.0F).direction, glm::vec3(0.0F, 1.0F, 0.0F));
}

BOOST_AUTO_TEST_CASE(a_curve_with_no_length_has_no_direction) {
    const Measured measured({ .shape = Poly{ .points = { glm::vec3(2.0F), glm::vec3(2.0F) } }, .closed = false });
    BOOST_TEST(measured.length() == 0.0F);
    checkNear(measured.at(1.0F).position, glm::vec3(2.0F));
    checkNear(measured.at(1.0F).direction, glm::vec3(0.0F));
}

BOOST_AUTO_TEST_CASE(a_distance_that_is_not_finite_is_the_start) {
    const Measured measured(quarter(1.0F));
    for (const float distance : { std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN() }) {
        checkNear(measured.at(distance).position, glm::vec3(1.0F, 0.0F, 0.0F));
    }
}

BOOST_AUTO_TEST_CASE(a_segments_parameter_gives_the_length_to_it) {
    const Measured measured(square());
    BOOST_TEST(measured.segments() == 4U);
    BOOST_CHECK_CLOSE(measured.along(1, 0.0F), 2.0F, 1e-3F);
    BOOST_CHECK_CLOSE(measured.along(1, 0.3F), 2.6F, 1e-3F);
    BOOST_CHECK_CLOSE(measured.along(3, 1.0F), 8.0F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_straight_distance_is_reached_across_the_curve) {
    const Measured arc(quarter(1.0F));
    // a chord as long as the radius spans a sixth of a circle
    BOOST_CHECK_CLOSE(arc.reach(0.2F, 1.0F), 0.2F + (glm::pi<float>() / 3.0F), 1e-2F);

    const Measured measured(square());
    // across the first corner, and then the first of the two places on the far side
    BOOST_CHECK_CLOSE(measured.reach(1.0F, std::sqrt(2.0F)), 3.0F, 1e-2F);
    // nothing on the square is this far from its corner
    BOOST_CHECK_CLOSE(measured.reach(0.0F, 3.0F), 3.0F, 1e-3F);
}

BOOST_AUTO_TEST_CASE(a_distance_past_an_open_curves_end_is_reached_along_its_line) {
    const Measured measured({ .shape = Poly{ .points = { glm::vec3(0.0F), { 1.0F, 0.0F, 0.0F } } }, .closed = false });
    BOOST_CHECK_CLOSE(measured.reach(0.5F, 4.0F), 4.5F, 1e-3F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
