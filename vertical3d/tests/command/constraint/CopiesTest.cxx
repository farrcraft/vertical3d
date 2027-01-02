/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Transform.h>
#include <vertical3d/src/command/chain/Links.h>
#include <vertical3d/src/command/chain/Made.h>
#include <vertical3d/src/command/chain/Mirror.h>
#include <vertical3d/src/command/Duplicate.h>
#include <vertical3d/src/command/Insert.h>
#include <vertical3d/src/command/Remove.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/constraint/Leg.h>
#include <vertical3d/tests/support/Look.h>

#include <cstdint>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor::command::constraint {
namespace {

using v3d::editor::test::look;
using Ids = std::vector<std::int64_t>;
using Names = std::vector<std::string>;

/**
 * The document id of the item of a name.
 **/
std::int64_t idOf(const scene::Scene& scene, const std::string& name) {
    const boost::shared_ptr<scene::item::Item> found = scene.named(name);
    BOOST_REQUIRE_MESSAGE(found, name);
    return found->documentId();
}

/**
 * A duplicated rig has copies of the constraints among its items, each after its original, with its
 * numbers and its curves. What a copy follows is the copy, or the original when it was not copied.
 **/
BOOST_AUTO_TEST_CASE(constraint_duplicated_with_its_items_test) {
    const v3d::editor::test::Leg leg;
    BOOST_REQUIRE(leg.scene->parent(leg.knee->id(), leg.hip->id()));
    const std::int64_t ik = leg.add(leg.ik());
    const std::int64_t aim = leg.add(leg.aim());
    leg.key(*leg.thigh, v3d::editor::test::Leg::weight(ik));
    const std::string before = look(*leg.scene);

    const boost::shared_ptr<Insert> command = duplicate(leg.scene, { leg.hip });
    BOOST_REQUIRE(command);
    BOOST_CHECK_EQUAL(look(*leg.scene), before);
    command->redo();
    BOOST_CHECK((leg.names() == Names{ "Leg.L", "Leg.L.001", "Look" }));
    const scene::constraint::List list = leg.scene->constraints();
    const scene::constraint::Constraint& copy = *list.named("Leg.L.001");
    BOOST_CHECK((copy.items == Ids{ idOf(*leg.scene, "Thigh.L.001"), idOf(*leg.scene, "Shin.L.001") }));
    BOOST_CHECK_EQUAL(copy.target, leg.goal->documentId());
    BOOST_CHECK_EQUAL(copy.pole, idOf(*leg.scene, "Knee.001"));
    BOOST_CHECK(copy.numbers == list.at(ik)->numbers);
    BOOST_CHECK_EQUAL(list.at(aim)->target, leg.foot->documentId());
    const boost::shared_ptr<scene::item::Item> thigh = leg.scene->named("Thigh.L.001");
    BOOST_CHECK(leg.scene->curves(thigh->id()).contains(v3d::editor::test::Leg::weight(copy.id)));
    BOOST_CHECK_EQUAL(leg.scene->curves(thigh->id()).size(), 1U);
    BOOST_CHECK_EQUAL(leg.scene->curves(leg.thigh->id()).size(), 1U);
    const std::string after = look(*leg.scene);
    command->undo();
    BOOST_CHECK_EQUAL(look(*leg.scene), before);
    command->redo();
    BOOST_CHECK_EQUAL(look(*leg.scene), after);
}

/**
 * A copy of some of the items a constraint poses is not constrained, and does not keep the curves
 * of the numbers.
 **/
BOOST_AUTO_TEST_CASE(constraint_not_copied_in_part_test) {
    const v3d::editor::test::Leg leg;
    scene::constraint::Constraint both = leg.parent();
    both.items = { leg.prop->documentId(), leg.knee->documentId() };
    both.target = leg.goal->documentId();
    const std::int64_t id = leg.add(both);
    leg.key(*leg.prop, v3d::editor::test::Leg::weight(id));
    duplicate(leg.scene, { leg.prop })->redo();
    BOOST_CHECK((leg.names() == Names{ "Held" }));
    BOOST_CHECK(leg.scene->curves(leg.scene->named("Prop.001")->id()).empty());
}

/**
 * Deleting an item takes the constraints that pose it and leaves those that follow it idle, and
 * says which. Undo puts back the list, its order and its curves.
 **/
BOOST_AUTO_TEST_CASE(constraint_removed_with_its_items_test) {
    const v3d::editor::test::Leg leg;
    leg.add(leg.aim());
    const std::int64_t ik = leg.add(leg.ik());
    leg.add(leg.parent());
    leg.key(*leg.thigh, v3d::editor::test::Leg::weight(ik));
    const std::string before = look(*leg.scene);

    Remove command(leg.scene, { leg.shin });
    BOOST_CHECK_EQUAL(command.lost(), ". Constraints went with an item they posed: Leg.L. Constraints are idle without an item that was removed: Look, Held");
    command.redo();
    BOOST_CHECK((leg.names() == Names{ "Look", "Held" }));
    command.undo();
    BOOST_CHECK_EQUAL(look(*leg.scene), before);
    command.redo();
    command.undo();
    BOOST_CHECK_EQUAL(look(*leg.scene), before);
}

/**
 * A joint taken out of a chain takes the constraints that pose it, and its children stay.
 **/
BOOST_AUTO_TEST_CASE(constraint_goes_with_a_joint_taken_out_test) {
    const v3d::editor::test::Leg leg;
    const std::int64_t ik = leg.add(leg.ik());
    leg.add(leg.aim());
    leg.key(*leg.thigh, v3d::editor::test::Leg::weight(ik));
    const std::string before = look(*leg.scene);
    const chain::Made made = chain::remove(leg.scene, { leg.thigh });
    BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
    BOOST_CHECK_MESSAGE(made->said.find("Constraints went with an item they posed: Leg.L") != std::string::npos, made->said);
    BOOST_CHECK((leg.names() == Names{ "Look" }));
    BOOST_CHECK(leg.scene->parent(leg.shin->id()) == leg.hip);
    made->command->undo();
    BOOST_CHECK_EQUAL(look(*leg.scene), before);
    made->command->redo();
    BOOST_CHECK((leg.names() == Names{ "Look" }));
}

/**
 * A mirrored chain has the mirror image of the constraint that bends it, after the original and
 * with no curve. It follows the goal of the other side, or the same one when there is none.
 **/
BOOST_AUTO_TEST_CASE(constraint_mirrored_with_its_chain_test) {
    const v3d::editor::test::Leg leg;
    const std::int64_t ik = leg.add(leg.ik());
    leg.add(leg.aim());
    leg.key(*leg.thigh, v3d::editor::test::Leg::weight(ik));
    for (const bool sided : { false, true }) {
        BOOST_TEST_CONTEXT("another goal " << sided) {
            std::int64_t goal = leg.goal->documentId();
            if (sided) {
                const boost::shared_ptr<scene::item::Group> other = boost::make_shared<scene::item::Group>();
                other->name("Goal.R");
                leg.scene->add(other);
                goal = other->documentId();
            }
            const std::string before = look(*leg.scene);
            const chain::Made made = chain::mirror(leg.scene, { leg.thigh }, chain::Across::X);
            BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
            BOOST_CHECK((leg.names() == Names{ "Leg.L", "Leg.R", "Look" }));
            const scene::constraint::List list = leg.scene->constraints();
            const scene::constraint::Constraint& image = *list.named("Leg.R");
            BOOST_CHECK((image.items == Ids{ idOf(*leg.scene, "Thigh.R"), idOf(*leg.scene, "Shin.R") }));
            BOOST_CHECK_EQUAL(image.target, goal);
            BOOST_CHECK_EQUAL(image.pole, leg.knee->documentId());
            BOOST_CHECK(leg.scene->curves(leg.scene->named("Thigh.R")->id()).empty());
            const std::string after = look(*leg.scene);
            made->command->undo();
            BOOST_CHECK_EQUAL(look(*leg.scene), before);
            made->command->redo();
            BOOST_CHECK_EQUAL(look(*leg.scene), after);
            made->command->undo();
        }
    }
}

/**
 * The offset of a parent constraint as a matrix in its target's space.
 **/
glm::mat4 offsetOf(const scene::constraint::Constraint& constraint) {
    const auto read = [&constraint](const std::string& group) {
        return glm::vec3(constraint.numbers.at(group + ".x"), constraint.numbers.at(group + ".y"), constraint.numbers.at(group + ".z"));
    };
    return v3d::type::Transform{ .position = read("offset.translation"),
        .rotation = scene::fromEuler(read("offset.rotation"), scene::item::Item::Order::XYZ), .scale = read("offset.scale") }.matrix();
}

/**
 * Two joints held by a parent constraint, where it puts them, are mirror images when one follows
 * the image of what the other does, and when both follow one item. An aim's directions run the
 * other way along the image's axes.
 **/
BOOST_AUTO_TEST_CASE(constraint_mirrored_offset_test) {
    const v3d::editor::test::Leg leg;
    leg.goal->translation({ 0.5F, -2.0F, 1.0F });
    leg.goal->rotation(scene::fromEuler({ 20.0F, 30.0F, 40.0F }, scene::item::Item::Order::XYZ));
    scene::constraint::Constraint held = leg.parent();
    held.items = { leg.foot->documentId() };
    held.numbers["offset.translation.x"] = 0.75F;
    held.numbers["offset.translation.y"] = -0.25F;
    held.numbers["offset.rotation.y"] = 35.0F;
    held.numbers["offset.scale.z"] = 2.0F;
    scene::constraint::Constraint look = leg.aim();
    look.items = { leg.shin->documentId() };
    look.target = leg.goal->documentId();
    for (const boost::shared_ptr<scene::item::Item>& target : { boost::shared_ptr<scene::item::Item>(leg.goal), boost::shared_ptr<scene::item::Item>(leg.hip) }) {
        BOOST_TEST_CONTEXT(target->name()) {
            held.target = target->documentId();
            leg.add(held);
            leg.add(look);
            const bool whole = target == leg.hip;
            const chain::Made made = chain::mirror(leg.scene, { whole ? leg.hip : leg.thigh }, chain::Across::X);
            BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
            const scene::constraint::List list = leg.scene->constraints();
            const scene::constraint::Constraint& original = *list.named("Held");
            const scene::constraint::Constraint& image = *list.named("Held.001");
            const scene::evaluation::Evaluation at = leg.scene->evaluate();
            const boost::shared_ptr<scene::item::Item> other = whole ? leg.scene->named("Hip.001") : target;
            BOOST_REQUIRE(other);
            BOOST_CHECK_EQUAL(image.target, other->documentId());
            // the plane is through the origin, and an image's axes run the other way
            const glm::mat4 stood = at.placed(target->id()).world * offsetOf(original);
            const glm::mat4 placed = at.placed(other->id()).world * offsetOf(image);
            const glm::vec4 flip(-1.0F, 1.0F, 1.0F, 1.0F);
            for (int axis = 0; axis < 4; axis++) {
                const glm::vec4 wanted = flip * stood[axis] * (axis == 3 ? 1.0F : -1.0F);
                BOOST_CHECK_SMALL(glm::distance(placed[axis], wanted), 1e-4F);
            }
            const scene::constraint::Constraint& turned = *list.named("Look.001");
            BOOST_CHECK_EQUAL(turned.numbers.at("axis.z"), -list.named("Look")->numbers.at("axis.z"));
            BOOST_CHECK_EQUAL(turned.numbers.at("up.y"), -list.named("Look")->numbers.at("up.y"));
            made->command->undo();
            BOOST_REQUIRE(leg.scene->constraints(scene::constraint::List()).has_value());
        }
    }
}

};  // namespace
};  // namespace v3d::editor::command::constraint
