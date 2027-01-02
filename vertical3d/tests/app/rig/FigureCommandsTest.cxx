/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/project/FileChoice.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/FigureCommands.h>
#include <vertical3d/src/app/rig/FigureSkinCommands.h>
#include <vertical3d/src/app/rig/JointCommands.h>
#include <vertical3d/src/app/rig/MeshCommands.h>
#include <vertical3d/src/app/rig/OutlineCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/Command.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Blend.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/LinkedMesh.h>
#include <vertical3d/src/scene/item/flat/Mesh.h>
#include <vertical3d/src/scene/item/flat/outline/Clipping.h>
#include <vertical3d/src/scene/item/flat/outline/Path.h>
#include <vertical3d/src/scene/item/flat/outline/Point.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/flat/Setup.h>
#include <vertical3d/src/scene/item/flat/Slot.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/tests/support/Dialogs.h>
#include <vertical3d/tests/support/Look.h>
#include <vertical3d/tests/support/Pictures.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::app::Ran;
using v3d::editor::test::look;
namespace flat = v3d::editor::scene::item::flat;

/**
 * The figure and joint commands, in a table and bound into a runtime, over an empty document. Its
 * project is a directory of the temporary directory that is removed before and after the case, and
 * has three images in it.
 **/
struct Desk {
    Desk() :
        project(boost::filesystem::temp_directory_path() / "v3d_figure_commands"),
        table(&commands, []() {}),
        scripting(&table),
        choice({ .reporter = reporter, .dialog = dialog, .prompt = prompt }),
        joints({ .reporter = reporter, .document = document }),
        figures({ .reporter = reporter, .document = document, .slots = slots, .choice = choice }),
        meshes({ .reporter = reporter, .document = document, .tools = tools }),
        outlines({ .reporter = reporter, .document = document, .slots = slots }),
        skins({ .reporter = reporter, .document = document, .slots = slots }) {
        boost::filesystem::remove_all(project);
        v3d::editor::test::picture(project / "torso.png", glm::uvec2(100U, 200U));
        v3d::editor::test::picture(project / "arm.png", glm::uvec2(50U, 25U));
        v3d::editor::test::picture(project / "hand.png", glm::uvec2(20U, 20U));
        joints.registerCommands(&table);
        figures.registerCommands(&table);
        meshes.registerCommands(&table);
        outlines.registerCommands(&table);
        skins.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        dialog = dialogs.dialog;
        prompt = boost::make_shared<v3d::ui::shell::Prompt>(nullptr);
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, project);
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    void run(const std::string& name, const boost::json::object& given = {}) {
        const Ran ran = table.run(name, given);
        BOOST_REQUIRE_MESSAGE(ran.has_value(), name << " " << (ran ? std::string() : ran.error().reason));
    }

    std::string refused(const std::string& name, const boost::json::object& given = {}) {
        const std::string before = look(*document->scene());
        const Ran ran = table.run(name, given);
        BOOST_CHECK_EQUAL(look(*document->scene()), before);
        return ran ? std::string() : ran.error().reason;
    }

    /**
     * What the figure called Figure holds.
     **/
    const flat::Setup& held() const {
        const boost::shared_ptr<flat::Figure> figure = v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Figure"));
        BOOST_REQUIRE(figure);
        return figure->setup();
    }

    /**
     * The command names of the history, the latest first.
     **/
    std::vector<std::string> history() const {
        std::vector<std::string> names;
        while (document->history()->undoDepth() > 0) {
            names.push_back(document->history()->undo()->name());
        }
        while (document->history()->redo()) {
        }
        return names;
    }

    boost::filesystem::path project;
    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    v3d::editor::test::Dialogs dialogs;
    boost::shared_ptr<v3d::ui::shell::FileDialog> dialog;
    boost::shared_ptr<v3d::ui::shell::Prompt> prompt;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::app::Tools tools;
    const boost::shared_ptr<v3d::editor::selection::ChosenSlots>& slots = tools.slots;
    v3d::editor::app::project::FileChoice choice;
    v3d::editor::app::rig::JointCommands joints;
    v3d::editor::app::rig::FigureCommands figures;
    v3d::editor::app::rig::MeshCommands meshes;
    v3d::editor::app::rig::OutlineCommands outlines;
    v3d::editor::app::rig::FigureSkinCommands skins;
};

