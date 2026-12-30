/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <moya/libmoya/kernel/geometry/figure/Front.h>
#include <moya/libmoya/kernel/geometry/figure/Part.h>
#include <moya/libmoya/kernel/geometry/Hit.h>

#include <algorithm>
#include <cstdint>
#include <limits>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::moya::kernel::geometry::figure {
namespace {

constexpr float kFar = std::numeric_limits<float>::infinity();

/** A hit on a part of a figure, at a distance, through one instance. **/
struct Met {
    Part part;
    Hit hit;
    bool counted { true };
};

/** What a front keeps, and how many looks it took. **/
struct Kept {
    Hit hit;
    std::uint32_t looks { 0 };
};

// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - as the names say
Met met(std::int32_t figure, std::int32_t order, std::uint32_t instance, float distance, std::uint32_t primitive = 0) {
    Met out;
    out.part.enter(figure, order, 0);
    out.hit.distance = distance;
    out.hit.primitive = primitive;
    out.hit.instances[0] = instance;
    out.hit.depth = 1;
    return out;
}

/** Offers hits to a front in their order, up to a solid surface at a distance. **/
Kept kept(const std::vector<Met> & hits, float solid) {
    Front front;
    Kept out;
    do {
        ++out.looks;
        BOOST_TEST_REQUIRE(out.looks <= 2U);
        for (const Met & each : hits) {
            // the first look may meet what lies behind the solid surface, and the second does not
            if (out.looks == 1U || each.hit.distance < solid) {
                front.offer(each.part, each.hit, [&](const Hit & /*hit*/) { return each.counted; });
            }
        }
    } while (front.again(solid));
    out.hit = front.hit();
    return out;
}

/** Checks that the instance kept is the one wanted, whatever order the hits come in. **/
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - the surface's distance, then the looks
void always(std::vector<Met> hits, float solid, std::uint32_t wanted) {
    const auto before = [](const Met & one, const Met & other) {
        return one.hit.instances[0] < other.hit.instances[0];
    };
    std::ranges::sort(hits, before);
    bool more = true;
    while (more) {
        const Hit hit = kept(hits, solid).hit;
        BOOST_TEST_REQUIRE(hit.found());
        BOOST_TEST(hit.instances[0] == wanted);
        more = std::ranges::next_permutation(hits, before).found;
    }
}

// the highest number is in front, though it is the farthest, whatever order the hits come in
BOOST_AUTO_TEST_CASE(moya_parts_the_highest_number_is_in_front_test) {
    always({ met(1, 1, 10, 5.0F), met(1, 3, 11, 5.2F), met(1, 2, 12, 4.9F) }, kFar, 11U);
    // of one number, the later instance is, and a number may be below zero
    always({ met(1, -1, 10, 5.0F), met(1, -1, 11, 5.2F), met(1, -2, 12, 4.9F) }, kFar, 11U);
}

// of one part, the later triangle is in front, and of one primitive the nearer place
BOOST_AUTO_TEST_CASE(moya_parts_a_later_triangle_is_in_front_test) {
    const Met low = met(1, 0, 10, 4.0F, 3);
    const Met high = met(1, 0, 10, 5.0F, 4);
    BOOST_TEST(kept({ low, high }, kFar).hit.primitive == 4U);
    BOOST_TEST(kept({ high, low }, kFar).hit.primitive == 4U);
    const Met near = met(1, 0, 10, 4.0F, 4);
    BOOST_TEST(kept({ near, high }, kFar).hit.distance == 4.0F);
    BOOST_TEST(kept({ high, near }, kFar).hit.distance == 4.0F);
}

// the nearest figure is met first, by the nearest of its hits that count
BOOST_AUTO_TEST_CASE(moya_parts_the_nearest_figure_is_met_first_test) {
    always({ met(1, 9, 10, 8.0F), met(1, 8, 11, 8.1F), met(2, 1, 12, 5.0F), met(2, 0, 13, 5.0F) }, kFar, 12U);
    // figures that cross: the nearest hit of the second is nearer, and its front one is behind the
    // first's
    always({ met(1, 1, 10, 5.0F), met(2, 5, 11, 7.0F), met(2, 1, 12, 4.0F), met(1, 0, 13, 6.0F) }, kFar, 11U);
    Met uncounted = met(2, 5, 12, 3.0F);
    uncounted.counted = false;
    always({ met(1, 1, 10, 5.0F), met(1, 0, 11, 4.5F), uncounted }, kFar, 10U);
}

// figures at one distance have no order by place, and one is chosen whatever order they come in
BOOST_AUTO_TEST_CASE(moya_parts_figures_at_one_distance_give_one_answer_test) {
    always({ met(1, 9, 10, 5.0F), met(2, 1, 11, 5.0F), met(2, 2, 12, 5.0F) }, kFar, 12U);
}

// a solid surface hides the parts behind it and none in front of it
BOOST_AUTO_TEST_CASE(moya_parts_a_surface_hides_the_parts_behind_it_test) {
    always({ met(1, 1, 10, 5.0F), met(1, 3, 11, 7.0F), met(1, 2, 12, 5.5F) }, 6.0F, 12U);
    BOOST_TEST(!kept({ met(1, 1, 10, 5.0F) }, 4.0F).hit.found());
    BOOST_TEST(!kept({}, kFar).hit.found());
}

// hits of one figure alone, all in front of what else the ray meets, take one look
BOOST_AUTO_TEST_CASE(moya_parts_a_figure_alone_takes_one_look_test) {
    BOOST_TEST(kept({ met(1, 1, 10, 5.0F), met(1, 3, 11, 5.0F), met(1, 2, 12, 5.0F) }, 6.0F).looks == 1U);
    BOOST_TEST(kept({ met(1, 1, 10, 5.0F), met(2, 3, 11, 8.0F) }, kFar).looks == 1U);
}

// one figure in a group that is placed twice is two, told apart by the chains around it
BOOST_AUTO_TEST_CASE(moya_parts_a_figure_placed_twice_is_two_test) {
    // NOLINTNEXTLINE(bugprone-easily-swappable-parameters) - as the names say
    const auto inside = [](std::uint32_t around, std::int32_t order, float distance) {
        Met out;
        out.part.enter(kNoFigure, 0, 0);
        out.part.enter(1, order, 1);
        out.hit.distance = distance;
        out.hit.primitive = 0;
        out.hit.instances[0] = around;
        out.hit.instances[1] = 20U + static_cast<std::uint32_t>(order);
        out.hit.depth = 2;
        return out;
    };
    const Met near = inside(1, 0, 4.0F);
    const Met far = inside(2, 5, 9.0F);
    BOOST_TEST(!together(near.part, near.hit, far.part, far.hit));
    BOOST_TEST(kept({ near, far }, kFar).hit.instances[1] == 20U);
    BOOST_TEST(kept({ far, near }, kFar).hit.instances[1] == 20U);
    const Met other = inside(1, 1, 4.0F);
    BOOST_TEST(together(near.part, near.hit, other.part, other.hit));
    // an instance inside a part that names no figure is of the part around it
    Part part;
    part.enter(3, 7, 0);
    part.enter(kNoFigure, 9, 1);
    BOOST_TEST((part.figure == 3 && part.order == 7 && part.level == 0U));
    part.enter(4, 1, 2);
    BOOST_TEST((part.figure == 4 && part.order == 1 && part.level == 2U));
}

};  // namespace
};  // namespace v3d::moya::kernel::geometry::figure
