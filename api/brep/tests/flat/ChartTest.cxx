/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/flat/Chart.h>

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/build/Builder.h>
#include <api/brep/build/Built.h>
#include <api/brep/build/Options.h>
#include <api/brep/build/Polygons.h>
#include <api/brep/Layer.h>
#include <api/type/Failure.h>

#include <array>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::brep::Attributes;
using v3d::brep::flat::Chart;

using Points = std::vector<glm::vec2>;
using Triangles = std::vector<std::array<std::uint32_t, 3>>;

/** The two triangles of a square's four corners. **/
Triangles square() {
    return {{0, 1, 2}, {0, 2, 3}};
}

/** Triangles as a mesh, with a UV for each corner in turn, or none. **/
boost::shared_ptr<v3d::brep::BRep> built(const Points& points, const Triangles& triangles, const Points& uvs) {
    v3d::brep::build::Polygons polygons;
    for (const glm::vec2& point : points) {
        polygons.points.emplace_back(point, 0.0F);
    }
    for (const std::array<std::uint32_t, 3>& triangle : triangles) {
        polygons.counts.push_back(3);
        polygons.indices.insert(polygons.indices.end(), triangle.begin(), triangle.end());
    }
    if (!uvs.empty()) {
        polygons.corners.push_back({.name = std::string(Attributes::UV), .domain = v3d::brep::Domain::Corner, .type = v3d::brep::Type::Uv, .values = uvs});
    }
    v3d::brep::build::Options options;
    options.winding = v3d::brep::build::Winding::CounterClockwise;
    options.weld = false;
    const std::expected<v3d::brep::build::Built, v3d::type::Failure> made = v3d::brep::build::mesh(polygons, options);
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    return made->mesh;
}

bool near(const std::optional<glm::vec2>& actual, const glm::vec2& expected) {
    return actual && glm::distance(*actual, expected) < 1.0e-5F;
}

BOOST_AUTO_TEST_SUITE(flat_chart_test)

/**
 * A square that shows the middle of an image shows the same image past its sides, both ways.
 **/
BOOST_AUTO_TEST_CASE(an_image_runs_on_past_the_sides) {
    // 4 units show half the image
    const auto mesh = built({{0.0F, 0.0F}, {4.0F, 0.0F}, {4.0F, 4.0F}, {0.0F, 4.0F}}, square(),
        {{0.25F, 0.25F}, {0.75F, 0.25F}, {0.75F, 0.75F}, {0.25F, 0.25F}, {0.75F, 0.75F}, {0.25F, 0.75F}});
    const auto chart = Chart::of(*mesh);
    BOOST_REQUIRE(chart.has_value());
    const Points places{{1.0F, 3.0F}, {3.0F, 1.0F}, {0.0F, 0.0F}, {-2.0F, 5.0F}, {6.0F, -1.0F}, {40.0F, 2.0F}};
    for (const glm::vec2& place : places) {
        const glm::vec2 uv = glm::vec2(0.25F) + (place * 0.125F);
        BOOST_TEST_CONTEXT(place.x << " " << place.y) {
            BOOST_TEST(near(chart->uvAt(place), uv));
            BOOST_TEST(near(chart->placeAt(uv), place));
        }
    }
}

/**
 * Each side of a mesh whose image is bent along an edge runs on as the triangle there does, and a
 * point can have a UV for each triangle.
 **/
BOOST_AUTO_TEST_CASE(each_triangle_has_its_own_part_of_the_image) {
    const auto mesh = built({{0.0F, 0.0F}, {1.0F, 0.0F}, {1.0F, 1.0F}, {0.0F, 1.0F}}, square(),
        {{0.0F, 0.0F}, {0.1F, 0.0F}, {0.1F, 0.1F}, {0.5F, 0.5F}, {1.0F, 1.0F}, {0.5F, 1.0F}});
    const auto chart = Chart::of(*mesh);
    BOOST_REQUIRE(chart.has_value());
    BOOST_TEST(near(chart->uvAt({2.0F, 0.5F}), {0.2F, 0.05F}));
    BOOST_TEST(near(chart->uvAt({-1.0F, 0.5F}), {0.0F, 0.75F}));
    BOOST_TEST(near(chart->placeAt({0.08F, 0.02F}), {0.8F, 0.2F}));
    BOOST_TEST(near(chart->placeAt({0.6F, 0.9F}), {0.2F, 0.8F}));
}

/**
 * A triangle with no area does not stand for the image beside it.
 **/
BOOST_AUTO_TEST_CASE(a_triangle_with_no_area_is_passed_over) {
    const auto mesh = built({{0.0F, 0.0F}, {1.0F, 0.0F}, {2.0F, 0.0F}, {1.0F, 1.0F}}, {{0, 1, 2}, {0, 2, 3}},
        {{0.0F, 0.0F}, {0.9F, 0.9F}, {1.0F, 0.0F}, {0.0F, 0.0F}, {1.0F, 0.0F}, {0.5F, 0.5F}});
    const auto chart = Chart::of(*mesh);
    BOOST_REQUIRE(chart.has_value());
    BOOST_TEST(near(chart->uvAt({1.0F, 0.0F}), {0.5F, 0.0F}));
}

BOOST_AUTO_TEST_CASE(a_mesh_with_nothing_to_chart_is_refused) {
    const Points line{{0.0F, 0.0F}, {1.0F, 0.0F}, {2.0F, 0.0F}};
    BOOST_TEST(Chart::of(*built(line, {{0, 1, 2}}, {})).error().reason == "the mesh has no UVs");
    BOOST_TEST(Chart::of(*built(line, {{0, 1, 2}}, line)).error().reason == "the mesh has no area");
    // every point can show one place on the image, which nothing else then lies in
    const auto dot = Chart::of(*built({{0.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}}, {{0, 1, 2}}, Points(3, glm::vec2(0.5F))));
    BOOST_REQUIRE(dot.has_value());
    BOOST_TEST(near(dot->uvAt({9.0F, 9.0F}), glm::vec2(0.5F)));
    BOOST_TEST(!dot->placeAt(glm::vec2(0.5F)).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
