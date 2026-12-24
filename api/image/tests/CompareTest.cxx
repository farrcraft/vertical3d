/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Compare.h>
#include <api/image/Image.h>

#include <cstdint>
#include <string>

#include <boost/test/unit_test.hpp>
#include <boost/make_shared.hpp>

namespace {

/** An image's size and depth, and the value every byte of it holds. **/
struct Solid {
    glm::uvec2 size{1U};
    uint8_t bpp = 24;
    unsigned char value = 0;
};

boost::shared_ptr<v3d::image::Image> solid(const Solid& spec) {
    const uint32_t width = spec.size.x;
    const uint32_t height = spec.size.y;
    const uint8_t bpp = spec.bpp;
    const unsigned char value = spec.value;
    boost::shared_ptr<v3d::image::Image> image = boost::make_shared<v3d::image::Image>(glm::uvec2(width, height), bpp);
    for (uint32_t i = 0; i < width * height * (bpp / 8U); i++) {
        (*image)[i] = value;
    }
    return image;
}

BOOST_AUTO_TEST_CASE(compare_identical_test) {
    const boost::shared_ptr<v3d::image::Image> expected = solid({.size = glm::uvec2(2, 2), .bpp = 24, .value = 128});
    const boost::shared_ptr<v3d::image::Image> actual = solid({.size = glm::uvec2(2, 2), .bpp = 24, .value = 128});

    const v3d::image::Difference difference = v3d::image::compare(*expected, *actual, 0);
    BOOST_CHECK_EQUAL(difference.match, true);
    BOOST_CHECK_EQUAL(difference.delta, 0U);
    BOOST_CHECK(difference.reason.empty());
}

BOOST_AUTO_TEST_CASE(compare_dimensions_test) {
    const boost::shared_ptr<v3d::image::Image> expected = solid({.size = glm::uvec2(2, 2), .bpp = 24, .value = 0});
    const boost::shared_ptr<v3d::image::Image> actual = solid({.size = glm::uvec2(2, 3), .bpp = 24, .value = 0});

    const v3d::image::Difference difference = v3d::image::compare(*expected, *actual, 255);
    // a tolerance wide enough to admit anything still does not admit a different picture
    BOOST_CHECK_EQUAL(difference.match, false);
    BOOST_CHECK(difference.reason.contains("dimensions"));
}

BOOST_AUTO_TEST_CASE(compare_format_test) {
    const boost::shared_ptr<v3d::image::Image> expected = solid({.size = glm::uvec2(2, 2), .bpp = 24, .value = 0});
    const boost::shared_ptr<v3d::image::Image> actual = solid({.size = glm::uvec2(2, 2), .bpp = 32, .value = 0});

    const v3d::image::Difference difference = v3d::image::compare(*expected, *actual, 255);
    BOOST_CHECK_EQUAL(difference.match, false);
    BOOST_CHECK(difference.reason.contains("formats"));
}

BOOST_AUTO_TEST_CASE(compare_tolerance_test) {
    const boost::shared_ptr<v3d::image::Image> expected = solid({.size = glm::uvec2(2, 2), .bpp = 24, .value = 100});
    const boost::shared_ptr<v3d::image::Image> actual = solid({.size = glm::uvec2(2, 2), .bpp = 24, .value = 100});
    // the third channel of the pixel at column 1, row 1
    (*actual)[11] = 102;

    // a difference of exactly the tolerance is a match
    const v3d::image::Difference within = v3d::image::compare(*expected, *actual, 2);
    BOOST_CHECK_EQUAL(within.match, true);

    // and one above it is not
    const v3d::image::Difference beyond = v3d::image::compare(*expected, *actual, 1);
    BOOST_CHECK_EQUAL(beyond.match, false);
}

/** 16 bit channels are compared whole, so a difference is counted in steps of 1 in 65535. **/
BOOST_AUTO_TEST_CASE(compare_16_bit_channels_test) {
    using v3d::image::Image;
    const Image expected(glm::uvec2(2, 2), Image::Format::RGB, Image::ChannelType::Integer16);
    Image actual(glm::uvec2(2, 2), Image::Format::RGB, Image::ChannelType::Integer16);
    // the second channel of the pixel at column 1, row 1
    actual.values<uint16_t>()[10] = 300;

    const v3d::image::Difference difference = v3d::image::compare(expected, actual, 299);
    BOOST_CHECK_EQUAL(difference.match, false);
    BOOST_CHECK_EQUAL(difference.delta, 300U);
    BOOST_CHECK_EQUAL(difference.column, 1U);
    BOOST_CHECK_EQUAL(difference.row, 1U);
    BOOST_CHECK_EQUAL(difference.channel, 1U);
    BOOST_CHECK_EQUAL(v3d::image::compare(expected, actual, 300).match, true);
}

/**
 * Images of one depth whose channels are of different types do not match, and neither do two of
 * float channels, which are not compared.
 **/
BOOST_AUTO_TEST_CASE(compare_channel_types_test) {
    using v3d::image::Image;
    const Image bytes(glm::uvec2(1, 1), 32);
    const Image real(glm::uvec2(1, 1), Image::Format::Grey, Image::ChannelType::Float);
    BOOST_REQUIRE_EQUAL(bytes.bpp(), real.bpp());

    const v3d::image::Difference mixed = v3d::image::compare(bytes, real, 255);
    BOOST_CHECK_EQUAL(mixed.match, false);
    BOOST_CHECK(mixed.reason.contains("formats"));

    const v3d::image::Difference floats = v3d::image::compare(real, real, 255);
    BOOST_CHECK_EQUAL(floats.match, false);
    BOOST_CHECK(floats.reason.contains("integer"));
}

BOOST_AUTO_TEST_CASE(compare_worst_pixel_test) {
    const boost::shared_ptr<v3d::image::Image> expected = solid({.size = glm::uvec2(2, 2), .bpp = 24, .value = 100});
    const boost::shared_ptr<v3d::image::Image> actual = solid({.size = glm::uvec2(2, 2), .bpp = 24, .value = 100});
    // two disagreements, so the report has to name the larger one
    (*actual)[1] = 105;
    (*actual)[10] = 60;

    const v3d::image::Difference difference = v3d::image::compare(*expected, *actual, 0);
    BOOST_CHECK_EQUAL(difference.match, false);
    BOOST_CHECK_EQUAL(difference.delta, 40U);
    BOOST_CHECK_EQUAL(difference.column, 1U);
    BOOST_CHECK_EQUAL(difference.row, 1U);
    BOOST_CHECK_EQUAL(difference.channel, 1U);

    // and says so in one line, rather than only that the images differed
    BOOST_CHECK(difference.description().contains("column 1"));
    BOOST_CHECK(difference.description().contains("row 1"));
}

};  // namespace
