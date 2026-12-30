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
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Inherit.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Placement.h>
#include <vertical3d/src/scene/item/flat/Pose.h>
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
#include <glm/geometric.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::scene::item::Joint;
namespace flat = v3d::editor::scene::item::flat;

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

    boost::shared_ptr<flat::Joint> flatJoint(const std::string& name) const {
        const boost::shared_ptr<flat::Joint> found = v3d::editor::scene::item::as<flat::Joint>(document->scene()->named(name));
        BOOST_REQUIRE_MESSAGE(found, "no 2D joint " << name);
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
            if (const boost::shared_ptr<flat::Joint> joint = v3d::editor::scene::item::as<flat::Joint>(each)) {
                const flat::Placement& rest = joint->pose().rest;
                made += " " + joint->rigName() + " " + std::string(flat::name(joint->pose().inherit)) + words(glm::vec3(rest.translation, rest.rotation)) +
                    words(glm::vec3(rest.scale, rest.shear.y));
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

/**
 * The first 2D joint is made by its own command, and each made beneath a 2D joint is one too, at
 * the end of its bone.
 **/
BOOST_AUTO_TEST_CASE(a_joint_beneath_a_flat_one_is_flat) {
    Desk desk;
    const v3d::editor::scene::Scene& scene = *desk.document->scene();
    desk.run("create::joint_2d");
    const boost::shared_ptr<flat::Joint> hip = desk.flatJoint("Joint");
    BOOST_CHECK(!scene.parent(hip->id()));
    hip->length(2.0F);
    desk.run("create::joint");
    const boost::shared_ptr<flat::Joint> knee = desk.flatJoint("Joint.001");
    BOOST_CHECK(scene.parent(knee->id()) == hip);
    BOOST_CHECK(knee->pose().rest.translation == glm::vec2(2.0F, 0.0F));
    BOOST_CHECK(scene.selection() == v3d::editor::scene::Items{ knee });
    desk.run("create::joint_2d", { { "parent", "Cube" }, { "translation", { 1, 2, 0 } } });
    BOOST_CHECK(desk.flatJoint("Joint.002")->pose().rest.translation == glm::vec2(1.0F, 2.0F));
    BOOST_CHECK_EQUAL(desk.refused("create::joint_2d", { { "translation", { 1, 2, 3 } } }), "joint: a 2D joint lies in its figure's plane, where z is 0");
}

/**
 * Each command makes the same scene from the command table and from the line a script runs, and an
 * undo takes each back.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_change_the_same_flat_joints) {
    Desk ran;
    Desk scripted;
    const auto step = [&](const std::string& name, const boost::json::object& given) {
        const std::string was = ran.look();
        ran.run(name, given);
        const std::string line = ran.table.journal()->entries()[ran.table.journal()->entries().size() - 2].text;
        scripted.scripting.line(line);
        BOOST_TEST_CONTEXT(line) {
            BOOST_CHECK_EQUAL(scripted.look(), ran.look());
            BOOST_CHECK(ran.look() != was);
            std::ignore = ran.document->undo();
            BOOST_CHECK_EQUAL(ran.look(), was);
            std::ignore = ran.document->redo();
        }
    };
    step("create::joint_2d", {});
    step("create::joint_2d", { { "parent", "Joint" }, { "translation", { 1, 0, 0 } } });
    for (const Desk* desk : { &ran, &scripted }) {
        desk->flatJoint("Joint")->pose({ .rest = { .rotation = 30.0F, .scale = glm::vec2(2.0F, 1.0F) } });
        const boost::shared_ptr<flat::Figure> figure = boost::make_shared<flat::Figure>();
        desk->document->scene()->add(figure);
        BOOST_REQUIRE(desk->document->scene()->parent(desk->flatJoint("Joint")->id(), figure->id()));
    }
    const auto world = [&ran]() { return ran.document->scene()->evaluate().placed(ran.flatJoint("Joint.001")->id()).world; };
    const auto apart = [](const glm::mat4& first, const glm::mat4& second) {
        return glm::distance(first[0], second[0]) + glm::distance(first[1], second[1]) + glm::distance(first[3], second[3]);
    };
    const glm::mat4 was = world();
    step("joint::inherit", { { "items", { "Joint.001" } }, { "inherit", "no_scale" }, { "keep_place", true } });
    BOOST_CHECK_SMALL(apart(world(), was), 1e-4F);
    BOOST_CHECK(ran.flatJoint("Joint.001")->pose().inherit == flat::Inherit::NoScale);
    step("joint::inherit", { { "items", { "Joint.001" } }, { "inherit", "only_translation" } });
    BOOST_CHECK_GT(apart(world(), was), 0.1F);
    step("joint::rig_name", { { "item", "Joint.001" }, { "name", "knee" } });
    BOOST_CHECK_EQUAL(ran.flatJoint("Joint.001")->rigName(), "knee");
    // the other joint of the figure has the name it is given next
    step("joint::rig_name", { { "item", "Joint.001" }, { "name", "Joint" } });
    BOOST_CHECK_EQUAL(ran.flatJoint("Joint.001")->givenName(), "Joint.001");
    step("joint::rig_name", { { "item", "Joint.001" }, { "name", "shin" } });
    step("joint::rig_name", { { "item", "Joint.001" }, { "name", "" } });
    BOOST_CHECK(ran.flatJoint("Joint.001")->givenName().empty());
}

/**
 * The bones of joints of both kinds are given a length, which is one change and moves nothing.
 **/
BOOST_AUTO_TEST_CASE(joints_are_given_a_length) {
    Desk desk;
    desk.run("create::joint");
    desk.document->scene()->deselect();
    desk.run("create::joint_2d", { { "parent", "" } });
    const std::string was = desk.look();
    const std::size_t depth = desk.document->history()->undoDepth();
    const boost::json::object given{ { "items", { "Joint", "Joint.001" } }, { "length", 2.5 } };
    desk.run("joint::length", given);
    BOOST_CHECK_EQUAL(desk.joint("Joint")->length(), 2.5F);
    BOOST_CHECK_EQUAL(desk.flatJoint("Joint.001")->length(), 2.5F);
    BOOST_CHECK_EQUAL(desk.look(), was);
    // a second time it changes nothing
    desk.run("joint::length", given);
    BOOST_CHECK_EQUAL(desk.document->history()->undoDepth(), depth + 1);
    BOOST_CHECK_EQUAL(desk.document->history()->undo()->name(), "length");
    BOOST_CHECK_EQUAL(desk.joint("Joint")->length(), 1.0F);
    desk.document->history()->redo();
    BOOST_CHECK_EQUAL(desk.flatJoint("Joint.001")->length(), 2.5F);

    BOOST_CHECK_EQUAL(desk.refused("joint::length", { { "items", { "Joint" } } }), "length: a length is given, from 0");
    BOOST_CHECK_EQUAL(desk.refused("joint::length", { { "items", { "Joint" } }, { "length", -1 } }), "length: a joint has a length of 0 or more");
    BOOST_CHECK_EQUAL(desk.refused("joint::length", { { "items", { "Cube" } }, { "length", 1 } }), "length: Cube is not a joint");
}

BOOST_AUTO_TEST_CASE(flat_joint_commands_refuse) {
    Desk desk;
    desk.run("create::joint_2d");
    desk.run("create::joint_2d");
    BOOST_CHECK_EQUAL(desk.refused("joint::inherit", { { "inherit", "all" } }),
        "inherit: all is not one of normal, only_translation, no_rotation_or_reflection, no_scale, no_scale_or_reflection");
    BOOST_CHECK_EQUAL(desk.refused("joint::inherit", { { "items", { "Cube" } } }), "inherit: Cube is not a 2D joint");
    BOOST_CHECK_EQUAL(desk.refused("joint::rig_name", { { "item", "Cube" }, { "name", "box" } }),
        "rig name: Cube is not a 2D joint, and only a 2D joint has a name in a rig");
    BOOST_CHECK_EQUAL(desk.refused("joint::rig_name", { { "item", "Spine" } }), "rig name: there is no item called Spine");
    desk.flatJoint("Joint")->pose({ .own = { .scale = glm::vec2(0.0F, 1.0F) } });
    BOOST_CHECK_EQUAL(desk.refused("joint::inherit", { { "items", { "Joint.001" } }, { "inherit", "no_scale" }, { "keep_place", true } }),
        "inherit: Joint.001's parent is scaled by nothing on an axis, so the joint cannot stay where it is");
    // a joint that inherits so already is no refusal, and is no change
    const std::size_t depth = desk.document->history()->undoDepth();
    desk.run("joint::inherit", { { "items", { "Joint.001" } }, { "inherit", "normal" } });
    BOOST_CHECK_EQUAL(desk.document->history()->undoDepth(), depth);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