BOOST_AUTO_TEST_SUITE(figure_commands_test)

/**
 * A script builds a figure of two joints and three images, and changes its slots and regions. Each
 * command is one entry of the history. An undo of each gives the scene from before it, and a redo
 * the scene from after it.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_builds_a_figure, Desk) {
    using boost::json::array;
    using boost::json::object;
    const std::vector<std::pair<std::string, object>> steps{
        { "create::figure", { { "name", "Figure" } } },
        { "create::joint_2d", { { "parent", "root" } } },
        { "figure::add_images", { { "files", array{ "torso.png" } }, { "joint", "Figure" } } },
        { "figure::add_images", { { "files", array{ "hand.png", "arm.png" } }, { "joint", "Joint" } } },
        { "slot::reorder", { { "slot", "hand" }, { "place", 2 } } },
        { "slot::move", { { "slot", "arm" }, { "joint", "root" }, { "keep_place", true } } },
        { "slot::rename", { { "slot", "arm" }, { "name", "upper" } } },
        { "slot::color", { { "slot", "upper" }, { "color", array{ 1, 0.5, 0.25 } } } },
        { "slot::dark_color", { { "slot", "upper" }, { "color", array{ 0.5, 0, 0 } } } },
        { "slot::blend", { { "slot", "upper" }, { "blend", "additive" } } },
        { "region::place", { { "slot", "upper" }, { "translation", array{ 1, 2 } }, { "rotation", 30 } } },
        { "region::color", { { "slot", "upper" }, { "color", array{ 1, 1, 1, 0.5 } } } },
        { "region::images", { { "slot", "upper" }, { "files", array{ "hand.png", "torso.png" } }, { "shown", 1 }, { "resize", true } } },
        { "figure::pixels_per_unit", { { "image", "hand" }, { "pixels", 50 } } },
        { "figure::pixels_per_unit", { { "figure", "Figure" }, { "pixels", 200 } } },
        { "figure::lit", { { "figure", "Figure" }, { "lit", true } } },
        { "region::add", { { "slot", "torso" }, { "files", array{ "arm.png" } }, { "name", "back" } } },
        { "region::rename", { { "slot", "torso" }, { "region", "back" }, { "name", "rear" } } },
        { "slot::show", { { "slot", "torso" }, { "region", "rear" } } },
        { "region::remove", { { "slot", "torso" } } },
        { "slot::add", { { "joint", "Joint" }, { "name", "spare" } } },
        { "slot::duplicate", { { "slot", "upper" }, { "name", "lower" } } },
        { "slot::remove", { { "slot", "spare" } } } };
    std::vector<std::string> looks{ look(*document->scene()) };
    for (const auto& [name, given] : steps) {
        BOOST_TEST_CONTEXT(name) {
            run(name, given);
            const std::string after = look(*document->scene());
            BOOST_CHECK(after != looks.back());
            std::ignore = document->undo();
            BOOST_CHECK_EQUAL(look(*document->scene()), looks.back());
            std::ignore = document->redo();
            BOOST_CHECK_EQUAL(look(*document->scene()), after);
            looks.push_back(after);
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), looks.size() - 1);
        }
    }
    BOOST_REQUIRE_EQUAL(held().slots.size(), 4U);
    BOOST_CHECK_EQUAL(held().slots[0].name, "torso");
    BOOST_CHECK(held().slots[0].shows.empty());
    BOOST_CHECK_EQUAL(held().slots[1].name, "upper");
    BOOST_CHECK(held().slots[1].colour == glm::vec4(1.0F, 0.5F, 0.25F, 1.0F));
    BOOST_CHECK(held().slots[1].dark == glm::vec3(0.5F, 0.0F, 0.0F));
    BOOST_CHECK(held().slots[1].blend == flat::Blend::Additive);
    BOOST_CHECK_EQUAL(held().slots[2].name, "lower");
    BOOST_CHECK_EQUAL(held().slots[3].name, "hand");
    BOOST_CHECK_EQUAL(document->scene()->images().size(), 3U);

    // all the way back and forth again
    for (std::size_t index = looks.size() - 1; index-- > 0;) {
        std::ignore = document->undo();
        BOOST_CHECK_EQUAL(look(*document->scene()), looks[index]);
    }
    for (std::size_t index = 1; index < looks.size(); index++) {
        std::ignore = document->redo();
        BOOST_CHECK_EQUAL(look(*document->scene()), looks[index]);
    }
}

/**
 * Left without a state, the command turns the switch of the figure the selection is in over. Given
 * the state a figure has already, it changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_figure_takes_the_scenes_light_or_not, Desk) {
    run("create::figure", { { "name", "Figure" } });
    const auto figure = v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Figure"));
    BOOST_REQUIRE(figure);
    const std::size_t depth = document->history()->undoDepth();
    run("figure::lit");
    BOOST_CHECK(figure->lit());
    run("figure::lit", { { "lit", true } });
    BOOST_CHECK(figure->lit());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    run("figure::lit");
    BOOST_CHECK(!figure->lit());
    std::ignore = document->undo();
    BOOST_CHECK(figure->lit());
}

/**
 * A script makes a figure from the layers of a PSD, which is one entry of the history.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_makes_a_figure_from_a_psd, Desk) {
    boost::filesystem::copy_file(boost::filesystem::path(V3D_PAINTED_DATA) / "painted.psd", project / "cat.psd");
    BOOST_CHECK_EQUAL(refused("create::figure_from_psd"), "figure from psd: a file is given");
    scripting.line(R"(create.figure_from_psd({ file: "cat.psd", name: "Figure", pixels: 48 }))");
    BOOST_REQUIRE_EQUAL(held().slots.size(), 8U);
    BOOST_CHECK(std::get<flat::Region>(held().attachments.front().shape).size == glm::vec2(1.0F));
    const std::string made = look(*document->scene());
    BOOST_CHECK(history() == std::vector<std::string>{ "import cat.psd" });
    BOOST_CHECK_EQUAL(look(*document->scene()), made);
    std::ignore = document->undo();
    BOOST_CHECK(!document->scene()->named("Figure"));
    // the console names what the figure does not show
    boost::filesystem::copy_file(boost::filesystem::path(V3D_PAINTED_DATA) / "figure.psd", project / "dog.psd");
    run("create::figure_from_psd", { { "file", "dog.psd" } });
    const auto& entries = reporter.journal->entries();
    BOOST_CHECK(std::ranges::any_of(entries, [](const v3d::editor::script::Journal::Entry& entry) {
        return entry.kind == v3d::editor::script::Journal::Kind::Said && entry.text.starts_with("the layer Curves, with an adjustment layer,");
    }));
    // the file's name is the figure's when none is given
    run("create::figure_from_psd", { { "file", "cat.psd" } });
    BOOST_CHECK(document->scene()->named("cat"));
}

/**
 * A script makes a region a mesh, binds it, weighs its points and links others to it. Each command
 * is one entry of the history, which an undo and a redo go over.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_bends_a_mesh, Desk) {
    using boost::json::array;
    using boost::json::object;
    run("create::figure", { { "name", "Figure" } });
    run("create::joint_2d", { { "parent", "root" } });
    run("figure::add_images", { { "files", array{ "arm.png", "hand.png" } }, { "joint", "Figure" } });
    const std::vector<std::pair<std::string, object>> steps{
        { "region::mesh", { { "slot", "arm" }, { "points", array{ array{ 0, 0 }, array{ 1, 0 }, array{ 1, 1 }, array{ 0, 1 } } },
            { "uvs", array{ array{ 0, 0 }, array{ 1, 0 }, array{ 1, 1 }, array{ 0, 1 } } }, { "triangles", array{ 0, 1, 2, 0, 2, 3 } } } },
        { "region::link", { { "slot", "arm" }, { "name", "glove" }, { "files", array{ "torso.png" } } } },
        { "region::link", { { "slot", "arm" }, { "to", "hand" } } },
        { "region::bind", { { "slot", "arm" }, { "joints", array{ "root", "Joint" } } } },
        { "region::weigh", { { "slot", "arm" }, { "points", array{ 1, 2 } }, { "joint", "Joint" }, { "weight", 0.25 } } },
        { "region::mesh", { { "slot", "hand" } } },
        { "region::source", { { "slot", "arm" }, { "region", "glove" }, { "source_slot", "hand" }, { "source", "hand" } } },
        { "region::unbind", { { "slot", "arm" } } } };
    std::vector<std::string> looks{ look(*document->scene()) };
    for (const auto& [name, given] : steps) {
        BOOST_TEST_CONTEXT(name) {
            run(name, given);
            const std::string after = look(*document->scene());
            BOOST_CHECK(after != looks.back());
            std::ignore = document->undo();
            BOOST_CHECK_EQUAL(look(*document->scene()), looks.back());
            std::ignore = document->redo();
            BOOST_CHECK_EQUAL(look(*document->scene()), after);
            looks.push_back(after);
        }
    }
    BOOST_CHECK_EQUAL(held().attachments.size(), 4U);
    BOOST_CHECK_EQUAL(std::get<flat::LinkedMesh>(held().attachments[2].shape).source, held().attachments[1].id);
    BOOST_CHECK_EQUAL(document->scene()->images().size(), 3U);

    BOOST_CHECK_EQUAL(refused("region::weigh", { { "slot", "arm" } }), "region weights: points and a weight are given");
    BOOST_CHECK_EQUAL(refused("region::mesh", { { "slot", "arm" }, { "triangles", array{ -1, 0, 1 } } }), "make mesh: the first point of a mesh is point 0");
    BOOST_CHECK_EQUAL(refused("region::source", { { "slot", "arm" }, { "region", "glove" } }), "mesh source: a source is given, by the name of a mesh");
    BOOST_CHECK_EQUAL(refused("region::bind", { { "slot", "arm" }, { "joints", array{ "Nobody" } } }), "bind region: there is no 2D joint called Nobody");
    BOOST_CHECK_EQUAL(refused("region::link", { { "slot", "arm" }, { "to", "leg" } }), "link mesh: Figure has no slot called leg");
}

/**
 * A script gives a figure two skins that share a mesh, and a joint that one of them owns. Each
 * command is one entry of the history, which an undo and a redo go over.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_dresses_a_figure, Desk) {
    using boost::json::array;
    using boost::json::object;
    run("create::figure", { { "name", "Figure" } });
    run("create::joint_2d", { { "parent", "root" } });
    run("figure::add_images", { { "files", array{ "arm.png", "torso.png" } }, { "joint", "Figure" } });
    const std::vector<std::pair<std::string, object>> steps{
        { "skin::add", { { "name", "red" } } },
        { "region::mesh", { { "slot", "arm" } } },
        { "region::link", { { "slot", "arm" }, { "to_skin", "red" }, { "files", array{ "hand.png" } } } },
        { "region::add", { { "slot", "torso" }, { "files", array{ "hand.png" } }, { "name", "torso" }, { "skin", "red" } } },
        { "slot::add_point", { { "slot", "torso" }, { "name", "hook" }, { "skin", "red" } } },
        { "skin::own", { { "skin", "red" }, { "joints", array{ "Joint" } } } },
        { "skin::duplicate", { { "skin", "red" }, { "name", "blue" } } },
        { "skin::rename", { { "skin", "blue" }, { "name", "green" } } },
        { "skin::reorder", { { "skin", "green" }, { "place", 1 } } },
        { "skin::wear", { { "skin", "red" } } },
        { "region::color", { { "slot", "torso" }, { "color", array{ 0.5, 0, 0 } } } },
        { "region::color", { { "slot", "torso" }, { "skin", "default" }, { "color", array{ 0, 1, 0 } } } },
        { "skin::take", { { "slot", "torso" }, { "region", "hook" } } },
        { "skin::put", { { "slot", "torso" }, { "region", "hook" }, { "into", "red" } } },
        { "region::images", { { "slot", "torso" }, { "skin", "default" }, { "resize", true } } },
        { "skin::disown", { { "joints", array{ "Joint" } } } },
        { "skin::wear", {} },
        { "skin::remove", { { "skin", "red" } } } };
    // the image of the default skin's torso has another size by the time it is read again
    v3d::editor::test::picture(project / "torso.png", glm::uvec2(300U, 400U));
    std::vector<std::string> looks{ look(*document->scene()) };
    for (const auto& [name, given] : steps) {
        BOOST_TEST_CONTEXT(name) {
            run(name, given);
            const std::string after = look(*document->scene());
            BOOST_CHECK(after != looks.back());
            std::ignore = document->undo();
            BOOST_CHECK_EQUAL(look(*document->scene()), looks.back());
            std::ignore = document->redo();
            BOOST_CHECK_EQUAL(look(*document->scene()), after);
            looks.push_back(after);
        }
    }
    BOOST_REQUIRE_EQUAL(held().skins.size(), 2U);
    BOOST_CHECK_EQUAL(held().skins[1].name, "green");
    BOOST_CHECK_EQUAL(held().skins[1].attachments.size(), 3U);
    BOOST_CHECK_EQUAL(held().skins[1].joints.size(), 1U);
    BOOST_CHECK(std::get<flat::Region>(held().attachments[1].shape).size == glm::vec2(3.0F, 4.0F));

    BOOST_CHECK_EQUAL(refused("skin::reorder", { { "skin", "green" } }), "reorder skin: a place is given, from 1 for the first after the default skin");
    BOOST_CHECK_EQUAL(refused("skin::wear", { { "skin", "red" } }), "wear skin: Figure has no skin called red");
    BOOST_CHECK_EQUAL(refused("skin::own", { { "skin", "green" }, { "joints", array{ "Figure" } } }), "own joints: Figure is not a 2D joint");
    // a joint a skin owns stays in its figure, though no slot is on it
    BOOST_CHECK_EQUAL(document->reparent(document->scene()->named("Joint"), nullptr).error().reason,
        "parent: Joint cannot leave its figure, since the skin green uses it or a joint beneath it");
    BOOST_CHECK_EQUAL(document->group({ document->scene()->named("Joint") }).error().reason,
        "group: Joint cannot leave its figure, since the skin green uses it or a joint beneath it");
}

/**
 * A script adds a clip, a bounding box, a point and a path, changes and binds them, and clips from
 * one slot to another. Each command is one entry of the history, which an undo and a redo go over.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_outlines_a_slot, Desk) {
    using boost::json::array;
    using boost::json::object;
    run("create::figure", { { "name", "Figure" } });
    run("create::joint_2d", { { "parent", "root" } });
    run("figure::add_images", { { "files", array{ "arm.png" } }, { "joint", "Figure" } });
    run("slot::add", { { "joint", "root" }, { "name", "guide" } });
    const array square{ array{ 0, 0 }, array{ 1, 0 }, array{ 1, 1 }, array{ 0, 1 } };
    const std::vector<std::pair<std::string, object>> steps{
        { "slot::add_clip", { { "slot", "guide" }, { "points", square }, { "end", "arm" }, { "outside", true }, { "name", "mask" } } },
        { "slot::add_box", { { "slot", "guide" }, { "points", square } } },
        { "slot::add_point", { { "slot", "guide" }, { "translation", array{ 1, 2 } }, { "rotation", 30 }, { "name", "muzzle" } } },
        { "slot::add_path", { { "slot", "guide" }, { "points", square }, { "closed", true }, { "constant_speed", false }, { "name", "track" } } },
        { "region::clip", { { "slot", "guide" }, { "region", "mask" }, { "end", "" } } },
        { "region::draw", { { "slot", "guide" }, { "region", "bounding box" }, { "points", array{ array{ 0, 0 }, array{ 2, 0 }, array{ 1, 1 } } } } },
        { "region::draw", { { "slot", "guide" }, { "region", "track" }, { "points", array{ array{ 0, 0 }, array{ 2, 0 } } },
            { "handles", array{ array{ -1, 0 }, array{ 1, 0 }, array{ 1, 0 }, array{ 3, 0 } } } } },
        { "region::path", { { "slot", "guide" }, { "region", "track" }, { "closed", false }, { "constant_speed", true } } },
        { "region::place", { { "slot", "guide" }, { "region", "muzzle" }, { "rotation", 45 } } },
        { "region::bind", { { "slot", "guide" }, { "region", "mask" }, { "joints", array{ "root", "Joint" } } } } };
    std::vector<std::string> looks{ look(*document->scene()) };
    for (const auto& [name, given] : steps) {
        BOOST_TEST_CONTEXT(name) {
            run(name, given);
            const std::string after = look(*document->scene());
            BOOST_CHECK(after != looks.back());
            std::ignore = document->undo();
            BOOST_CHECK_EQUAL(look(*document->scene()), looks.back());
            std::ignore = document->redo();
            BOOST_CHECK_EQUAL(look(*document->scene()), after);
            looks.push_back(after);
        }
    }
    BOOST_REQUIRE_EQUAL(held().attachments.size(), 5U);
    BOOST_CHECK_EQUAL(held().slots.back().shows, "mask");
    const auto& clip = std::get<flat::outline::Clipping>(held().attachments[1].shape);
    BOOST_CHECK(clip.outside);
    BOOST_CHECK_EQUAL(clip.end, 0);
    BOOST_CHECK_EQUAL(clip.binds.size(), 2U);
    BOOST_CHECK_EQUAL(std::get<flat::outline::Point>(held().attachments[3].shape).rotation, 45.0F);
    BOOST_CHECK(!std::get<flat::outline::Path>(held().attachments[4].shape).curve.closed);

    const object mask{ { "slot", "guide" }, { "region", "mask" } };
    BOOST_CHECK_EQUAL(refused("region::clip", mask), "end clip: give the slot it ends at, or whether it shows what is outside it");
    BOOST_CHECK_EQUAL(refused("region::path", mask), "change path: give whether it is closed, or whether its speed is constant");
    BOOST_CHECK_EQUAL(refused("slot::add_box", { { "slot", "leg" }, { "points", square } }), "add bounding box: Figure has no slot called leg");
}

/**
 * The menu acts on the slot of the joint that a click on its part selects, and does what a script
 * does that names it.
 **/
