/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/brep/weight/Edit.h>
#include <api/brep/weight/Groups.h>
#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/MeshCommands.h>
#include <vertical3d/src/app/rig/WeightCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/Components.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/tests/support/CutOut.h>

#include <cstddef>
#include <set>
#include <string>
#include <tuple>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
using v3d::editor::scene::item::Component;
using Points = std::vector<v3d::brep::Index>;

/**
 * The weight and the mesh commands, bound into a runtime, over a document of a cube and a figure.
 * The figure's two slots, sleeve and cuff, are on its root. The sleeve is a mesh of six points in
 * two squares, bound to the root and to the joint elbow in its middle. Nothing is selected.
 **/
struct Desk {
    Desk() :
        files("figure_weight_commands"),
        table(&commands, []() {}),
        scripting(&table),
        meshes({ .reporter = reporter, .document = document, .tools = tools }),
        weights({ .reporter = reporter, .tools = tools, .document = document }) {
        files.image("sleeve.png", v3d::editor::test::half(glm::u8vec4(255)));
        files.image("cuff.png", v3d::editor::test::half(glm::u8vec4(255)));
        meshes.registerCommands(&table);
        weights.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, files.project);
        std::ignore = tools.make(document, reporter.logger, [this](const std::string& reason) { std::ignore = reporter.refuse(reason); });
        BOOST_REQUIRE(document->createPrimitive(v3d::editor::document::Document::Primitive::Cube).has_value());
        BOOST_REQUIRE(document->createFigure("Figure").has_value());
        const auto root = v3d::editor::scene::item::as<flat::Joint>(document->scene()->named("root"));
        BOOST_REQUIRE(document->addImages(root, { "sleeve.png", "cuff.png" }).has_value());
        const boost::shared_ptr<flat::Joint> elbow = boost::make_shared<flat::Joint>();
        elbow->name("elbow");
        document->scene()->add(elbow);
        BOOST_REQUIRE(document->scene()->parent(elbow->id(), root->id()));
        root->length(1.0F);
        elbow->length(1.0F);
        elbow->pose({ .rest = { .translation = glm::vec2(1.0F, 0.0F) } });
        scripting.line("region.mesh({ figure: 'Figure', slot: 'sleeve', points: [[0, -0.2], [0, 0.2], [1, -0.2], [1, 0.2], [2, -0.2], [2, 0.2]],"
            " triangles: [0, 2, 3, 0, 3, 1, 2, 4, 5, 2, 5, 3] })");
        scripting.line("region.bind({ figure: 'Figure', slot: 'sleeve' })");
        document->scene()->deselect();
        BOOST_REQUIRE_EQUAL(mesh().binds.size(), 2U);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    const flat::Figure& figure() const {
        return *v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Figure"));
    }

    const flat::Mesh& mesh() const {
        return std::get<flat::Mesh>(figure().setup().attachments.front().shape);
    }

    float weight(v3d::brep::Index point, const std::string& group) const {
        const auto place = v3d::brep::weight::groupNamed(*mesh().geometry, group);
        BOOST_REQUIRE(place.has_value());
        return v3d::brep::weight::weightOf(*mesh().geometry, point, *place);
    }

    /** Why a command was refused, or nothing when it was not. **/
    std::string refused(const std::string& name, const boost::json::object& given) {
        const v3d::editor::app::Ran ran = table.run(name, given);
        return ran ? std::string() : ran.error().reason;
    }

    /** The line the journal lists for the last command. **/
    std::string line() const {
        const auto& entries = table.journal()->entries();
        return entries.at(entries.size() - 2).text;
    }

    std::string said() const {
        return table.journal()->entries().back().text;
    }

    /** Choose a slot as a click on it does. **/
    void choose(std::size_t slot) const {
        tools.slots->click(document->scene().get(), { .slot = figure().setup().slots[slot].id }, false);
    }

    v3d::editor::test::CutOut files;    /**< for its project's directory alone **/
    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::Tools tools;
    v3d::editor::app::rig::MeshCommands meshes;
    v3d::editor::app::rig::WeightCommands weights;
};

BOOST_AUTO_TEST_SUITE(figure_weight_commands_test)

