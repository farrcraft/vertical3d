/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/item/lattice/Cage.h>

#include <cstddef>
#include <optional>
#include <string>

#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::scene::item::lattice::Cage;
using v3d::editor::scene::item::lattice::Counts;
using v3d::editor::scene::item::lattice::INTERPOLATIONS;
using v3d::editor::scene::item::lattice::Interpolation;

BOOST_AUTO_TEST_SUITE(lattice_cage_test)

/**
 * The points are numbered along x first, then y, then z, and stand evenly through a box of size 1.
 **/
BOOST_AUTO_TEST_CASE(points_stand_evenly_through_the_box) {
    const Cage cage({ 2, 3, 5 });
    BOOST_CHECK_EQUAL(cage.size(), 30U);
    BOOST_CHECK(cage.resting());
    BOOST_CHECK(cage.rest(0) == glm::vec3(-0.5F));
    BOOST_CHECK(cage.rest(1) == glm::vec3(0.5F, -0.5F, -0.5F));
    BOOST_CHECK(cage.rest(2) == glm::vec3(-0.5F, 0.0F, -0.5F));
    BOOST_CHECK(cage.rest(6) == glm::vec3(-0.5F, -0.5F, -0.25F));
    BOOST_CHECK(cage.rest(29) == glm::vec3(0.5F));
    BOOST_CHECK_EQUAL(cage.at({ 1, 2, 4 }), 29U);
    BOOST_CHECK_EQUAL(cage.at({ 0, 1, 0 }), 2U);
}

/**
 * Every number of every point has one path, and a path that is not written as one names none.
 **/
BOOST_AUTO_TEST_CASE(a_number_has_one_path) {
    for (const std::size_t point : { 0U, 7U, 4095U }) {
        for (int axis = 0; axis < 3; axis++) {
            const std::optional<Cage::Part> part = Cage::partAt(Cage::path({ .point = point, .axis = axis }));
            BOOST_REQUIRE(part.has_value());
            const Cage::Part found = part.value_or(Cage::Part{});
            BOOST_CHECK_EQUAL(found.point, point);
            BOOST_CHECK_EQUAL(found.axis, axis);
        }
    }
    for (const std::string path : { "point.01.x", "point.1", "point.1.w", "point..x", "point.1.xy", "point.-1.x", "points.1.x", "translation.x",
             "point.99999999999999999999999.x" }) {
        BOOST_TEST_CONTEXT(path) {
            BOOST_CHECK(!Cage::partAt(path));
        }
    }
}

/**
 * Trilinear passes through each point, and B-spline takes a share of each near it. The sides of the
 * box are the ends of both.
 **/
BOOST_AUTO_TEST_CASE(offsets_are_blended_between_points) {
    Cage cage({ 3, 3, 3 }, Interpolation::Trilinear);
    const std::size_t middle = cage.at({ 1, 1, 1 });
    cage.offset(middle, glm::vec3(0.0F, 0.0F, 1.0F));
    BOOST_CHECK_CLOSE(cage.displacement(glm::dvec3(0.0)).z, 1.0, 1e-6);
    BOOST_CHECK_CLOSE(cage.displacement(glm::dvec3(0.25, 0.0, 0.0)).z, 0.5, 1e-6);
    BOOST_CHECK_CLOSE(cage.displacement(glm::dvec3(0.25, 0.25, 0.25)).z, 0.125, 1e-6);
    BOOST_CHECK_EQUAL(cage.displacement(glm::dvec3(0.5, 0.0, 0.0)).z, 0.0);

    cage.interpolation(Interpolation::BSpline);
    BOOST_CHECK_CLOSE(cage.displacement(glm::dvec3(0.0)).z, 8.0 / 27.0, 1e-6);
    BOOST_CHECK_CLOSE(cage.displacement(glm::dvec3(0.5, 0.0, 0.0)).z, 1.0 / 6.0 * 4.0 / 9.0, 1e-6);
}

/**
 * All the points moved by one offset move every place in the box by it, whatever blends them.
 **/
BOOST_AUTO_TEST_CASE(a_whole_lattice_moves_as_one) {
    for (const Interpolation interpolation : INTERPOLATIONS) {
        Cage cage({ 2, 4, 3 }, interpolation);
        for (std::size_t point = 0; point < cage.size(); point++) {
            cage.offset(point, glm::vec3(1.0F, 2.0F, 3.0F));
        }
        for (const glm::dvec3& place : { glm::dvec3(-0.5), glm::dvec3(0.5), glm::dvec3(0.1, -0.3, 0.45), glm::dvec3(0.0) }) {
            BOOST_CHECK_SMALL(glm::length(cage.displacement(place) - glm::dvec3(1.0, 2.0, 3.0)), 1e-9);
        }
    }
}

/**
 * Other counts keep the shape. Trilinear keeps it exactly when each old point has a new one in its
 * place.
 **/
BOOST_AUTO_TEST_CASE(other_counts_take_up_the_shape) {
    Cage cage({ 2, 2, 2 }, Interpolation::Trilinear);
    cage.offset(7, glm::vec3(0.5F, 0.0F, 0.0F));
    const Cage more = cage.resized({ 3, 3, 3 });
    BOOST_CHECK((more.counts() == Counts{ 3, 3, 3 }));
    BOOST_CHECK(more.interpolation() == Interpolation::Trilinear);
    BOOST_CHECK(more.offset(26) == glm::vec3(0.5F, 0.0F, 0.0F));
    for (const glm::dvec3& place : { glm::dvec3(0.1, -0.3, 0.45), glm::dvec3(0.4, 0.4, 0.2), glm::dvec3(0.5) }) {
        BOOST_CHECK_SMALL(glm::length(more.displacement(place) - cage.displacement(place)), 1e-6);
    }
    BOOST_CHECK(Cage({ 4, 4, 4 }).resized({ 2, 3, 16 }).resting());

    BOOST_CHECK(!Cage::valid({ 1, 3, 3 }));
    BOOST_CHECK(!Cage::valid({ 3, 3, 17 }));
    BOOST_CHECK(Cage::valid({ 2, 16, 3 }));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
