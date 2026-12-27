/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Index.h>
#include <api/brep/Primitives.h>
#include <api/brep/Vertex.h>
#include <api/brep/weight/brush/Brush.h>
#include <api/brep/weight/brush/Coat.h>
#include <api/brep/weight/brush/Eye.h>
#include <api/brep/weight/brush/Paint.h>
#include <api/brep/weight/brush/Reflection.h>
#include <api/brep/weight/brush/Stroke.h>
#include <api/brep/weight/Influence.h>
#include <api/type/geometry/Plane.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <vector>

#include "Weighted.h"

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

namespace brush = v3d::brep::weight::brush;
namespace weight = v3d::brep::weight;

using v3d::brep::BRep;
using v3d::brep::Index;
using brush::Brush;
using brush::Eye;
using weight::Influences;
using weight::tests::graded;
using weight::tests::holds;
using weight::tests::refusal;
using weight::tests::strip;

constexpr float NOT_A_NUMBER = std::numeric_limits<float>::quiet_NaN();
constexpr glm::mat4 STILL(1.0F);

/**
 * A mesh made from polygons, each a loop of points.
 **/
boost::shared_ptr<BRep> meshed(const std::vector<std::vector<glm::vec3>>& polygons) {
    const auto made = v3d::brep::build::mesh(v3d::brep::build::Polygons::of(polygons), v3d::brep::build::Options{});
    BOOST_REQUIRE(made.has_value());
    return made->mesh;
}

/**
 * The share a stroke through some places gives each vertex.
 **/
std::vector<float> stroked(const BRep& mesh, const Brush& brush, const std::vector<glm::vec3>& places, const std::optional<Eye>& eye = std::nullopt,
    const glm::mat4& world = STILL) {
    auto stroke = brush::Stroke::on(mesh, world, brush, eye);
    BOOST_REQUIRE_MESSAGE(stroke.has_value(), refusal(stroke));
    for (const glm::vec3& place : places) {
        BOOST_REQUIRE_EQUAL(refusal(stroke->to(place)), "");
    }
    return stroke->shares();
}

/**
 * The places of the vertices some shares reach.
 **/
std::set<std::array<float, 3>> reached(const BRep& mesh, const std::vector<float>& shares) {
    std::set<std::array<float, 3>> found;
    for (Index vertex = 0; vertex < shares.size(); vertex++) {
        if (shares[vertex] > 0.0F) {
            const glm::vec3 point = mesh.vertex(vertex)->point();
            found.insert({ point.x, point.y, point.z });
        }
    }
    return found;
}

/**
 * A row of squares one wide along x from 0, between two heights.
 **/
std::vector<std::vector<glm::vec3>> row(std::size_t count, const glm::vec2& heights) {
    std::vector<std::vector<glm::vec3>> squares;
    for (std::size_t square = 0; square < count; square++) {
        const float x = static_cast<float>(square);
        squares.push_back({ { x, heights.x, 0.0F }, { x, heights.y, 0.0F }, { x + 1.0F, heights.y, 0.0F }, { x + 1.0F, heights.x, 0.0F } });
    }
    return squares;
}

/**
 * Shares for the strip's six vertices that are 0 but for some of them.
 **/
std::vector<float> only(const std::vector<Index>& vertices, float share = 1.0F) {
    std::vector<float> shares(6, 0.0F);
    for (const Index vertex : vertices) {
        shares[vertex] = share;
    }
    return shares;
}

BOOST_AUTO_TEST_CASE(brush_falloffs_test) {
    Brush brush{ .falloff = Brush::Falloff::Smooth, .radius = 2.0F };
    BOOST_CHECK_EQUAL(brush.share(0.0F), 1.0F);
    BOOST_CHECK_CLOSE(brush.share(1.0F), 0.5625F, 1.0e-3F);
    BOOST_CHECK_EQUAL(brush.share(2.0F), 0.0F);
    brush.falloff = Brush::Falloff::Linear;
    BOOST_CHECK_EQUAL(brush.share(0.5F), 0.75F);
    brush.falloff = Brush::Falloff::Constant;
    BOOST_CHECK_EQUAL(brush.share(2.0F), 1.0F);
    BOOST_CHECK_EQUAL(brush.share(2.01F), 0.0F);
}

/**
 * A stroke gives each point the share of the nearest place it passed, however it was drawn: in one
 * line, in many short ones, or back over itself.
 **/
