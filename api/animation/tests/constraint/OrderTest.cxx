/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Skeleton.h>
#include <api/animation/constraint/Constraint.h>
#include <api/animation/constraint/Order.h>
#include <api/animation/rig/Rig.h>
#include <api/animation/tests/rig/constraint/Idle.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include "Follow.h"

using v3d::animation::Skeleton;
using v3d::animation::constraint::Constraint;
using v3d::animation::constraint::Follow;
using v3d::animation::constraint::Order;
using v3d::animation::rig::constraint::Idle;
namespace rig = v3d::animation::rig;

namespace {

using Places = std::vector<std::size_t>;

/**
 * Six joints: 0, with 1 on it and 2 on 1, and then 3, 4 and 5 with no parent.
 **/
Skeleton skeleton() {
    Skeleton made;
    made.joints.resize(6);
    made.joints[1].parent = 0;
    made.joints[2].parent = 1;
    return made;
}

/**
 * The skeleton with followers, each given as the joint it poses and the joint it reads.
 **/
Skeleton following(std::initializer_list<std::pair<std::uint16_t, std::uint16_t>> followers) {
    Skeleton made = skeleton();
    for (const auto& [joint, target] : followers) {
        made.constraints.push_back(Follow::make(joint, target));
    }
    return made;
}

BOOST_AUTO_TEST_SUITE(constraint_order_suite)

BOOST_AUTO_TEST_CASE(a_writer_is_suggested_before_its_reader) {
    // the first reads joint 4, which the second poses
    const Order order(following({ { 5, 4 }, { 4, 3 } }));
    BOOST_TEST(order.suggested() == (Places{ 1, 0 }), boost::test_tools::per_element());
    const std::vector<Order::Late> late = order.late();
    BOOST_REQUIRE_EQUAL(late.size(), 1U);
    BOOST_CHECK_EQUAL(late[0].reader, 0U);
    BOOST_CHECK_EQUAL(late[0].writer, 1U);
    BOOST_CHECK_EQUAL(late[0].joint, 4);
}

BOOST_AUTO_TEST_CASE(a_list_in_order_is_suggested_as_it_is) {
    const Order order(following({ { 4, 3 }, { 5, 4 } }));
    BOOST_TEST(order.suggested() == (Places{ 0, 1 }), boost::test_tools::per_element());
    BOOST_CHECK(order.late().empty());
}

BOOST_AUTO_TEST_CASE(a_joint_above_one_that_is_read_counts_as_read) {
    // the second poses joint 0, which carries joint 2
    const Order order(following({ { 5, 2 }, { 0, 3 } }));
    BOOST_TEST(order.suggested() == (Places{ 1, 0 }), boost::test_tools::per_element());
    BOOST_REQUIRE_EQUAL(order.late().size(), 1U);
    BOOST_CHECK_EQUAL(order.late()[0].joint, 0);
}

BOOST_AUTO_TEST_CASE(a_joint_above_one_that_is_posed_counts_as_read) {
    const Order order(following({ { 2, 3 }, { 0, 4 } }));
    BOOST_TEST(order.suggested() == (Places{ 1, 0 }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(two_on_one_joint_stay_as_listed) {
    const Order order(following({ { 5, 4 }, { 5, 3 } }));
    BOOST_TEST(order.suggested() == (Places{ 0, 1 }), boost::test_tools::per_element());
    BOOST_CHECK(order.late().empty());
}

BOOST_AUTO_TEST_CASE(a_loop_is_reported_and_starts_with_its_first) {
    // the first two read each other, and the third reads neither but is read by both
    Skeleton looped = skeleton();
    looped.constraints.push_back(boost::make_shared<Follow>(Constraint{ .name = "one", .reads = { 4, 3 }, .writes = { 5 } }));
    looped.constraints.push_back(boost::make_shared<Follow>(Constraint{ .name = "other", .reads = { 5, 3 }, .writes = { 4 } }));
    looped.constraints.push_back(Follow::make(3, 0));
    const Order order(looped);
    BOOST_TEST(order.suggested() == (Places{ 2, 0, 1 }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(order.late().size(), 3U);
}

BOOST_AUTO_TEST_CASE(what_reads_a_loop_follows_the_part_it_reads) {
    // the last two read each other. The first reads joint 4, which only the second poses
    const Order order(following({ { 3, 4 }, { 4, 5 }, { 5, 4 } }));
    BOOST_TEST(order.suggested() == (Places{ 1, 0, 2 }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(a_rig_is_ordered_as_a_skeleton_is) {
    rig::Rig made;
    made.joints.resize(3);
    made.constraints.push_back(boost::make_shared<Idle>(Constraint{ .name = "reader", .reads = { 1 }, .writes = { 2 } }));
    made.constraints.push_back(boost::make_shared<Idle>(Constraint{ .name = "writer", .reads = { 0 }, .writes = { 1 } }));
    BOOST_TEST(Order(made).suggested() == (Places{ 1, 0 }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
