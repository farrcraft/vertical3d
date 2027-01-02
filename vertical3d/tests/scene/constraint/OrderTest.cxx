/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/constraint/Order.h>
#include <vertical3d/tests/support/constraint/Leg.h>

#include <cstdint>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace v3d::editor::scene::constraint {
namespace {

using Ids = std::vector<std::int64_t>;

/**
 * A constraint that follows an item beneath one that a later constraint poses is late, whether
 * either is off. The order suggested has none that is late, and keeps the rest as they were listed.
 **/
BOOST_AUTO_TEST_CASE(constraint_order_test) {
    const v3d::editor::test::Leg leg;
    const std::int64_t look = leg.add(leg.aim());
    const std::int64_t held = leg.add(leg.parent());
    const std::int64_t ik = leg.add(leg.ik());
    const Order order(*leg.scene);
    BOOST_CHECK((order.suggested() == Ids{ ik, look, held }));
    BOOST_REQUIRE_EQUAL(order.late().size(), 2U);
    BOOST_CHECK((order.late()[0] == Order::Late{ .reader = look, .writer = ik, .item = leg.thigh->documentId() }));
    BOOST_CHECK((order.late()[1] == Order::Late{ .reader = held, .writer = ik, .item = leg.thigh->documentId() }));

    List list = leg.scene->constraints();
    Constraint off = *list.at(ik);
    off.on = false;
    list.replace(off);
    BOOST_REQUIRE(leg.scene->constraints(list).has_value());
    BOOST_CHECK(Order(*leg.scene).late() == order.late());

    list.reorder(ik, 0);
    BOOST_REQUIRE(leg.scene->constraints(list).has_value());
    BOOST_CHECK(Order(*leg.scene).late().empty());
    BOOST_CHECK((Order(*leg.scene).suggested() == Ids{ ik, look, held }));
}

/**
 * A constraint with no target, and one whose target is gone, are after nothing.
 **/
BOOST_AUTO_TEST_CASE(constraint_order_idle_test) {
    const v3d::editor::test::Leg leg;
    Constraint idle = leg.aim();
    idle.target = 0;
    const std::int64_t first = leg.add(idle);
    idle = leg.parent();
    idle.target = leg.scene->nextDocumentId() + 1000;
    const std::int64_t second = leg.add(idle);
    const std::int64_t ik = leg.add(leg.ik());
    const Order order(*leg.scene);
    BOOST_CHECK((order.suggested() == Ids{ first, second, ik }));
    BOOST_CHECK(order.late().empty());
}

};  // namespace
};  // namespace v3d::editor::scene::constraint