BOOST_AUTO_TEST_CASE(the_menu_makes_and_binds_a_mesh_as_a_script_does) {
    std::vector<std::string> looks;
    std::vector<std::vector<std::string>> histories;
    for (const bool menu : { false, true }) {
        Desk desk;
        desk.run("create::figure", { { "name", "Figure" } });
        desk.run("create::joint_2d", { { "parent", "root" } });
        desk.run("figure::add_images", { { "files", boost::json::array{ "torso.png" } }, { "joint", "Figure" } });
        desk.run("figure::add_images", { { "files", boost::json::array{ "arm.png" } }, { "joint", "Joint" } });
        desk.document->scene()->deselect();
        desk.document->scene()->named("Joint")->selected(true);
        for (const char* const name : { "region::mesh", "region::bind", "region::unbind", "region::bind" }) {
            if (menu) {
                desk.commands.invoke(v3d::event::Event(name));
            } else {
                desk.run(name, { { "figure", "Figure" }, { "slot", "arm" }, { "region", "arm" } });
            }
        }
        BOOST_CHECK_EQUAL(std::get<flat::Mesh>(desk.held().attachments[1].shape).binds.size(), 2U);
        looks.push_back(look(*desk.document->scene()));
        histories.push_back(desk.history());
    }
    BOOST_CHECK_EQUAL(looks[0], looks[1]);
    BOOST_CHECK(histories[0] == histories[1]);
    BOOST_CHECK_EQUAL(histories[0].size(), 8U);
}

