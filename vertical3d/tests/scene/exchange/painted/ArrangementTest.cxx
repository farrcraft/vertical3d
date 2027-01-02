/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/exchange/painted/Arrangement.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/exchange/painted/Tags.h>
#include <vertical3d/src/scene/item/flat/Blend.h>

#include <cstddef>
#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

namespace {

namespace painted = v3d::editor::scene::exchange::painted;
using painted::Arrangement;
using v3d::editor::scene::item::flat::Blend;

/**
 * A layer that takes the name, the slot and the skin of some tags.
 **/
painted::Layer layer(const painted::Tags& tags, bool visible = true) {
    painted::Layer made;
    made.name = tags.name;
    made.called = tags.name;
    made.slot = tags.slot;
    made.skin = tags.skin;
    made.visible = visible;
    return made;
}

/**
 * Each slot in the draw order, with what it shows and what is in it. A layer is written with its
 * skin's index.
 **/
std::vector<std::string> slotsOf(const Arrangement& made) {
    std::vector<std::string> found;
    for (const Arrangement::Slot& slot : made.slots) {
        std::string line = slot.name + " shows " + (slot.shows.empty() ? "nothing" : slot.shows) + " of";
        for (const std::size_t index : slot.layers) {
            line += " " + made.layers[index].name + "/" + std::to_string(made.layers[index].skin);
        }
        found.push_back(line);
    }
    return found;
}

BOOST_AUTO_TEST_SUITE(painted_arrangement_test)

/**
 * Layers without a slot tag have a slot each, even when they share a name. A number that is given
 * is never the name of another layer.
 **/
BOOST_AUTO_TEST_CASE(layers_without_tags_share_no_slot) {
    const Arrangement made = Arrangement::of({ layer({ .name = "Arm" }), layer({ .name = "Arm" }), layer({ .name = "Arm.001" }, false) });
    BOOST_TEST(slotsOf(made) == (std::vector<std::string>{ "Arm shows Arm of Arm/0", "Arm.002 shows Arm.002 of Arm.002/0", "Arm.001 shows nothing of Arm.001/0" }),
        boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(made.worn, 0U);
    BOOST_CHECK(made.notes.empty());
}

/**
 * A slot shows its frontmost visible layer, at that layer's place in the order and with its blend
 * mode. Each other layer the painting shows has a note, and so has one with another blend mode.
 **/
BOOST_AUTO_TEST_CASE(a_slot_shows_its_frontmost_visible_layer) {
    std::vector<painted::Layer> layers{ layer({ .name = "smile", .slot = "mouth" }), layer({ .name = "face" }), layer({ .name = "smile", .slot = "mouth" }),
        layer({ .name = "shout", .slot = "mouth" }, false) };
    layers[2].blend = Blend::Multiply;
    layers[3].blend = Blend::Multiply;
    const Arrangement made = Arrangement::of(layers);
    BOOST_TEST(slotsOf(made) == (std::vector<std::string>{ "face shows face of face/0", "mouth shows smile.001 of smile/0 smile.001/0 shout/0" }),
        boost::test_tools::per_element());
    BOOST_CHECK(made.slots[1].blend == Blend::Multiply);
    BOOST_TEST(made.notes == (std::vector<std::string>{ "the layer smile is in the slot mouth, which has another blend mode",
        "the layer smile does not show, since the slot mouth shows smile" }), boost::test_tools::per_element());
}

/**
 * Layers of one name in different skins share a slot, and one without a skin is in the default
 * one. The figure wears the first skin with a visible layer, and a note names each other skin that
 * has one.
 **/
BOOST_AUTO_TEST_CASE(skins_share_the_slot_of_a_name) {
    const Arrangement made = Arrangement::of({ layer({ .name = "hat" }, false), layer({ .name = "hat", .skin = "blue" }, false), layer({ .name = "hat", .skin = "red" }),
        layer({ .name = "hat", .skin = "green" }), layer({ .name = "coat", .skin = "default" }) });
    BOOST_TEST(made.skins == (std::vector<std::string>{ "default", "blue", "red", "green" }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(made.worn, 2U);
    BOOST_TEST(slotsOf(made) == (std::vector<std::string>{ "hat shows hat of hat/0 hat/1 hat/2 hat/3", "coat shows coat of coat/0" }),
        boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(made.slots[0].place, 2U);
    BOOST_TEST(made.notes == (std::vector<std::string>{ "the layers of the skin green do not show, since the figure wears the skin red" }),
        boost::test_tools::per_element());
}

/**
 * A slot that only skins that are not worn fill shows their layer, so that it is there once the
 * skin is worn. It does not when the layer is hidden within its skin, or when the name would show
 * a hidden layer now.
 **/
BOOST_AUTO_TEST_CASE(a_skin_that_is_not_worn_is_ready_to_be) {
    std::vector<painted::Layer> layers{ layer({ .name = "cape", .skin = "blue" }, false), layer({ .name = "wig", .skin = "blue" }, false), layer({ .name = "mask" }, false),
        layer({ .name = "mask", .skin = "blue" }, false) };
    layers[1].visibleInSkin = false;
    layers[2].visibleInSkin = false;
    const Arrangement made = Arrangement::of(layers);
    BOOST_CHECK_EQUAL(made.worn, 0U);
    BOOST_TEST(slotsOf(made) == (std::vector<std::string>{ "cape shows cape of cape/1", "wig shows nothing of wig/1", "mask shows nothing of mask/0 mask/1" }),
        boost::test_tools::per_element());
    BOOST_CHECK(made.notes.empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
