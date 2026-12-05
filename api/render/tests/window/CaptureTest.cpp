/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/image/reader/Png.h>
#include <api/log/Logger.h>
#include <api/render/realtime/WindowRenderer.h>
#include <api/type/Failure.h>

#include <cstddef>
#include <expected>
#include <stdexcept>
#include <string>
#include <tuple>

#include <boost/filesystem/operations.hpp>
#include <boost/make_shared.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec4.hpp>

#include "Windowed.h"

namespace {

/**
 * How many texels of an image are not the RGBA given.
 **/
std::size_t mismatches(const boost::shared_ptr<v3d::image::Image>& image, unsigned char red, unsigned char green,
    unsigned char blue, unsigned char alpha) {
    const unsigned char* pixels = image->data();
    std::size_t count = 0;
    const std::size_t texels = static_cast<std::size_t>(image->width()) * image->height();
    for (std::size_t i = 0; i < texels; ++i) {
        const unsigned char* texel = pixels + (i * 4);
        if (texel[0] != red || texel[1] != green || texel[2] != blue || texel[3] != alpha) {
            ++count;
        }
    }
    return count;
}

/**
 * A capture holds the frame it was requested for, not the one before it.
 *
 * The first frame is cleared red and the captured one green. A copy taken before the frame is
 * recorded would read the image as an earlier frame left it, which is red or undefined, never
 * green.
 **/
BOOST_AUTO_TEST_CASE(window_renderer_capture_writes_the_frame_it_presents_test) {
    const v3d::test::Windowed windowed;
    const std::string path = "data_out/window_renderer_capture.png";
    boost::filesystem::remove(path);

    windowed.renderer->clearColour(glm::vec4(1.0F, 0.0F, 0.0F, 1.0F));
    BOOST_REQUIRE(windowed.renderer->renderFrame());

    windowed.renderer->clearColour(glm::vec4(0.0F, 1.0F, 0.0F, 1.0F));
    BOOST_REQUIRE(windowed.renderer->capture(path));
    BOOST_REQUIRE(windowed.renderer->renderFrame());

    v3d::image::reader::Png png;
    const boost::shared_ptr<v3d::image::Image> written = png.read(path).value_or(nullptr);
    BOOST_REQUIRE_MESSAGE(written != nullptr, "the frame wrote no readable " + path);
    BOOST_TEST(written->width() > 0U);
    BOOST_TEST(written->height() > 0U);
    BOOST_TEST(mismatches(written, 0, 255, 0, 255) == 0U);
    BOOST_TEST(windowed.silent());
}

/**
 * A request is answered by one frame, and the frame after it writes nothing.
 **/
BOOST_AUTO_TEST_CASE(window_renderer_capture_is_cleared_by_the_frame_that_writes_it_test) {
    const v3d::test::Windowed windowed;
    const std::string path = "data_out/window_renderer_capture_once.png";
    boost::filesystem::remove(path);

    BOOST_REQUIRE(windowed.renderer->capture(path));
    BOOST_REQUIRE(windowed.renderer->renderFrame());
    BOOST_REQUIRE(boost::filesystem::exists(path));

    boost::filesystem::remove(path);
    BOOST_REQUIRE(windowed.renderer->renderFrame());
    BOOST_TEST(!boost::filesystem::exists(path));
    BOOST_TEST(windowed.silent());
}

/**
 * A capture that cannot be written is the frame's failure, and the frame says where it was
 * to go. The request is cleared, so the next frame draws as usual.
 **/
BOOST_AUTO_TEST_CASE(window_renderer_a_capture_not_written_fails_the_frame_test) {
    const v3d::test::Windowed windowed;
    const std::string path = "data_out/no_such_directory/window_renderer_capture.png";
    boost::filesystem::remove_all("data_out/no_such_directory");

    BOOST_REQUIRE(windowed.renderer->capture(path));
    const std::expected<void, v3d::type::Failure> rendered = windowed.renderer->renderFrame();
    BOOST_REQUIRE(!rendered);
    BOOST_CHECK_EQUAL(rendered.error().reason, "A capture could not be written: the temporary file " + path + ".tmp cannot be opened");
    BOOST_TEST(!boost::filesystem::exists(path));

    BOOST_TEST(windowed.renderer->renderFrame().has_value());
    BOOST_TEST(windowed.silent());
}

/**
 * A capture asked of a renderer with no window is a bug in the caller, and throws.
 **/
BOOST_AUTO_TEST_CASE(window_renderer_a_capture_before_initialize_throws_test) {
    v3d::render::realtime::WindowRenderer renderer(boost::make_shared<v3d::log::Logger>());
    BOOST_CHECK_THROW(std::ignore = renderer.capture("data_out/never.png"), std::logic_error);
}

};  // namespace
