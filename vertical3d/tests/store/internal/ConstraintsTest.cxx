/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/store/Scene.h>
#include <vertical3d/tests/store/Scenes.h>
#include <vertical3d/tests/support/constraint/Leg.h>
#include <vertical3d/tests/support/Look.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::editor::store::scenes {
namespace {

using v3d::editor::test::Leg;
using v3d::editor::test::look;
namespace constraint = v3d::editor::scene::constraint;

/**
 * Why a document is refused, or nothing when it is read.
 **/
std::string refusal(const Scratch& scratch) {
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    const std::expected<void, v3d::type::Failure> read = store.read(scratch.path(), &scene);
    return read ? std::string() : read.error().reason;
}

/**
 * Check that a document reads as a scene, its constraints, their order and their curves included.
 **/
void readsAs(const Scratch& scratch, const v3d::editor::scene::Scene& scene) {
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene read;
    BOOST_REQUIRE(store.read(scratch.path(), &read).has_value());
    BOOST_CHECK_EQUAL(look(read), look(scene));
    BOOST_CHECK(read.constraints() == scene.constraints());
}

BOOST_AUTO_TEST_SUITE(store_constraints_test)

/**
 * The constraints, their order and their curves are read as they were saved. A save writes only the
 * constraints that changed or moved.
 **/
BOOST_AUTO_TEST_CASE(constraints_are_saved_as_they_change) {
    const Scratch scratch("constraints");
    const Leg leg;
    const std::int64_t ik = leg.add(leg.ik());
    const std::int64_t aim = leg.add(leg.aim());
    leg.add(leg.parent());
    leg.key(*leg.thigh, Leg::weight(ik));
    v3d::editor::store::Scene store(logger());
    BOOST_REQUIRE(store.write(scratch.path(), *leg.scene).has_value());
    BOOST_CHECK_EQUAL(store.written().constraints, 3U);
    readsAs(scratch, *leg.scene);
    const auto saves = [&](std::size_t constraints, std::size_t rows) {
        BOOST_REQUIRE(store.write(scratch.path(), *leg.scene).has_value());
        BOOST_CHECK(!store.written().whole);
        BOOST_CHECK_EQUAL(store.written().constraints, constraints);
        BOOST_CHECK_EQUAL(store.written().rows, rows);
        readsAs(scratch, *leg.scene);
    };
    saves(0, 0);

    constraint::List list = leg.scene->constraints();
    constraint::Constraint changed = *list.at(aim);
    changed.on = false;
    changed.name = "Watch";
    changed.target = leg.goal->documentId();
    BOOST_REQUIRE(list.replace(changed));
    BOOST_REQUIRE(leg.scene->constraints(list).has_value());
    saves(1, 0);

    BOOST_REQUIRE(list.reorder(ik, 1));
    BOOST_REQUIRE(leg.scene->constraints(list).has_value());
    saves(2, 0);

    // the item holds the number, so its row is written too
    list.set(Leg::weight(aim), 0.25F);
    BOOST_REQUIRE(leg.scene->constraints(list).has_value());
    saves(1, 1);

    BOOST_REQUIRE(list.remove(aim));
    BOOST_REQUIRE(leg.scene->constraints(list).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), *leg.scene).has_value());
    BOOST_CHECK_EQUAL(query(scratch, "SELECT count(*) FROM constraints"), 2);
    readsAs(scratch, *leg.scene);
}

/**
 * A document read and written again writes no constraint. One whose target has gone is read, and is
 * idle.
 **/
