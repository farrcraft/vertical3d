/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/order/Order.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <cstdint>
#include <set>
#include <string>

#include <boost/test/unit_test.hpp>

namespace {

namespace order = v3d::editor::command::figure::order;
using order::Order;
using order::Toward;
using v3d::editor::test::look;

BOOST_AUTO_TEST_SUITE(figure_order_command_test)

/**
 * A slot moves by one place and stays once it is at the end.
 **/
BOOST_AUTO_TEST_CASE(one_slot_moves_by_a_place) {
    const Order start{ 1, 2, 3, 4 };
    BOOST_TEST(order::moved(start, { 2 }, Toward::Forward) == (Order{ 1, 3, 2, 4 }), boost::test_tools::per_element());
    BOOST_TEST(order::moved(start, { 2 }, Toward::Backward) == (Order{ 2, 1, 3, 4 }), boost::test_tools::per_element());
    BOOST_TEST(order::moved(start, { 4 }, Toward::Forward) == start, boost::test_tools::per_element());
    BOOST_TEST(order::moved(start, { 1 }, Toward::Backward) == start, boost::test_tools::per_element());
    BOOST_CHECK(order::moved({}, { 1 }, Toward::Forward).empty());
}

/**
 * Several slots each move by one place and never past each other, so they close up at the end.
 **/
BOOST_AUTO_TEST_CASE(several_slots_keep_their_order) {
    const Order start{ 1, 2, 3, 4, 5 };
    BOOST_TEST(order::moved(start, { 1, 2 }, Toward::Forward) == (Order{ 3, 1, 2, 4, 5 }), boost::test_tools::per_element());
    BOOST_TEST(order::moved(start, { 2, 5 }, Toward::Forward) == (Order{ 1, 3, 2, 4, 5 }), boost::test_tools::per_element());
    BOOST_TEST(order::moved(start, { 4, 5 }, Toward::Forward) == start, boost::test_tools::per_element());
    BOOST_TEST(order::moved(start, { 1, 4 }, Toward::Backward) == (Order{ 1, 2, 4, 3, 5 }), boost::test_tools::per_element());
    BOOST_TEST(order::moved(start, { 1, 3 }, Toward::Front) == (Order{ 2, 4, 5, 1, 3 }), boost::test_tools::per_element());
    BOOST_TEST(order::moved(start, { 3, 5 }, Toward::Back) == (Order{ 3, 5, 1, 2, 4 }), boost::test_tools::per_element());
}

/**
 * Slots are put together at a place, and a place past the front is the front.
 **/
BOOST_AUTO_TEST_CASE(slots_are_gathered) {
    const Order start{ 1, 2, 3, 4, 5 };
    BOOST_TEST(order::gathered(start, { 1, 4 }, 1) == (Order{ 2, 1, 4, 3, 5 }), boost::test_tools::per_element());
    BOOST_TEST(order::gathered(start, { 1, 4 }, 9) == (Order{ 2, 3, 5, 1, 4 }), boost::test_tools::per_element());
    BOOST_TEST(order::gathered(start, { 7 }, 0) == start, boost::test_tools::per_element());
}

/**
 * A figure takes an order with undo, and one that does not hold each slot once is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_figure_takes_an_order, v3d::editor::test::Puppet) {
    const v3d::editor::command::figure::Change::Subject subject{ .scene = scene, .figure = figure };
    const std::string before = look(*scene);
    const Order start = order::orderOf(*figure);
    BOOST_REQUIRE_EQUAL(start.size(), 2U);
    const auto made = order::moveSlots(subject, { start[0] }, Toward::Front);
    BOOST_REQUIRE(made.has_value());
    BOOST_CHECK_EQUAL((*made)->name(), "draw order");
    BOOST_CHECK_EQUAL((*made)->said(), "moved arm in the draw order of " + figure->name());
    (*made)->redo();
    BOOST_TEST(order::orderOf(*figure) == (Order{ start[1], start[0] }), boost::test_tools::per_element());
    (*made)->undo();
    BOOST_CHECK_EQUAL(look(*scene), before);

    BOOST_CHECK((*order::moveSlots(subject, { start[1] }, Toward::Front))->empty());
    for (const Order& wrong : { Order{ start[0] }, Order{ start[0], start[0] }, Order{ start[0], start[1], start[1] }, Order{ start[0], 999 } }) {
        const auto refused = order::setOrder(subject, wrong, { start[0] });
        BOOST_REQUIRE(!refused.has_value());
        BOOST_CHECK_EQUAL(refused.error().reason, "draw order: the order has to hold each slot of " + figure->name() + " once");
    }
    BOOST_CHECK(!order::moveSlots(subject, { 999 }, Toward::Front).has_value());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
