/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Channels.h>
#include <api/image/Image.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

#include <boost/test/unit_test.hpp>

namespace {

BOOST_AUTO_TEST_CASE(image_test) {
    const v3d::image::Image img24(glm::uvec2(2, 4), 24);
    BOOST_CHECK_EQUAL((img24.format() == v3d::image::Image::Format::RGB), true);

    const v3d::image::Image img32(glm::uvec2(1, 5), 32);
    BOOST_CHECK_EQUAL((img32.format() == v3d::image::Image::Format::RGBA), true);

    BOOST_CHECK_EQUAL(img24.width(), 2U);
    BOOST_CHECK_EQUAL(img24.height(), 4U);
    BOOST_CHECK_EQUAL(img24.bpp(), 24U);

    v3d::image::Image img(glm::uvec2(2, 2), 24);

    // pixel data starts zeroed
    BOOST_CHECK_EQUAL(img[3], 0);
    img[0] = 3;
    BOOST_CHECK_EQUAL(img[0], 3);

    // and data() is the same storage the subscript reaches
    BOOST_CHECK_EQUAL(img.data()[0], 3);
}

/**
 * An image owns its buffer and frees it, so the compiler refuses a copy rather than the
 * program freeing it twice. crop() is how a copy is actually made.
 *
 * Stated here rather than in a case, because the check is the build: a copy constructor put
 * back by hand fails to compile at this line instead of failing a run somewhere else.
 **/
static_assert(!std::is_copy_constructible<v3d::image::Image>::value,
    "copying an image would free its buffer twice");
static_assert(!std::is_copy_assignable<v3d::image::Image>::value,
    "assigning an image would free its buffer twice");

/**
 * format() is the channel count, and follows the depth the image was made with.
 **/
BOOST_AUTO_TEST_CASE(image_format_follows_depth_test) {
    // a texture atlas packed at depth 1 is this
    const v3d::image::Image grey(glm::uvec2(4, 4), 8);
    BOOST_CHECK((grey.format() == v3d::image::Image::Format::Grey));

    const v3d::image::Image colour(glm::uvec2(2, 2), 24);
    BOOST_CHECK((colour.format() == v3d::image::Image::Format::RGB));
    const v3d::image::Image alpha(glm::uvec2(2, 2), 32);
    BOOST_CHECK((alpha.format() == v3d::image::Image::Format::RGBA));
}

/**
 * An image of each channel type has the depth, the size and the zeroed channels its type and
 * format give, and one made from a depth alone has 8 bit channels.
 **/
BOOST_AUTO_TEST_CASE(image_holds_each_channel_type_test) {
    using v3d::image::Image;
    BOOST_CHECK((Image(glm::uvec2(1, 1), 32).channelType() == Image::ChannelType::Integer8));

    struct Expectation {
        Image::ChannelType type;
        std::size_t bytes;
    };
    const Expectation types[] = {
        { Image::ChannelType::Integer8, 1 },
        { Image::ChannelType::Integer16, 2 },
        { Image::ChannelType::Half, 2 },
        { Image::ChannelType::Float, 4 }
    };
    for (const Expectation& expected : types) {
        for (const Image::Format format : { Image::Format::Grey, Image::Format::RGB, Image::Format::RGBA }) {
            const std::size_t channels = static_cast<std::size_t>(format);
            BOOST_TEST_CONTEXT(channels << " channels of " << expected.bytes << " bytes") {
                const Image image(glm::uvec2(3, 2), format, expected.type);
                BOOST_CHECK((image.format() == format));
                BOOST_CHECK((image.channelType() == expected.type));
                BOOST_CHECK_EQUAL(image.channelBytes(), expected.bytes);
                BOOST_CHECK_EQUAL(image.bpp(), channels * expected.bytes * 8);
                BOOST_CHECK_EQUAL(image.size(), 6 * channels * expected.bytes);
                const std::span<const unsigned char> bytes(image.data(), image.size());
                BOOST_CHECK(std::ranges::all_of(bytes, [](unsigned char byte) { return byte == 0; }));
            }
        }
    }
}

/**
 * values() reads and writes the storage data() gives, one value a channel, and gives nothing for a
 * value of another width.
 **/
BOOST_AUTO_TEST_CASE(image_values_are_its_channels_test) {
    using v3d::image::Image;
    Image image(glm::uvec2(2, 1), Image::Format::RGB, Image::ChannelType::Integer16);
    BOOST_REQUIRE_EQUAL(image.values<std::uint16_t>().size(), 6U);
    image.values<std::uint16_t>()[5] = 0xABCD;
    const Image& same = image;
    BOOST_CHECK_EQUAL(same.values<std::uint16_t>()[5], 0xABCD);
    BOOST_CHECK_EQUAL(image[10] + image[11], 0xAB + 0xCD);
    BOOST_CHECK(image.values<std::uint8_t>().empty());
    BOOST_CHECK(same.values<float>().empty());
}

/**
 * swapRedBlue() exchanges red and blue and copies an alpha unchanged, in place or into another
 * buffer.
 **/
BOOST_AUTO_TEST_CASE(image_swap_red_blue_test) {
    const unsigned char pixels[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    unsigned char swapped[8] = {};
    v3d::image::swapRedBlue(pixels, swapped, {.pixels = 2, .channels = 4});
    const unsigned char expected[8] = { 3, 2, 1, 4, 7, 6, 5, 8 };
    BOOST_CHECK_EQUAL_COLLECTIONS(swapped, swapped + 8, expected, expected + 8);

    unsigned char inPlace[6] = { 1, 2, 3, 4, 5, 6 };
    v3d::image::swapRedBlue(inPlace, inPlace, {.pixels = 2, .channels = 3});
    const unsigned char turned[6] = { 3, 2, 1, 6, 5, 4 };
    BOOST_CHECK_EQUAL_COLLECTIONS(inPlace, inPlace + 6, turned, turned + 6);
}

};  // namespace
