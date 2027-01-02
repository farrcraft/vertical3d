/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/Attributes.h>
#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Influence.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/deform/SkinCommands.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/WeightCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/item/Mesh.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>

#include <algorithm>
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
#include <glm/vec3.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::scene::item::Component;
using v3d::editor::scene::item::Mesh;
using v3d::editor::script::Journal;
using Points = std::vector<v3d::brep::Index>;

/**
 * A command and what it is given.
 **/
using Step = std::pair<std::string, boost::json::object>;

/**
 * The weight commands and those of skins, in a table and bound into a runtime, over a document
 * holding a cube, a cone, and two joints in the cube called Joint and Joint.001. Nothing is
 * selected, and nothing is written to its project.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        scripting(&table),
        weights({ .reporter = reporter, .tools = tools, .document = document }),
        skins({ .reporter = reporter, .document = document }) {
        weights.registerCommands(&table);
        skins.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, boost::filesystem::temp_directory_path() / "v3d_weight_commands");
        tools.select = boost::make_shared<v3d::editor::tool::Select>(document->scene(), reporter.logger);
        tools.transform = boost::make_shared<v3d::editor::tool::Transform>(document->scene(), reporter.logger);
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cube);
        std::ignore = document->createPrimitive(v3d::editor::document::Document::Primitive::Cone);
        BOOST_REQUIRE(document->createJoint(nullptr, glm::vec3(-0.25F, 0.0F, 0.0F)).has_value());
        BOOST_REQUIRE(document->createJoint(document->scene()->named("Joint"), glm::vec3(0.25F, 0.0F, 0.0F)).has_value());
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

    boost::shared_ptr<Mesh> mesh(const std::string& name) const {
        const boost::shared_ptr<Mesh> found = v3d::editor::scene::item::as<Mesh>(document->scene()->named(name));
        if (!found) {
            throw std::runtime_error("the scene has no mesh " + name);
        }
        return found;
    }

    /**
     * The groups and weights of each mesh, in words.
     **/
    std::string look() const {
        std::ostringstream made;
        for (const std::string name : { "Cube", "Cone" }) {
            const v3d::brep::BRep& geometry = *mesh(name)->geometry();
            for (const std::string& group : geometry.groups()) {
                made << name << " " << group << "\n";
            }
            const auto* lists = geometry.attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
            for (std::size_t point = 0; lists != nullptr && point < lists->size(); point++) {
                made << point;
                for (const v3d::brep::weight::Influence& influence : (*lists)[point]) {
                    made << " " << influence.group << " " << influence.weight;
                }
                made << "\n";
            }
        }
        return made.str();
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::rig::WeightCommands weights;
    v3d::editor::app::deform::SkinCommands skins;
};

/**
 * Every command that changes weights, each at least once, in an order that each of them changes
 * something.
 **/
std::vector<Step> everything() {
    return {
        { "weight::add_group", { { "item", "Cube" }, { "name", "hip" } } },
        { "weight::add_group", { { "item", "Cube" }, { "name", "arm.L" } } },
        { "weight::add_group", { { "item", "Cube" } } },
        { "weight::rename_group", { { "item", "Cube" }, { "group", "Group" }, { "name", "hand" } } },
        { "weight::set", { { "parts", { "Cube.v[0:7]" } }, { "group", "hip" }, { "weight", 1 } } },
        { "weight::set", { { "parts", { "Cube.v[0:3]" } }, { "group", "arm.L" }, { "weight", 0.5 } } },
        { "weight::add", { { "parts", { "Cube.v[1]", "Cube.v[3]" } }, { "group", "hand" }, { "amount", 0.125 } } },
        { "weight::scale", { { "parts", { "Cube.v[1]" } }, { "group", "hand" }, { "factor", 2 }, { "normalize", false } } },
        { "weight::normalize", { { "item", "Cube" }, { "locked", { "hand" } } } },
        { "weight::limit", { { "parts", { "Cube.v[3]" } }, { "count", 2 } } },
        { "weight::smooth", { { "item", "Cube" }, { "strength", 0.25 } } },
        { "weight::smooth", { { "item", "Cube" }, { "group", "hand" }, { "locked", { "hip" } } } },
        { "weight::prune", { { "item", "Cube" }, { "below", 0.1 } } },
        { "weight::mirror", { { "item", "Cube" }, { "from", "arm.L" }, { "axis", "y" }, { "offset", 0.25 } } },
        { "weight::reorder_group", { { "item", "Cube" }, { "group", "hand" }, { "place", 0 } } },
        { "weight::copy", { { "item", "Cone" }, { "from", "Cube" } } },
        { "weight::remove_group", { { "item", "Cube" }, { "group", "hip" } } },
        { "deform::bind", { { "item", "Cube" }, { "joints", { "Joint", "Joint.001" } }, { "resolution", 16 } } },
        { "weight::automatic", { { "item", "Cube" }, { "resolution", 16 }, { "falloff", 1 } } },
        { "weight::automatic", { { "parts", { "Cube.v[0:3]" } }, { "deformer", "Skin" }, { "groups", { "Joint" } }, { "resolution", 16 },
            { "locked", { "hand" } } } } };
}

