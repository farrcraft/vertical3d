/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/animation/rig/Part.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/OrderCommands.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/view/figure/Posed.h>
#include <vertical3d/tests/support/Look.h>
#include <vertical3d/tests/support/Pictures.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::test::look;
namespace flat = v3d::editor::scene::item::flat;
using Names = std::vector<std::string>;

/**
 * The commands of the draw order over the figures Puppet and Other. Each has the slots tail, body,
 * arm and head on its one joint, from the back, and each slot shows an image. The project is a
 * directory that is removed before and after the case.
 **/
struct Stage {
    Stage() :
        project(boost::filesystem::temp_directory_path() / "v3d_order_commands"),
        table(&commands, []() {}),
        orders({ .reporter = reporter, .document = document, .slots = tools.slots }) {
        boost::filesystem::remove_all(project);
        orders.registerCommands(&table);
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, project);
        tools.make(document, reporter.logger, [](const std::string& reason) { BOOST_ERROR(reason); });
        const Names images{ "tail.png", "body.png", "arm.png", "head.png" };
        for (const std::string& image : images) {
            v3d::editor::test::picture(project / image, glm::uvec2(8U));
        }
        for (const std::string name : { "Puppet", "Other" }) {
            BOOST_REQUIRE(document->createFigure(name).has_value());
            BOOST_REQUIRE(document->addImages(v3d::editor::scene::item::as<flat::Joint>(document->scene()->selection().front()), images).has_value());
        }
        document->scene()->deselect();
        depth = document->history()->undoDepth();
    }

    ~Stage() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Stage(const Stage&) = delete;
    Stage& operator=(const Stage&) = delete;

    boost::shared_ptr<flat::Figure> figure(const std::string& name) const {
        return v3d::editor::scene::item::as<flat::Figure>(document->scene()->named(name));
    }

    /**
     * Choose a slot as a click does.
     **/
    void click(const flat::Figure& of, const std::string& name, bool adding = false) const {
        const std::vector<flat::Slot>& slots = of.setup().slots;
        const auto found = std::ranges::find(slots, name, &flat::Slot::name);
        BOOST_REQUIRE(found != slots.end());
        tools.slots->click(document->scene().get(), { .slot = found->id }, adding);
    }

    /**
     * The slots whose parts the views draw of a figure, from the back.
     **/
    Names drawn(const std::string& of) const {
        Names names;
        for (const v3d::editor::view::figure::Posed& posed : tools.figures->of(*document->scene())) {
            if (posed.figure == figure(of)) {
                for (const v3d::animation::rig::Part& part : posed.parts) {
                    names.push_back(posed.rig->rig.slots[part.slot].name);
                }
            }
        }
        return names;
    }

    boost::filesystem::path project;
    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::rig::OrderCommands orders;
    std::size_t depth = 0;
};

BOOST_AUTO_TEST_SUITE(order_commands_test)

/**
 * Each command moves the slots a script names, and the parts the views draw follow. It is one
 * change, which undo takes back.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_moves_slots, Stage) {
    struct Step {
        std::string command;
        Names after;
    };
    const boost::json::object named{ { "slots", boost::json::array{ "Puppet/tail", "Puppet/arm" } } };
    for (const Step& step : { Step{ "slot::forward", { "body", "tail", "head", "arm" } }, Step{ "slot::backward", { "tail", "arm", "body", "head" } },
             Step{ "slot::to_front", { "body", "head", "tail", "arm" } }, Step{ "slot::to_back", { "tail", "arm", "body", "head" } } }) {
        BOOST_TEST_CONTEXT(step.command) {
            const std::string before = look(*document->scene());
            BOOST_REQUIRE(table.run(step.command, named).has_value());
            BOOST_TEST(drawn("Puppet") == step.after, boost::test_tools::per_element());
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
            const std::string after = look(*document->scene());
            BOOST_CHECK_EQUAL(document->history()->undo()->name(), "draw order");
            BOOST_CHECK_EQUAL(look(*document->scene()), before);
            BOOST_TEST(drawn("Puppet") == (Names{ "tail", "body", "arm", "head" }), boost::test_tools::per_element());

            // the menu does the same to the chosen slots
            click(*figure("Puppet"), "tail");
            click(*figure("Puppet"), "arm", true);
            BOOST_CHECK(commands.invoke(v3d::event::Event(step.command)));
            BOOST_CHECK_EQUAL(look(*document->scene()), after);
            BOOST_REQUIRE(document->undo().has_value());
            document->scene()->deselect();
        }
    }
}

/**
 * The chosen slots of two figures move in one change, and a figure whose slots are there already
 * takes no part.
 **/
BOOST_FIXTURE_TEST_CASE(slots_of_two_figures_move_together, Stage) {
    const std::string before = look(*document->scene());
    click(*figure("Puppet"), "body");
    click(*figure("Other"), "tail", true);
    BOOST_REQUIRE(table.run("slot::to_front", {}).has_value());
    BOOST_TEST(drawn("Puppet") == (Names{ "tail", "arm", "head", "body" }), boost::test_tools::per_element());
    BOOST_TEST(drawn("Other") == (Names{ "body", "arm", "head", "tail" }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    BOOST_REQUIRE(table.run("slot::to_front", {}).has_value());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    BOOST_CHECK_EQUAL(document->history()->undo()->name(), "draw order");
    BOOST_CHECK_EQUAL(look(*document->scene()), before);
}

/**
 * With no slot chosen, a figure of several slots needs one named. A slot that is not there, and a
 * list of none, are refused.
 **/
BOOST_FIXTURE_TEST_CASE(what_names_no_slot_is_refused, Stage) {
    const std::string before = look(*document->scene());
    figure("Puppet")->selected(true);
    const Ran several = table.run("slot::forward", {});
    BOOST_REQUIRE(!several.has_value());
    BOOST_CHECK_EQUAL(several.error().reason, "draw order: Puppet has several slots, so name one");
    BOOST_CHECK(!table.run("slot::forward", { { "slots", boost::json::array{ "Puppet/leg" } } }).has_value());
    BOOST_CHECK(!table.run("slot::forward", { { "slots", boost::json::array{} } }).has_value());
    BOOST_CHECK_EQUAL(look(*document->scene()), before);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
