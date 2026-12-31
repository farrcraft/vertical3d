/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/rig/ImageCommands.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/ChosenSlots.h>
#include <vertical3d/tests/support/Pictures.h>

#include <cstddef>
#include <fstream>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace flat = v3d::editor::scene::item::flat;
namespace image = v3d::editor::scene::image;
using v3d::editor::app::Ran;

/**
 * The image commands, in a table and bound into a runtime. A figure shows arm.png, of 50 by 25
 * pixels. The project is a directory that is removed before and after the case, and has a larger
 * leg.png as well.
 **/
struct Desk {
    Desk() :
        project(boost::filesystem::temp_directory_path() / "v3d_image_commands"),
        table(&commands, []() {}),
        scripting(&table),
        images({ .reporter = reporter, .document = document, .slots = slots }) {
        boost::filesystem::remove_all(project);
        v3d::editor::test::picture(project / "arm.png", glm::uvec2(50U, 25U));
        v3d::editor::test::picture(project / "leg.png", glm::uvec2(80U, 40U));
        images.registerCommands(&table);
        scripting.bind();
        reporter.logger = boost::make_shared<v3d::log::Logger>();
        reporter.journal = table.journal();
        document = boost::make_shared<v3d::editor::document::Document>(reporter.logger, project);
        BOOST_REQUIRE(document->createFigure("Figure").has_value());
        BOOST_REQUIRE(document->addImages(v3d::editor::scene::item::as<flat::Joint>(document->scene()->selection().front()), { "arm.png" }).has_value());
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(project, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    /**
     * Every image file as the scene holds it.
     **/
    std::vector<image::File> held() const {
        std::vector<image::File> files;
        for (const boost::shared_ptr<const image::File>& each : document->scene()->images()) {
            files.push_back(*each);
        }
        return files;
    }

    /**
     * Why a command is refused, which changes nothing.
     **/
    std::string refused(const std::string& name, const boost::json::object& given = {}) {
        const std::vector<image::File> before = held();
        const std::size_t depth = document->history()->undoDepth();
        const Ran ran = table.run(name, given);
        BOOST_CHECK(held() == before);
        BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth);
        return ran ? std::string() : ran.error().reason;
    }

    boost::filesystem::path project;
    v3d::event::Commands commands;
    v3d::editor::app::CommandTable table;
    v3d::editor::app::Scripting scripting;
    v3d::editor::app::Reporter reporter;
    boost::shared_ptr<v3d::editor::document::Document> document;
    boost::shared_ptr<v3d::editor::selection::ChosenSlots> slots = boost::make_shared<v3d::editor::selection::ChosenSlots>();
    v3d::editor::app::rig::ImageCommands images;
};

BOOST_AUTO_TEST_SUITE(image_commands_test)

/**
 * A script runs each command. Each is one entry of the history, and its undo and its redo give the
 * records from before it and after it.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_changes_an_image, Desk) {
    const std::vector<std::string> lines{
        R"(image.rename({ name: "limb" }))",
        R"(image.path({ image: "limb", file: "leg.png" }))",
        R"(image.pixels_per_unit({ image: "limb", pixels: 20 }))",
        R"(image.rename_part({ name: "whole" }))",
        R"(image.add_part({ image: "limb", name: "foot", area: [60, 20, 20, 20] }))",
        R"(image.place_part({ part: "foot", area: [50, 10, 30, 30] }))",
        R"(image.add_part({ name: "spare" }))",
        R"(image.remove_part({ part: "spare" }))" };
    const std::size_t depth = document->history()->undoDepth();
    std::vector<std::vector<image::File>> states{ held() };
    for (const std::string& line : lines) {
        BOOST_TEST_CONTEXT(line) {
            scripting.line(line);
            states.push_back(held());
            BOOST_CHECK(states.back() != states[states.size() - 2]);
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + states.size() - 1);
        }
    }
    const image::File& limb = states.back().front();
    BOOST_CHECK_EQUAL(limb.name, "limb");
    BOOST_CHECK_EQUAL(limb.path, "leg.png");
    BOOST_CHECK(limb.size == glm::uvec2(80U, 40U));
    BOOST_CHECK_EQUAL(limb.pixelsPerUnit, 20.0F);
    BOOST_REQUIRE_EQUAL(limb.parts.size(), 2U);
    BOOST_CHECK_EQUAL(limb.parts[0].name, "whole");
    BOOST_CHECK(limb.parts[1].area == (image::Area{ .corner = glm::uvec2(50U, 10U), .size = glm::uvec2(30U) }));

    for (std::size_t index = states.size() - 1; index-- > 0;) {
        std::ignore = document->undo();
        BOOST_CHECK(held() == states[index]);
    }
    for (std::size_t index = 1; index < states.size(); index++) {
        std::ignore = document->redo();
        BOOST_CHECK(held() == states[index]);
    }
}

/**
 * An image is removed once no figure shows it, and an undo puts its record back.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_removes_an_image_nothing_shows, Desk) {
    BOOST_CHECK_EQUAL(refused("image::remove"), "remove image: arm cannot be removed: its part 'arm' is shown by Figure");
    BOOST_REQUIRE(document->remove({ document->scene()->named("Figure") }, {}).has_value());
    const std::vector<image::File> before = held();
    BOOST_REQUIRE_EQUAL(before.size(), 1U);
    scripting.line("image.remove()");
    BOOST_CHECK(held().empty());
    std::ignore = document->undo();
    BOOST_CHECK(held() == before);
    // the figure comes back to the image it showed
    std::ignore = document->undo();
    BOOST_CHECK(document->scene()->named("Figure"));
    BOOST_CHECK_EQUAL(document->scene()->showing(before.front().parts.front().id).size(), 1U);
}

/**
 * An undo after the project is saved in another place names the file that was moved from there.
 **/
BOOST_FIXTURE_TEST_CASE(a_path_is_put_back_after_a_save_in_another_place, Desk) {
    BOOST_REQUIRE(table.run("image::path", { { "file", "leg.png" } }).has_value());
    BOOST_REQUIRE(document->saveAs(project / "copy").has_value());
    std::ignore = document->undo();
    BOOST_CHECK_EQUAL(held().front().path, (project / "arm.png").generic_string());
    std::ignore = document->redo();
    BOOST_CHECK_EQUAL(held().front().path, (project / "leg.png").generic_string());
}

/**
 * The painted file of a record with layers is found and not read, so the record keeps its size.
 **/
BOOST_FIXTURE_TEST_CASE(a_painted_file_is_named_and_not_read, Desk) {
    image::File cat{ .id = {}, .name = "cat", .path = "cat.psd", .size = glm::uvec2(300U, 200U) };
    cat.parts = { { .name = "hat", .layer = image::Layer{ .name = "Hat", .frame = { .size = glm::uvec2(9U) }, .image = "assets/layers/hat.png" } } };
    BOOST_REQUIRE(document->scene()->add(cat).has_value());
    BOOST_CHECK_EQUAL(refused("image::path", { { "image", "cat" }, { "file", "dog.psd" } }),
        "image path: there is no file " + (project / "dog.psd").generic_string());
    std::ofstream((project / "dog.psd").string()) << "not a picture";
    BOOST_REQUIRE(table.run("image::path", { { "image", "cat" }, { "file", "dog.psd" } }).has_value());
    const image::File moved = held().back();
    BOOST_CHECK_EQUAL(moved.path, "dog.psd");
    BOOST_CHECK(moved.size == cat.size);
    BOOST_CHECK(moved.parts.front().layer == cat.parts.front().layer);
}

/**
 * What a command cannot use is refused, saying why.
 **/
BOOST_FIXTURE_TEST_CASE(an_image_command_says_why_it_refuses, Desk) {
    BOOST_CHECK_EQUAL(refused("image::rename"), "rename image: a name is given");
    BOOST_CHECK_EQUAL(refused("image::rename", { { "image", "hat" }, { "name", "cap" } }), "rename image: there is no image called hat");
    BOOST_CHECK_EQUAL(refused("image::path"), "image path: a file is given");
    BOOST_CHECK(refused("image::path", { { "file", "none.png" } }).starts_with("image path: " + (project / "none.png").generic_string() + " cannot be shown: "));
    BOOST_CHECK_EQUAL(refused("image::pixels_per_unit"), "image pixels per unit: a number of pixels is given, above 0");
    BOOST_CHECK_EQUAL(refused("image::remove_part", { { "image", "hat" } }), "remove image part: there is no image called hat");
    const std::string area = ": an area is its left, its top, its width and its height in pixels, none below 0";
    BOOST_CHECK_EQUAL(refused("image::add_part", { { "area", boost::json::array{ 0, 0, 10 } } }), "add image part" + area);
    BOOST_CHECK_EQUAL(refused("image::place_part", { { "area", boost::json::array{ -1, 0, 10, 10 } } }), "place image part" + area);
    BOOST_REQUIRE(table.run("image::add_part", { { "name", "hand" } }).has_value());
    BOOST_CHECK_EQUAL(refused("image::rename_part", { { "name", "fist" } }), "rename image part: arm has several parts, so name one");
    BOOST_REQUIRE(document->scene()->add(image::File{ .id = {}, .name = "hat", .path = "hat.png" }).has_value());
    BOOST_CHECK_EQUAL(refused("image::remove"), "remove image: the scene has several images, so name one");
    BOOST_CHECK_EQUAL(refused("image::rename_part", { { "image", "hat" }, { "name", "brim" } }), "rename image part: hat has no part");
    document->scene()->clear();
    BOOST_CHECK_EQUAL(refused("image::remove"), "remove image: the scene has no image");
}

/**
 * A script reads a painted file again, as one entry of the history, and the console lists what
 * changed. A file with no layers is refused.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_reads_a_painted_file_again, Desk) {
    BOOST_CHECK_EQUAL(refused("image::read_again"), "read image again: arm has no layers. The views read its file when it changes");
    const boost::filesystem::path data(V3D_PAINTED_DATA);
    boost::filesystem::copy_file(data / "painted.psd", project / "cat.psd");
    BOOST_REQUIRE(document->createFigureFrom("cat.psd", "Cat", 12.0F).has_value());
    const std::vector<image::File> before = held();
    boost::filesystem::copy_file(data / "repainted.psd", project / "cat.psd", boost::filesystem::copy_options::overwrite_existing);
    const std::size_t depth = document->history()->undoDepth();
    scripting.line(R"(image.read_again({ image: "cat" }))");
    BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
    const std::vector<image::File> after = held();
    BOOST_CHECK(after != before);
    std::size_t noted = 0;
    for (const v3d::editor::script::Journal::Entry& entry : table.journal()->entries()) {
        noted += entry.text.contains("the layer Hat is missing") ? 1 : 0;
    }
    BOOST_CHECK_EQUAL(noted, 1U);
    std::ignore = document->undo();
    BOOST_CHECK(held() == before);
    std::ignore = document->redo();
    BOOST_CHECK(held() == after);
}

/**
 * A script gives a missing part the layer that came as new, and then says that the layer is not
 * that part. Each is one entry of the history.
 **/
BOOST_FIXTURE_TEST_CASE(a_script_matches_a_layer, Desk) {
    const boost::filesystem::path data(V3D_PAINTED_DATA);
    boost::filesystem::copy_file(data / "painted.psd", project / "cat.psd");
    BOOST_REQUIRE(document->createFigureFrom("cat.psd", "Cat", 12.0F).has_value());
    boost::filesystem::copy_file(data / "repainted.psd", project / "cat.psd", boost::filesystem::copy_options::overwrite_existing);
    scripting.line("image.read_again()");
    BOOST_CHECK_EQUAL(refused("image::match_layer"), "match layer: cat has several parts, so name one");
    BOOST_CHECK_EQUAL(refused("image::match_layer", { { "part", "Hat" } }), "match layer: the part whose layer is taken is given as from");
    BOOST_CHECK_EQUAL(refused("image::split_layer", { { "part", "Boot" } }), "split layer: there is no part called Boot");
    std::vector<std::vector<image::File>> states{ held() };
    for (const std::string line : { R"(image.match_layer({ part: "Hat", from: "Scarf" }))", R"(image.split_layer({ image: "cat", part: "Hat" }))" }) {
        BOOST_TEST_CONTEXT(line) {
            const std::size_t depth = document->history()->undoDepth();
            scripting.line(line);
            BOOST_CHECK_EQUAL(document->history()->undoDepth(), depth + 1);
            states.push_back(held());
            BOOST_CHECK(states.back() != states[states.size() - 2]);
        }
    }
    std::ignore = document->undo();
    BOOST_CHECK(held() == states[1]);
    std::ignore = document->undo();
    BOOST_CHECK(held() == states[0]);
}

/**
 * The menu reads the painted file that the selection shows again. Without one it reads the scene's
 * only one, and with several it asks for a name.
 **/
BOOST_FIXTURE_TEST_CASE(the_menu_reads_what_the_selection_shows, Desk) {
    const boost::filesystem::path data(V3D_PAINTED_DATA);
    const auto said = [this]() { return table.journal()->entries().back().text; };
    const auto press = [this]() { commands.invoke(v3d::event::Event("image::read_again")); };
    boost::filesystem::copy_file(data / "painted.psd", project / "cat.psd");
    boost::filesystem::copy_file(data / "painted.psd", project / "dog.psd");
    BOOST_REQUIRE(document->createFigureFrom("cat.psd", "Cat", 12.0F).has_value());
    document->scene()->deselect();
    press();
    BOOST_CHECK_EQUAL(said(), "read image again: cat.psd is as it was");
    BOOST_REQUIRE(document->createFigureFrom("dog.psd", "Dog", 12.0F).has_value());
    document->scene()->deselect();
    press();
    BOOST_CHECK_EQUAL(said(), "read image again: the scene has several painted files, so name one or select what shows it");
    document->scene()->named("Cat")->selected(true);
    press();
    BOOST_CHECK_EQUAL(said(), "read image again: cat.psd is as it was");
    const flat::Figure& dog = *v3d::editor::scene::item::as<flat::Figure>(document->scene()->named("Dog"));
    slots->click(document->scene().get(), { .slot = dog.setup().slots.front().id }, false);
    press();
    BOOST_CHECK_EQUAL(said(), "read image again: dog.psd is as it was");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
