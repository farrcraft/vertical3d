/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/log/Logger.h>
#include <api/rib/Reader.h>
#include <api/rib/Sampling.h>
#include <api/rib/tests/Handlers.h>

#include <cmath>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace v3d::rib::reading {
namespace {

BOOST_AUTO_TEST_CASE(ribreader_camera_requests_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "version 3.03\n"
        "Format 640 480 1\n"
        "Projection \"perspective\" \"fov\" 45\n"
        "Clipping 1 100\n"
        "Display \"out.png\" \"file\" \"rgb\"\n"
        "FrameBegin 1\n"
        "WorldBegin\n"
        "WorldEnd\n"
        "FrameEnd\n", &handler, &reader));

    BOOST_CHECK_CLOSE(handler.version_, 3.03F, 0.01F);
    BOOST_CHECK_EQUAL(handler.width_, 640U);
    BOOST_CHECK_EQUAL(handler.height_, 480U);
    BOOST_CHECK_EQUAL(handler.pixelAspect_, 1.0F);
    BOOST_CHECK_EQUAL(handler.projection_, "perspective");
    BOOST_CHECK_EQUAL(handler.fov_, 45.0F);
    BOOST_CHECK_EQUAL(handler.hither_, 1.0F);
    BOOST_CHECK_EQUAL(handler.yon_, 100.0F);
    BOOST_CHECK_EQUAL(handler.display_, "out.png|file|rgb");
    BOOST_CHECK_EQUAL(handler.frame_, 1);
    BOOST_CHECK_EQUAL(handler.count("WorldBegin"), 1U);
    BOOST_CHECK_EQUAL(handler.count("WorldEnd"), 1U);
}

/**
 * A Format, a FrameBegin or a PixelFilter width that is not a size is skipped with a warning.
 * Converting an out of range value to an unsigned count is undefined. A Format side above
 * largestResolution, infinite, or between 0 and 1 is not a size. The file still reads, and
 * the requests that are sizes still arrive.
 **/
