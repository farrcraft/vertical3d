/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/tests/control/rig/Pane.h>
#include <vertical3d/tests/support/constraint/Reach.h>
#include <vertical3d/tests/support/Look.h>

#include <string>

#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

namespace {

using v3d::editor::scene::constraint::Constraint;
using v3d::editor::scene::constraint::List;
using v3d::editor::test::Reach;

/**
 * An arm in the panel, whose sections above the constraints are folded.
 **/
struct Bench : v3d::editor::test::Pane {
    Bench() :
        Pane("v3d_constraint_rows"),
        arm(document->scene()) {
        look = [this]() { return v3d::editor::test::look(*document->scene()); };
    }

    Constraint at(const std::string& name) const {
        const List list = document->scene()->constraints();
        BOOST_REQUIRE_MESSAGE(list.named(name) != nullptr, name);
        return *list.named(name);
    }

    /** Put the arm on ik with the hand holding the cup, from the panel. **/
    void hold() {
        select("Fore");
        click(at("Snap to Target", "Add"));
        one("add constraint", [this]() { pick(at("IK to", "Add"), "Goal"); });
        click(at("Snap to Target", "Add"));
        select("Cup");
        one("add constraint", [this]() { pick(at("Parent to", "Add"), "Hand"); });
    }

    using Pane::at;

    Reach arm;
};

BOOST_AUTO_TEST_SUITE(constraint_rows_test)

/**
 * The panel puts an arm on IK and a cup in its hand. The hand goes to the goal, the cup stays where
 * it stands, and from then on both follow the goal.
 **/
BOOST_FIXTURE_TEST_CASE(the_panel_puts_a_cup_in_a_hand_on_ik, Bench) {
    const glm::mat4 stood = arm.world(arm.cup);
    hold();
    BOOST_CHECK_EQUAL(at("IK").items.size(), 2U);
    BOOST_CHECK_SMALL(glm::distance(arm.end(), arm.goal->translation()), 1e-3F);
    BOOST_CHECK_SMALL(Reach::apart(arm.world(arm.cup), stood), 1e-3F);
    arm.checkHolds();
}

/**
 * A drag of a weight is one change. With auto key on, it keys the weight.
 **/
BOOST_FIXTURE_TEST_CASE(a_weight_is_dragged, Bench) {
    hold();
    one("edit constraint", [this]() { drag(at("Weight", "Solved"), { -20.0F, -40.0F }); });
    const Constraint held = at("Parent");
    BOOST_CHECK_LT(held.numbers.at("weight"), 1.0F);
    BOOST_CHECK(document->scene()->curves(arm.cup->id()).empty());
    v3d::editor::scene::Timeline timeline = document->scene()->timeline();
    timeline.autoKey = true;
    document->scene()->timeline(timeline);
    frame({});
    drag(at("Weight", "Solved"), { -10.0F, -20.0F });
    BOOST_CHECK_EQUAL(document->scene()->curves(arm.cup->id()).size(), 1U);
    BOOST_CHECK(document->scene()->curves(arm.cup->id()).contains(List::path(held.id, "weight")));
    BOOST_CHECK(wrote("1 key"));
}

/**
 * The goal lists the ik that follows it, and its weight is dragged there as one change, though the
 * number is the arm's.
 **/
BOOST_FIXTURE_TEST_CASE(a_follower_is_changed_from_its_target, Bench) {
    hold();
    select("Goal");
    BOOST_REQUIRE(wrote("Followed By"));
    BOOST_CHECK(!wrote("Solved"));
    click(at("IK", "Followed By"));
    BOOST_CHECK(wrote("Poses Upper, Fore"));
    one("edit constraint", [this]() { drag(at("Weight", "Solved"), { -20.0F, -40.0F }); });
    BOOST_CHECK_LT(at("IK").numbers.at("weight"), 1.0F);
}

/**
 * Each switch, list and button is one change.
 **/
BOOST_FIXTURE_TEST_CASE(each_part_is_one_change, Bench) {
    hold();
    one("disable constraint", [this]() { click(end("Parent", "Constraints")); });
    one("enable constraint", [this]() { click(end("Parent", "Constraints")); });
    one("set constraint", [this]() { pick(at("Target", "Solved"), "Goal"); });
    BOOST_CHECK_EQUAL(at("Parent").target, arm.goal->documentId());
    one("set constraint", [this]() { pick(at("Target", "Solved"), "None"); });
    BOOST_CHECK_EQUAL(at("Parent").target, 0);
    one("reorder constraint", [this]() { click(at("Move Up", "Solved")); });
    BOOST_CHECK(wrote("Solved 1 of 2"));
    one("remove constraint", [this]() { click(at("Remove", "Solved")); });
    select("Fore");
    one("set constraint", [this]() { pick(at("Pole", "Solved"), "Cup"); });
    BOOST_CHECK_EQUAL(at("IK").pole, arm.cup->documentId());
    one("set constraint", [this]() { pick(at("From", "Solved"), "Fore"); });
    BOOST_CHECK_EQUAL(at("IK").items.size(), 1U);
}

/**
 * A constraint that follows what a later one poses is marked, and a button puts the list in order.
 **/
BOOST_FIXTURE_TEST_CASE(a_late_one_is_marked, Bench) {
    hold();
    BOOST_CHECK(!wrote("Solved too early"));
    click(at("Move Up", "Solved"));
    frame({});
    BOOST_CHECK(wrote("Solved too early"));
    one("order constraints", [this]() { click(at("Put in Order", "Solved")); });
    BOOST_CHECK(!wrote("Solved too early"));
    BOOST_CHECK(wrote("Solved 2 of 2"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