BOOST_AUTO_TEST_CASE(stroke_is_the_same_however_it_is_drawn_test) {
    const boost::shared_ptr<BRep> mesh = meshed(row(6, { 0.0F, 1.0F }));
    const Brush brush{ .falloff = Brush::Falloff::Linear, .radius = 1.0F };
    const std::vector<float> once = stroked(*mesh, brush, { { 1.0F, 0.0F, 0.0F }, { 3.0F, 0.0F, 0.0F } });
    std::vector<glm::vec3> many;
    for (std::size_t step = 0; step <= 16; step++) {
        many.emplace_back(1.0F + (static_cast<float>(step) / 8.0F), 0.0F, 0.0F);
    }
    many.emplace_back(1.0F, 0.0F, 0.0F);
    const std::vector<float> often = stroked(*mesh, brush, many);
    BOOST_REQUIRE_EQUAL(once.size(), often.size());
    for (Index vertex = 0; vertex < once.size(); vertex++) {
        const glm::vec3 point = mesh->vertex(vertex)->point();
        const bool under = point.y == 0.0F && point.x >= 1.0F && point.x <= 3.0F;
        BOOST_TEST_CONTEXT("vertex at " << point.x << " " << point.y) {
            BOOST_CHECK_SMALL(once[vertex] - (under ? 1.0F : 0.0F), 1.0e-5F);
            BOOST_CHECK_SMALL(once[vertex] - often[vertex], 1.0e-5F);
        }
    }
}

/**
 * A stroke whose brush was lifted begins a new line, and reaches nothing between the two. What it
 * reached before stays reached.
 **/
BOOST_AUTO_TEST_CASE(stroke_lifted_reaches_nothing_between_test) {
    const boost::shared_ptr<BRep> mesh = meshed(row(6, { 0.0F, 1.0F }));
    const Brush brush{ .falloff = Brush::Falloff::Constant, .radius = 0.5F };
    auto stroke = brush::Stroke::on(*mesh, STILL, brush, std::nullopt);
    BOOST_REQUIRE(stroke.has_value());
    stroke->lift();
    BOOST_REQUIRE(stroke->to({ 1.0F, 0.0F, 0.0F }).has_value());
    stroke->lift();
    BOOST_REQUIRE(stroke->to({ 4.0F, 0.0F, 0.0F }).has_value());
    using Places = std::set<std::array<float, 3>>;
    BOOST_CHECK((reached(*mesh, stroke->shares()) == Places{ { 1.0F, 0.0F, 0.0F }, { 4.0F, 0.0F, 0.0F } }));
    BOOST_REQUIRE(stroke->to({ 5.0F, 0.0F, 0.0F }).has_value());
    BOOST_CHECK((reached(*mesh, stroke->shares()) == Places{ { 1.0F, 0.0F, 0.0F }, { 4.0F, 0.0F, 0.0F }, { 5.0F, 0.0F, 0.0F } }));
}

/**
 * The radius is measured where the mesh is placed, and the middle of the brush is on the surface
 * nearest to the place given. A place farther from the surface than the radius reaches nothing.
 **/
BOOST_AUTO_TEST_CASE(stroke_is_in_the_space_of_the_world_test) {
    const boost::shared_ptr<BRep> mesh = meshed(row(3, { 0.0F, 1.0F }));
    const Brush brush{ .falloff = Brush::Falloff::Constant, .radius = 1.5F };
    const glm::mat4 world = glm::scale(glm::translate(STILL, glm::vec3(10.0F, 0.0F, 0.0F)), glm::vec3(2.0F));
    using Places = std::set<std::array<float, 3>>;
    BOOST_CHECK((reached(*mesh, stroked(*mesh, brush, { { 10.0F, 0.0F, 1.0F } }, std::nullopt, world)) == Places{ { 0.0F, 0.0F, 0.0F } }));
    BOOST_CHECK((reached(*mesh, stroked(*mesh, brush, { { 10.0F, 0.0F, 1.6F } }, std::nullopt, world)).empty()));
    BOOST_CHECK((reached(*mesh, stroked(*mesh, brush, { { 0.0F, 0.0F, 0.0F } })) ==
        Places{ { 0.0F, 0.0F, 0.0F }, { 0.0F, 1.0F, 0.0F }, { 1.0F, 0.0F, 0.0F }, { 1.0F, 1.0F, 0.0F } }));
}

/**
 * Two strips a small gap apart, joined at their far end, are two fingers. A brush on one does not
 * reach the other across the gap, unless it goes through.
 **/