BOOST_AUTO_TEST_SUITE(weight_commands_test)

/**
 * Every weight command makes the same weights and the same history from the command table and from
 * a script. Each is one change. Undo goes back through every state, and redo comes back.
 **/
BOOST_AUTO_TEST_CASE(a_script_and_the_table_make_the_same_weights) {
    Desk ran;
    Desk scripted;
    std::set<std::string> left;
    for (const auto& [name, parameters] : ran.table.scripted()) {
        if (name.starts_with("weight::")) {
            left.insert(name);
        }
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
 * A script sets every weight of a mesh as it gives them, one group at a time, when it leaves the
 * sums as they fall.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_sets_a_meshs_weights_whole, Desk) {
    scripting.line(
        "const weights: { [group: string]: number[] } = { hip: [0.2, 1, 0, 0, 1, 1, 1, 1], arm: [0.3, 0, 0.5, 0, 0, 0, 0, 0], hand: [0.5, 0, 0.5, 0, 0, 0, 0, 0] };"
        "for (const group of Object.keys(weights)) {"
        "  weight.add_group({ item: 'Cube', name: group });"
        "  weights[group].forEach((value, point) => weight.set({ parts: [`Cube.v[${point}]`], group, weight: value, normalize: false }));"
        "}");
    const auto* lists = mesh("Cube")->geometry()->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
    BOOST_REQUIRE(lists != nullptr);
    BOOST_REQUIRE_EQUAL(lists->size(), 8U);
    BOOST_CHECK((lists->at(0) == v3d::brep::weight::Influences{ { 0, 0.2F }, { 1, 0.3F }, { 2, 0.5F } }));
    BOOST_CHECK((lists->at(1) == v3d::brep::weight::Influences{ { 0, 1.0F } }));
    BOOST_CHECK((lists->at(2) == v3d::brep::weight::Influences{ { 1, 0.5F }, { 2, 0.5F } }));
    BOOST_CHECK(lists->at(3).empty());
}

/**
 * With one mesh selected, the item is told, and so are the points: those of the selected parts of
 * any kind, or every one. The mesh's only group is told too.
 **/
BOOST_FIXTURE_TEST_CASE(what_can_be_told_is_left_out, Desk) {
    const boost::shared_ptr<Mesh> cube = mesh("Cube");
    cube->selected(true);
    run("weight::add_group", {});
    run("weight::set", { { "weight", 1 } });
    BOOST_CHECK_EQUAL(line(), R"(weight.set({ item: "Cube", parts: ["Cube.v[0:7]"], group: "Group", weight: 1 }))");
    run("weight::limit", {});
    BOOST_CHECK_EQUAL(line(), R"(weight.limit({ item: "Cube", parts: ["Cube.v[0:7]"], count: 4 }))");
    run("weight::prune", {});
    BOOST_CHECK_EQUAL(line(), R"(weight.prune({ item: "Cube", parts: ["Cube.v[0:7]"], below: 0.01 }))");

    for (const auto& [kind, count] : { std::pair{ Component::Vertex, 1 }, std::pair{ Component::Edge, 2 }, std::pair{ Component::Face, 4 } }) {
        document->scene()->deselect();
        cube->selected(true);
        document->scene()->components().select(cube->id(), kind, 0, true);
        run("weight::set", { { "weight", 0 } });
        const auto* lists = cube->geometry()->attributes().values<v3d::brep::weight::Influences>(v3d::brep::Attributes::WEIGHTS);
        BOOST_REQUIRE(lists != nullptr);
        BOOST_CHECK_EQUAL(std::ranges::count_if(*lists, [](const v3d::brep::weight::Influences& list) { return list.empty(); }), count);
        BOOST_REQUIRE(document->history()->undo());
    }
}

/**
 * With one mesh selected, its skin and its points are told. The groups stay untold, and all of
 * them are weighed. The notice names what was done.
 **/
BOOST_FIXTURE_TEST_CASE(a_skinned_mesh_is_weighed, Desk) {
    mesh("Cube")->selected(true);
    BOOST_CHECK_EQUAL(refused("weight::automatic", {}), "weigh by joints: Cube has no skin");
    run("deform::bind", { { "joints", { "Joint", "Joint.001" } }, { "resolution", 16 } });
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "bound Cube to 2 joints, and weighed 8 vertices");
    run("weight::automatic", { { "resolution", 16 }, { "falloff", 1 } });
    BOOST_CHECK_EQUAL(line(), R"(weight.automatic({ item: "Cube", parts: ["Cube.v[0:7]"], deformer: "Skin", resolution: 16, falloff: 1 }))");
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "weighed 8 vertices of Cube by joints");
    BOOST_CHECK_EQUAL(refused("weight::automatic", { { "resolution", -5 } }), "weigh by joints: the grid's resolution is 0: expected 1 to 256");
    BOOST_CHECK_EQUAL(refused("deform::bind", { { "joints", { "Joint" } }, { "deformer", "Fold" } }), "bind skin: Cube has no deformer called Fold");
}

