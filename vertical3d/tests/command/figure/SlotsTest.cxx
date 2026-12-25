/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/scene/evaluation/Evaluation.h>
#include <vertical3d/src/scene/evaluation/Placed.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat3x3.hpp>
#include <glm/trigonometric.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

namespace figure = v3d::editor::command::figure;
namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::test::look;

/**
 * A puppet whose slots are changed.
 **/
struct Changing : v3d::editor::test::Puppet {
    figure::Change::Subject subject(const std::string& slot) const {
        return { .scene = scene, .figure = figure, .slot = slot };
    }

    /**
     * Do a change, undo it and do it again, and check that each leaves what it should.
     **/
    void run(const figure::Change::Made& made) const {
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        const std::string before = look(*scene);
        (*made)->redo();
        const std::string after = look(*scene);
        (*made)->undo();
        BOOST_CHECK_EQUAL(look(*scene), before);
        (*made)->redo();
        BOOST_CHECK_EQUAL(look(*scene), after);
        BOOST_CHECK_EQUAL(before == after, (*made)->empty());
    }

    static std::string refused(const figure::Change::Made& made) {
        return made ? std::string() : made.error().reason;
    }

    /**
     * The slots' names in the draw order.
     **/
    std::vector<std::string> order() const {
        std::vector<std::string> names;
        for (const flat::Slot& slot : figure->setup().slots) {
            names.push_back(slot.name);
        }
        return names;
    }

    /**
     * Where three corners of the region the arm's slot shows are in the figure's plane.
     **/
    std::array<glm::vec2, 3> corners(const boost::shared_ptr<flat::Joint>& on) const {
        const flat::Region& region = std::get<flat::Region>(figure->setup().attachments[1].shape);
        const glm::mat3 joint = scene->evaluate().placed(on->id()).flat.value_or(v3d::editor::scene::evaluation::Placed::Flat()).joint;
        const float turn = glm::radians(region.rotation);
        const auto place = [&](const glm::vec2& corner) {
            const glm::vec2 scaled = corner * region.size * region.scale * 0.5F;
            const glm::vec2 turned((std::cos(turn) * scaled.x) - (std::sin(turn) * scaled.y), (std::sin(turn) * scaled.x) + (std::cos(turn) * scaled.y));
            return glm::vec2(joint * glm::vec3(turned + region.translation, 1.0F));
        };
        return { place({ -1.0F, -1.0F }), place({ 1.0F, -1.0F }), place({ 1.0F, 1.0F }) };
    }
};

BOOST_AUTO_TEST_SUITE(figure_slots_command_test)

/**
 * A new slot is in front and shows nothing, and takes the joint's name with a number.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_added_in_front, Changing) {
    run(figure::addSlot(subject(""), body, ""));
    run(figure::addSlot(subject(""), arm, "hand"));
    BOOST_CHECK(order() == (std::vector<std::string>{ "arm", "body", "body.001", "hand" }));
    BOOST_CHECK_EQUAL(figure->setup().slots.back().joint, arm->documentId());
    BOOST_CHECK(figure->setup().slots.back().shows.empty());
    const v3d::editor::test::Puppet other;
    BOOST_CHECK_EQUAL(refused(figure::addSlot(subject(""), other.arm, "")), "add slot: arm is not a joint of " + figure->name());
}

/**
 * Making a change changes nothing of the scene until it is done.
 **/
BOOST_FIXTURE_TEST_CASE(a_change_is_made_before_it_is_done, Changing) {
    const std::string before = look(*scene);
    const figure::Change::Made made = figure::removeSlot(subject("arm"));
    BOOST_REQUIRE(made.has_value());
    BOOST_CHECK_EQUAL(look(*scene), before);
    run(made);
    BOOST_CHECK(order() == std::vector<std::string>{ "body" });
    BOOST_CHECK_EQUAL(figure->setup().attachments.size(), 1U);
    BOOST_CHECK_EQUAL(figure->setup().skins.front().attachments.size(), 1U);
    BOOST_CHECK_EQUAL(refused(figure::removeSlot(subject("arm"))), "remove slot: " + figure->name() + " has no slot called arm");
}

/**
 * A copy goes directly in front of its slot and shows what it shows.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_copied_in_front_of_itself, Changing) {
    run(figure::duplicateSlot(subject("arm"), ""));
    run(figure::duplicateSlot(subject("body"), "shadow"));
    BOOST_CHECK(order() == (std::vector<std::string>{ "arm", "arm.001", "body", "shadow" }));
    BOOST_CHECK_EQUAL(figure->setup().slots[1].shows, "wave");
    BOOST_CHECK(figure->setup().slots[1].blend == flat::Blend::Additive);
    BOOST_CHECK_EQUAL(figure->setup().attachments.size(), 6U);
}

/**
 * A slot takes a name, its place in the order, its colours, its blend mode and what it shows. What
 * it has already is an empty change.
 **/