/**
 * A script runs every weight command but the brush's on a figure's mesh. Each is one entry of the
 * history, whose undo puts back all the figure held.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_weighs_a_figures_mesh, Desk) {
    const std::string on = "({ figure: 'Figure', slot: 'sleeve', region: 'sleeve', ";
    const std::vector<std::string> lines{ "weight.add_group" + on + "name: 'cuff.L' })", "weight.set" + on + "points: [2, 3, 4], group: 'cuff.L', weight: 0.5 })",
        "weight.add" + on + "points: [4], group: 'cuff.L', amount: 0.25 })", "weight.scale" + on + "points: [2], group: 'cuff.L', factor: 0.5, normalize: false })",
        "weight.normalize" + on + "})", "weight.smooth" + on + "strength: 0.25 })", "weight.limit" + on + "count: 2 })", "weight.prune" + on + "below: 0.3 })",
        "weight.mirror" + on + "from: 'cuff.L', offset: 1 })", "weight.rename_group" + on + "group: 'elbow', name: 'bend' })",
        "weight.reorder_group" + on + "group: 'bend', place: 0 })", "weight.automatic" + on + "points: [2, 3], resolution: 16, falloff: 1 })",
        "weight.add_group({ item: 'Cube', name: 'ink' }); weight.set({ item: 'Cube', group: 'ink', weight: 1 })",
        "weight.copy" + on + "points: [5], from: 'Cube' })", "weight.remove_group" + on + "group: 'bend' })" };
    std::set<std::string> left;
    for (const auto& [name, parameters] : table.scripted()) {
        if (name.starts_with("weight::")) {
            left.insert(name.substr(8));
        }
    }
    for (const std::string& text : lines) {
        BOOST_TEST_CONTEXT(text) {
            left.erase(text.substr(7, text.find('(') - 7));
            const flat::Setup before = figure().setup();
            const std::size_t depth = document->history()->undoDepth();
            scripting.line(text);
            if (text.contains("Cube', name")) {
                continue;
            }
            BOOST_REQUIRE_MESSAGE(document->history()->undoDepth() == depth + 1, said());
            const flat::Setup after = figure().setup();
            BOOST_CHECK(after != before);
            std::ignore = document->undo();
            BOOST_CHECK(figure().setup() == before);
            std::ignore = document->redo();
            BOOST_CHECK(figure().setup() == after);
        }
    }
    BOOST_TEST(left.empty());
    BOOST_CHECK_EQUAL(mesh().binds.size(), 1U);
    BOOST_CHECK_CLOSE(weight(5, "ink"), 1.0F, 0.01F);

    // the other way, from the figure's only mesh in a slot that is named
    BOOST_CHECK_EQUAL(refused("weight::copy", { { "item", "Cube" }, { "from", "Figure" }, { "from_slot", "sleeve" } }), "");
    BOOST_CHECK(line().contains(R"(from: "Figure", from_slot: "sleeve", from_region: "sleeve")"));
    BOOST_CHECK_EQUAL(said(), "copied the weights of sleeve to the points of Cube");
}

/**
 * With nothing named, a command from the menu takes the mesh of the chosen slot, and the points of
 * it that are selected, or all of them. The journal lists what it took.
 **/
BOOST_FIXTURE_TEST_CASE(the_menu_weighs_the_chosen_slot, Desk) {
    choose(0);
    BOOST_REQUIRE_EQUAL(refused("weight::add_group", { { "name", "a" } }), "");
    for (const char* const name : { "b", "c" }) {
        BOOST_REQUIRE_EQUAL(refused("weight::add_group", { { "name", name } }), "");
    }
    for (const char* const name : { "a", "b", "c" }) {
        BOOST_REQUIRE_EQUAL(refused("weight::set", { { "group", name }, { "weight", 0.2 } }), "");
    }
    BOOST_REQUIRE_EQUAL(refused("weight::set", { { "group", "a" }, { "weight", 0.005 }, { "points", { 0 } } }), "");
    BOOST_CHECK_GT(weight(0, "a"), 0.0F);

    const std::string every = R"(({ figure: "Figure", slot: "sleeve", region: "sleeve", points: [0, 1, 2, 3, 4, 5])";
    BOOST_CHECK(commands.invoke(v3d::event::Event("weight::prune")));
    BOOST_CHECK_EQUAL(line(), "weight.prune" + every + ", below: 0.01 })");
    BOOST_CHECK_EQUAL(weight(0, "a"), 0.0F);
    BOOST_CHECK(commands.invoke(v3d::event::Event("weight::limit")));
    BOOST_CHECK_EQUAL(line(), "weight.limit" + every + ", count: 4 })");
    for (const char* const name : { "smooth", "normalize", "automatic" }) {
        BOOST_CHECK(commands.invoke(v3d::event::Event(std::string("weight::") + name)));
        BOOST_CHECK_MESSAGE(line().starts_with("weight." + std::string(name) + every), line());
    }

    document->scene()->components().replace(figure().id(), Component::Vertex, { 1, 4 });
    BOOST_CHECK(commands.invoke(v3d::event::Event("weight::smooth")));
    BOOST_CHECK(line().contains("points: [1, 4]"));
}