/**
 * The menu asks for the files and adds them by name order, whatever order the platform gives, with
 * the command a script adds them with, so the scene and the history are the same.
 **/
BOOST_AUTO_TEST_CASE(the_menu_adds_images_as_a_script_does) {
    std::string scripted;
    std::vector<std::string> history;
    {
        Desk desk;
        desk.run("create::figure");
        desk.run("figure::add_images", { { "files", boost::json::array{ "arm.png", "hand.png", "torso.png" } } });
        scripted = look(*desk.document->scene());
        history = desk.history();
    }
    Desk desk;
    desk.commands.invoke(v3d::event::Event("create::figure"));
    desk.commands.invoke(v3d::event::Event("create::figure_images"));
    BOOST_REQUIRE_EQUAL(desk.dialogs.asked.size(), 1U);
    BOOST_CHECK(desk.dialogs.asked.back().location == desk.project);
    BOOST_REQUIRE_EQUAL(desk.dialogs.asked.back().filters.size(), 1U);
    // the choice of a joint is kept while the dialog is up
    desk.document->scene()->deselect();
    desk.dialogs.answerSeveral(std::optional(std::vector<boost::filesystem::path>{ desk.project / "torso.png", desk.project / "arm.png", desk.project / "hand.png" }));
    BOOST_CHECK_EQUAL(look(*desk.document->scene()), scripted);
    BOOST_CHECK(desk.history() == history);
    BOOST_CHECK_EQUAL(history.size(), 2U);
}