BOOST_AUTO_TEST_CASE(stroke_follows_the_surface_test) {
    std::vector<std::vector<glm::vec3>> squares = row(4, { 0.0F, 1.0F });
    const std::vector<std::vector<glm::vec3>> second = row(4, { 1.125F, 2.125F });
    squares.insert(squares.end(), second.begin(), second.end());
    // the palm, which has the ends of both along one side
    squares.push_back({ { 4.0F, 0.0F, 0.0F }, { 4.0F, 1.0F, 0.0F }, { 4.0F, 1.125F, 0.0F }, { 4.0F, 2.125F, 0.0F }, { 5.0F, 2.125F, 0.0F },
        { 5.0F, 0.0F, 0.0F } });
    const boost::shared_ptr<BRep> mesh = meshed(squares);
    Brush brush{ .falloff = Brush::Falloff::Constant, .radius = 0.5F };
    const std::vector<glm::vec3> tip{ { 1.0F, 1.0F, 0.0F } };
    using Places = std::set<std::array<float, 3>>;
    BOOST_CHECK((reached(*mesh, stroked(*mesh, brush, tip)) == Places{ { 1.0F, 1.0F, 0.0F } }));
    brush.through = true;
    BOOST_CHECK((reached(*mesh, stroked(*mesh, brush, tip)) == Places{ { 1.0F, 1.0F, 0.0F }, { 1.0F, 1.125F, 0.0F } }));
    // where the fingers meet, the surface joins them
    brush.through = false;
    BOOST_CHECK((reached(*mesh, stroked(*mesh, brush, { { 4.0F, 1.0F, 0.0F } })) == Places{ { 4.0F, 1.0F, 0.0F }, { 4.0F, 1.125F, 0.0F } }));
}

/**
 * With an eye, a brush reaches only the faces that face it. A brush that goes through reaches the
 * others as well, and one with no eye goes round the edges. A mesh placed as its mirror image
 * faces the same way.
 **/
BOOST_AUTO_TEST_CASE(stroke_reaches_what_faces_the_eye_test) {
    const boost::shared_ptr<BRep> cube = v3d::brep::cube();
    const float side = cube->bound().max().z;
    Brush brush{ .falloff = Brush::Falloff::Constant, .radius = side * 10.0F };
    const std::vector<glm::vec3> front{ { 0.0F, 0.0F, side } };
    const auto count = [&](const std::vector<float>& shares) { return reached(*cube, shares).size(); };
    for (const Eye& eye : { Eye{ .at = glm::vec3(0.0F, 0.0F, side * 9.0F) }, Eye{ .at = glm::vec3(0.0F, 0.0F, 1.0F), .parallel = true } }) {
        const std::vector<float> seen = stroked(*cube, brush, front, eye);
        BOOST_CHECK_EQUAL(count(seen), 4U);
        for (const std::array<float, 3>& place : reached(*cube, seen)) {
            BOOST_CHECK_EQUAL(place[2], side);
        }
        BOOST_CHECK_EQUAL(count(stroked(*cube, brush, front, eye, glm::scale(STILL, glm::vec3(-1.0F, 1.0F, 1.0F)))), 4U);
    }
    BOOST_CHECK_EQUAL(count(stroked(*cube, brush, front)), 8U);
    brush.through = true;
    BOOST_CHECK_EQUAL(count(stroked(*cube, brush, front, Eye{ .at = glm::vec3(0.0F, 0.0F, side * 9.0F) })), 8U);
}

BOOST_AUTO_TEST_CASE(stroke_refuses_test) {
    const boost::shared_ptr<BRep> mesh = meshed(row(1, { 0.0F, 1.0F }));
    const auto refused = [&](const Brush& brush) { return refusal(brush::Stroke::on(*mesh, STILL, brush, std::nullopt)); };
    BOOST_CHECK_EQUAL(refused({ .radius = 0.0F }), "the radius of a brush is a number above 0");
    BOOST_CHECK_EQUAL(refused({ .radius = NOT_A_NUMBER }), "the radius of a brush is a number above 0");
    BOOST_CHECK_EQUAL(refused({ .strength = 1.5F }), "the strength of a brush is from 0 to 1");
    BOOST_CHECK_EQUAL(refused({ .weight = -1.0F }), "the weight of a brush is from 0 to 1");
    BOOST_CHECK_EQUAL(refusal(brush::Stroke::on(BRep(), STILL, {}, std::nullopt)), "the mesh has no face to paint");
    BOOST_CHECK_EQUAL(refusal(brush::Stroke::on(*mesh, STILL, {}, Eye{ .at = glm::vec3(NOT_A_NUMBER) })), "the eye of a stroke is at a finite place");
    auto stroke = brush::Stroke::on(*mesh, STILL, { .radius = 1.0e-6F }, std::nullopt);
    BOOST_REQUIRE(stroke.has_value());
    BOOST_CHECK_EQUAL(refusal(stroke->to(glm::vec3(NOT_A_NUMBER))), "a stroke is drawn through finite places");
    BOOST_REQUIRE(stroke->to(glm::vec3(0.0F)).has_value());
    BOOST_CHECK_EQUAL(refusal(stroke->to(glm::vec3(1.0F))), "the radius of the brush is too small for the length of the stroke");
    BOOST_CHECK_EQUAL(stroke->reached(), 1U);
}