/**
 * One mesh is weighed at a time, so with an item and a slot both selected one has to be named.
 **/
BOOST_FIXTURE_TEST_CASE(an_item_and_a_slot_are_told_apart, Desk) {
    choose(0);
    document->scene()->named("Cube")->selected(true);
    const flat::Setup before = figure().setup();
    BOOST_CHECK_EQUAL(refused("weight::add_group", {}),
        "add weight group: the mesh Cube and a slot of a figure are both selected. Name the item or the figure");
    BOOST_CHECK_EQUAL(refused("weight::add_group", { { "item", "Cube" }, { "slot", "sleeve" } }),
        "add weight group: a mesh item is named, and so is a mesh of a figure. Name one");
    BOOST_CHECK(figure().setup() == before);
    BOOST_CHECK_EQUAL(refused("weight::add_group", { { "item", "Cube" } }), "");
    BOOST_CHECK_EQUAL(refused("weight::add_group", { { "figure", "Figure" } }), "");
    BOOST_CHECK_EQUAL(mesh().geometry->groups().size(), 3U);
    // a joint that is only selected chooses no slot
    document->scene()->deselect();
    tools.slots->clear();
    document->scene()->named("elbow")->selected(true);
    document->scene()->named("Cube")->selected(true);
    BOOST_CHECK_EQUAL(refused("weight::add_group", {}), "");
    BOOST_CHECK(line().contains("item: \"Cube\""));
}

/**
 * The points of a figure's mesh in a group are selected by the figure's numbers, with the slot
 * chosen, and those no joint's group has too. What is selected is what a change then acts on.
 **/
BOOST_FIXTURE_TEST_CASE(points_of_a_figures_mesh_are_selected_by_group, Desk) {
    BOOST_REQUIRE_EQUAL(refused("region::mesh", { { "figure", "Figure" }, { "slot", "cuff" } }), "");
    document->scene()->named("Cube")->selected(true);
    const std::size_t depth = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(refused("select::unweighted", { { "figure", "Figure" }, { "slot", "cuff" } }), "");
    BOOST_CHECK_EQUAL(said(), "selected 4 points of cuff in no weight group that follows a joint");
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Vertex);
    BOOST_CHECK(!document->scene()->named("Cube")->selected());
    // the cuff's points come after the six of the sleeve
    BOOST_CHECK((document->scene()->components().of(figure().id(), Component::Vertex) == Points{ 6, 7, 8, 9 }));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);

    BOOST_REQUIRE_EQUAL(refused("weight::add_group", { { "name", "trim" } }), "");
    BOOST_CHECK(line().contains(R"(slot: "cuff")"));
    BOOST_REQUIRE_EQUAL(refused("weight::set", { { "points", { 1, 3 } }, { "weight", 1 } }), "");
    BOOST_CHECK_EQUAL(refused("select::weight_group", {}), "");
    BOOST_CHECK((document->scene()->components().of(figure().id(), Component::Vertex) == Points{ 7, 9 }));
    BOOST_CHECK_EQUAL(refused("weight::set", { { "weight", 0.5 }, { "normalize", false } }), "");
    BOOST_CHECK(line().contains("points: [1, 3]"));
}

/**
 * A script welds a mesh to another by name. From the menu, the first of two chosen slots is welded
 * to the second, and unwelded from it whichever was chosen first.
 **/
