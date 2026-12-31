/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <vertical3d/src/scene/figure/Pixels.h>
#include <vertical3d/src/scene/image/Area.h>
#include <vertical3d/src/scene/image/File.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/tests/support/CutOut.h>

#include <cstdint>
#include <string>

#include <boost/filesystem/operations.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/gtc/type_precision.hpp>
#include <glm/vec2.hpp>

namespace {

namespace image = v3d::editor::scene::image;
using v3d::editor::scene::figure::pixelsOf;

/** A picture whose red is a pixel's column and whose green is its row. **/
glm::u8vec4 numbered(const glm::uvec2& pixel) {
    return { static_cast<std::uint8_t>(pixel.x), static_cast<std::uint8_t>(pixel.y), 0, 255 };
}

BOOST_AUTO_TEST_SUITE(figure_pixels_test)

/**
 * Each part gives its own pixels alone: the whole file, a rectangle of it, or a layer's PNG. A
 * rectangle covers the same share of a file that has another size than when the scene read it.
 **/
BOOST_AUTO_TEST_CASE(a_part_gives_its_own_pixels) {
    v3d::editor::test::CutOut cut("pixels");
    cut.image("atlas.png", numbered);
    cut.image("layer.png", v3d::editor::test::plain(glm::u8vec4(9, 9, 9, 255)));
    const auto held = cut.scene.add(image::File{ .id = {}, .name = "atlas", .path = "atlas.png", .size = glm::uvec2(16U, 8U), .parts = { { .name = "whole" },
        { .name = "hand", .area = image::Area{ .corner = glm::uvec2(4U, 3U), .size = glm::uvec2(6U, 2U) } },
        { .name = "ink", .layer = image::Layer{ .name = "ink", .frame = { .size = glm::uvec2(8U) }, .image = "layer.png" } } } });
    BOOST_REQUIRE(held.has_value());
    const auto locate = [&cut](const std::string& path) { return (cut.project / path).string(); };

    const auto whole = pixelsOf(cut.scene, (*held)->parts[0].id, locate);
    BOOST_REQUIRE(whole.has_value());
    BOOST_CHECK_EQUAL((*whole)->width(), 8U);
    BOOST_CHECK_EQUAL((*whole)->height(), 8U);

    // the file is half as wide as the scene has it
    const auto hand = pixelsOf(cut.scene, (*held)->parts[1].id, locate);
    BOOST_REQUIRE(hand.has_value());
    BOOST_CHECK_EQUAL((*hand)->width(), 3U);
    BOOST_CHECK_EQUAL((*hand)->height(), 2U);
    BOOST_CHECK_EQUAL((*hand)->data()[0], 2);
    BOOST_CHECK_EQUAL((*hand)->data()[1], 3);

    const auto layer = pixelsOf(cut.scene, (*held)->parts[2].id, locate);
    BOOST_REQUIRE(layer.has_value());
    BOOST_CHECK_EQUAL((*layer)->data()[0], 9);

    BOOST_CHECK_EQUAL(pixelsOf(cut.scene, 999, locate).error().reason, "the image it shows is not in the scene");
    boost::filesystem::remove(cut.project / "atlas.png");
    BOOST_CHECK(pixelsOf(cut.scene, (*held)->parts[0].id, locate).error().reason.contains("cannot be read"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
