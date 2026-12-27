/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/deform/SkinCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/deform/Deformer.h>
#include <vertical3d/src/scene/deform/Skinning.h>
#include <vertical3d/src/scene/deform/Stack.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>

#include <cstddef>
#include <set>
#include <sstream>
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
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::scene::deform::Deformer;
using v3d::editor::scene::deform::Skinning;
using v3d::editor::scene::item::Mesh;
using v3d::editor::script::Journal;

/**
 * A command and what it is given.
 **/
using Step = std::pair<std::string, boost::json::object>;

/**
 * The skin commands, in a table and bound into a runtime, over a document holding a cube, and a
 * chain of two joints called Joint and Joint.001. Nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        skins({ .reporter = reporter, .document = document }) {
        skins.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_skin_commands");
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
        BOOST_REQUIRE(document->createJoint(nullptr, glm::vec3(-1.0F, 0.0F, 0.0F)).has_value());
        BOOST_REQUIRE(document->createJoint(document->scene()->named("Joint"), glm::vec3(1.0F, 0.0F, 0.0F)).has_value());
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

    /** The line the journal lists for the last command. **/
    std::string line() const {
        const std::size_t count = table.journal()->entries().size();
        return table.journal()->entries().at(count - 2).text;
    }

    boost::shared_ptr<Mesh> cube() const {
        const boost::shared_ptr<Mesh> found = v3d::editor::scene::item::as<Mesh>(document->scene()->named("Cube"));
        if (!found) {
            throw std::runtime_error("the scene has no cube");
        }
        return found;
    }

    /**
     * What the cube's deformers follow, and its groups and weights, in words.
     **/
    std::string look() const {
        std::ostringstream made;
        for (const Deformer& each : cube()->deformers().deformers()) {
            made << each.id << " " << each.name << " " << v3d::editor::scene::deform::name(each.skinning.method) << "\n";
            for (const Skinning::Bind& bind : each.skinning.binds) {
                made << bind.group << " " << bind.joint;
                for (int column = 0; column < 4; column++) {
                    made << " " << bind.matrix[column].x << " " << bind.matrix[column].y << " " << bind.matrix[column].z;
                }
                made << "\n";
            }
        }
        const v3d::brep::BRep& geometry = *cube()->geometry();
        for (v3d::brep::Index group = 0; group < geometry.groups().size(); group++) {
            made << geometry.groups()[group];
            for (v3d::brep::Index point = 0; point < geometry.vertexCount(); point++) {
                made << " " << v3d::brep::weight::weightOf(geometry, point, group);
            }
            made << "\n";
        }
        return made.str();
    }

    /** The groups a skin of the cube binds, each with the name of its joint. **/
    std::vector<std::string> follows(const std::string& skin) const {
        std::vector<std::string> made;
        for (const Skinning::Bind& bind : cube()->deformers().named(skin)->skinning.binds) {
            for (const auto& each : document->scene()->items()) {
                if (each->documentId() == bind.joint) {
                    made.push_back(bind.group + " " + each->name());
                }
            }
        }
        return made;
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::deform::SkinCommands skins;
};

/**
 * Every skin command, each at least once, in an order that each of them changes something.
 **/
std::vector<Step> everything() {
    return {
        { "deform::bind", { { "item", "Cube" }, { "joints", { "Joint", "Joint.001" } }, { "resolution", 16 }, { "falloff", 2 } } },
        { "deform::skin_method", { { "item", "Cube" }, { "deformer", "Skin" }, { "method", "dual_quaternion" } } },
        { "deform::map_group", { { "item", "Cube" }, { "deformer", "Skin" }, { "group", "Joint.001" }, { "joint", "Joint" } } },
        { "deform::map_group", { { "item", "Cube" }, { "deformer", "Skin" }, { "group", "Joint" }, { "joint", "" } } },
        { "deform::unbind", { { "item", "Cube" }, { "deformer", "Skin" } } },
        { "deform::bind", { { "item", "Cube" }, { "deformer", "Skin" }, { "joints", { "Joint" } }, { "resolution", 16 } } } };
}

BOOST_AUTO_TEST_SUITE(skin_commands_test)

/**
 * Every skin command makes the same skin and the same history from the command table and from a
 * script. Each is one change. Undo goes back through every state, and redo comes back.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_skin) {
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
            scripted.scripting.line(ran.line());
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
 * A mesh and the top of a skeleton that are selected are bound whole. With the mesh selected alone,
 * a bind takes the joints it follows. Each value found fills its parameter.
 **/
