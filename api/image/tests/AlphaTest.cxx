/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Channels.h>

#include <api/image/Image.h>

#include <array>
#include <cstddef>

#include <boost/test/unit_test.hpp>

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
