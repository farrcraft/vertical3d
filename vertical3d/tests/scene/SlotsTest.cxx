/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/Failure.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/Slots.h>
#include <vertical3d/tests/support/Figures.h>

#include <cstdint>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;

BOOST_AUTO_TEST_SUITE(scene_slots_test)

/**
 * A slot is taken with its attachments and what the skins hold of them, and nothing of the others.
 **/
BOOST_AUTO_TEST_CASE(a_slot_is_taken_with_what_is_its_own) {
    const v3d::editor::test::Puppet puppet;
    const flat::Setup& whole = puppet.figure->setup();
    const flat::Setup arm = v3d::editor::scene::slotsOf(whole, [](const flat::Slot& slot) { return slot.name == "arm"; });
    BOOST_REQUIRE_EQUAL(arm.slots.size(), 1U);
    BOOST_CHECK(arm.slots.front() == whole.slots.front());
    BOOST_CHECK_EQUAL(arm.attachments.size(), 2U);
    BOOST_REQUIRE_EQUAL(arm.skins.size(), 1U);
    BOOST_CHECK(arm.skins.front().attachments == (std::vector<std::int64_t>{ whole.attachments[1].id, whole.attachments[2].id }));
}

/**
 * Copies put into the setup they are from take ids and a name of their own, and go where they are
 * asked to. The setup agrees with itself.
 **/
BOOST_AUTO_TEST_CASE(copies_join_beside_their_originals) {
    const v3d::editor::test::Puppet puppet;
    flat::Setup setup = puppet.figure->setup();
    std::int64_t next = 100;
    const flat::Setup arm = v3d::editor::scene::slotsOf(setup, [](const flat::Slot& slot) { return slot.name == "arm"; });
    BOOST_REQUIRE(v3d::editor::scene::join(&setup, v3d::editor::scene::renumbered(arm, { { puppet.arm->documentId(), 7 } }, &next), 1).has_value());
    BOOST_REQUIRE_EQUAL(setup.slots.size(), 3U);
    BOOST_CHECK_EQUAL(setup.slots[1].name, "arm.001");
    BOOST_CHECK_EQUAL(setup.slots[1].joint, 7);
    BOOST_CHECK_EQUAL(setup.slots[1].shows, "wave");
    BOOST_CHECK_EQUAL(next, 103);
    BOOST_CHECK_EQUAL(setup.skins.front().attachments.size(), 5U);
    BOOST_CHECK(setup.check().has_value());
}

/**
 * What another skin than the default holds has no place in a setup without that skin. The refusal
 * names the skin and changes nothing.
 **/
BOOST_AUTO_TEST_CASE(a_skin_that_is_not_there_refuses_its_slots) {
    const v3d::editor::test::Puppet puppet;
    flat::Setup from = puppet.figure->setup();
    from.skins.push_back({ .id = 90, .name = "armour", .attachments = { from.attachments.back().id } });
    flat::Setup into;
    into.skins = { { .id = 91, .name = "default" } };
    const flat::Setup before = into;
    const auto joined = v3d::editor::scene::join(&into, from, 0);
    BOOST_REQUIRE(!joined.has_value());
    BOOST_CHECK_EQUAL(joined.error().reason, "the skin 'armour' holds what its slots show");
    BOOST_CHECK(into == before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
