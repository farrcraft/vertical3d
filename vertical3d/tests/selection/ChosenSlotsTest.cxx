/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/tests/support/CutOut.h>

#include <cstddef>
#include <cstdint>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

using v3d::editor::selection::ChosenSlots;

/**
 * A figure with two slots on its root and one on an arm.
 **/
struct Arm : v3d::editor::test::CutOut {
    Arm() :
        CutOut("chosen_slots"),
        arm(joint("arm", root)) {
        slot("body", *root, "body.png", { .size = glm::vec2(1.0F) });
        slot("belt", *root, "belt.png", { .size = glm::vec2(1.0F) });
        slot("sleeve", *arm, "sleeve.png", { .size = glm::vec2(1.0F) });
    }

    std::int64_t id(std::size_t place) const {
        return figure->setup().slots[place].id;
    }

    boost::shared_ptr<v3d::editor::scene::item::flat::Joint> arm;
    ChosenSlots slots;
};

BOOST_AUTO_TEST_SUITE(chosen_slots_test)

/**
 * A click chooses one slot and selects its joint alone. While adding, it adds a slot or lets it
 * go, and a joint stays selected while a chosen slot stands on it.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_goes_with_its_joint, Arm) {
    arm->selected(true);
    slots.click(&scene, { .slot = id(0) }, false);
    BOOST_CHECK(root->selected() && !arm->selected());
    BOOST_CHECK(slots.has(id(0)));

    slots.click(&scene, { .slot = id(1) }, true);
    slots.click(&scene, { .slot = id(2) }, true);
    BOOST_CHECK(root->selected() && arm->selected());
    BOOST_CHECK_EQUAL(slots.of(scene, *figure).size(), 3U);
    slots.click(&scene, { .slot = id(0) }, true);
    BOOST_CHECK(root->selected());
    slots.click(&scene, { .slot = id(1) }, true);
    BOOST_CHECK(!root->selected() && arm->selected());

    // a slot there is none of changes nothing
    slots.click(&scene, { .slot = 1000 }, false);
    BOOST_CHECK(slots.has(id(2)) && arm->selected());
}

/**
 * A slot is let go once its joint is not selected, and an attachment once it is gone. A slot
 * that is deleted while its joint is selected is chosen again when it is back.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_let_go_with_its_joint, Arm) {
    const std::int64_t part = figure->setup().attachments[2].id;
    slots.click(&scene, { .slot = id(2), .attachment = part }, false);
    BOOST_CHECK_EQUAL(slots.of(scene, *figure).front().attachment, part);
    v3d::editor::scene::item::flat::Setup setup = figure->setup();
    setup.withoutAttachments({ part });
    BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());
    slots.prune(scene);
    BOOST_REQUIRE_EQUAL(slots.all().size(), 1U);
    BOOST_CHECK_EQUAL(slots.all().front().attachment, 0);

    scene.deselect();
    BOOST_CHECK(slots.of(scene, *figure).empty());
    slots.prune(scene);
    arm->selected(true);
    BOOST_CHECK(slots.of(scene, *figure).empty());

    slots.click(&scene, { .slot = id(2) }, false);
    const v3d::editor::scene::item::flat::Setup before = figure->setup();
    setup.withoutJoints({ arm->documentId() });
    BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());
    slots.prune(scene);
    BOOST_CHECK(slots.of(scene, *figure).empty());
    BOOST_REQUIRE(scene.setup(figure->id(), before).has_value());
    BOOST_CHECK_EQUAL(slots.of(scene, *figure).size(), 1U);
    BOOST_REQUIRE(scene.setup(figure->id(), setup).has_value());
    scene.deselect();
    slots.prune(scene);
    BOOST_CHECK(slots.all().empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