/**
 * The menu asks for a painted file, and makes a figure of it with the command a script does. A
 * cancel makes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(the_menu_makes_a_figure_from_a_painted_file, Desk) {
    const boost::filesystem::path file = boost::filesystem::path(V3D_PAINTED_DATA) / "painted.psd";
    commands.invoke(v3d::event::Event("create::painted_figure"));
    BOOST_REQUIRE_EQUAL(dialogs.asked.size(), 1U);
    BOOST_CHECK(dialogs.asked.back().location == project);
    BOOST_REQUIRE_EQUAL(dialogs.asked.back().filters.size(), 1U);
    BOOST_TEST(dialogs.asked.back().filters.front().extensions == (std::vector<std::string>{ ".psd", ".psb" }), boost::test_tools::per_element());
    dialogs.answer(std::optional<boost::filesystem::path>());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);
    commands.invoke(v3d::event::Event("create::painted_figure"));
    dialogs.answer(std::optional(file));
    const std::string made = look(*document->scene());
    BOOST_CHECK(document->scene()->named("painted"));
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);
    std::ignore = document->undo();
    Desk other;
    other.run("create::figure_from_psd", { { "file", file.generic_string() } });
    BOOST_CHECK_EQUAL(look(*other.document->scene()), made);
}

/**
 * The menu is refused before it asks for files when no joint is selected. A cancel adds nothing.
 **/