BOOST_AUTO_TEST_CASE(ribreader_sizes_that_are_not_sizes_are_skipped_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "Format 65537 480 1\n"
        "Format 640 1e39 1\n"
        "Format 0.5 480 1\n"
        "PixelFilter \"box\" 0 1\n"
        "FrameBegin 1e30\n"
        "FrameEnd\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.count("Format"), 0U);
    BOOST_CHECK_EQUAL(handler.filterWidth_.x, 0.0F);
    BOOST_CHECK_EQUAL(handler.count("PixelFilter"), 0U);
    BOOST_CHECK_EQUAL(handler.count("FrameBegin"), 0U);
    BOOST_CHECK_EQUAL(handler.count("FrameEnd"), 1U);

    BOOST_REQUIRE(read("Format 64 48 1\nPixelFilter \"box\" 2 2\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.width_, 64U);
    BOOST_CHECK_EQUAL(handler.filterWidth_.x, 2.0F);
}

/**
 * A Format side of zero or less selects the renderer's default for that side, as RI reads it.
 * It arrives as 0, and the other side arrives as named.
 **/
BOOST_AUTO_TEST_CASE(ribreader_format_nonpositive_side_asks_for_the_default_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Format -1 480 1\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.count("Format"), 1U);
    BOOST_CHECK_EQUAL(handler.width_, 0U);
    BOOST_CHECK_EQUAL(handler.height_, 480U);

    BOOST_REQUIRE(read("Format 640 0 1\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.count("Format"), 2U);
    BOOST_CHECK_EQUAL(handler.width_, 640U);
    BOOST_CHECK_EQUAL(handler.height_, 0U);
}

/**
 * A pixel aspect of zero or less selects the device's own. The size still arrives, with
 * square pixels.
 **/
BOOST_AUTO_TEST_CASE(ribreader_default_pixel_aspect_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Format 640 480 -1\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.width_, 640U);
    BOOST_CHECK_EQUAL(handler.height_, 480U);
    BOOST_CHECK_EQUAL(handler.pixelAspect_, 1.0F);

    BOOST_REQUIRE(read("Format 320 240 1e39\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.width_, 320U);
    BOOST_CHECK_EQUAL(handler.pixelAspect_, 1.0F);
}

/**
 * The requests that say how a pixel is sampled reach the handler with their arguments, and
 * a sample rate is a count by the time it does.
 **/
BOOST_AUTO_TEST_CASE(ribreader_sampling_requests_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "PixelSamples 4 2.6\n"
        "PixelFilter \"catmull-rom\" 3 4\n"
        "PixelVariance 0.05\n"
        "Shutter 0 0.5\n"
        "DepthOfField 8 0.1 3\n"
        "WorldBegin\n"
        "WorldEnd\n", &handler, &reader));

    BOOST_CHECK(reader.unrecognised().empty());
    BOOST_CHECK_EQUAL(handler.samples_.x, 4U);
    BOOST_CHECK_EQUAL(handler.samples_.y, 3U);
    BOOST_CHECK(handler.filter_ == v3d::rib::Filter::CatmullRom);
    BOOST_CHECK_EQUAL(handler.filterWidth_.x, 3.0F);
    BOOST_CHECK_EQUAL(handler.filterWidth_.y, 4.0F);
    BOOST_CHECK_CLOSE(handler.variance_, 0.05F, 1.0e-4F);
    BOOST_CHECK_EQUAL(handler.shutter_.x, 0.0F);
    BOOST_CHECK_EQUAL(handler.shutter_.y, 0.5F);
    BOOST_CHECK_EQUAL(handler.lens_.x, 8.0F);
    BOOST_CHECK_CLOSE(handler.lens_.y, 0.1F, 1.0e-4F);
    BOOST_CHECK_EQUAL(handler.lens_.z, 3.0F);
}

/**
 * A filter the reader does not recognise is reported and never reaches the handler, so the
 * renderer keeps the filter it had. The rest of the scene still reads.
 **/
BOOST_AUTO_TEST_CASE(ribreader_unknown_filter_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "PixelFilter \"mitchell\" 2 2\n"
        "PixelSamples 1 1\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("PixelFilter"), 0U);
    BOOST_CHECK_EQUAL(handler.count("PixelSamples"), 1U);
    BOOST_CHECK(reader.unrecognised().empty());
}

/**
 * RIB's DepthOfField with no arguments sets a pinhole, which RI writes as an infinite
 * fstop, and a sample rate below one still takes a sample.
 **/
BOOST_AUTO_TEST_CASE(ribreader_pinhole_and_rate_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read(
        "DepthOfField\n"
        "PixelSamples 0.25 0\n", &handler, &reader));

    BOOST_CHECK_EQUAL(handler.count("DepthOfField"), 1U);
    BOOST_CHECK(std::isinf(handler.lens_.x));
    BOOST_CHECK_EQUAL(handler.samples_.x, 1U);
    BOOST_CHECK_EQUAL(handler.samples_.y, 1U);

    // a rate too large for a pixel's grid of samples, or for the conversion, is capped
    BOOST_REQUIRE(read("PixelSamples 65536 1e39\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.samples_.x, v3d::rib::maximumSamples);
    BOOST_CHECK_EQUAL(handler.samples_.y, v3d::rib::maximumSamples);
}

/**
 * Hider names how the renderer decides what the camera sees, and reaches the handler by name.
 **/
BOOST_AUTO_TEST_CASE(ribreader_hider_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Hider \"raytrace\"\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.count("Hider"), 1U);
    BOOST_CHECK_EQUAL(handler.hider_, "raytrace");
    BOOST_CHECK(reader.unrecognised().empty());
}

/**
 * Imager names the shader run over the finished frame, and reaches the handler with its
 * parameters.
 **/
BOOST_AUTO_TEST_CASE(ribreader_imager_test) {
    CountingHandler handler;
    v3d::rib::Reader reader(boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(read("Imager \"background\" \"background\" [0.1 0.2 0.3]\n", &handler, &reader));
    BOOST_CHECK_EQUAL(handler.imager_, "background");
    BOOST_REQUIRE_EQUAL(handler.background_.size(), 1U);
    BOOST_CHECK_CLOSE(handler.background_[0].b, 0.3F, 0.01F);
}

};  // namespace
};  // namespace v3d::rib::reading
