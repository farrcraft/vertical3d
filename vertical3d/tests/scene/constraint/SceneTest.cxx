/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/Curve.h>
#include <vertical3d/src/command/Edit.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Properties.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/constraint/Leg.h>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::scene::constraint {
namespace {

/**
 * Where each item is at a frame, in the scene's order.
 **/
std::vector<glm::mat4> places(const Scene& scene, float frame) {
    const evaluation::Evaluation evaluation = scene.evaluate(frame);
    std::vector<glm::mat4> found;
    for (const boost::shared_ptr<item::Item>& item : scene.items()) {
        found.push_back(evaluation.placed(item->id()).world);
    }
    return found;
}

/**
 * A constraint's numbers are properties of the first item it poses, and of no other. A curve drives
 * one, kept within its range, and an edit of it is pending until the frame is set.
 **/
BOOST_AUTO_TEST_CASE(constraint_numbers_are_properties_test) {
    const v3d::editor::test::Leg leg;
    const std::int64_t id = leg.add(leg.ik());
    const std::string weight = v3d::editor::test::Leg::weight(id);
    BOOST_CHECK(declares(*leg.thigh, weight));
    BOOST_CHECK(!declares(*leg.shin, weight));
    BOOST_CHECK(!declares(*leg.goal, weight));
    BOOST_CHECK_EQUAL(properties(*leg.thigh).size(), properties(item::Item::Kind::Joint).size() + 2);
    BOOST_CHECK_EQUAL(values(*leg.thigh, glm::vec3(0.0F)).at(weight), 1.0F);

    leg.scene->frame(5);
    leg.key(*leg.thigh, weight);
    BOOST_CHECK_CLOSE(leg.scene->evaluate().pose(*leg.thigh).constraints.at(weight).value, 0.5F, 1e-3F);
    v3d::animation::Curve over;
    over.set(1.0F, 3.0F);
    BOOST_REQUIRE(leg.scene->curve(leg.thigh->id(), weight, over));
    BOOST_CHECK_EQUAL(leg.scene->evaluate().pose(*leg.thigh).constraints.at(weight).value, 1.0F);

    command::Edit::Values wanted = command::Edit::of(*leg.thigh);
    wanted.pose = posed(leg.thigh->kind(), wanted.pose, { { weight, 0.25F } });
    BOOST_CHECK(valid(*leg.thigh, wanted.pose));
    BOOST_CHECK(!command::Edit::same(wanted, command::Edit::of(*leg.thigh)));
    command::Edit::apply(leg.thigh.get(), wanted);
    BOOST_CHECK_EQUAL(leg.scene->constraints().at(id)->numbers.at("weight"), 0.25F);
    BOOST_CHECK_EQUAL(leg.scene->evaluate().pose(*leg.thigh).constraints.at(weight).value, 0.25F);
    leg.scene->frame(6);
    BOOST_CHECK_EQUAL(leg.scene->evaluate().pose(*leg.thigh).constraints.at(weight).value, 1.0F);

    wanted.pose = posed(leg.thigh->kind(), wanted.pose, { { weight, 1.25F } });
    BOOST_CHECK(!valid(*leg.thigh, wanted.pose));
}

/**
 * Constraints, one keyed and one pending, place every item where it was.
 **/
BOOST_AUTO_TEST_CASE(constraints_place_nothing_test) {
    const v3d::editor::test::Leg leg;
    leg.goal->translation({ 4.0F, 1.0F, 0.0F });
    leg.key(*leg.shin, "rotation.z");
    const std::vector<glm::mat4> before = places(*leg.scene, 4.5F);
    const std::int64_t id = leg.add(leg.ik());
    leg.add(leg.aim());
    leg.add(leg.parent());
    leg.key(*leg.thigh, v3d::editor::test::Leg::weight(id));
    BOOST_CHECK(places(*leg.scene, 4.5F) == before);
}

/**
 * When another item becomes the first that a constraint poses, it takes the numbers, their curves
 * and the edits pending on them.
 **/
BOOST_AUTO_TEST_CASE(constraint_numbers_follow_the_first_item_test) {
    const v3d::editor::test::Leg leg;
    const std::int64_t id = leg.add(leg.parent());
    const std::string weight = v3d::editor::test::Leg::weight(id);
    leg.key(*leg.prop, weight);
    command::Edit::Values wanted = command::Edit::of(*leg.prop);
    wanted.pose.constraints.at(weight).value = 0.75F;
    command::Edit::apply(leg.prop.get(), wanted);

    List list = leg.scene->constraints();
    Constraint moved = *list.at(id);
    moved.items = { leg.goal->documentId(), leg.prop->documentId() };
    BOOST_REQUIRE(list.replace(moved));
    BOOST_REQUIRE(leg.scene->constraints(list).has_value());
    BOOST_CHECK(leg.scene->constraints() == list);
    BOOST_CHECK(leg.scene->curves(leg.prop->id()).empty());
    BOOST_CHECK(leg.prop->constraints().empty());
    BOOST_CHECK(leg.scene->curves(leg.goal->id()).contains(weight));
    BOOST_CHECK_EQUAL(leg.scene->evaluate().pose(*leg.goal).constraints.at(weight).value, 0.75F);
    leg.scene->frame(9);
    BOOST_CHECK_EQUAL(leg.scene->evaluate().pose(*leg.goal).constraints.at(weight).value, 1.0F);
}

/**
 * A removed item takes the constraints that pose it, with their numbers and curves. One that reads
 * it stays.
 **/
BOOST_AUTO_TEST_CASE(constraint_goes_with_what_it_poses_test) {
    const v3d::editor::test::Leg leg;
    const std::int64_t id = leg.add(leg.ik());
    leg.add(leg.aim());
    leg.add(leg.parent());
    leg.key(*leg.thigh, v3d::editor::test::Leg::weight(id));
    BOOST_REQUIRE(leg.scene->remove(leg.shin->id()));
    BOOST_CHECK((leg.names() == std::vector<std::string>{ "Look", "Held" }));
    BOOST_CHECK(leg.scene->curves(leg.thigh->id()).empty());
    BOOST_CHECK(leg.thigh->constraints().empty());
    BOOST_CHECK_EQUAL(leg.scene->constraints().named("Look")->target, leg.foot->documentId());
    leg.scene->clear();
    BOOST_CHECK(leg.scene->constraints().empty());
}

/**
 * A parent that would break a constraint is refused, and the reason names the items. One that does
 * not is allowed.
 **/
BOOST_AUTO_TEST_CASE(constraint_refuses_a_parent_test) {
    const v3d::editor::test::Leg leg;
    leg.add(leg.ik());
    const auto refused = leg.scene->parentable(leg.shin->id(), leg.hip->id());
    BOOST_REQUIRE(!refused.has_value());
    BOOST_CHECK_EQUAL(refused.error().reason, "Leg.L bends a chain, in which Shin.L has to be beneath Thigh.L");
    BOOST_CHECK(!leg.scene->parent(leg.shin->id(), leg.hip->id()));
    BOOST_CHECK(leg.scene->parent(leg.shin->id()) == leg.thigh);

    const auto followed = leg.scene->parentable(leg.goal->id(), leg.foot->id());
    BOOST_REQUIRE(!followed.has_value());
    BOOST_CHECK_EQUAL(followed.error().reason, "Leg.L cannot follow Goal.L, which is beneath Thigh.L, an item it poses");
    BOOST_CHECK(!leg.scene->parent(leg.goal->id(), leg.foot->id()));

    BOOST_CHECK(!leg.scene->parentable(leg.hip->id(), leg.foot->id()).has_value());
    BOOST_CHECK(leg.scene->parent(leg.goal->id(), leg.hip->id()));
    BOOST_CHECK(leg.scene->parent(leg.thigh->id(), 0));
}

};  // namespace
};  // namespace v3d::editor::scene::constraint
