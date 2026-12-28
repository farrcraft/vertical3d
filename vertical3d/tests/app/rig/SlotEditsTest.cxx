/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/engine/Settings.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/EditCommands.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/figure/Slots.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/PanelSet.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/tests/support/Look.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::test::look;
namespace flat = v3d::editor::scene::item::flat;

/**
 * The commands of the Edit menu over a cube and a figure called Puppet. Its joint root has the
 * slots back and front, and the joint arm beneath it has the slot sleeve.
 **/
struct Puppet {
    Puppet() :
        table(&commands, []() {}),
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(),
            boost::filesystem::temp_directory_path() / "v3d_slot_edits")) {
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        v3d::editor::app::EditCommands({ .reporter = reporter, .places = places, .tools = tools, .document = document, .keys = keys,
            .curveKey = curveKey, .settings = settings }).registerCommands(&table);
        BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
        BOOST_REQUIRE(document->createFigure("Puppet").has_value());
        v3d::editor::scene::Scene& scene = *document->scene();
        figure = v3d::editor::scene::item::as<flat::Figure>(scene.named("Puppet"));
        root = v3d::editor::scene::item::as<flat::Joint>(scene.named("root"));
        arm = boost::make_shared<flat::Joint>();
        arm->name("arm");
        scene.add(arm);
        BOOST_REQUIRE(scene.parent(arm->id(), root->id()));
        slot("back", root);
        slot("front", root);
        slot("sleeve", arm);
        depth = document->history()->undoDepth();
    }

    void slot(const std::string& name, const boost::shared_ptr<flat::Joint>& joint) const {
        const auto added = document->figure(v3d::editor::command::figure::addSlot({ .scene = document->scene(), .figure = figure }, joint, name));
        BOOST_REQUIRE(added.has_value());
    }

    /**
     * Click a slot, as in the outliner or a view.
     **/
    void click(const std::string& name, bool adding = false) const {
        const std::vector<flat::Slot>& slots = figure->setup().slots;
        const auto found = std::ranges::find(slots, name, &flat::Slot::name);
        BOOST_REQUIRE(found != slots.end());
        tools.slots->click(document->scene().get(), { .slot = found->id }, adding);
    }

    /**
     * The names of the figure's slots, the back first.
     **/
    std::vector<std::string> slots() const {
        std::vector<std::string> names;
        for (const flat::Slot& each : figure->setup().slots) {
            names.push_back(each.name);
        }
        return names;
    }

    /**
     * How many of the figure's slots are chosen.
     **/
    std::size_t chosen() const {
        return tools.slots->of(*document->scene(), *figure).size();
    }

    /**
     * What a command said last.
     **/
    std::string said() const {
        return table.journal()->entries().back().text;
    }

    void press(const std::string& name) {
        BOOST_CHECK(commands.invoke(v3d::event::Event(name)));
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::selection::ChosenKeys> keys = boost::make_shared<v3d::editor::selection::ChosenKeys>();
    boost::shared_ptr<v3d::editor::selection::ChosenCurveKey> curveKey = boost::make_shared<v3d::editor::selection::ChosenCurveKey>();
    boost::shared_ptr<v3d::engine::Settings> settings;
    boost::shared_ptr<flat::Figure> figure;
    boost::shared_ptr<flat::Joint> root;
    boost::shared_ptr<flat::Joint> arm;
    std::size_t depth = 0;
};

BOOST_AUTO_TEST_SUITE(slot_edits_test)

/**
 * Edit > Delete takes out the chosen slot and leaves its joint selected. A second one deletes the
 * joint. Each undo brings back one, and the slot is chosen again.
 **/
BOOST_FIXTURE_TEST_CASE(delete_takes_the_chosen_slot, Puppet) {
    click("sleeve");
    press("edit::remove");
    BOOST_CHECK_EQUAL(said(), "removed the slot sleeve from Puppet");
    BOOST_CHECK(slots() == std::vector<std::string>({ "back", "front" }));
    BOOST_CHECK(document->scene()->named("arm") && arm->selected());
    BOOST_CHECK_EQUAL(chosen(), 0U);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);

    press("edit::remove");
    BOOST_CHECK(!document->scene()->named("arm"));
    BOOST_CHECK(document->undo().has_value());
    BOOST_CHECK(document->undo().has_value());
    BOOST_CHECK_EQUAL(slots().size(), 3U);
    BOOST_CHECK_EQUAL(chosen(), 1U);
    press("edit::remove");
    BOOST_CHECK(document->scene()->named("arm"));
}

/**
 * Several chosen slots go in one change, and the line in the journal does the same from a script.
 **/
BOOST_FIXTURE_TEST_CASE(delete_takes_every_chosen_slot, Puppet) {
    const std::string before = look(*document->scene());
    click("back");
    click("sleeve", true);
    press("edit::remove");
    BOOST_CHECK(slots() == std::vector<std::string>({ "front" }));
    BOOST_CHECK_EQUAL(said(), "removed the slots back, sleeve from Puppet");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    const std::string after = look(*document->scene());
    BOOST_CHECK(document->undo().has_value());
    BOOST_CHECK_EQUAL(look(*document->scene()), before);

    document->scene()->deselect();
    BOOST_REQUIRE(table.run("edit::remove", { { "slots", boost::json::array{ "Puppet/back", "Puppet/sleeve" } } }).has_value());
    BOOST_CHECK_EQUAL(look(*document->scene()), after);
    const Ran refused = table.run("edit::remove", { { "slots", boost::json::array{ "Puppet/leg" } } });
    BOOST_REQUIRE(!refused.has_value());
    BOOST_CHECK_EQUAL(refused.error().reason, "delete: there is no slot called Puppet/leg, which is a figure's name, a slash and the slot's");
}