/**
 * The points in a group, and the points in none, are selected under the vertex mask, and nothing
 * else is. A selection is not a change.
 **/
BOOST_FIXTURE_TEST_CASE(points_are_selected_by_group, Desk) {
    const boost::shared_ptr<Mesh> cube = mesh("Cube");
    run("weight::add_group", { { "item", "Cube" }, { "name", "hip" } });
    run("weight::set", { { "parts", { "Cube.v[2]", "Cube.v[5:6]" } }, { "group", "hip" }, { "weight", 1 } });
    mesh("Cone")->selected(true);
    const std::size_t depth = document->history()->undoDepth();

    run("select::weight_group", { { "item", "Cube" }, { "group", "hip" } });
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Vertex);
    BOOST_CHECK(cube->selected());
    BOOST_CHECK(!mesh("Cone")->selected());
    BOOST_CHECK((document->scene()->components().of(cube->id(), Component::Vertex) == Points{ 2, 5, 6 }));
    BOOST_CHECK_EQUAL(table.journal()->entries().back().text, "selected 3 vertices of Cube in hip");
    run("select::unweighted", {});
    BOOST_CHECK((document->scene()->components().of(cube->id(), Component::Vertex) == Points{ 0, 1, 3, 4, 7 }));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);

    // what is selected is what a change then acts on
    run("weight::set", { { "weight", 1 } });
    run("select::unweighted", {});
    BOOST_CHECK(document->scene()->components().of(cube->id(), Component::Vertex).empty());
    BOOST_CHECK(cube->selected());
}

/**
 * A command that cannot do what it is asked says why, and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(what_cannot_be_done_is_refused, Desk) {
    BOOST_CHECK_EQUAL(refused("weight::add_group", {}), "add weight group: weights are one mesh's. Name the item or select it alone");
    BOOST_CHECK_EQUAL(refused("weight::add_group", { { "item", "Ball" } }), "add weight group: there is no item called Ball");
    BOOST_CHECK_EQUAL(refused("weight::set", { { "item", "Cube" }, { "weight", 1 } }), "set weights: Cube has no weight group");
    BOOST_CHECK_EQUAL(refused("weight::copy", { { "item", "Cone" }, { "from", "Cube" } }), "copy weights: Cube has no weight groups");
    run("weight::add_group", { { "item", "Cube" }, { "name", "hip" } });
    run("weight::add_group", { { "item", "Cube" }, { "name", "hand" } });

    const std::string look = this->look();
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refused("weight::set", { { "item", "Cube" }, { "weight", 1 } }), "set weights: Cube has several weight groups. Name one");
    BOOST_CHECK_EQUAL(refused("weight::set", { { "item", "Cube" }, { "group", "hip" } }), "set weights: the argument weight is given");
    BOOST_CHECK_EQUAL(refused("weight::set", { { "item", "Cube" }, { "group", "tail" }, { "weight", 1 } }),
        "set weights: Cube has no weight group called tail");
    BOOST_CHECK_EQUAL(refused("weight::set", { { "item", "Cube" }, { "group", "hip" }, { "weight", 1 }, { "parts", { "Cone.v[0]" } } }),
        "set weights: Cone.v[0] is not a part of Cube");
    BOOST_CHECK_EQUAL(refused("weight::set", { { "group", "hip" }, { "weight", 1 }, { "parts", { "Cube.v[8]" } } }),
        "set weights: Cube has no part 8 of the kind Cube.v[8] names");
    BOOST_CHECK_EQUAL(refused("weight::set", { { "item", "Cube" }, { "group", "hip" }, { "weight", 1 }, { "parts", boost::json::array() } }),
        "set weights: no parts are given");
    BOOST_CHECK_EQUAL(refused("weight::limit", { { "item", "Cube" }, { "count", 0 } }), "limit weights: a count of at least 1 is given");
    BOOST_CHECK_EQUAL(refused("weight::reorder_group", { { "item", "Cube" }, { "group", "hip" } }),
        "reorder weight group: a place is given, from 0 for the first");
    BOOST_CHECK_EQUAL(refused("weight::mirror", { { "item", "Cube" }, { "from", "hip" }, { "axis", "w" } }),
        "mirror weights: w is not an axis, which is x, y or z");
    BOOST_CHECK(refused("weight::mirror", { { "item", "Cube" }, { "from", "hip" } }).starts_with("mirror weights: a group to mirror into is given"));
    BOOST_CHECK_EQUAL(refused("weight::copy", { { "item", "Cone" }, { "from", "Ball" } }), "copy weights: there is no mesh called Ball");
    BOOST_CHECK_EQUAL(refused("select::weight_group", { { "item", "Cube" }, { "group", "tail" } }),
        "select weight group: Cube has no weight group called tail");
    // no point has a weight yet, so there is nothing to change
    run("weight::normalize", { { "item", "Cube" } });
    BOOST_CHECK_EQUAL(this->look(), look);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