BOOST_FIXTURE_TEST_CASE(what_can_be_told_is_left_out, Desk) {
    cube()->selected(true);
    document->scene()->named("Joint")->selected(true);
    run("deform::bind", { { "resolution", 16 } });
    BOOST_CHECK_EQUAL(line(), "deform.bind({ item: \"Cube\", joints: [\"Joint\", \"Joint.001\"], resolution: 16 })");
    BOOST_CHECK(follows("Skin") == (std::vector<std::string>{ "Joint Joint", "Joint.001 Joint.001" }));
    run("deform::map_group", { { "group", "Joint.001" } });
    BOOST_CHECK(follows("Skin") == (std::vector<std::string>{ "Joint Joint", "Joint.001 Joint" }));

    document->scene()->named("Joint")->selected(false);
    document->scene()->named("Joint")->translation(glm::vec3(0.0F, 1.0F, 0.0F));
    run("deform::bind", {});
    BOOST_CHECK_EQUAL(line(), "deform.bind({ item: \"Cube\", deformer: \"Skin\", joints: [\"Joint\"] })");
    BOOST_CHECK(follows("Skin") == (std::vector<std::string>{ "Joint Joint", "Joint.001 Joint" }));
    run("deform::unbind", {});
    BOOST_CHECK(follows("Skin").empty());
    run("deform::skin_method", { { "method", "dual_quaternion" } });
    run("deform::skin_method", {});
    BOOST_CHECK(cube()->deformers().named("Skin")->skinning.method == Skinning::Method::Linear);
}

/**
 * A command with nothing to change is refused, or says so. Neither changes the scene or adds to the
 * history.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_done_is_refused, Desk) {
    BOOST_CHECK_EQUAL(refused("deform::bind", {}), "bind skin: a skin is one mesh's, so name the item or select it alone");
    BOOST_CHECK_EQUAL(refused("deform::bind", { { "item", "Joint" } }), "bind skin: Joint is not a mesh");
    BOOST_CHECK_EQUAL(refused("deform::bind", { { "item", "Cube" } }), "bind skin: joints to follow are named or selected, and there were none");
    BOOST_CHECK_EQUAL(refused("deform::bind", { { "item", "Cube" }, { "joints", { "Cube" } } }), "bind skin: Cube is not a joint a skin can follow");
    BOOST_CHECK_EQUAL(refused("deform::unbind", { { "item", "Cube" } }), "unbind skin: Cube has no skin");
    run("deform::bind", { { "item", "Cube" }, { "joints", { "Joint", "Joint.001" } }, { "resolution", 16 } });

    const std::string look = this->look();
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refused("deform::map_group", { { "item", "Cube" }, { "joint", "Joint" } }), "map skin group: Cube has several weight groups. Name one");
    BOOST_CHECK_EQUAL(refused("deform::map_group", { { "item", "Cube" }, { "group", "Joint" } }),
        "map skin group: one joint is given or selected, or an empty name for none");
    BOOST_CHECK_EQUAL(refused("deform::map_group", { { "item", "Cube" }, { "group", "Joint" }, { "joint", "Cube" } }),
        "map skin group: there is no joint called Cube a skin can follow");
    BOOST_CHECK_EQUAL(refused("deform::skin_method", { { "item", "Cube" }, { "method", "mixed" } }), "set skin method: mixed is not linear or dual_quaternion");
    run("deform::bind", { { "item", "Cube" } });
    run("deform::skin_method", { { "item", "Cube" }, { "method", "linear" } });
    run("deform::map_group", { { "item", "Cube" }, { "group", "Joint" }, { "joint", "Joint" } });
    BOOST_CHECK_EQUAL(this->look(), look);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * Deleting a joint says which skins it leaves without it.
 **/
BOOST_FIXTURE_TEST_CASE(a_deleted_joint_names_the_skins_that_followed_it, Desk) {
    run("deform::bind", { { "item", "Cube" }, { "joints", { "Joint", "Joint.001" } }, { "resolution", 16 } });
    const v3d::editor::document::Outcome done = document->remove({ document->scene()->named("Joint.001") });
    BOOST_REQUIRE(done.has_value());
    BOOST_CHECK_EQUAL(done->message, "deleted 1 item. Skins no longer follow a joint that was removed: Skin of Cube");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
