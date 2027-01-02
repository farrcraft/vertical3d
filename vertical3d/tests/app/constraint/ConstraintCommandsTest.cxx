/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/constraint/ConstraintCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/constraint/Constraint.h>
#include <vertical3d/src/scene/constraint/List.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Text.h>
#include <vertical3d/tests/support/constraint/Reach.h>
#include <vertical3d/tests/support/Look.h>

#include <cstddef>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::script::Journal;
using v3d::editor::test::Reach;
using boost::json::array;
using boost::json::object;

/**
 * A command and what it is given.
 **/
using Step = std::pair<std::string, object>;

/**
 * The constraint commands, in a table and bound into a runtime, over a document holding an arm.
 * Nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        document(boost::make_shared<v3d::editor::document::Document>(boost::make_shared<v3d::log::Logger>(),
            boost::filesystem::temp_directory_path() / "v3d_constraint_commands")),
        constraints({ .reporter = reporter, .document = document }),
        arm(document->scene()) {
        constraints.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void run(const std::string& name, const object& given) {
        const Ran ran = table.run(name, given);
        BOOST_REQUIRE_MESSAGE(ran.has_value(), name << " " << (ran ? std::string() : ran.error().reason));
    }

    /** Why a command refused, which its notice said, or nothing when it did not. **/
    std::string refused(const std::string& name, const object& given) {
        const Ran ran = table.run(name, given);
        if (ran) {
            return "";
        }
        const Journal::Entry& last = table.journal()->entries().back();
        BOOST_CHECK(last.kind == Journal::Kind::Refused);
        BOOST_CHECK_EQUAL(last.text, ran.error().reason);
        return ran.error().reason;
    }

    void select(const std::vector<std::string>& names) const {
        document->scene()->deselect();
        for (const std::string& name : names) {
            document->scene()->named(name)->selected(true);
        }
    }

    std::string look() const {
        return v3d::editor::test::look(*document->scene());
    }

    /** A copy of a constraint, by its name. **/
    v3d::editor::scene::constraint::Constraint at(const std::string& name) const {
        const v3d::editor::scene::constraint::List list = document->scene()->constraints();
        BOOST_REQUIRE_MESSAGE(list.named(name) != nullptr, name);
        return *list.named(name);
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::constraint::ConstraintCommands constraints;
    Reach arm;
};

/**
 * Every constraint command, each at least once, in an order that each of them changes something.
 **/
std::vector<Step> everything() {
    return {
        { "constraint::parent", { { "items", array{ "Cup" } }, { "target", "Hand" } } },
        { "constraint::ik", { { "items", array{ "Upper", "Fore" } }, { "target", "Goal" }, { "snap", true }, { "name", "Reach" } } },
        { "constraint::order", {} },
        { "constraint::aim", { { "items", array{ "Hand" } }, { "target", "Goal" } } },
        { "constraint::rename", { { "constraint", "Parent" }, { "name", "Held" } } },
        { "constraint::move", { { "constraint", "Held" }, { "place", 2 } } },
        { "constraint::enable", { { "constraint", "Aim" }, { "on", false } } },
        { "constraint::set", { { "constraint", "Reach" }, { "setting", "softness" }, { "value", 0.25 } } },
        { "constraint::remove", { { "constraint", "Held" } } },
        { "constraint::set", { { "constraint", "Aim" }, { "items", array{ "Cup" } }, { "target", "Upper" }, { "pole", "Goal" } } },
        { "constraint::set", { { "constraint", "Aim" }, { "pole", "" } } },
        { "constraint::remove", { { "constraint", "Aim" } } },
        { "constraint::point", { { "items", array{ "Cup" } }, { "target", "Hand" } } },
    };
}

BOOST_AUTO_TEST_SUITE(constraint_commands_test)

