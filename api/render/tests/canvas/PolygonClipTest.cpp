/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/render/realtime/canvas/PolygonClip.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

using v3d::render::realtime::canvas::PolygonClip;

namespace {

// an L with its corner at the origin, two units across and one thick: three square units
constexpr std::array<glm::vec2, 6> ell{
glm::vec2(0.0F, 0.0F), glm::vec2(2.0F, 0.0F), glm::vec2(2.0F, 1.0F), glm::vec2(1.0F, 1.0F), glm::vec2(1.0F, 2.0F), glm::vec2(0.0F, 2.0F) };

/**
 * @return the area a cut kept, with each kept corner placed by its weights over the triangle
 **/
float keptArea(const std::array<glm::vec2, 3>& triangle, const std::vector<std::vector<PolygonClip::Weights>>& kept) {
    float total = 0.0F;
    for (const std::vector<PolygonClip::Weights>& polygon : kept) {
        float twice = 0.0F;
        for (std::size_t corner = 0; corner < polygon.size(); corner++) {
            const PolygonClip::Weights& from = polygon[corner];
            const PolygonClip::Weights& to = polygon[(corner + 1) % polygon.size()];
            const glm::vec2 here = (triangle[0] * from.x) + (triangle[1] * from.y) + (triangle[2] * from.z);
            const glm::vec2 there = (triangle[0] * to.x) + (triangle[1] * to.y) + (triangle[2] * to.z);
            twice += (here.x * there.y) - (there.x * here.y);
        }
        total += std::abs(twice) / 2.0F;
    }
    return total;
}

BOOST_AUTO_TEST_SUITE(polygon_clip_test)

/**
 * A convex polygon is one piece, and a concave one is cut into convex pieces that cover it. An L
 * cannot be fewer than two.
 **/
BOOST_AUTO_TEST_CASE(a_concave_polygon_is_cut_into_convex_pieces) {
    PolygonClip clip;
    const std::array<glm::vec2, 4> square{ glm::vec2(0.0F), glm::vec2(1.0F, 0.0F), glm::vec2(1.0F), glm::vec2(0.0F, 1.0F) };
    BOOST_REQUIRE(clip.set(square, PolygonClip::Keep::Inside));
    BOOST_CHECK(clip.active());
    BOOST_CHECK_EQUAL(clip.pieces().size(), 1U);

    BOOST_REQUIRE(clip.set(ell, PolygonClip::Keep::Inside));
    BOOST_CHECK_EQUAL(clip.pieces().size(), 2U);
    float area = 0.0F;
    for (const std::vector<glm::vec2>& piece : clip.pieces()) {
        float twice = 0.0F;
        for (std::size_t corner = 0; corner < piece.size(); corner++) {
            const glm::vec2& from = piece[corner];
            const glm::vec2& to = piece[(corner + 1) % piece.size()];
            twice += (from.x * to.y) - (to.x * from.y);
        }
        // every piece turns counter clockwise
        BOOST_CHECK_GT(twice, 0.0F);
        area += twice / 2.0F;
    }
    BOOST_CHECK_CLOSE(area, 3.0F, 0.001F);
}

/**
 * A polygon given clockwise is taken as it is given counter clockwise.
 **/
BOOST_AUTO_TEST_CASE(a_clockwise_polygon_is_turned_round) {
    PolygonClip clip;
    const std::vector<glm::vec2> clockwise(ell.rbegin(), ell.rend());
    BOOST_REQUIRE(clip.set(clockwise, PolygonClip::Keep::Inside));
    BOOST_CHECK_EQUAL(clip.pieces().size(), 2U);
}

/**
 * A polygon that crosses itself, or has no area, or fewer than three corners, is refused and
 * leaves nothing clipped.
 **/
BOOST_AUTO_TEST_CASE(a_polygon_that_crosses_itself_is_refused) {
    PolygonClip clip;
    BOOST_REQUIRE(clip.set(ell, PolygonClip::Keep::Inside));
    const std::array<glm::vec2, 4> bowtie{ glm::vec2(0.0F), glm::vec2(1.0F), glm::vec2(1.0F, 0.0F), glm::vec2(0.0F, 1.0F) };
    BOOST_CHECK(!clip.set(bowtie, PolygonClip::Keep::Inside));
    BOOST_CHECK(!clip.active());

    const std::array<glm::vec2, 3> line{ glm::vec2(0.0F), glm::vec2(1.0F), glm::vec2(2.0F) };
    BOOST_CHECK(!clip.set(line, PolygonClip::Keep::Inside));
    const std::array<glm::vec2, 2> two{ glm::vec2(0.0F), glm::vec2(1.0F) };
    BOOST_CHECK(!clip.set(two, PolygonClip::Keep::Inside));
}

/**
 * A triangle wholly inside keeps itself, and its corners keep their own weights.
 **/
BOOST_AUTO_TEST_CASE(a_triangle_inside_is_kept_whole) {
    PolygonClip clip;
    BOOST_REQUIRE(clip.set(ell, PolygonClip::Keep::Inside));
    const std::array<glm::vec2, 3> triangle{ glm::vec2(0.25F, 0.25F), glm::vec2(1.75F, 0.25F), glm::vec2(0.25F, 0.75F) };
    std::vector<std::vector<PolygonClip::Weights>> kept;
    clip.cut(triangle, &kept);
    BOOST_CHECK_CLOSE(keptArea(triangle, kept), 0.375F, 0.001F);

    // and outside, nothing of it is kept
    BOOST_REQUIRE(clip.set(ell, PolygonClip::Keep::Outside));
    clip.cut(triangle, &kept);
    BOOST_CHECK(kept.empty());
}

/**
 * A triangle across the L's notch keeps what the L covers inside, and the rest outside, and the
 * two together are the whole triangle.
 **/
BOOST_AUTO_TEST_CASE(inside_and_outside_together_are_the_whole_triangle) {
    PolygonClip clip;
    const std::array<glm::vec2, 3> triangle{ glm::vec2(0.0F, 0.0F), glm::vec2(2.0F, 0.0F), glm::vec2(2.0F, 2.0F) };
    std::vector<std::vector<PolygonClip::Weights>> kept;

    BOOST_REQUIRE(clip.set(ell, PolygonClip::Keep::Inside));
    clip.cut(triangle, &kept);
    // the triangle's part of the bar along x, two units long and one thick less its own corner
    const float inside = keptArea(triangle, kept);
    BOOST_CHECK_CLOSE(inside, 1.5F, 0.001F);

    BOOST_REQUIRE(clip.set(ell, PolygonClip::Keep::Outside));
    clip.cut(triangle, &kept);
    const float outside = keptArea(triangle, kept);
    BOOST_CHECK_CLOSE(inside + outside, 2.0F, 0.001F);

    // every weight of every kept corner is a blend of the corners, so none is below 0
    for (const std::vector<PolygonClip::Weights>& polygon : kept) {
        for (const PolygonClip::Weights& weights : polygon) {
            BOOST_CHECK_GE(weights.x, -0.0001F);
            BOOST_CHECK_GE(weights.y, -0.0001F);
            BOOST_CHECK_GE(weights.z, -0.0001F);
            BOOST_CHECK_CLOSE(weights.x + weights.y + weights.z, 1.0F, 0.001F);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