/**
 * Each kind of brush changes a weight by its strength times the point's share, and the point's
 * other groups take the difference.
 **/
BOOST_AUTO_TEST_CASE(paint_keeps_points_whole_test) {
    BRep mesh;
    strip(&mesh, graded());
    // vertex 3 is half in arm and half in hand
    BOOST_CHECK(brush::paint(mesh, { { .group = 1, .shares = only({ 3 }, 0.5F) } }, { .kind = Brush::Kind::Add, .strength = 0.5F }, {}).value_or(false));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.25F }, { 1, 0.75F } }));
    BOOST_CHECK(holds(mesh, 2, graded()[2]));
    BOOST_CHECK(brush::paint(mesh, { { .group = 1, .shares = only({ 3 }) } }, { .kind = Brush::Kind::Remove, .strength = 0.25F }, {}).value_or(false));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F }, { 1, 0.5F } }));
    BOOST_CHECK(brush::paint(mesh, { { .group = 2, .shares = only({ 0, 3 }) } }, { .kind = Brush::Kind::Replace, .strength = 0.5F, .weight = 0.5F }, {}).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 0, 0.75F }, { 2, 0.25F } }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.375F }, { 1, 0.375F }, { 2, 0.25F } }));

    // a point in one group alone has nowhere to give what a brush removes
    BOOST_CHECK(!brush::paint(mesh, { { .group = 0, .shares = only({ 1 }) } }, { .kind = Brush::Kind::Remove, .strength = 0.5F }, {}).value_or(true));
    BOOST_CHECK(!brush::paint(mesh, { { .group = 0, .shares = only({ 1 }) } }, { .kind = Brush::Kind::Remove, .strength = 1.0F }, {}).value_or(true));
    BOOST_CHECK(holds(mesh, 1, { { 0, 1.0F } }));
    BOOST_CHECK(brush::paint(mesh, { { .group = 0, .shares = only({ 1 }) } }, { .kind = Brush::Kind::Remove, .strength = 0.25F }, { .whole = false }).value_or(false));
    BOOST_CHECK(holds(mesh, 1, { { 0, 0.75F } }));
    BOOST_CHECK_EQUAL(refusal(mesh.validate()), "");
}

/**
 * A brush that smooths moves a point's weight in the group toward its neighbours' average.
 **/
BOOST_AUTO_TEST_CASE(paint_smooths_test) {
    BRep mesh;
    strip(&mesh, graded());
    // vertex 3 has 0.5 in arm. An edge joins it to vertices 0, 2 and 5, which have 1, 0.75 and 0
    BOOST_CHECK(brush::paint(mesh, { { .group = 0, .shares = only({ 3 }) } }, { .kind = Brush::Kind::Smooth, .strength = 1.0F }, {}).value_or(false));
    BOOST_CHECK(holds(mesh, 3, { { 0, 1.75F / 3.0F }, { 1, 1.25F / 3.0F } }));
    BOOST_CHECK(holds(mesh, 0, graded()[0]));
}

/**
 * A locked group keeps its weight, and the painted group takes no more than it leaves.
 **/
BOOST_AUTO_TEST_CASE(paint_leaves_locked_groups_test) {
    BRep mesh;
    strip(&mesh, graded());
    const Brush full{ .kind = Brush::Kind::Add, .strength = 1.0F };
    BOOST_CHECK(brush::paint(mesh, { { .group = 2, .shares = only({ 0, 2, 3 }) } }, full, { .locked = { 0 } }).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 0, 1.0F } }));
    BOOST_CHECK(holds(mesh, 2, { { 0, 0.75F }, { 2, 0.25F } }));
    BOOST_CHECK(holds(mesh, 3, { { 0, 0.5F }, { 2, 0.5F } }));
}