/**
 * Every constraint command makes the same scene and the same history from the command table and
 * from a script. Each is one change. Undo goes back through every state, and redo comes back.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_constraints) {
    Desk ran;
    Desk scripted;
    std::set<std::string> left;
    for (const auto& [name, parameters] : ran.table.scripted()) {
        left.insert(name);
    }
    std::vector<std::string> looks = { ran.look() };
    for (const auto& [name, given] : everything()) {
        BOOST_TEST_CONTEXT(name << " " << looks.size()) {
            left.erase(name);
            ran.run(name, given);
            BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), looks.size());
            // the line the journal lists for a run is what a script writes to run it again
            scripted.scripting.line(v3d::editor::script::line(name, ran.table.scripted().at(name), given));
            BOOST_CHECK_EQUAL(scripted.look(), ran.look());
            BOOST_CHECK(ran.look() != looks.back());
            looks.push_back(ran.look());
        }
    }
    BOOST_TEST(left.empty());
    for (std::size_t state = looks.size() - 1; state > 0; state--) {
        const std::string name = ran.document->history()->undo()->name();
        BOOST_CHECK_EQUAL(scripted.document->history()->undo()->name(), name);
        BOOST_CHECK_EQUAL(ran.look(), looks[state - 1]);
    }
    for (std::size_t state = 1; state < looks.size(); state++) {
        BOOST_REQUIRE(ran.document->history()->redo());
        BOOST_CHECK_EQUAL(ran.look(), looks[state]);
    }
}

/**
 * A constraint the menu makes of the selection is the one a script makes of the same items. The
 * last selected in the scene is the target.
 **/
BOOST_AUTO_TEST_CASE(the_menu_and_a_script_make_the_same) {
    struct Chosen final {
        std::string command;
        std::vector<std::string> selected;
        std::string script;
    };
    const std::vector<Chosen> each = {
        { "ik", { "Upper", "Fore", "Goal" }, R"(constraint.ik({ items: ["Upper", "Fore"], target: "Goal" }))" },
        { "aim", { "Hand", "Cup" }, R"(constraint.aim({ items: ["Hand"], target: "Cup" }))" },
        { "parent", { "Goal", "Hand", "Cup" }, R"(constraint.parent({ items: ["Hand", "Goal"], target: "Cup" }))" },
        { "point", { "Goal", "Cup" }, R"(constraint.point({ items: ["Goal"], target: "Cup" }))" },
    };
    for (const Chosen& chosen : each) {
        BOOST_TEST_CONTEXT(chosen.command) {
            const Desk menu;
            Desk script;
            menu.select(chosen.selected);
            BOOST_REQUIRE(menu.commands.invoke(v3d::event::Event("constraint::" + chosen.command)));
            script.scripting.line(chosen.script);
            BOOST_CHECK(!menu.document->scene()->constraints().empty());
            BOOST_CHECK_EQUAL(menu.look(), script.look());
        }
    }
}

/**
 * Each command that makes one names what is missing when too little is selected or given.
 **/