/**
 * With other items selected as well, the slots and those items go in one change, and the slots'
 * joints stay. A slot beneath an item that goes, goes with it. Items a script names go alone.
 **/
BOOST_FIXTURE_TEST_CASE(delete_takes_slots_and_other_items_together, Puppet) {
    const std::string before = look(*document->scene());
    click("back");
    document->scene()->named("Cube")->selected(true);
    arm->selected(true);
    press("edit::remove");
    BOOST_CHECK(!document->scene()->named("Cube"));
    BOOST_CHECK(!document->scene()->named("arm"));
    BOOST_CHECK(document->scene()->named("root"));
    BOOST_CHECK(slots() == std::vector<std::string>({ "front" }));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    const std::string after = look(*document->scene());
    BOOST_CHECK(document->undo().has_value());
    BOOST_CHECK_EQUAL(look(*document->scene()), before);
    BOOST_CHECK(document->redo().has_value());
    BOOST_CHECK_EQUAL(look(*document->scene()), after);
    BOOST_CHECK(document->undo().has_value());

    click("sleeve");
    root->selected(true);
    press("edit::remove");
    BOOST_CHECK(slots().empty());
    BOOST_CHECK(!document->scene()->named("root"));
    BOOST_CHECK(document->undo().has_value());

    click("back");
    BOOST_REQUIRE(table.run("edit::remove", { { "items", boost::json::array{ "Cube" } } }).has_value());
    BOOST_CHECK_EQUAL(slots().size(), 3U);
}

/**
 * Edit > Duplicate copies the chosen slots and not their joints, and the copies are chosen. Copies
 * of other items are selected beside them.
 **/
BOOST_FIXTURE_TEST_CASE(duplicate_copies_the_chosen_slot, Puppet) {
    const std::size_t items = document->scene()->count();
    click("back");
    press("edit::duplicate");
    BOOST_CHECK(slots() == std::vector<std::string>({ "back", "back.001", "front", "sleeve" }));
    BOOST_CHECK_EQUAL(said(), "copied the slot back as back.001");
    BOOST_CHECK_EQUAL(document->scene()->count(), items);
    BOOST_CHECK(root->selected());
    BOOST_CHECK_EQUAL(chosen(), 1U);
    BOOST_CHECK(tools.slots->has(figure->setup().slots[1].id));
    BOOST_CHECK(document->undo().has_value());

    click("back");
    click("front", true);
    document->scene()->named("Cube")->selected(true);
    press("edit::duplicate");
    BOOST_CHECK(slots() == std::vector<std::string>({ "back", "front", "back.001", "front.001", "sleeve" }));
    BOOST_CHECK_EQUAL(document->scene()->count(), items + 1);
    BOOST_CHECK_EQUAL(chosen(), 2U);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    BOOST_CHECK(document->undo().has_value());
    BOOST_CHECK_EQUAL(slots().size(), 3U);
    BOOST_CHECK_EQUAL(document->scene()->count(), items);
}

/**
 * The Delete key alone takes out the chosen slots, and is left to its binding when none is chosen,
 * so it never deletes the joint. Over a timeline, the keys chosen there come first. Ctrl+Delete is
 * a binding of its own.
 **/
BOOST_FIXTURE_TEST_CASE(the_delete_key_takes_the_chosen_slot, Puppet) {
    v3d::editor::PanelSet panels;
    panels.build({ .document = document, .playback = boost::make_shared<v3d::editor::control::Playback>(document), .keys = keys,
        .curveKey = curveKey, .slots = tools.slots, .run = [this](const std::string& name) { press(name); }, .journal = table.journal() },
        v3d::log::Logger());
    SDL_KeyboardEvent pressed{};
    pressed.key = SDLK_DELETE;
    BOOST_CHECK(!panels.slotKey(pressed, places));

    click("sleeve");
    pressed.mod = SDL_KMOD_LCTRL;
    BOOST_CHECK(!panels.slotKey(pressed, places));
    pressed.mod = SDL_KMOD_NUM;
    BOOST_CHECK(panels.slotKey(pressed, places));
    BOOST_CHECK(slots() == std::vector<std::string>({ "back", "front" }));
    BOOST_CHECK(!panels.slotKey(pressed, places));
    BOOST_CHECK(document->scene()->named("arm"));

    places.layout = boost::make_shared<v3d::editor::view::AreaLayout>();
    BOOST_REQUIRE(places.layout->load(boost::json::parse(R"({"root": {"editors": [{"kind": "timeline"}]}})").as_object()));
    places.keyed = [this]() { return v3d::editor::app::Places::Placed{ .layout = places.layout, .views = nullptr, .area = 0 }; };
    click("front");
    keys->choose({ .item = root->id(), .frame = 1.0F });
    BOOST_CHECK(!panels.slotKey(pressed, places));
    keys->clear();
    BOOST_CHECK(panels.slotKey(pressed, places));
    BOOST_CHECK(slots() == std::vector<std::string>({ "back" }));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
