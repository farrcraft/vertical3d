/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/brep/BRep.h>
#include <api/brep/Index.h>
#include <api/engine/Settings.h>
#include <api/event/Commands.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/EditCommands.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/command/figure/Change.h>
#include <vertical3d/src/command/figure/Meshes.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/item/flat/Attachment.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>

#include <cstddef>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec3.hpp>

namespace {

/**
 * The edit commands over a document that holds a puppet, whose torso is a mesh of a unit square
 * with a point in its middle.
 **/
struct Desk {
    Desk() :
        table(&commands, []() {}),
        logger(boost::make_shared<v3d::log::Logger>()),
        document(boost::make_shared<v3d::editor::document::Document>(logger, boost::filesystem::temp_directory_path() / "v3d_mesh_parts")),
        puppet(document->scene()) {
        reporter.logger = logger;
        reporter.journal = table.journal();
        tools.select = boost::make_shared<v3d::editor::tool::Select>(document->scene(), logger);
        tools.transform = boost::make_shared<v3d::editor::tool::Transform>(document->scene(), logger);
        v3d::editor::app::EditCommands({ .reporter = reporter, .places = places, .tools = tools, .document = document, .keys = keys, .curveKey = curveKey,
            .settings = settings }).registerCommands(&table);
        const v3d::editor::command::figure::Change::Made made = v3d::editor::command::figure::makeMesh(
            { .scene = document->scene(), .figure = puppet.figure, .slot = "body", .region = "torso" },
            { .points = { { 0.0F, 0.0F }, { 1.0F, 0.0F }, { 1.0F, 1.0F }, { 0.0F, 1.0F }, { 0.5F, 0.5F } }, .triangles = { 0, 1, 4, 1, 2, 4, 2, 3, 4, 3, 0, 4 } });
        BOOST_REQUIRE_MESSAGE(made.has_value(), (made ? std::string() : made.error().reason));
        (*made)->redo();
    }

    /**
     * Move parts by an offset, and give the reason it was refused for, or nothing.
     **/
    std::string shift(const std::string& parts, const std::string& offset) {
        const v3d::editor::app::Ran ran =
            table.run("transform::poly::move", boost::json::parse(R"({"parts": [")" + parts + R"("], "offset": )" + offset + "}").as_object());
        return ran ? std::string() : ran.error().reason;
    }

    glm::vec3 point(v3d::brep::Index vertex) const {
        return puppet.figure->setup().attachments.front().geometry()->vertex(vertex)->point();
    }

    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    boost::shared_ptr<v3d::log::Logger> logger;
    boost::shared_ptr<v3d::editor::document::Document> document;
    v3d::editor::test::Puppet puppet;
    v3d::editor::app::Reporter reporter;
    v3d::editor::app::Places places;
    v3d::editor::app::Tools tools;
    boost::shared_ptr<v3d::editor::selection::ChosenKeys> keys;
    boost::shared_ptr<v3d::editor::selection::ChosenCurveKey> curveKey;
    boost::shared_ptr<v3d::engine::Settings> settings;
};

BOOST_AUTO_TEST_SUITE(mesh_parts_test)

/**
 * A script moves the points and the edges of a figure's mesh by their numbers, in the mesh's own
 * space, as one undo.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_moves_the_parts_of_a_mesh, Desk) {
    const std::string figure = puppet.figure->name();
    const std::string before = v3d::editor::test::look(*document->scene());
    const std::size_t made = document->history()->undoDepth();
    BOOST_CHECK_EQUAL(shift(figure + ".v[4]", "[0.25, 0, 0]"), "");
    BOOST_CHECK(point(4) == glm::vec3(0.75F, 0.5F, 0.0F));
    BOOST_CHECK(point(1) == glm::vec3(1.0F, 0.0F, 0.0F));
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_EQUAL(v3d::editor::test::look(*document->scene()), before);

    // every edge of the mesh takes every point
    BOOST_CHECK_EQUAL(shift(figure + ".e[0:7]", "[0, 0.5, 0]"), "");
    BOOST_CHECK(tools.select->mask() == v3d::editor::selection::SelectMask::Edge);
    BOOST_CHECK(point(0) == glm::vec3(0.0F, 0.5F, 0.0F));
    BOOST_CHECK(point(4) == glm::vec3(0.5F, 1.0F, 0.0F));
    BOOST_REQUIRE(document->undo().has_value());
    BOOST_CHECK_EQUAL(v3d::editor::test::look(*document->scene()), before);
    BOOST_CHECK_EQUAL(shift(figure + ".e[8]", "[0, 0.5, 0]"), "move: " + figure + " has no part 8 of the kind " + figure + ".e[8] names");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), made);
}

/**
 * A move the mesh cannot take is refused with the reason, and changes nothing.
 **/
BOOST_FIXTURE_TEST_CASE(a_move_out_of_the_outline_is_refused, Desk) {
    const std::string before = v3d::editor::test::look(*document->scene());
    BOOST_CHECK_EQUAL(shift(puppet.figure->name() + ".v[4]", "[3, 0, 0]"),
        "move: torso cannot take that shape. Could not cut the shape: point 4 is outside the outlines");
    BOOST_CHECK_EQUAL(v3d::editor::test::look(*document->scene()), before);
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), 0U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