BOOST_FIXTURE_TEST_CASE(the_menu_asks_only_for_a_joint, Desk) {
    commands.invoke(v3d::event::Event("create::figure_images"));
    BOOST_CHECK(dialogs.asked.empty());
    BOOST_REQUIRE(!reporter.journal->entries().empty());
    BOOST_CHECK_EQUAL(reporter.journal->entries().back().text, "add images: name one joint of a figure, or select it alone");
    run("create::figure");
    commands.invoke(v3d::event::Event("create::figure_images"));
    dialogs.answerSeveral(std::optional<std::vector<boost::filesystem::path>>());
    BOOST_CHECK(held().slots.empty());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 1U);
}

/**
 * The button of the properties editor asks for the images of the region it shows, and gives it them
 * with the command a script does. It is refused before it asks when there is no such region.
 **/
BOOST_FIXTURE_TEST_CASE(a_region_is_given_images_that_are_asked_for, Desk) {
    run("create::figure", { { "name", "Figure" } });
    commands.invoke(v3d::event::Event("region::choose_images"));
    BOOST_CHECK(dialogs.asked.empty());
    run("figure::add_images", { { "files", boost::json::array{ "torso.png" } }, { "joint", "Figure" } });
    commands.invoke(v3d::event::Event("region::choose_images"));
    BOOST_REQUIRE_EQUAL(dialogs.asked.size(), 1U);
    dialogs.answerSeveral(std::optional(std::vector<boost::filesystem::path>{ project / "torso.png", project / "arm.png" }));
    BOOST_CHECK_EQUAL(held().attachments.front().images().size(), 2U);
    BOOST_CHECK_EQUAL(document->history()->undo()->name(), "region images");
}