BOOST_FIXTURE_TEST_CASE(a_slot_is_changed, Changing) {
    run(figure::renameSlot(subject("arm"), "body"));
    BOOST_CHECK(order() == (std::vector<std::string>{ "body.001", "body" }));
    run(figure::reorderSlot(subject("body.001"), 1));
    BOOST_CHECK(order() == (std::vector<std::string>{ "body", "body.001" }));
    BOOST_CHECK(!refused(figure::reorderSlot(subject("body"), 2)).empty());
    BOOST_CHECK_EQUAL(refused(figure::renameSlot(subject("body"), "")), "rename slot: a name is given");
    run(figure::colourSlot(subject("body"), glm::vec4(0.5F)));
    run(figure::darkenSlot(subject("body"), glm::vec3(0.25F)));
    run(figure::blendSlot(subject("body"), flat::Blend::Screen));
    const flat::Slot& slot = figure->setup().slots.front();
    BOOST_CHECK(slot.colour == glm::vec4(0.5F));
    BOOST_CHECK(slot.dark == glm::vec3(0.25F));
    BOOST_CHECK(slot.blend == flat::Blend::Screen);
    run(figure::blendSlot(subject("body"), flat::Blend::Screen));
    run(figure::darkenSlot(subject("body"), std::nullopt));
    BOOST_CHECK(!figure->setup().slots.front().dark);
    run(figure::showInSlot(subject("body.001"), "fist"));
    BOOST_CHECK_EQUAL(figure->setup().slots.back().shows, "fist");
    run(figure::showInSlot(subject("body.001"), ""));
    BOOST_CHECK(figure->setup().slots.back().shows.empty());
    BOOST_CHECK_EQUAL(refused(figure::showInSlot(subject("body"), "fist")), "show in slot: no skin gives the slot body anything called fist");
}

/**
 * A slot moved with its place kept shows its region where it was, on a joint that is turned,
 * scaled the same both ways and mirrored. The region's angle stays near the one it had.
 **/
BOOST_FIXTURE_TEST_CASE(a_moved_slot_keeps_its_place, Changing) {
    flat::Pose pose = arm->pose();
    pose.rest = { .translation = glm::vec2(1.5F, 0.25F), .rotation = 70.0F, .scale = glm::vec2(2.0F, -2.0F) };
    arm->pose(pose);
    const std::array<glm::vec2, 3> before = corners(arm);
    const figure::Change::Made made = figure::moveSlot(subject("arm"), body, true);
    run(made);
    BOOST_CHECK_EQUAL(figure->setup().slots.front().joint, body->documentId());
    const std::array<glm::vec2, 3> after = corners(body);
    for (std::size_t index = 0; index < before.size(); index++) {
        BOOST_CHECK_SMALL(glm::distance(before[index], after[index]), 1e-4F);
    }
    const flat::Region& region = std::get<flat::Region>(figure->setup().attachments[1].shape);
    BOOST_CHECK_LE(std::abs(region.rotation - 400.0F), 180.0F);
    BOOST_CHECK((*made)->said().find("shear") == std::string::npos);
}

/**
 * Without its place kept, a slot's region goes with the joint. A joint that would shear the region
 * says so, and one scaled to nothing cannot keep a place.
 **/
BOOST_FIXTURE_TEST_CASE(a_moved_slot_says_what_it_cannot_keep, Changing) {
    const flat::Region held = std::get<flat::Region>(figure->setup().attachments[1].shape);
    flat::Pose pose = arm->pose();
    pose.rest.scale = glm::vec2(3.0F, 1.0F);
    arm->pose(pose);
    const figure::Change::Made sheared = figure::moveSlot(subject("arm"), body, true);
    BOOST_REQUIRE(sheared.has_value());
    BOOST_CHECK((*sheared)->said().find("shear") != std::string::npos);
    run(figure::moveSlot(subject("arm"), body, false));
    BOOST_CHECK(std::get<flat::Region>(figure->setup().attachments[1].shape) == held);
    run(figure::moveSlot(subject("arm"), body, true));

    pose.rest.scale = glm::vec2(0.0F, 1.0F);
    arm->pose(pose);
    BOOST_CHECK_EQUAL(refused(figure::moveSlot(subject("body"), arm, true)),
        "move slot: its parts cannot stay where they are, since a joint is scaled to nothing");
    run(figure::moveSlot(subject("body"), arm, false));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