/**
 * With a limit, a painted point leaves the group with the least weight for the one it enters. A
 * point whose locked groups fill the limit does not enter another.
 **/
BOOST_AUTO_TEST_CASE(paint_keeps_a_limit_test) {
    BRep mesh;
    strip(&mesh, graded());
    const Brush some{ .kind = Brush::Kind::Add, .strength = 0.25F };
    BOOST_CHECK(brush::paint(mesh, { { .group = 2, .shares = only({ 2 }) } }, some, { .limit = 2 }).value_or(false));
    BOOST_CHECK(holds(mesh, 2, { { 0, 0.75F }, { 2, 0.25F } }));
    BOOST_CHECK(!brush::paint(mesh, { { .group = 2, .shares = only({ 3 }) } }, some, { .locked = { 0, 1 }, .limit = 2 }).value_or(true));
    BOOST_CHECK(holds(mesh, 3, graded()[3]));
}

/**
 * Two groups painted at once are treated alike, so a point between two sides is in both evenly.
 **/
BOOST_AUTO_TEST_CASE(paint_two_groups_at_once_test) {
    BRep mesh;
    strip(&mesh, graded());
    const Brush most{ .kind = Brush::Kind::Add, .strength = 0.75F };
    BOOST_CHECK(brush::paint(mesh, { { .group = 1, .shares = only({ 0 }) }, { .group = 2, .shares = only({ 0, 1 }) } }, most, {}).value_or(false));
    BOOST_CHECK(holds(mesh, 0, { { 1, 0.5F }, { 2, 0.5F } }));
    BOOST_CHECK(holds(mesh, 1, { { 0, 0.25F }, { 2, 0.75F } }));
}

BOOST_AUTO_TEST_CASE(paint_refuses_test) {
    BRep mesh;
    strip(&mesh, graded());
    const std::uint64_t changes = mesh.changes();
    const brush::Coat arm{ .group = 0, .shares = only({ 3 }) };
    BOOST_CHECK_EQUAL(refusal(brush::paint(mesh, { arm }, { .strength = 2.0F }, {})), "the strength of a brush is from 0 to 1");
    BOOST_CHECK_EQUAL(refusal(brush::paint(mesh, { arm }, {}, { .limit = 0 })), "a point keeps at least one influence");
    BOOST_CHECK_EQUAL(refusal(brush::paint(mesh, { arm }, {}, { .locked = { 0 } })), "weight group arm is locked");
    BOOST_CHECK_EQUAL(refusal(brush::paint(mesh, { arm, arm }, {}, {})), "weight group arm is painted twice at once");
    BOOST_CHECK_EQUAL(refusal(brush::paint(mesh, { { .group = 7, .shares = only({ 3 }) } }, {}, {})), "the mesh has no weight group 7");
    BOOST_CHECK_EQUAL(refusal(brush::paint(mesh, { { .group = 0, .shares = { 1.0F } } }, {}, {})), "a stroke gives 1 shares to a mesh of 6 vertices");
    BOOST_CHECK_EQUAL(mesh.changes(), changes);
}

/**
 * A stroke's image across a plane has the shares of the points across it. A point whose reflection
 * is off the mesh has none.
 **/
BOOST_AUTO_TEST_CASE(reflection_mirrors_shares_test) {
    BRep mesh;
    strip(&mesh, graded());
    v3d::type::geometry::Plane plane;
    plane.set(glm::vec3(2.0F, 0.0F, 0.0F), 2.0F);
    const auto middle = brush::Reflection::of(mesh, plane);
    BOOST_REQUIRE(middle.has_value());
    // vertex 0 is at (0, 0) and 5 at (2, 0), and vertex 3 between them is its own image
    std::vector<float> shares = only({ 0 }, 0.75F);
    shares[3] = 0.25F;
    std::vector<float> image = only({ 5 }, 0.75F);
    image[3] = 0.25F;
    BOOST_CHECK(middle->across(shares) == image);

    plane.set(glm::vec3(1.0F, 0.0F, 0.0F), 2.0F);
    const auto end = brush::Reflection::of(mesh, plane);
    BOOST_REQUIRE(end.has_value());
    BOOST_CHECK(end->across(only({ 0, 1, 2, 3, 4, 5 })) == only({ 4, 5 }));

    plane.set(glm::vec3(0.0F), 0.0F);
    BOOST_CHECK_EQUAL(refusal(brush::Reflection::of(mesh, plane)), "the mirror plane has no normal");
}

};  // namespace
