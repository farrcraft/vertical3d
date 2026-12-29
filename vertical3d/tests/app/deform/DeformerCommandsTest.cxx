/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/deform/DeformerCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/script/Text.h>
#include <vertical3d/tests/support/Deformers.h>

#include <cstddef>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::scene::deform::Deformer;
using v3d::editor::scene::item::Mesh;
using v3d::editor::script::Journal;

/**
 * A command and what it is given.
 **/
using Step = std::pair<std::string, boost::json::object>;

/**
 * The deformer commands, in a table and bound into a runtime, over a document holding a cube and
 * the cases' own kinds of deformer. Nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        deformers({ .reporter = reporter, .document = document }) {
        deformers.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_deformer_commands");
        v3d::editor::test::deformable(document->scene().get());
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
        document->scene()->deselect();
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void run(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        BOOST_REQUIRE_MESSAGE(ran.has_value(), name << " " << (ran ? std::string() : ran.error().reason));
    }

    /** Why a command refused, which its notice said, or nothing when it did not. **/
    std::string refused(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        if (ran) {
            return "";
        }
        const Journal::Entry& last = table.journal()->entries().back();
        BOOST_CHECK(last.kind == Journal::Kind::Refused);
        BOOST_CHECK_EQUAL(last.text, ran.error().reason);
        return ran.error().reason;
    }

    boost::shared_ptr<Mesh> cube() const {
        const boost::shared_ptr<Mesh> found = v3d::editor::scene::item::as<Mesh>(document->scene()->named("Cube"));
        if (!found) {
            throw std::runtime_error("the scene has no cube");
        }
        return found;
    }

    /**
     * The cube's deformers in the order they run, with their numbers and curves, in words.
     **/
    std::string look() const {
        std::string made;
        for (const Deformer& each : cube()->deformers().deformers()) {
            made += std::to_string(each.id) + " " + each.name + " " + each.kind->name() + (each.on ? " on" : " off");
            for (const auto& [name, number] : each.numbers) {
                made += " " + name + " " + std::to_string(number);
            }
            made += "\n";
        }
        for (const auto& [path, curve] : document->scene()->curves(cube()->id())) {
            made += path + " " + std::to_string(curve.keys().size()) + "\n";
        }
        return made;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::deform::DeformerCommands deformers;
};

/**
 * Every deformer command, each at least once, in an order that each of them changes something.
 **/
std::vector<Step> everything() {
    return {
        { "deform::add", { { "item", "Cube" }, { "kind", "offset" } } },
        { "deform::set", { { "item", "Cube" }, { "deformer", "Offset" }, { "setting", "x" }, { "value", 3.5 } } },
        { "deform::add", { { "item", "Cube" }, { "kind", "offset" } } },
        { "deform::add", { { "item", "Cube" }, { "kind", "turn" }, { "name", "Twist" } } },
        { "deform::rename", { { "item", "Cube" }, { "deformer", "Offset.001" }, { "name", "Push" } } },
        { "deform::reorder", { { "item", "Cube" }, { "deformer", "Twist" }, { "place", 0 } } },
        { "deform::enable", { { "item", "Cube" }, { "deformer", "Push" }, { "on", false } } },
        { "deform::set", { { "item", "Cube" }, { "deformer", "Twist" }, { "setting", "angle" }, { "value", -45 } } },
        { "deform::remove", { { "item", "Cube" }, { "deformer", "Offset" } } },
        { "deform::add_skin", { { "items", boost::json::array{ "Cube" } } } },
        { "deform::add_wrap", { { "items", boost::json::array{ "Cube" } } } },
        { "deform::add_blend_shape", { { "items", boost::json::array{ "Cube" } } } } };
}

BOOST_AUTO_TEST_SUITE(deformer_commands_test)

/**
 * Every deformer command makes the same scene and the same history from the command table and from
 * a script. Each is one change. Undo goes back through every state, and redo comes back.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_deformers) {
    Desk ran;
    Desk scripted;
    std::set<std::string> left;
    for (const auto& [name, parameters] : ran.table.scripted()) {
        left.insert(name);
    }
    std::vector<std::string> looks = { ran.look() };
    const std::size_t depth = ran.document->history()->undoDepth();
    for (const auto& [name, given] : everything()) {
        BOOST_TEST_CONTEXT(name) {
            left.erase(name);
            ran.run(name, given);
            BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), depth + looks.size());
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
    BOOST_TEST(looks.front().empty());
    for (std::size_t state = 1; state < looks.size(); state++) {
        BOOST_REQUIRE(ran.document->history()->redo());
        BOOST_CHECK_EQUAL(ran.look(), looks[state]);
    }
}

/**
 * With one mesh selected and one deformer on it, neither has to be named, and the switch flips
 * when it is left out.
 **/