BOOST_FIXTURE_TEST_CASE(what_is_missing_is_named, Desk) {
    const std::string look = this->look();
    for (const std::string command : { "constraint::ik", "constraint::aim", "constraint::parent", "constraint::point" }) {
        BOOST_TEST_CONTEXT(command) {
            select({});
            BOOST_CHECK_EQUAL(refused(command, {}), "add constraint: the items and the target are missing, so select or give them");
            BOOST_CHECK_EQUAL(refused(command, { { "target", "Goal" } }), "add constraint: the items are missing, so select or give what is to follow Goal");
            BOOST_CHECK_EQUAL(refused(command, { { "items", array{ "Cup" } } }), "add constraint: the target is missing, so give what the items are to follow");
            BOOST_CHECK_EQUAL(refused(command, { { "items", array{ "Cup" } }, { "target", "Shelf" } }), "add constraint: there is no item called Shelf");
            BOOST_CHECK(!refused(command, { { "items", array{ "Shelf" } }, { "target", "Cup" } }).empty());
            select({ "Cup" });
            BOOST_CHECK_EQUAL(refused(command, {}), "add constraint: only Cup is selected, so select or give its target too");
            // the target alone is not among what follows it
            BOOST_CHECK_EQUAL(refused(command, { { "target", "Cup" } }), "add constraint: the items are missing, so select or give what is to follow Cup");
        }
    }
    BOOST_CHECK_EQUAL(refused("constraint::remove", {}), "remove constraint: no constraint poses what is selected, so name one");
    BOOST_CHECK_EQUAL(refused("constraint::remove", { { "constraint", "Held" } }), "remove constraint: the scene has no constraint called Held");
    BOOST_CHECK_EQUAL(this->look(), look);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);

    run("constraint::parent", { { "target", "Hand" } });
    const std::string one = this->look();
    BOOST_CHECK_EQUAL(refused("constraint::rename", {}), "rename constraint: a name is given");
    BOOST_CHECK_EQUAL(refused("constraint::move", {}), "reorder constraint: a place is given, from 0 for the first to be solved");
    BOOST_CHECK_EQUAL(refused("constraint::set", {}), "set constraint: a setting and a value are given, or other items, another target or another pole");
    BOOST_CHECK_EQUAL(refused("constraint::set", { { "setting", "weight" } }), "set constraint: a setting and a value are given");
    BOOST_CHECK_EQUAL(refused("constraint::set", { { "setting", "size" }, { "value", 1 } }), "set constraint: Parent has no setting called size");
    BOOST_CHECK_EQUAL(refused("constraint::set", { { "setting", "weight" }, { "value", 1 }, { "target", "Goal" } }),
        "set constraint: a number and what the constraint joins are set one at a time");
    BOOST_CHECK_EQUAL(refused("constraint::set", { { "target", "Shelf" } }), "set constraint: there is no item called Shelf");
    BOOST_CHECK(!refused("constraint::set", { { "setting", "weight" }, { "value", 2 } }).empty());
    run("constraint::order", {});
    BOOST_CHECK_EQUAL(this->look(), one);
    run("constraint::point", { { "target", "Goal" } });
    BOOST_CHECK_EQUAL(refused("constraint::enable", {}), "enable constraint: several constraints pose what is selected, so name one");
}

/**
 * The only constraint that poses what is selected does not have to be named, and the switch flips
 * when it is left out.
 **/
BOOST_FIXTURE_TEST_CASE(what_can_be_told_is_left_out, Desk) {
    select({ "Cup" });
    run("constraint::parent", { { "target", "Hand" } });
    run("constraint::enable", {});
    BOOST_CHECK(!at("Parent").on);
    run("constraint::enable", {});
    BOOST_CHECK(at("Parent").on);
    run("constraint::rename", { { "name", "Held" } });
    run("constraint::set", { { "target", "" } });
    BOOST_CHECK_EQUAL(at("Held").target, 0);
    run("constraint::remove", {});
    BOOST_CHECK(document->scene()->constraints().empty());
}

/**
 * With auto key on, a number is keyed at the current frame.
 **/
BOOST_FIXTURE_TEST_CASE(a_number_is_keyed, Desk) {
    select({ "Cup" });
    run("constraint::parent", { { "target", "Hand" } });
    v3d::editor::scene::Timeline timeline = document->scene()->timeline();
    timeline.frame = 5;
    timeline.autoKey = true;
    document->scene()->timeline(timeline);
    run("constraint::set", { { "setting", "weight" }, { "value", 0.5 } });
    const v3d::editor::scene::Curves curves = document->scene()->curves(arm.cup->id());
    BOOST_REQUIRE_EQUAL(curves.size(), 1U);
    BOOST_CHECK_EQUAL(curves.begin()->first, v3d::editor::scene::constraint::List::path(at("Parent").id, "weight"));
}

/**
 * A script puts an arm on IK and a cup in its hand. The hand goes to the goal, the cup stays where
 * it stands, and from then on both follow the goal.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_puts_a_cup_in_a_hand_on_ik, Desk) {
    const glm::mat4 stood = arm.world(arm.cup);
    scripting.line(R"(constraint.ik({ items: ["Upper", "Fore"], target: "Goal", snap: true }))");
    scripting.line(R"(constraint.parent({ items: ["Cup"], target: "Hand" }))");
    BOOST_CHECK_SMALL(glm::distance(arm.end(), arm.goal->translation()), 1e-3F);
    BOOST_CHECK_SMALL(Reach::apart(arm.world(arm.cup), stood), 1e-3F);
    arm.checkHolds();
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
