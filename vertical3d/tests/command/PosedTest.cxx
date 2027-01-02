/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Group.h>
#include <vertical3d/src/command/Parent.h>
#include <vertical3d/src/command/Place.h>
#include <vertical3d/src/manipulator/Target.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Unsolved.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/tests/support/constraint/Hold.h>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/ext/quaternion_float.hpp>
#include <glm/geometric.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/mat4x4.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec3.hpp>

namespace {

namespace command = v3d::editor::command;
using v3d::editor::manipulator::Target;
using v3d::editor::scene::item::Group;
using v3d::editor::scene::item::Item;
using v3d::editor::scene::Scene;

constexpr float CLOSE = 1e-4F;

/**
 * A cup that a constraint holds at a hand, with a handle beneath it. The cup's own values put it
 * at (1, 0, 0), and the hand is at (5, 2, 0), turned a quarter about z.
 **/
struct Table {
    Table() {
        cup->translation(glm::vec3(1.0F, 0.0F, 0.0F));
        handle->translation(glm::vec3(0.0F, 1.0F, 0.0F));
        hand->translation(glm::vec3(5.0F, 2.0F, 0.0F));
        hand->rotation(glm::angleAxis(glm::radians(90.0F), glm::vec3(0.0F, 0.0F, 1.0F)));
        BOOST_REQUIRE(scene->parent(handle->id(), cup->id()));
    }

    boost::shared_ptr<Group> group() const {
        const boost::shared_ptr<Group> made = boost::make_shared<Group>();
        scene->add(made);
        return made;
    }

    glm::vec3 at(const Item& item) const {
        return { scene->evaluate().placed(item.id()).world[3] };
    }

    /** Where an item would be with no constraint. **/
    glm::vec3 own(const Item& item) const {
        return { v3d::editor::scene::evaluation::unsolved(*scene, scene->evaluate()).placed(item.id()).world[3] };
    }

    boost::shared_ptr<Scene> scene = boost::make_shared<Scene>();
    boost::shared_ptr<Group> cup = group();
    boost::shared_ptr<Group> handle = group();
    boost::shared_ptr<Group> hand = group();
};

bool near(const glm::vec3& first, const glm::vec3& second) {
    return glm::distance(first, second) < CLOSE;
}

BOOST_AUTO_TEST_SUITE(command_posed_test)

/**
 * The handles of an item a constraint poses are where it is shown. A drag changes the item's own
 * values by as much as it moves, and the constraint keeps the item where it holds it.
 **/
BOOST_FIXTURE_TEST_CASE(handles_are_where_a_posed_item_is_shown, Table) {
    v3d::editor::test::hold(scene.get(), *cup, *hand);
    cup->selected(true);
    Target target = Target::selected(*scene, v3d::editor::selection::SelectMask::Object);
    BOOST_CHECK(near(target.pivot(), glm::vec3(5.0F, 2.0F, 0.0F)));
    BOOST_CHECK(near(target.axes() * glm::vec3(1.0F, 0.0F, 0.0F), glm::vec3(0.0F, 1.0F, 0.0F)));

    const glm::quat turn = glm::angleAxis(glm::radians(30.0F), glm::vec3(0.0F, 0.0F, 1.0F));
    target.move({ .offset = glm::vec3(0.0F, 3.0F, 0.0F), .turn = turn }, target.pivot(), glm::quat(1.0F, 0.0F, 0.0F, 0.0F));
    BOOST_CHECK(near(target.pivot(), glm::vec3(5.0F, 5.0F, 0.0F)));
    BOOST_CHECK(near(target.axes() * glm::vec3(1.0F, 0.0F, 0.0F), turn * glm::vec3(0.0F, 1.0F, 0.0F)));
    BOOST_CHECK(near(cup->translation(), glm::vec3(1.0F, 3.0F, 0.0F)));
    BOOST_CHECK(near(cup->rotation() * glm::vec3(1.0F, 0.0F, 0.0F), turn * glm::vec3(1.0F, 0.0F, 0.0F)));
    BOOST_CHECK(near(at(*cup), glm::vec3(5.0F, 2.0F, 0.0F)));
}

/**
 * An item placed in the scene's space beneath a posed one ends where the values say.
 **/
BOOST_FIXTURE_TEST_CASE(an_item_is_placed_beneath_a_posed_one, Table) {
    v3d::editor::test::hold(scene.get(), *cup, *hand);
    const glm::vec3 before = handle->translation();
    const auto placed = command::place(scene, { handle }, { .translation = glm::vec3(7.0F, 7.0F, 7.0F), .space = command::Placing::Space::Scene });
    BOOST_REQUIRE(placed.has_value());
    BOOST_CHECK(near(at(*handle), glm::vec3(7.0F)));
    (*placed)->undo();
    BOOST_CHECK(handle->translation() == before);
}

/**
 * An item a constraint poses in part keeps its own place in the world beneath another parent, so it
 * is shown where it was. One put beneath a posed item is shown where it was too.
 **/
BOOST_FIXTURE_TEST_CASE(a_new_parent_keeps_an_items_own_place, Table) {
    v3d::editor::test::hold(scene.get(), *cup, *hand, 0.5F);
    const boost::shared_ptr<Group> shelf = group();
    shelf->translation(glm::vec3(0.0F, 0.0F, 4.0F));
    shelf->scale(glm::vec3(2.0F));
    const glm::vec3 shown = at(*cup);
    BOOST_REQUIRE(near(shown, glm::vec3(3.0F, 1.0F, 0.0F)));
    command::Parent beneath(scene, { .item = cup, .parent = shelf });
    BOOST_REQUIRE(!beneath.empty());
    beneath.redo();
    BOOST_CHECK(near(own(*cup), glm::vec3(1.0F, 0.0F, 0.0F)));
    BOOST_CHECK(near(at(*cup), shown));
    beneath.undo();
    BOOST_CHECK(cup->translation() == glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_CHECK(near(at(*cup), shown));

    const boost::shared_ptr<Group> spoon = group();
    spoon->translation(glm::vec3(-2.0F, 0.0F, 1.0F));
    command::Parent(scene, { .item = spoon, .parent = cup }).redo();
    BOOST_CHECK(near(at(*spoon), glm::vec3(-2.0F, 0.0F, 1.0F)));
}

/**
 * A group stands at the middle of where its items are shown, and an item in it that a constraint
 * poses in part is shown where it was.
 **/
BOOST_FIXTURE_TEST_CASE(a_group_takes_a_posed_item, Table) {
    v3d::editor::test::hold(scene.get(), *cup, *hand, 0.5F);
    const boost::shared_ptr<Group> spoon = group();
    spoon->translation(glm::vec3(-3.0F, 1.0F, 2.0F));
    command::Group grouped(scene, { cup, spoon });
    grouped.redo();
    BOOST_CHECK(near(grouped.group()->translation(), glm::vec3(0.0F, 1.0F, 1.0F)));
    BOOST_CHECK(near(at(*cup), glm::vec3(3.0F, 1.0F, 0.0F)));
    BOOST_CHECK(near(own(*cup), glm::vec3(1.0F, 0.0F, 0.0F)));
    BOOST_CHECK(near(at(*spoon), glm::vec3(-3.0F, 1.0F, 2.0F)));
    grouped.undo();
    BOOST_CHECK(cup->translation() == glm::vec3(1.0F, 0.0F, 0.0F));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
