/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/JointCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Joint.h>
#include <vertical3d/src/scene/Scene.h>

#include <cstddef>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::scene::item::Joint;

/**
 * The joint commands, in a table and bound into a runtime, over a document holding a cube. Nothing
 * is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        joints({ .reporter = reporter, .document = document }) {
        joints.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_joint_commands");
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
        document->scene()->deselect();
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void run(const std::string& name, const boost::json::object& given = {}) {
        const Ran ran = table.run(name, given);
        BOOST_REQUIRE_MESSAGE(ran.has_value(), name << " " << (ran ? std::string() : ran.error().reason));
    }

    std::string refused(const std::string& name, const boost::json::object& given) {
        const Ran ran = table.run(name, given);
        return ran ? std::string() : ran.error().reason;
    }

    boost::shared_ptr<Joint> joint(const std::string& name) const {
        const boost::shared_ptr<Joint> found = v3d::editor::scene::item::as<Joint>(document->scene()->named(name));
        BOOST_REQUIRE_MESSAGE(found, "no joint " << name);
        return found;
    }

    /**
     * Every item, its parent, and a joint's rest and own translation, in words.
     **/
    std::string look() const {
        const auto words = [](const glm::vec3& value) {
            return " " + std::to_string(value.x) + " " + std::to_string(value.y) + " " + std::to_string(value.z);
        };
        std::string made;
        for (const boost::shared_ptr<v3d::editor::scene::item::Item>& each : document->scene()->items()) {
            const boost::shared_ptr<v3d::editor::scene::item::Item> parent = document->scene()->parent(each->id());
            made += each->name() + " beneath " + (parent ? parent->name() : "nothing") + words(each->translation());
            if (const boost::shared_ptr<Joint> joint = v3d::editor::scene::item::as<Joint>(each)) {
                made += " from" + words(joint->rest().position);
            }
            made += "\n";
        }
        return made;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::rig::JointCommands joints;
};

BOOST_AUTO_TEST_SUITE(joint_commands_test)

/**
 * With nothing given, as from the menu, each joint goes beneath the selected one, at the end of its
 * bone, and becomes the selection.
 **/
BOOST_AUTO_TEST_CASE(joints_made_in_turn_are_a_chain) {
    Desk desk;
    const v3d::editor::scene::Scene& scene = *desk.document->scene();
    desk.run("create::joint");
    const boost::shared_ptr<Joint> hip = desk.joint("Joint");
    BOOST_CHECK(!scene.parent(hip->id()));
    BOOST_CHECK(hip->rest().position == glm::vec3(0.0F));
    hip->length(2.0F);
    hip->axis(Joint::Axis::Y);
    desk.run("create::joint");
    const boost::shared_ptr<Joint> knee = desk.joint("Joint.001");
    BOOST_CHECK(scene.parent(knee->id()) == hip);
    BOOST_CHECK(knee->rest().position == glm::vec3(0.0F, 2.0F, 0.0F));
    BOOST_CHECK(knee->translation() == glm::vec3(0.0F));
    BOOST_CHECK(scene.selection() == v3d::editor::scene::Items{ knee });

    // undo takes the last one out, and redo puts it back beneath its parent
    std::ignore = desk.document->undo();
    BOOST_CHECK_EQUAL(scene.count(), 2U);
    std::ignore = desk.document->redo();
    BOOST_CHECK(scene.parent(knee->id()) == hip);

    // an item of another kind that is selected is no parent
    desk.document->scene()->deselect();
    scene.named("Cube")->selected(true);
    desk.run("create::joint");
    BOOST_CHECK(!scene.parent(desk.joint("Joint.002")->id()));
}

/**
 * Each command makes the same scene and the same history from the command table and from the line a
 * script runs. The line a run is listed as holds what it filled.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_joints) {
    Desk ran;
    Desk scripted;
    const std::vector<std::pair<std::string, boost::json::object>> steps{ { "create::joint", {} },
        { "create::joint", { { "parent", "Joint" }, { "translation", { 0, 1.5, 0 } } } }, { "create::joint", { { "parent", "" } } },
        { "create::joint", { { "parent", "Cube" } } } };
    std::vector<std::string> looks{ ran.look() };
    for (const auto& [name, given] : steps) {
        ran.run(name, given);
        const std::string line = ran.table.journal()->entries()[ran.table.journal()->entries().size() - 2].text;
        scripted.scripting.line(line);
        BOOST_TEST_CONTEXT(line) {
            BOOST_CHECK_EQUAL(scripted.look(), ran.look());
            BOOST_CHECK(ran.look() != looks.back());
        }
        looks.push_back(ran.look());
    }
    for (const Desk* desk : { &ran, &scripted }) {
        desk->joint("Joint.001")->translation(glm::vec3(1.0F, 0.0F, 0.0F));
    }
    ran.run("joint::rest", { { "items", { "Joint.001" } }, { "keep_motion", true } });
    scripted.scripting.line("joint.rest({ items: [\"Joint.001\"], keep_motion: true })");
    BOOST_CHECK_EQUAL(scripted.look(), ran.look());
    BOOST_CHECK(ran.joint("Joint.001")->rest().position == glm::vec3(1.0F, 1.5F, 0.0F));
    BOOST_CHECK_EQUAL(ran.document->history()->undo()->name(), "rest");
    ran.joint("Joint.001")->translation(glm::vec3(0.0F));

    for (std::size_t state = looks.size() - 1; state > 0; state--) {
        BOOST_CHECK_EQUAL(ran.document->history()->undo()->name(), "create joint");
        BOOST_CHECK_EQUAL(ran.look(), looks[state - 1]);
    }
}

BOOST_AUTO_TEST_CASE(joint_commands_refuse) {
    Desk desk;
    BOOST_CHECK_EQUAL(desk.refused("create::joint", { { "parent", "Spine" } }), "joint: there is no item called Spine");
    BOOST_CHECK_EQUAL(desk.refused("joint::rest", {}), "rest: joints are given a rest, and none was given");
    BOOST_CHECK_EQUAL(desk.refused("joint::rest", { { "items", { "Cube" } } }), "rest: Cube is not a joint, and only a joint has a rest");
    // a joint at its rest already is no refusal, and is no change
    desk.run("create::joint");
    const std::size_t depth = desk.document->history()->undoDepth();
    desk.run("joint::rest");
    BOOST_CHECK_EQUAL(desk.document->history()->undoDepth(), depth);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
