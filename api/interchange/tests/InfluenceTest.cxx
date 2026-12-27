/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/interchange/mesh/Influence.h>

#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

using v3d::interchange::mesh::Influences;
using v3d::interchange::mesh::largest;

BOOST_AUTO_TEST_SUITE(influence_test)

/** The largest are kept in the order they were listed, and sum to one. **/
BOOST_AUTO_TEST_CASE(the_largest_influences_sum_to_one) {
    const Influences kept = largest({ { .joint = 0, .weight = 0.25F }, { .joint = 1, .weight = 0.125F }, { .joint = 2, .weight = 0.5F }, { .joint = 3, .weight = 0.125F } }, 2);
    BOOST_REQUIRE_EQUAL(kept.size(), 2U);
    BOOST_TEST(kept[0].joint == 0U);
    BOOST_TEST(kept[0].weight == 1.0F / 3.0F, boost::test_tools::tolerance(1e-6F));
    BOOST_TEST(kept[1].joint == 2U);
    BOOST_TEST(kept[1].weight == 2.0F / 3.0F, boost::test_tools::tolerance(1e-6F));
}

/** A point with no more than that keeps every joint that moves it. **/
BOOST_AUTO_TEST_CASE(few_influences_are_all_kept) {
    BOOST_TEST(largest({}, 4).empty());
    const Influences kept = largest({ { .joint = 5, .weight = 1.0F } }, 4);
    BOOST_REQUIRE_EQUAL(kept.size(), 1U);
    BOOST_TEST(kept[0].weight == 1.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