BOOST_FIXTURE_TEST_CASE(a_mesh_is_welded_to_another, Desk) {
    scripting.line("region.mesh({ figure: 'Figure', slot: 'cuff', points: [[2, -0.2], [2, 0.2], [3, -0.2], [3, 0.2]], triangles: [0, 2, 3, 0, 3, 1] })");
    scripting.line("region.bind({ figure: 'Figure', slot: 'cuff', joints: ['elbow'] })");
    const auto cuff = [this]() -> const flat::Mesh& { return std::get<flat::Mesh>(figure().setup().attachments[1].shape); };
    const flat::Setup before = figure().setup();
    scripting.line("region.weld({ figure: 'Figure', slot: 'cuff', source_slot: 'sleeve', source: 'sleeve', distance: 0.5 })");
    BOOST_REQUIRE_MESSAGE(cuff().welds.size() == 1, said());
    BOOST_CHECK_EQUAL(cuff().welds.front().distance, 0.5F);
    BOOST_CHECK(said().starts_with("welded cuff to sleeve of the slot sleeve"));
    std::ignore = document->undo();
    BOOST_CHECK(figure().setup() == before);

    BOOST_CHECK(refused("region::weld", { { "figure", "Figure" }, { "slot", "cuff" } }).starts_with("weld: a source is given"));
    const auto both = [this](std::size_t first, std::size_t second) {
        choose(first);
        tools.slots->click(document->scene().get(), { .slot = figure().setup().slots[second].id }, true);
    };
    both(1, 0);
    BOOST_CHECK(commands.invoke(v3d::event::Event("region::weld")));
    const std::string named = R"(({ figure: "Figure", slot: "cuff", region: "cuff", source_slot: "sleeve", source: "sleeve" }))";
    BOOST_CHECK_EQUAL(line(), "region.weld" + named);
    BOOST_REQUIRE_EQUAL(cuff().welds.size(), 1U);
    for (const std::size_t first : { 0U, 1U }) {
        both(first, 1 - first);
        BOOST_CHECK(commands.invoke(v3d::event::Event("region::unweld")));
        BOOST_CHECK_EQUAL(line(), "region.unweld" + named);
        BOOST_CHECK(cuff().welds.empty());
        std::ignore = document->undo();
    }
    choose(1);
    BOOST_CHECK_EQUAL(refused("region::unweld", {}), "");
    BOOST_CHECK(cuff().welds.empty());
}

/**
 * A command that cannot weigh a figure's mesh says why, and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(what_a_figures_mesh_cannot_do_is_refused, Desk) {
    BOOST_REQUIRE_EQUAL(refused("region::link", { { "figure", "Figure" }, { "slot", "sleeve" }, { "region", "sleeve" }, { "to", "cuff" }, { "name", "coat" } }), "");
    const flat::Setup before = figure().setup();
    const auto on = [](const std::string& slot, const std::string& region) {
        return boost::json::object{ { "figure", "Figure" }, { "slot", slot }, { "region", region } };
    };
    const std::string linked = "coat is linked to sleeve of the slot sleeve, which is weighed instead";
    BOOST_CHECK_EQUAL(refused("weight::smooth", on("cuff", "coat")), "smooth weights: " + linked);
    BOOST_CHECK_EQUAL(refused("select::unweighted", on("cuff", "coat")), "select unweighted points: " + linked);
    BOOST_CHECK_EQUAL(refused("weight::smooth", on("cuff", "cuff")), "smooth weights: cuff is a region and not a mesh");
    boost::json::object given = on("sleeve", "sleeve");
    given["deformer"] = "Skin";
    BOOST_CHECK_EQUAL(refused("weight::automatic", given), "weigh by joints: sleeve is a mesh of a figure, which has no deformer to name");
    given = on("sleeve", "sleeve");
    given["points"] = boost::json::array{ -1 };
    BOOST_CHECK_EQUAL(refused("weight::normalize", given), "normalize weights: the first point is point 0");
    given["points"] = boost::json::array();
    BOOST_CHECK_EQUAL(refused("weight::normalize", given), "normalize weights: no points are given");
    given["points"] = boost::json::array{ 6 };
    BOOST_CHECK(!refused("weight::normalize", given).empty());
    BOOST_CHECK_EQUAL(refused("weight::copy", { { "figure", "Figure" }, { "slot", "sleeve" }, { "from", "Cube" }, { "from_slot", "sleeve" } }),
        "copy weights: Cube is a mesh item, which has no slot");
    BOOST_CHECK_EQUAL(refused("weight::copy", { { "item", "Cube" }, { "from", "Figure" } }), "copy weights: Figure has several slots, so name one");
    BOOST_CHECK(figure().setup() == before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
