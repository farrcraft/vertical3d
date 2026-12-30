/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <vertical3d/src/command/figure/Regions.h>
#include <vertical3d/src/command/Stack.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/item/flat/Figure.h>
#include <vertical3d/src/scene/item/flat/Joint.h>
#include <vertical3d/src/scene/item/flat/Region.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/Figures.h>
#include <vertical3d/tests/support/Look.h>
#include <vertical3d/tests/support/Pictures.h>

#include <cstddef>
#include <fstream>
#include <string>
#include <tuple>
#include <variant>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/system/error_code.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace item = v3d::editor::scene::item;
using v3d::editor::document::Document;
using v3d::editor::document::Outcome;
using v3d::editor::test::look;
using v3d::editor::test::picture;

/**
 * A document with a figure of one joint, in a directory of the temporary directory that is removed
 * before and after the case. Beside its project are an image in the project and one out of it.
 **/
struct Desk {
    Desk() :
        directory(boost::filesystem::temp_directory_path() / "v3d_document_figures"),
        document(boost::make_shared<v3d::log::Logger>(), directory / "first") {
        boost::filesystem::remove_all(directory);
        picture(directory / "first" / "assets" / "arm.png", glm::uvec2(200U, 100U));
        picture(directory / "shared" / "hat.png", glm::uvec2(50U, 50U));
        done(document.createFigure(""));
        root = item::as<item::flat::Joint>(document.scene()->named("root"));
        BOOST_REQUIRE(root);
    }

    ~Desk() {
        boost::system::error_code error;
        boost::filesystem::remove_all(directory, error);
    }

    Desk(const Desk&) = delete;
    Desk& operator=(const Desk&) = delete;

    /**
     * What an operation said, which has to be done.
     **/
    static std::string done(const Outcome& outcome) {
        BOOST_REQUIRE_MESSAGE(outcome.has_value(), (outcome ? std::string() : outcome.error().reason));
        return outcome->message;
    }

    std::string path(std::size_t image) const {
        return document.scene()->images()[image]->path;
    }

    boost::filesystem::path directory;
    Document document;
    boost::shared_ptr<item::flat::Joint> root;
};

BOOST_AUTO_TEST_SUITE(document_figures_test)

/**
 * Each figure has a joint the rig calls root, whatever the item is called.
 **/
BOOST_FIXTURE_TEST_CASE(a_second_figure_has_a_root_too, Desk) {
    BOOST_CHECK(document.scene()->selection() == v3d::editor::scene::Items{ root });
    BOOST_CHECK_EQUAL(done(document.createFigure("Dog")), "created the figure Dog with the joint root.001");
    const boost::shared_ptr<item::flat::Joint> second = item::as<item::flat::Joint>(document.scene()->named("root.001"));
    BOOST_REQUIRE(second);
    BOOST_CHECK_EQUAL(second->rigName(), "root");
    BOOST_CHECK_EQUAL(document.scene()->parent(second->id())->name(), "Dog");
}

/**
 * An image in the project is named from it, and another by its whole path. Saving in another place
 * goes on naming the same files, and an undo and a redo after it do as well.
 **/
BOOST_FIXTURE_TEST_CASE(a_saved_copy_goes_on_naming_its_images, Desk) {
    const std::string hat = (directory / "shared" / "hat.png").generic_string();
    const std::string arm = (directory / "first" / "assets" / "arm.png").generic_string();
    BOOST_CHECK_EQUAL(done(document.addImages(root, { "assets/arm.png", hat })), "added 2 images to root");
    BOOST_CHECK_EQUAL(path(0), "assets/arm.png");
    BOOST_CHECK_EQUAL(path(1), hat);

    BOOST_REQUIRE(document.saveAs(directory / "shared" / "second").has_value());
    BOOST_CHECK_EQUAL(path(0), arm);
    BOOST_CHECK_EQUAL(path(1), hat);
    const std::string moved = look(*document.scene());
    std::ignore = document.undo();
    BOOST_CHECK(document.scene()->images().empty());
    std::ignore = document.redo();
    BOOST_CHECK_EQUAL(look(*document.scene()), moved);
    // a file put into the new project is named from it
    picture(directory / "shared" / "second" / "assets" / "leg.png", glm::uvec2(10U));
    done(document.addImages(root, { "assets/leg.png" }));
    BOOST_CHECK_EQUAL(path(2), "assets/leg.png");
}

/**
 * A save that fails leaves the images named as they were.
 **/
BOOST_FIXTURE_TEST_CASE(a_failed_save_leaves_the_images, Desk) {
    done(document.addImages(root, { "assets/arm.png" }));
    const std::string before = look(*document.scene());
    // a file is where the project's directory would be
    std::ofstream((directory / "taken").string()) << "a file";
    BOOST_CHECK(!document.saveAs(directory / "taken").has_value());
    BOOST_CHECK_EQUAL(look(*document.scene()), before);
}

/**
 * Saving in another place takes the PNGs of the layers with it, those an undo brings back included.
 * The painted file is not taken. A region that takes its layer's size has its frame's.
 **/
