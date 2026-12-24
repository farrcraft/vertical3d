/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Channels.h>
#include <api/image/Image.h>

#include <algorithm>
#include <cstdint>
#include <span>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace {

using v3d::image::Image;

template <typename Value>
void fill(Image * image, const std::vector<Value> & values) {
    BOOST_REQUIRE(image->values<Value>().size() == values.size());
    std::ranges::copy(values, image->values<Value>().begin());
}

template <typename Value>
void checkValues(const Image & image, const std::vector<Value> & expected) {
    const std::span<const Value> values = image.values<Value>();
    BOOST_TEST(values == expected, boost::test_tools::per_element());
}

// a step of 8 bits is 257 steps of 16, so 128 rounds down and 129 up
BOOST_AUTO_TEST_CASE(a_16_bit_image_is_rounded_to_8_bits_test) {
    Image source(glm::uvec2(2, 1), Image::Format::RGBA, Image::ChannelType::Integer16);
    source.alpha(Image::Alpha::Premultiplied);
    fill<std::uint16_t>(&source, { 0, 128, 129, 257, 514, 32896, 65407, 65535 });
    const boost::shared_ptr<Image> bytes = v3d::image::toBytes(source);
    BOOST_REQUIRE(bytes);
    BOOST_TEST((bytes->format() == Image::Format::RGBA));
    BOOST_TEST((bytes->alpha() == Image::Alpha::Premultiplied));
    checkValues<std::uint8_t>(*bytes, { 0, 0, 1, 1, 2, 128, 255, 255 });
}

BOOST_AUTO_TEST_CASE(an_8_bit_image_is_copied_and_a_float_one_is_not_made_bytes_test) {
    Image source(glm::uvec2(2, 1), Image::Format::Grey, Image::ChannelType::Integer8);
    fill<std::uint8_t>(&source, { 3, 200 });
    const boost::shared_ptr<Image> bytes = v3d::image::toBytes(source);
    BOOST_REQUIRE(bytes);
    BOOST_TEST(bytes->data() != source.data());
    checkValues<std::uint8_t>(*bytes, { 3, 200 });
    BOOST_TEST(!v3d::image::toBytes(Image(glm::uvec2(1, 1), Image::Format::Grey, Image::ChannelType::Half)));
    BOOST_TEST(!v3d::image::toBytes(Image(glm::uvec2(1, 1), Image::Format::Grey, Image::ChannelType::Float)));
}

BOOST_AUTO_TEST_CASE(a_grey_image_is_repeated_as_colour_at_every_depth_test) {
    Image bytes(glm::uvec2(2, 1), Image::Format::Grey, Image::ChannelType::Integer8);
    fill<std::uint8_t>(&bytes, { 3, 200 });
    checkValues<std::uint8_t>(*v3d::image::toColour(bytes), { 3, 3, 3, 200, 200, 200 });
    Image halves(glm::uvec2(2, 1), Image::Format::Grey, Image::ChannelType::Half);
    fill<std::uint16_t>(&halves, { 0x3C00, 0xBC00 });
    checkValues<std::uint16_t>(*v3d::image::toColour(halves), { 0x3C00, 0x3C00, 0x3C00, 0xBC00, 0xBC00, 0xBC00 });
    Image floats(glm::uvec2(2, 1), Image::Format::Grey, Image::ChannelType::Float);
    fill<float>(&floats, { -1.0F, 9.5F });
    checkValues<float>(*v3d::image::toColour(floats), { -1.0F, -1.0F, -1.0F, 9.5F, 9.5F, 9.5F });
}

BOOST_AUTO_TEST_CASE(a_colour_image_is_copied_as_it_is_test) {
    Image source(glm::uvec2(1, 1), Image::Format::RGBA, Image::ChannelType::Integer8);
    source.alpha(Image::Alpha::Premultiplied);
    fill<std::uint8_t>(&source, { 1, 2, 3, 4 });
    const boost::shared_ptr<Image> colour = v3d::image::toColour(source);
    BOOST_TEST((colour->format() == Image::Format::RGBA));
    BOOST_TEST((colour->alpha() == Image::Alpha::Premultiplied));
    checkValues<std::uint8_t>(*colour, { 1, 2, 3, 4 });
}

};  // namespace