BOOST_FIXTURE_TEST_CASE(what_can_be_told_is_left_out, Desk) {
    cube()->selected(true);
    run("deform::add", { { "kind", "turn" } });
    run("deform::enable", {});
    BOOST_CHECK(!cube()->deformers().named("Turn")->on);
    run("deform::enable", {});
    BOOST_CHECK(cube()->deformers().named("Turn")->on);
    run("deform::set", { { "setting", "angle" }, { "value", 10 } });
    BOOST_CHECK_EQUAL(cube()->deformers().named("Turn")->numbers.at("angle"), 10.0F);
    run("deform::remove", {});
    BOOST_CHECK(cube()->deformers().empty());
}

/**
 * A command with nothing to change is refused, or says so. Neither changes the scene or adds to
 * the history.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_done_is_refused, Desk) {
    BOOST_CHECK_EQUAL(refused("deform::add", { { "kind", "turn" } }), "add deformer: a deformer is one mesh's, so name the item or select it alone");
    BOOST_CHECK_EQUAL(refused("deform::add", { { "item", "Ball" }, { "kind", "turn" } }), "add deformer: there is no item called Ball");
    BOOST_CHECK_EQUAL(refused("deform::add", { { "item", "Cube" } }), "add deformer: the kind of deformer is given");
    BOOST_CHECK_EQUAL(refused("deform::add", { { "item", "Cube" }, { "kind", "bend" } }), "add deformer: there is no kind of deformer called bend");
    BOOST_CHECK_EQUAL(refused("deform::remove", { { "item", "Cube" } }), "remove deformer: Cube has no deformer");
    run("deform::add", { { "item", "Cube" }, { "kind", "turn" }, { "name", "One" } });
    run("deform::add", { { "item", "Cube" }, { "kind", "turn" }, { "name", "Two" } });

    const std::string look = this->look();
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refused("deform::remove", { { "item", "Cube" } }), "remove deformer: Cube has several deformers, so name one");
    BOOST_CHECK_EQUAL(refused("deform::remove", { { "item", "Cube" }, { "deformer", "Three" } }), "remove deformer: Cube has no deformer called Three");
    BOOST_CHECK_EQUAL(refused("deform::rename", { { "item", "Cube" }, { "deformer", "One" } }), "rename deformer: a name is given");
    BOOST_CHECK_EQUAL(refused("deform::reorder", { { "item", "Cube" }, { "deformer", "One" }, { "place", 2 } }),
        "reorder deformer: Cube has no place 2, and its last is 1");
    BOOST_CHECK_EQUAL(refused("deform::reorder", { { "item", "Cube" }, { "deformer", "One" } }),
        "reorder deformer: a place is given, from 0 for the first to run");
    BOOST_CHECK_EQUAL(refused("deform::set", { { "item", "Cube" }, { "deformer", "One" }, { "setting", "size" }, { "value", 1 } }),
        "set deformer: One has no setting called size");
    BOOST_CHECK_EQUAL(refused("deform::set", { { "item", "Cube" }, { "deformer", "One" } }), "set deformer: a setting and a value are given");
    BOOST_CHECK(!refused("deform::set", { { "item", "Cube" }, { "deformer", "One" }, { "setting", "angle" }, { "value", 181 } }).empty());
    run("deform::rename", { { "item", "Cube" }, { "deformer", "One" }, { "name", "One" } });
    run("deform::reorder", { { "item", "Cube" }, { "deformer", "One" }, { "place", 0 } });
    run("deform::enable", { { "item", "Cube" }, { "deformer", "One" }, { "on", true } });
    BOOST_CHECK_EQUAL(this->look(), look);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);

    // a name another deformer has takes the next free number
    run("deform::rename", { { "item", "Cube" }, { "deformer", "One" }, { "name", "Two" } });
    BOOST_CHECK(cube()->deformers().named("Two.001") != nullptr);
}

/**
 * The commands the menu has add a deformer to each selected mesh as one change. A blend shape goes
 * before what is not one, and the others go last. An item that is not a mesh is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_deformer_is_added_to_each_mesh, Desk) {
    using v3d::editor::document::Document;
    BOOST_REQUIRE(document->createPrimitive(Document::Primitive::Plane).has_value());
    const boost::shared_ptr<Mesh> plane = v3d::editor::scene::item::as<Mesh>(document->scene()->named("Plane"));
    document->scene()->deselect();
    BOOST_CHECK_EQUAL(refused("deform::add_wrap", {}), "add deformer: a mesh is given or selected");
    cube()->selected(true);
    plane->selected(true);
    const auto names = [](const Mesh& mesh) {
        std::string made;
        for (const Deformer& each : mesh.deformers().deformers()) {
            made += each.name + ":" + each.kind->name() + " ";
        }
        return made;
    };
    const std::size_t depth = document->history()->undoDepth();
    run("deform::add_skin", {});
    run("deform::add_wrap", {});
    run("deform::add_blend_shape", {});
    run("deform::add_blend_shape", { { "items", boost::json::array{ "Cube", "Cube" } } });
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 4);
    BOOST_CHECK_EQUAL(names(*cube()), "Blend Shape:blendshape Blend Shape.001:blendshape Skin:skin Wrap:wrap ");
    BOOST_CHECK_EQUAL(names(*plane), "Blend Shape:blendshape Skin:skin Wrap:wrap ");
    document->history()->undo();
    document->history()->undo();
    BOOST_CHECK_EQUAL(names(*cube()), "Skin:skin Wrap:wrap ");
    BOOST_CHECK_EQUAL(names(*plane), "Skin:skin Wrap:wrap ");

    BOOST_REQUIRE(document->group({ plane }).has_value());
    BOOST_CHECK_EQUAL(refused("deform::add_skin", { { "items", boost::json::array{ "Cube", "Group" } } }), "add deformer: Group is not a mesh");
    BOOST_CHECK_EQUAL(names(*cube()), "Skin:skin Wrap:wrap ");
}

/**
 * Auto key and Set Key key a deformer's numbers as they key a placement. A deformer taken out
 * takes its curves along, and undo puts them back.
 **/