BOOST_AUTO_TEST_CASE(constraints_read_are_known_to_be_saved) {
    const Scratch scratch("constraints_again");
    const Leg leg;
    leg.add(leg.ik());
    leg.add(leg.aim());
    BOOST_REQUIRE(leg.scene->remove(leg.goal->id()));
    BOOST_REQUIRE(v3d::editor::store::Scene(logger()).write(scratch.path(), *leg.scene).has_value());
    readsAs(scratch, *leg.scene);
    v3d::editor::store::Scene store(logger());
    v3d::editor::scene::Scene scene;
    BOOST_REQUIRE(store.read(scratch.path(), &scene).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(store.written().constraints, 0U);
}

/**
 * A document of version 10 has no table of constraints, and opens with none. Its first write adds
 * the table.
 **/
BOOST_AUTO_TEST_CASE(store_reads_and_migrates_version_10_test) {
    const Scratch scratch("version_10");
    const Leg leg;
    BOOST_REQUIRE(v3d::editor::store::Scene(logger()).write(scratch.path(), *leg.scene).has_value());
    alter(scratch, "DROP TABLE constraints; PRAGMA user_version = 10");
    v3d::editor::store::Scene store(logger());
    Leg other;
    BOOST_REQUIRE(store.read(scratch.path(), other.scene.get()).has_value());
    BOOST_CHECK(other.scene->constraints().empty());
    BOOST_CHECK_EQUAL(look(*other.scene), look(*leg.scene));
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), 10);

    constraint::List list;
    constraint::Constraint added = leg.ik();
    added.id = other.scene->nextDocumentId();
    other.scene->nextDocumentId(added.id + 1);
    list.add(added);
    BOOST_REQUIRE(other.scene->constraints(list).has_value());
    BOOST_REQUIRE(store.write(scratch.path(), *other.scene).has_value());
    BOOST_CHECK(!store.written().whole);
    BOOST_CHECK_EQUAL(query(scratch, "PRAGMA user_version"), v3d::editor::store::Scene::SCHEMA_VERSION);
    readsAs(scratch, *other.scene);
}

/**
 * A constraint this build cannot read as it was saved is refused, with a reason that names it and
 * says what is wrong.
 **/
BOOST_AUTO_TEST_CASE(a_damaged_constraint_is_refused) {
    const auto payload = [](const std::string& change) { return "UPDATE constraints SET payload = " + change; };
    struct Damage final {
        std::string said;
        std::string sql;
    };
    const std::vector<Damage> damages = {
        { "it was written by a later build", "UPDATE constraints SET type_version = 2" },
        { "it has no version this build can read", "UPDATE constraints SET type_version = 0" },
        { "its id is not one the document has given", "UPDATE constraints SET id = 900" },
        { "its kind, pin, is not one this build reads", "UPDATE constraints SET kind = 'pin'" },
        { "it has no name, or one that another has", "UPDATE constraints SET name = ''" },
        { "its payload is not an object", payload("'[]'") },
        { "pole", payload("json_remove(payload, '$.pole')") },
        { "its numbers are not an object", payload("json_set(payload, '$.numbers', 3)") },
        { "softness", payload("json_remove(payload, '$.numbers.softness')") },
        { "its weight is not a finite number", payload("json_set(payload, '$.numbers.weight', 'all')") },
        { "the weight of Leg.L is missing or out of range", payload("json_set(payload, '$.numbers.weight', 2)") },
        { "its items are not a list", payload("json_set(payload, '$.items', 3)") },
        { "its items are not a list", payload("json_set(payload, '$.items[0]', 900)") },
        { "its target or its pole", payload("json_set(payload, '$.target', -1)") },
        { "Leg.L poses Shin.L twice", payload("json_set(payload, '$.items[0]', json_extract(payload, '$.items[1]'))") },
        { "Leg.L cannot follow Shin.L, which it poses", payload("json_set(payload, '$.target', json_extract(payload, '$.items[1]'))") },
    };
    const Leg leg;
    leg.add(leg.ik());
    for (const Damage& damage : damages) {
        BOOST_TEST_CONTEXT(damage.sql) {
            const Scratch scratch("constraint_damaged");
            BOOST_REQUIRE(v3d::editor::store::Scene(logger()).write(scratch.path(), *leg.scene).has_value());
            alter(scratch, damage.sql);
            const std::string said = refusal(scratch);
            BOOST_CHECK_MESSAGE(said.find(damage.said) != std::string::npos, said);
            BOOST_CHECK_MESSAGE(said.find("constraint ") != std::string::npos, said);
        }
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::editor::store::scenes
