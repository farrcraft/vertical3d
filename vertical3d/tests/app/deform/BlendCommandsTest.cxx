/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/deform/BlendCommands.h>
#include <vertical3d/src/app/deform/DeformerCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Points.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/deform/Targets.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>

#include <cstddef>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

namespace deform = v3d::editor::scene::deform;
using v3d::editor::app::Ran;
using v3d::editor::scene::item::Mesh;
using v3d::editor::script::Journal;

/**
 * The blend shape commands and the other deformer commands, in a table and bound into a runtime,
 * over a document holding a plane, and another called Sculpt whose first point is raised by one.
 * Nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        deformers({ .reporter = reporter, .document = document }),
        blends({ .reporter = reporter, .document = document }) {
        deformers.registerCommands(&table);
        blends.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_blend_commands");
        for (int each = 0; each < 2; each++) {
            BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Plane).has_value());
        }
        BOOST_REQUIRE(document->rename(document->scene()->named("Plane.001"), "Sculpt").has_value());
        raise("Sculpt");
        document->scene()->deselect();
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    boost::shared_ptr<Mesh> mesh(const std::string& name) const {
        const boost::shared_ptr<Mesh> found = v3d::editor::scene::item::as<Mesh>(document->scene()->named(name));
        if (!found) {
            throw std::runtime_error("the scene has no " + name);
        }
        return found;
    }

    /** Raise the first point of a mesh by one, as an edit in the history. **/
    void raise(const std::string& name) const {
        document->scene()->deselect();
        mesh(name)->selected(true);
        document->scene()->components().select(mesh(name)->id(), v3d::editor::scene::item::Component::Vertex, 0, true);
        BOOST_REQUIRE(document->moveParts(v3d::editor::scene::item::Component::Vertex, glm::vec3(0.0F, 0.0F, 1.0F)).has_value());
        document->scene()->deselect();
    }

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

    /** The line the journal lists for the last command. **/
    std::string line() const {
        const std::size_t count = table.journal()->entries().size();
        return table.journal()->entries().at(count - 2).text;
    }

    /**
     * The plane's points, its targets, whether it holds a shape, its deformers and its curves, in
     * words.
     **/
    std::string look() const {
        std::ostringstream made;
        const boost::shared_ptr<Mesh> plane = mesh("Plane");
        const auto list = [&made](const deform::PerPoint& points) {
            for (const glm::vec3& point : points) {
                made << " " << point.x << " " << point.y << " " << point.z;
            }
            made << "\n";
        };
        list(deform::pointsOf(*plane->geometry()));
        for (const std::string& target : deform::targetsOf(plane->geometry()->attributes())) {
            made << target;
            list(*deform::targetNamed(plane->geometry()->attributes(), target));
        }
        made << (deform::heldShape(plane->geometry()->attributes()) == nullptr ? "" : "held\n");
        for (const deform::Deformer& each : plane->deformers().deformers()) {
            made << each.id << " " << each.name << " " << each.target << " " << each.numbers.at("weight") << "\n";
        }
        for (const auto& [path, curve] : document->scene()->curves(plane->id())) {
            made << path << " " << curve.keys().size() << "\n";
        }
        return made.str();
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::deform::DeformerCommands deformers;
    v3d::editor::app::deform::BlendCommands blends;
};

/**
 * A command and what it is given, or, with no name, an edit of the plane.
 **/
using Step = std::pair<std::string, boost::json::object>;

/**
 * Every blend shape command, each at least once, in an order that each of them changes something.
 **/
std::vector<Step> everything() {
    return {
        { "blend::hold", { { "item", "Plane" } } },
        { "blend::release", { { "item", "Plane" } } },
        { "blend::hold", { { "item", "Plane" } } },
        { "", {} },
        { "blend::add", { { "item", "Plane" }, { "name", "Smile" } } },
        { "blend::add", { { "item", "Plane" }, { "source", "Sculpt" } } },
        { "deform::set", { { "item", "Plane" }, { "deformer", "Sculpt" }, { "setting", "weight" }, { "value", 0.5 } } },
        { "blend::use", { { "item", "Plane" }, { "target", "Smile" } } },
        { "blend::use", { { "item", "Plane" }, { "deformer", "Smile" }, { "target", "Sculpt" } } },
        { "blend::rename", { { "item", "Plane" }, { "target", "Sculpt" }, { "name", "Frown" } } },
        { "blend::remove", { { "item", "Plane" }, { "target", "Frown" } } } };
}

BOOST_AUTO_TEST_SUITE(blend_commands_test)

/**
 * Every blend shape command makes the same targets, blend shapes and history from the command table
 * and from a script. Each is one change. Undo goes back through every state, and redo comes back.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_blend_shapes) {
    Desk ran;
    Desk scripted;
    std::set<std::string> left;
    for (const auto& [name, parameters] : ran.table.scripted()) {
        if (name.starts_with("blend::")) {
            left.insert(name);
        }
    }
    BOOST_TEST(!left.empty());
    std::vector<std::string> looks = { ran.look() };
    const std::size_t depth = ran.document->history()->undoDepth();
    for (const auto& [name, given] : everything()) {
        BOOST_TEST_CONTEXT(name) {
            left.erase(name);
            if (name.empty()) {
                ran.raise("Plane");
                scripted.raise("Plane");
            } else {
                ran.run(name, given);
                // the line the journal lists for a run is what a script writes to run it again
                scripted.scripting.line(ran.line());
            }
            BOOST_CHECK_EQUAL(ran.document->history()->undoDepth(), depth + looks.size());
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
 * The item left out is the selected mesh, and the target left out is its only one. Each value found
 * fills its parameter.
 **/
BOOST_FIXTURE_TEST_CASE(what_can_be_told_is_left_out, Desk) {
    mesh("Plane")->selected(true);
    run("blend::add", { { "source", "Sculpt" }, { "name", "Smile" } });
    BOOST_CHECK_EQUAL(line(), "blend.add({ item: \"Plane\", source: \"Sculpt\", name: \"Smile\" })");
    run("blend::rename", { { "name", "Grin" } });
    BOOST_CHECK_EQUAL(line(), "blend.rename({ item: \"Plane\", target: \"Smile\", name: \"Grin\" })");
    run("blend::remove", {});
    BOOST_CHECK_EQUAL(line(), "blend.remove({ item: \"Plane\", target: \"Grin\" })");
}

/**
 * A command that cannot be done is refused, and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_done_is_refused, Desk) {
    BOOST_CHECK_EQUAL(refused("blend::hold", {}), "hold shape: a blend shape is one mesh's, so name the item or select it alone");
    BOOST_CHECK_EQUAL(refused("blend::remove", { { "item", "Plane" } }), "remove blend shape target: Plane has no blend shape target");
    BOOST_CHECK_EQUAL(refused("blend::add", { { "item", "Plane" }, { "source", "Gone" } }), "add blend shape target: there is no mesh called Gone");
    run("blend::add", { { "item", "Plane" }, { "source", "Sculpt" } });
    run("blend::add", { { "item", "Plane" }, { "source", "Sculpt" } });
    const std::string look = this->look();
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refused("blend::use", { { "item", "Plane" } }), "use blend shape target: Plane has several blend shape targets. Name one");
    run("blend::rename", { { "item", "Plane" }, { "target", "Sculpt" }, { "name", "Sculpt" } });
    BOOST_CHECK_EQUAL(this->look(), look);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