BOOST_FIXTURE_TEST_CASE(a_number_is_keyed, Desk) {
    run("deform::add", { { "item", "Cube" }, { "kind", "offset" } });
    const std::string path = v3d::editor::scene::deform::Stack::path(cube()->deformers().named("Offset")->id, "x");
    v3d::editor::scene::Timeline timeline = document->scene()->timeline();
    timeline.frame = 5;
    timeline.autoKey = true;
    document->scene()->timeline(timeline);
    run("deform::set", { { "item", "Cube" }, { "deformer", "Offset" }, { "setting", "x" }, { "value", 3 } });
    BOOST_CHECK_EQUAL(document->scene()->curves(cube()->id()).size(), 1U);
    document->scene()->frame(9);
    run("deform::set", { { "item", "Cube" }, { "deformer", "Offset" }, { "setting", "x" }, { "value", 7 } });
    const float held = cube()->geometry()->vertex(0)->point().x;
    const auto shown = [this](float frame) { return document->scene()->evaluate(frame).shape(*cube()).geometry->vertex(0)->point().x; };
    BOOST_CHECK_CLOSE(shown(5.0F), held + 3.0F, 0.01F);
    BOOST_CHECK_CLOSE(shown(9.0F), held + 7.0F, 0.01F);
    BOOST_REQUIRE(document->key({ cube() }, 9).has_value());
    // nine of its placement and four of its deformer
    BOOST_CHECK_EQUAL(document->scene()->curves(cube()->id()).size(), 13U);

    const std::string look = this->look();
    run("deform::remove", { { "item", "Cube" } });
    BOOST_CHECK_EQUAL(document->scene()->curves(cube()->id()).size(), 9U);
    BOOST_CHECK_EQUAL(shown(5.0F), held);
    // an undo at another frame shows the curves, and leaves no edit pending on them
    document->scene()->frame(5);
    BOOST_REQUIRE(document->history()->undo());
    BOOST_CHECK_EQUAL(this->look(), look);
    BOOST_CHECK(document->scene()->curves(cube()->id()).contains(path));
    BOOST_CHECK_CLOSE(document->scene()->evaluate().shape(*cube()).geometry->vertex(0)->point().x, held + 3.0F, 0.01F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
