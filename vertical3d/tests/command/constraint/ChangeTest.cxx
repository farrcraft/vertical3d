/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/command/constraint/Change.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/Kinds.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Group.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/constraint/Leg.h>
#include <vertical3d/tests/support/Look.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace v3d::editor::command::constraint {
namespace {

using v3d::editor::test::look;
using Names = std::vector<std::string>;

/**
 * Each change is one undo, which puts back the constraints, their order and their curves exactly.
 * Redo makes it again.
 **/
BOOST_AUTO_TEST_CASE(constraint_changes_undo_test) {
    const v3d::editor::test::Leg leg;
    const std::int64_t ik = leg.add(leg.ik());
    leg.add(leg.aim());
    leg.add(leg.parent());
    leg.key(*leg.thigh, v3d::editor::test::Leg::weight(ik));
    const Change::Subject subject{ .scene = leg.scene, .constraint = "Leg.L" };
    scene::constraint::Constraint other = *leg.scene->constraints().at(ik);
    other.items = { leg.shin->documentId(), leg.foot->documentId() };
    other.pole = 0;
    other.numbers["softness"] = 0.5F;
    struct Made final {
        const char* said;
        std::function<Change::Made()> make;
        Names names;
    };
    const std::vector<Made> changes = {
        { "added the constraint Look.001", [&]() { return Change::add(leg.scene, leg.aim()); }, { "Leg.L", "Look", "Held", "Look.001" } },
        { "removed the constraint Leg.L", [&]() { return Change::remove(subject); }, { "Look", "Held" } },
        { "renamed Leg.L to Held.001", [&]() { return Change::rename(subject, "Held"); }, { "Held.001", "Look", "Held" } },
        { "switched Leg.L off", [&]() { return Change::enable(subject, false); }, { "Leg.L", "Look", "Held" } },
        { "moved Leg.L to place 2", [&]() { return Change::reorder(subject, 2); }, { "Look", "Held", "Leg.L" } },
        { "changed Leg.L", [&]() { return Change::set(subject, other); }, { "Leg.L", "Look", "Held" } },
    };
    for (const Made& each : changes) {
        BOOST_TEST_CONTEXT(each.said) {
            const std::string before = look(*leg.scene);
            const Change::Made made = each.make();
            BOOST_REQUIRE(made.has_value());
            BOOST_CHECK_EQUAL((*made)->said(), each.said);
            BOOST_CHECK(!(*made)->empty());
            BOOST_CHECK_EQUAL(look(*leg.scene), before);
            (*made)->redo();
            const std::string after = look(*leg.scene);
            BOOST_CHECK(after != before);
            BOOST_CHECK(leg.names() == each.names);
            (*made)->undo();
            BOOST_CHECK_EQUAL(look(*leg.scene), before);
            (*made)->redo();
            BOOST_CHECK_EQUAL(look(*leg.scene), after);
            (*made)->undo();
        }
    }
}

/**
 * Several constraints are added as one change, and the list is put in order as one.
 **/
BOOST_AUTO_TEST_CASE(constraint_several_changes_test) {
    const v3d::editor::test::Leg leg;
    const std::string before = look(*leg.scene);
    const Change::Made added = Change::add(leg.scene, std::vector<scene::constraint::Constraint>{ leg.aim(), leg.parent(), leg.parent(), leg.ik() });
    BOOST_REQUIRE(added.has_value());
    BOOST_CHECK_EQUAL((*added)->said(), "added the constraints Look, Held, Held.001, Leg.L");
    (*added)->redo();
    const std::string unordered = look(*leg.scene);
    const Change::Made ordered = Change::order(leg.scene);
    BOOST_REQUIRE(ordered.has_value());
    BOOST_CHECK_EQUAL((*ordered)->name(), "order constraints");
    (*ordered)->redo();
    BOOST_CHECK((leg.names() == Names{ "Leg.L", "Look", "Held", "Held.001" }));
    BOOST_CHECK((*Change::order(leg.scene))->empty());
    (*ordered)->undo();
    BOOST_CHECK_EQUAL(look(*leg.scene), unordered);
    (*added)->undo();
    BOOST_CHECK_EQUAL(look(*leg.scene), before);
}

/**
 * A change that changes nothing is empty and says so, and one the scene refuses says why.
 **/
BOOST_AUTO_TEST_CASE(constraint_changes_refused_test) {
    const v3d::editor::test::Leg leg;
    leg.add(leg.ik());
    const Change::Subject subject{ .scene = leg.scene, .constraint = "Leg.L" };
    const scene::constraint::Constraint held = *leg.scene->constraints().named("Leg.L");
    for (const Change::Made& made : { Change::rename(subject, "Leg.L"), Change::enable(subject, true), Change::reorder(subject, 0), Change::set(subject, held) }) {
        BOOST_REQUIRE(made.has_value());
        BOOST_CHECK((*made)->empty());
        BOOST_CHECK((*made)->said().find("already") != std::string::npos);
    }
    scene::constraint::Constraint twice = held;
    twice.items.push_back(leg.shin->documentId());
    const Change::Subject nobody{ .scene = leg.scene, .constraint = "Arm" };
    const std::int64_t next = leg.scene->nextDocumentId();
    struct Refused final {
        Change::Made made;
        const char* said;
    };
    const std::vector<Refused> refusals = {
        { Change::add(leg.scene, twice), "add constraint: Leg.L.001 poses Shin.L twice" },
        { Change::add(leg.scene, scene::constraint::Constraint()), "add constraint: a scene and a kind are given" },
        { Change::set(subject, twice), "set constraint: Leg.L poses Shin.L twice" },
        { Change::reorder(subject, 1), "reorder constraint: there is no place 1, and the last is 0" },
        { Change::rename(subject, ""), "rename constraint: a name is given" },
        { Change::remove(nobody), "remove constraint: the scene has no constraint called Arm" },
        { Change::enable(nobody, false), "disable constraint: the scene has no constraint called Arm" },
    };
    for (const Refused& refused : refusals) {
        BOOST_REQUIRE(!refused.made.has_value());
        BOOST_CHECK_EQUAL(refused.made.error().reason, refused.said);
    }
    BOOST_CHECK_EQUAL(leg.scene->nextDocumentId(), next);
}

/**
 * A new constraint with no name has its kind's title, and starts at its kind's numbers.
 **/
BOOST_AUTO_TEST_CASE(constraint_added_with_defaults_test) {
    const v3d::editor::test::Leg leg;
    scene::constraint::Constraint wanted = leg.ik();
    wanted.name.clear();
    leg.add(wanted);
    const scene::constraint::List list = leg.scene->constraints();
    BOOST_REQUIRE(list.named("IK") != nullptr);
    BOOST_CHECK_EQUAL(list.named("IK")->numbers.at("weight"), 1.0F);
    BOOST_CHECK(list.named("IK")->on);
}

/**
 * A document makes a change as one undo. It sets a constraint's number by its path on the first
 * item it poses, and refuses a parent or a group that would break a constraint.
 **/
BOOST_AUTO_TEST_CASE(constraint_in_a_document_test) {
    document::Document document(boost::make_shared<v3d::log::Logger>(), boost::filesystem::temp_directory_path() / "v3d_constraints");
    const boost::shared_ptr<scene::item::Group> hand = boost::make_shared<scene::item::Group>();
    const boost::shared_ptr<scene::item::Group> cup = boost::make_shared<scene::item::Group>();
    BOOST_REQUIRE(document.create(hand, "Hand").has_value());
    BOOST_REQUIRE(document.create(cup, "Cup").has_value());
    const std::string before = look(*document.scene());
    const scene::constraint::Constraint wanted{ .name = "Grip", .kind = scene::constraint::kindNamed("parent"), .items = { cup->documentId() },
        .target = hand->documentId() };
    const document::Outcome added = document.constrain(Change::add(document.scene(), wanted));
    BOOST_REQUIRE(added.has_value());
    BOOST_CHECK(added->undoable);
    BOOST_CHECK_EQUAL(added->message, "added the constraint Grip");

    const std::string weight = scene::constraint::List::path(document.scene()->constraints().named("Grip")->id, "weight");
    BOOST_REQUIRE(document.set({ cup }, weight, 0.5F).has_value());
    BOOST_CHECK_EQUAL(document.scene()->constraints().named("Grip")->numbers.at("weight"), 0.5F);
    BOOST_CHECK(!document.set({ cup }, weight, 2.0F).has_value());
    BOOST_CHECK(!document.set({ hand }, weight, 0.5F).has_value());
    BOOST_REQUIRE(document.undo().has_value());
    BOOST_CHECK_EQUAL(document.scene()->constraints().named("Grip")->numbers.at("weight"), 1.0F);

    const document::Outcome parented = document.reparent(hand, cup);
    BOOST_REQUIRE(!parented.has_value());
    BOOST_CHECK_EQUAL(parented.error().reason, "parent: Hand cannot go there, since Grip cannot follow Hand, which is beneath Cup, an item it poses");

    const document::Outcome same = document.constrain(Change::enable({ .scene = document.scene(), .constraint = "Grip" }, true));
    BOOST_REQUIRE(same.has_value());
    BOOST_CHECK(!same->undoable);
    BOOST_CHECK(!document.constrain(Change::remove({ .scene = document.scene(), .constraint = "Grasp" })).has_value());
    BOOST_REQUIRE(document.undo().has_value());
    BOOST_CHECK_EQUAL(look(*document.scene()), before);
}

/**
 * A joint cannot be grouped out of the chain a constraint bends. A chain can be grouped whole.
 **/
BOOST_AUTO_TEST_CASE(constraint_refuses_a_group_test) {
    document::Document document(boost::make_shared<v3d::log::Logger>(), boost::filesystem::temp_directory_path() / "v3d_constraints");
    const auto joint = [&document](const char* name, const boost::shared_ptr<scene::item::Item>& above) {
        BOOST_REQUIRE(document.createJoint(above, glm::vec3(1.0F, 0.0F, 0.0F)).has_value());
        const boost::shared_ptr<scene::item::Item> made = document.scene()->items().back();
        made->name(name);
        return made;
    };
    const boost::shared_ptr<scene::item::Item> upper = joint("Upper", nullptr);
    const boost::shared_ptr<scene::item::Item> lower = joint("Lower", upper);
    const boost::shared_ptr<scene::item::Item> end = joint("End", lower);
    BOOST_REQUIRE(document.constrain(Change::add(document.scene(), { .name = "Bend", .kind = scene::constraint::kindNamed("ik"),
        .items = { upper->documentId(), lower->documentId(), end->documentId() } })).has_value());
    const document::Outcome grouped = document.group({ upper, lower, end });
    BOOST_REQUIRE(grouped.has_value());
    BOOST_REQUIRE(document.undo().has_value());
    const std::string before = look(*document.scene());
    BOOST_REQUIRE(document.createJoint(nullptr, glm::vec3(0.0F)).has_value());
    const document::Outcome apart = document.group({ lower, document.scene()->items().back() });
    BOOST_REQUIRE(!apart.has_value());
    BOOST_CHECK_EQUAL(apart.error().reason, "group: Bend bends a chain, in which Lower has to be beneath Upper");
    BOOST_REQUIRE(document.undo().has_value());
    BOOST_CHECK_EQUAL(look(*document.scene()), before);
}

};  // namespace
};  // namespace v3d::editor::command::constraint
