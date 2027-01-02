/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/scene/figure/Paint.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/view/figure/Images.h>
#include <vertical3d/tests/support/CutOut.h>

#include <cstdint>
#include <fstream>
#include <ios>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

using v3d::editor::test::CutOut;
using v3d::editor::test::plain;
using v3d::editor::view::figure::Images;

/**
 * A figure of one slot that shows body.png, whose red the cases change.
 **/
struct Shown : CutOut {
    Shown() :
        CutOut("images") {
        image("body.png", plain(glm::u8vec4(10U, 0U, 0U, 255U)));
        slot("body", *root, "body.png", { .size = glm::vec2(1.0F) });
    }

    /**
     * The red of the image, or -1 for one that has no pixels.
     **/
    int red() {
        const Images::Held& held = figures->images().of("body.png");
        return held.pixels ? held.pixels->data()[0] : -1;
    }

    void look() {
        figures->images().refresh(scene.images());
    }

    /**
     * Give the file a time of its own, as a program that saved it would.
     **/
    void saved(int time) const {
        boost::filesystem::last_write_time(project / "body.png", time);
    }
};

BOOST_AUTO_TEST_SUITE(figure_images_test)

/**
 * A file is read once, and again when a look has found it changed and the next finds it the same.
 **/
BOOST_FIXTURE_TEST_CASE(a_changed_file_is_read_again_once_it_settles, Shown) {
    BOOST_CHECK_EQUAL(red(), 10);
    const std::uint64_t first = figures->images().of("body.png").revision;
    look();
    look();
    BOOST_CHECK_EQUAL(figures->images().of("body.png").revision, first);

    image("body.png", plain(glm::u8vec4(20U, 0U, 0U, 255U)));
    saved(1000);
    look();
    BOOST_CHECK_EQUAL(red(), 10);
    saved(2000);
    look();
    BOOST_CHECK_EQUAL(red(), 10);
    look();
    BOOST_CHECK_EQUAL(red(), 20);
    BOOST_CHECK(figures->images().of("body.png").revision != first);
    BOOST_CHECK(reports.empty());
}

/**
 * A changed file that cannot be read keeps the picture it had, and is reported. One that goes has
 * no picture, and one that comes back is read.
 **/
BOOST_FIXTURE_TEST_CASE(a_file_that_fails_is_reported_once, Shown) {
    BOOST_CHECK_EQUAL(red(), 10);
    std::ofstream((project / "body.png").string(), std::ios::binary) << "not a picture";
    saved(1000);
    for (int each = 0; each < 4; each++) {
        look();
    }
    BOOST_CHECK_EQUAL(red(), 10);
    BOOST_REQUIRE_EQUAL(reports.size(), 1U);
    BOOST_CHECK(reports.back().contains("body.png"));

    boost::filesystem::remove(project / "body.png");
    for (int each = 0; each < 4; each++) {
        look();
    }
    BOOST_CHECK_EQUAL(red(), -1);
    BOOST_CHECK_EQUAL(reports.size(), 2U);

    image("body.png", plain(glm::u8vec4(30U, 0U, 0U, 255U)));
    look();
    look();
    BOOST_CHECK_EQUAL(red(), 30);
    BOOST_CHECK_EQUAL(reports.size(), 2U);
}

/**
 * A file the scene no longer names is let go, and read afresh if it is asked for again.
 **/
BOOST_FIXTURE_TEST_CASE(a_file_no_longer_named_is_let_go, Shown) {
    const std::uint64_t first = figures->images().of("body.png").revision;
    figures->images().refresh({});
    BOOST_CHECK(figures->images().of("body.png").revision != first);
}

/**
 * A layer's PNG is kept while the scene has the layer, and let go after it.
 **/
BOOST_FIXTURE_TEST_CASE(a_layers_image_is_kept_while_the_scene_has_it, Shown) {
    image("layer.png", plain(glm::u8vec4(40U, 0U, 0U, 255U)));
    const auto held = scene.add(v3d::editor::scene::image::File{ .id = {}, .name = "cat", .path = "cat.psd",
        .parts = { { .name = "hat", .layer = v3d::editor::scene::image::Layer{ .image = "layer.png" } } } });
    BOOST_REQUIRE(held.has_value());
    const std::uint64_t first = figures->images().of("layer.png").revision;
    look();
    BOOST_CHECK_EQUAL(figures->images().of("layer.png").revision, first);
    BOOST_REQUIRE(scene.removeImage((*held)->id));
    look();
    BOOST_CHECK(figures->images().of("layer.png").revision != first);
}

/**
 * A painted file is not read, and a change to it is reported once it settles. A file that is gone
 * is not reported until it is back with a change.
 **/
BOOST_FIXTURE_TEST_CASE(a_painted_file_that_changes_is_reported, Shown) {
    BOOST_REQUIRE(scene.add(v3d::editor::scene::image::File{ .id = {}, .name = "cat", .path = "cat.psd",
        .parts = { { .name = "hat", .layer = v3d::editor::scene::image::Layer{ .image = "layer.png" } } } }).has_value());
    const auto paint = [this](const std::string& what, int time) {
        std::ofstream((project / "cat.psd").string(), std::ios::binary) << what;
        boost::filesystem::last_write_time(project / "cat.psd", time);
    };
    paint("one", 1000);
    look();
    look();
    BOOST_CHECK(reports.empty());
    paint("two", 2000);
    look();
    paint("three", 3000);
    look();
    BOOST_CHECK(reports.empty());
    look();
    look();
    BOOST_REQUIRE_EQUAL(reports.size(), 1U);
    BOOST_CHECK_EQUAL(reports.front(), "The painted file cat.psd has changed on disk. Run image::read_again to show the change.");

    boost::filesystem::remove(project / "cat.psd");
    look();
    look();
    paint("three", 3000);
    look();
    look();
    BOOST_CHECK_EQUAL(reports.size(), 1U);
    paint("four", 4000);
    look();
    look();
    BOOST_CHECK_EQUAL(reports.size(), 2U);
}

/**
 * A render is given the whole path of an image that has pixels, and nothing for one that has none.
 **/
BOOST_FIXTURE_TEST_CASE(a_render_reads_the_file_the_views_show, Shown) {
    const auto found = figures->images().picture("body.png");
    BOOST_REQUIRE(found.has_value());
    const v3d::editor::scene::figure::Paint::Picture picture = found.value_or(v3d::editor::scene::figure::Paint::Picture());
    BOOST_CHECK_EQUAL(boost::filesystem::path(picture.file), project / "body.png");
    BOOST_CHECK(!picture.premultiplied);
    BOOST_CHECK(!figures->images().picture("lost.png").has_value());
    BOOST_CHECK_EQUAL(reports.size(), 1U);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