/**
 * The pixels to a unit of an image are set for every figure that shows it, and are above 0.
 **/
BOOST_FIXTURE_TEST_CASE(pixels_per_unit_are_refused, Desk) {
    run("create::figure", { { "name", "Figure" } });
    BOOST_CHECK_EQUAL(refused("figure::pixels_per_unit", { { "pixels", 50 } }), "pixels per unit: Figure shows no image");
    run("figure::add_images", { { "files", boost::json::array{ "torso.png" } }, { "joint", "Figure" } });
    BOOST_CHECK_EQUAL(refused("figure::pixels_per_unit", { { "image", "leg" }, { "pixels", 50 } }), "pixels per unit: Figure shows no image called leg");
    BOOST_CHECK_EQUAL(refused("figure::pixels_per_unit"), "pixels per unit: a number of pixels is given, above 0");
    BOOST_CHECK_EQUAL(refused("figure::pixels_per_unit", { { "pixels", 0 } }),
        "pixels per unit: torso cannot be used: its pixels to a unit are not above zero");
}

/**
 * A click on a part selects its joint, and the menu goes from there to the figure. A script names
 * the items. Neither adds to the history.
 **/
BOOST_FIXTURE_TEST_CASE(a_figure_is_selected_from_its_joint, Desk) {
    run("create::figure", { { "name", "Figure" } });
    run("create::joint_2d", { { "parent", "root" } });
    run("create::figure", { { "name", "Other" } });
    const std::size_t depth = document->history()->undoDepth();
    v3d::editor::scene::Scene& scene = *document->scene();
    scene.deselect();
    scene.named("Joint")->selected(true);
    commands.invoke(v3d::event::Event("select::figure"));
    BOOST_REQUIRE_EQUAL(scene.selection().size(), 1U);
    BOOST_CHECK_EQUAL(scene.selection().front()->name(), "Figure");

    run("select::figure", { { "items", boost::json::array{ "Joint", "Other" } } });
    BOOST_CHECK_EQUAL(scene.selection().size(), 2U);
    scene.deselect();
    BOOST_CHECK(!refused("select::figure").empty());
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
}

