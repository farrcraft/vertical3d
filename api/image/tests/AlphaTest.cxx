/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Channels.h>

#include <api/image/Image.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include <boost/test/unit_test.hpp>

#include <glm/gtc/packing.hpp>
#include <glm/vec2.hpp>

namespace {

/** One texel of each kind premultiplying treats apart: opaque, half, faint and transparent. **/
constexpr std::array<unsigned char, 16> straight = {
    200, 100, 50, 255,
    200, 100, 51, 128,
    255, 255, 255, 3,
    90, 180, 240, 0,
};

/** The same texels premultiplied, each colour times its alpha over 255, rounded. **/
constexpr std::array<unsigned char, 16> premultiplied = {
    200, 100, 50, 255,
    100, 50, 26, 128,
    3, 3, 3, 3,
    0, 0, 0, 0,
};

/** A straight image is multiplied by its alpha, rounded, and marked premultiplied. **/
BOOST_AUTO_TEST_CASE(premultiply_multiplies_each_colour_by_its_alpha_test) {
    v3d::image::Image image(glm::uvec2(4, 1), 32);
    for (std::size_t i = 0; i < straight.size(); ++i) {
        image[static_cast<unsigned int>(i)] = straight[i];
    }
    BOOST_TEST((image.alpha() == v3d::image::Image::Alpha::Straight));
    v3d::image::premultiply(&image);
    BOOST_TEST((image.alpha() == v3d::image::Image::Alpha::Premultiplied));
    for (std::size_t i = 0; i < premultiplied.size(); ++i) {
        BOOST_TEST_CONTEXT("byte " << i) {
            BOOST_TEST(image[static_cast<unsigned int>(i)] == premultiplied[i]);
        }
    }

    // a second call finds the mark and changes nothing
    v3d::image::premultiply(&image);
    BOOST_TEST(image[4] == 100);
}

/**
 * A premultiplied image is divided by its alpha and marked straight. An opaque texel comes back
 * exactly, a half one within a step, and a transparent one black.
 **/
BOOST_AUTO_TEST_CASE(unpremultiply_divides_each_colour_by_its_alpha_test) {
    v3d::image::Image image(glm::uvec2(4, 1), 32);
    for (std::size_t i = 0; i < premultiplied.size(); ++i) {
        image[static_cast<unsigned int>(i)] = premultiplied[i];
    }
    image.alpha(v3d::image::Image::Alpha::Premultiplied);
    v3d::image::unpremultiply(&image);
    BOOST_TEST((image.alpha() == v3d::image::Image::Alpha::Straight));
    for (unsigned int i = 0; i < 4; ++i) {
        BOOST_TEST(image[i] == straight[i]);
    }
    BOOST_TEST(image[4] == 199);
    BOOST_TEST(image[5] == 100);
    BOOST_TEST(image[6] == 52);
    BOOST_TEST(image[8] == 255);
    BOOST_TEST(image[12] == 0);
    BOOST_TEST(image[15] == 0);
}

/** 16 bit channels are multiplied and divided in their own range, up to the largest value. **/
BOOST_AUTO_TEST_CASE(premultiply_takes_16_bit_channels_test) {
    using v3d::image::Image;
    Image image(glm::uvec2(3, 1), Image::Format::RGBA, Image::ChannelType::Integer16);
    const std::array<std::uint16_t, 12> given = { 65535, 1000, 0, 65535, 65535, 40000, 3, 32768, 500, 600, 700, 0 };
    const std::span<std::uint16_t> values = image.values<std::uint16_t>();
    std::ranges::copy(given, values.begin());

    v3d::image::premultiply(&image);
    BOOST_TEST((image.alpha() == Image::Alpha::Premultiplied));
    const std::array<std::uint16_t, 12> multiplied = { 65535, 1000, 0, 65535, 32768, 20000, 2, 32768, 0, 0, 0, 0 };
    BOOST_CHECK_EQUAL_COLLECTIONS(values.begin(), values.end(), multiplied.begin(), multiplied.end());

    values[6] = 40000;  // above its alpha, so it comes back as white
    v3d::image::unpremultiply(&image);
    BOOST_TEST((image.alpha() == Image::Alpha::Straight));
    const std::array<std::uint16_t, 12> divided = { 65535, 1000, 0, 65535, 65535, 39999, 65535, 32768, 0, 0, 0, 0 };
    BOOST_CHECK_EQUAL_COLLECTIONS(values.begin(), values.end(), divided.begin(), divided.end());
}

/** Float channels are multiplied and divided as they are, and a colour above 1 is kept. **/
BOOST_AUTO_TEST_CASE(premultiply_takes_float_channels_test) {
    using v3d::image::Image;
    Image image(glm::uvec2(2, 1), Image::Format::RGBA, Image::ChannelType::Float);
    const std::array<float, 8> given = { 4.0F, 0.5F, -1.0F, 0.25F, 2.0F, 3.0F, 4.0F, 0.0F };
    const std::span<float> values = image.values<float>();
    std::ranges::copy(given, values.begin());

    v3d::image::premultiply(&image);
    const std::array<float, 8> multiplied = { 1.0F, 0.125F, -0.25F, 0.25F, 0.0F, 0.0F, 0.0F, 0.0F };
    BOOST_CHECK_EQUAL_COLLECTIONS(values.begin(), values.end(), multiplied.begin(), multiplied.end());

    v3d::image::unpremultiply(&image);
    const std::array<float, 8> divided = { 4.0F, 0.5F, -1.0F, 0.25F, 0.0F, 0.0F, 0.0F, 0.0F };
    BOOST_CHECK_EQUAL_COLLECTIONS(values.begin(), values.end(), divided.begin(), divided.end());
}

/** Half channels are changed as floats, and one too large for a half is held to the largest. **/
BOOST_AUTO_TEST_CASE(premultiply_takes_half_channels_test) {
    using v3d::image::Image;
    Image image(glm::uvec2(1, 1), Image::Format::RGBA, Image::ChannelType::Half);
    const std::span<std::uint16_t> values = image.values<std::uint16_t>();
    const std::array<float, 4> given = { 4.0F, 0.5F, 60000.0F, 0.25F };
    std::ranges::transform(given, values.begin(), [](float value) { return glm::packHalf1x16(value); });

    v3d::image::premultiply(&image);
    BOOST_TEST(glm::unpackHalf1x16(values[0]) == 1.0F);
    BOOST_TEST(glm::unpackHalf1x16(values[1]) == 0.125F);
    BOOST_TEST(glm::unpackHalf1x16(values[3]) == 0.25F);

    values[2] = glm::packHalf1x16(60000.0F);
    v3d::image::unpremultiply(&image);
    BOOST_TEST(glm::unpackHalf1x16(values[0]) == 4.0F);
    BOOST_TEST(glm::unpackHalf1x16(values[1]) == 0.5F);
    BOOST_TEST(glm::unpackHalf1x16(values[2]) == 65504.0F);
}

/** An image with no alpha channel is straight, and neither call changes it. **/
BOOST_AUTO_TEST_CASE(an_image_with_no_alpha_is_left_alone_test) {
    v3d::image::Image image(glm::uvec2(2, 1), 24);
    image[0] = 200;
    v3d::image::premultiply(&image);
    BOOST_TEST((image.alpha() == v3d::image::Image::Alpha::Straight));
    BOOST_TEST(image[0] == 200);

    v3d::image::premultiply(nullptr);
    v3d::image::unpremultiply(nullptr);
}

};  // namespace