BOOST_FIXTURE_TEST_CASE(a_saved_copy_has_its_layers, Desk) {
    namespace image = v3d::editor::scene::image;
    const std::string first = "assets/layers/" + std::string(40, 'a') + ".png";
    const std::string second = "assets/layers/" + std::string(40, 'b') + ".png";
    for (const std::string& each : { first, second }) {
        picture(directory / "first" / each, glm::uvec2(8U));
    }
    done(document.addImages(root, { "assets/arm.png" }));
    const boost::shared_ptr<v3d::editor::scene::Scene> scene = document.scene();
    image::File file = *scene->images().front();
    const auto paint = [&](const std::string& png) {
        file.parts.front().layer = image::Layer{ .name = "arm", .frame = { .corner = glm::ivec2(-5, 0), .size = glm::uvec2(50U, 200U) }, .image = png };
        BOOST_REQUIRE(scene->replace(file).has_value());
    };
    paint(first);
    // the command keeps the first layer to put it back
    const boost::shared_ptr<item::flat::Figure> figure = item::as<item::flat::Figure>(scene->parent(root->id()));
    done(document.showImages({ .scene = scene, .figure = figure, .slot = "arm", .region = "arm" }, { .resize = true }));
    BOOST_CHECK(std::get<item::flat::Region>(figure->setup().attachments.front().shape).size == glm::vec2(0.5F, 2.0F));
    done(document.figure(v3d::editor::command::figure::scaleImages({ .scene = scene, .figure = figure }, document.project(), "", 20.0F)));
    paint(second);

    BOOST_REQUIRE(document.saveAs(directory / "second").has_value());
    BOOST_CHECK(boost::filesystem::is_regular_file(directory / "second" / first));
    BOOST_CHECK(boost::filesystem::is_regular_file(directory / "second" / second));
    BOOST_CHECK(!boost::filesystem::exists(directory / "second" / "assets" / "arm.png"));
    std::ignore = document.undo();
    BOOST_CHECK_EQUAL(scene->images().front()->parts.front().layer.value_or(image::Layer()).image, first);
    // the history may still need the second, so a save removes neither
    BOOST_REQUIRE(document.save().has_value());
    BOOST_CHECK(boost::filesystem::is_regular_file(directory / "second" / second));

    // the whole of the painted file is another part than its layer
    done(document.addImages(root, { (directory / "first" / "assets" / "arm.png").string() }));
    BOOST_REQUIRE_EQUAL(scene->images().size(), 1U);
    BOOST_REQUIRE_EQUAL(scene->images().front()->parts.size(), 2U);
    BOOST_CHECK(!scene->images().front()->parts.back().layer.has_value());

    // once it is opened there is nothing to undo, and the next save removes what is not used
    BOOST_REQUIRE(document.open(directory / "second" / "project.json").has_value());
    BOOST_REQUIRE(document.save().has_value());
    BOOST_CHECK(boost::filesystem::is_regular_file(directory / "second" / first));
    BOOST_CHECK(!boost::filesystem::exists(directory / "second" / second));
}

/**
 * One file that cannot be read adds none of them.
 **/
BOOST_FIXTURE_TEST_CASE(a_file_that_cannot_be_read_adds_nothing, Desk) {
    const std::string before = look(*document.scene());
    const std::size_t depth = document.history()->undoDepth();
    const Outcome refused = document.addImages(root, { "assets/arm.png", "assets/none.png" });
    BOOST_REQUIRE(!refused.has_value());
    BOOST_CHECK(refused.error().reason.starts_with("add images: " + (directory / "first" / "assets" / "none.png").generic_string() + " cannot be shown: "));
    BOOST_CHECK_EQUAL(look(*document.scene()), before);
    BOOST_CHECK_EQUAL(document.history()->undoDepth(), depth);
}

/**
 * A region that takes its image's size reads the file again, so a file painted larger since is
 * taken as it is now.
 **/
BOOST_FIXTURE_TEST_CASE(a_repainted_image_is_read_again, Desk) {
    done(document.addImages(root, { "assets/arm.png" }));
    picture(directory / "first" / "assets" / "arm.png", glm::uvec2(400U, 300U));
    const boost::shared_ptr<item::flat::Figure> figure = item::as<item::flat::Figure>(document.scene()->parent(root->id()));
    done(document.showImages({ .scene = document.scene(), .figure = figure, .slot = "arm", .region = "arm" }, { .resize = true }));
    BOOST_CHECK(document.scene()->images().front()->size == glm::uvec2(400U, 300U));
}

/**
 * A joint goes to another figure with its slots, and the message counts them.
 **/
BOOST_FIXTURE_TEST_CASE(a_joint_goes_to_another_figure_with_its_slots, Desk) {
    const v3d::editor::test::Puppet puppet(document.scene());
    const std::string before = look(*document.scene());
    BOOST_CHECK_EQUAL(done(document.reparent(puppet.arm, root)), "put arm beneath root, with 1 slot");
    BOOST_CHECK_EQUAL(done(document.remove({ root })), "deleted 2 items and 1 slot that stood on them");
    std::ignore = document.undo();
    std::ignore = document.undo();
    BOOST_CHECK_EQUAL(look(*document.scene()), before);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