/**
 * A command left without a slot acts on the one chosen, and on the attachment chosen with it,
 * where the joint holds several. With two chosen it asks for a name.
 **/
BOOST_FIXTURE_TEST_CASE(a_command_acts_on_the_chosen_slot, Desk) {
    run("create::figure");
    run("figure::add_images", { { "files", boost::json::array{ "arm.png", "hand.png" } } });
    run("slot::add_point", { { "slot", "arm" }, { "name", "grip" } });
    const flat::Setup setup = held();
    v3d::editor::scene::Scene& scene = *document->scene();
    slots->click(&scene, { .slot = setup.slots[0].id, .attachment = setup.attachments.back().id }, false);
    run("region::rename", { { "name", "hold" } });
    BOOST_CHECK_EQUAL(held().attachments.back().name, "hold");
    run("region::color", { { "region", "arm" }, { "color", boost::json::array{ 1, 0, 0 } } });

    slots->click(&scene, { .slot = setup.slots[1].id }, true);
    BOOST_CHECK_EQUAL(refused("slot::remove"), "remove slot: Figure has several slots, so name one");
    slots->click(&scene, { .slot = setup.slots[1].id }, false);
    commands.invoke(v3d::event::Event("slot::remove"));
    BOOST_REQUIRE_EQUAL(held().slots.size(), 1U);
    BOOST_CHECK_EQUAL(held().slots[0].name, "arm");
}

/**
 * What a command cannot use is refused, saying why, and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_command_says_why_it_refuses, Desk) {
    BOOST_CHECK_EQUAL(refused("slot::remove"), "remove slot: name a figure, or select it or its joints alone");
    run("create::figure");
    BOOST_CHECK_EQUAL(refused("slot::remove"), "remove slot: Figure has no slot");
    BOOST_CHECK_EQUAL(refused("figure::add_images"), "add images: image files are given, and there were none");
    BOOST_CHECK_EQUAL(refused("figure::add_images", { { "files", boost::json::array() } }), "add images: image files are given, and there were none");
    BOOST_CHECK_EQUAL(refused("figure::add_images", { { "files", "arm.png" } }), "figure.add_images: files is a list of text");
    BOOST_CHECK_EQUAL(refused("slot::add", { { "joint", "Nobody" } }), "add slot: there is no item called Nobody");
    run("figure::add_images", { { "files", boost::json::array{ "arm.png", "hand.png" } } });
    BOOST_CHECK_EQUAL(refused("slot::remove"), "remove slot: Figure has several slots, so name one");
    BOOST_CHECK_EQUAL(refused("slot::remove", { { "slot", "leg" } }), "remove slot: Figure has no slot called leg");
    BOOST_CHECK_EQUAL(refused("slot::blend", { { "slot", "arm" }, { "blend", "burn" } }), "blend slot: burn is not one of normal, additive, multiply, screen");
    BOOST_CHECK_EQUAL(refused("slot::color", { { "slot", "arm" }, { "color", boost::json::array{ 1, 1 } } }),
        "color slot: a color of three numbers is given, or of four with its alpha");
    BOOST_CHECK_EQUAL(refused("slot::reorder", { { "slot", "arm" } }), "reorder slot: a place is given, from 0 for the back");
    BOOST_CHECK_EQUAL(refused("region::place", { { "slot", "arm" } }), "place region: give a translation, a rotation, a scale or a size");
    BOOST_CHECK_EQUAL(refused("region::images", { { "slot", "arm" } }), "region images: give the files, the place of the one shown, or resize");
    run("slot::show", { { "slot", "arm" } });
    // the slot shows nothing, and has one region
    run("region::color", { { "slot", "arm" }, { "color", boost::json::array{ 1, 0, 0 } } });
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
