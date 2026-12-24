/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/image/Writer.h>
#include <api/image/production/Encode.h>
#include <api/image/production/Picture.h>
#include <api/image/production/Read.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <fstream>
#include <ios>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/gtc/packing.hpp>
#include <glm/vec2.hpp>

namespace {

namespace production = v3d::image::production;

using v3d::image::Image;

/** Two texels of red, green, blue and alpha. **/
const std::vector<std::uint8_t> & bytes() {
    static const std::vector<std::uint8_t> values = { 200, 100, 7, 255, 10, 20, 30, 128 };
    return values;
}

/** An image of two texels, its channels given in order. **/
template <typename Value>
boost::shared_ptr<Image> made(Image::Format format, Image::ChannelType type, const std::vector<Value> & values) {
    const auto out = boost::make_shared<Image>(glm::uvec2(2, 1), format, type);
    BOOST_REQUIRE(out->values<Value>().size() == values.size());
    std::ranges::copy(values, out->values<Value>().begin());
    return out;
}

/** Encode an image, write it to a file, and read it back. **/
production::Picture written(const Image & image, const std::string & kind, const std::string & space = {}) {
    const v3d::image::Encoded encoded = production::encode(image, kind, space);
    BOOST_REQUIRE_MESSAGE(encoded.has_value(), (encoded ? std::string() : encoded.error().reason));
    const std::string file = "encoded." + kind;
    {
        std::ofstream out(file, std::ios::binary);
        out.write(encoded->data(), static_cast<std::streamsize>(encoded->size()));
    }
    std::expected<production::Picture, v3d::type::Failure> read = production::read(file);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().reason));
    return *read;
}

template <typename Value>
void checkValues(const Image & image, const std::vector<Value> & expected) {
    const std::span<const Value> values = image.values<Value>();
    BOOST_TEST(values == expected, boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(a_byte_image_comes_back_from_each_format_that_loses_nothing_test) {
    const boost::shared_ptr<Image> image = made(Image::Format::RGBA, Image::ChannelType::Integer8, bytes());
    for (const std::string kind : { "bmp", "png", "tga", "tif", "tiff" }) {
        BOOST_TEST_CONTEXT(kind) {
            const production::Picture back = written(*image, kind);
            BOOST_TEST((back.image->alpha() == Image::Alpha::Straight));
            checkValues(*back.image, bytes());
        }
    }
}

BOOST_AUTO_TEST_CASE(a_grey_image_is_written_grey_test) {
    const std::vector<std::uint8_t> values = { 200, 10 };
    const boost::shared_ptr<Image> image = made(Image::Format::Grey, Image::ChannelType::Integer8, values);
    for (const std::string kind : { "png", "tga", "tif" }) {
        BOOST_TEST_CONTEXT(kind) {
            const production::Picture back = written(*image, kind);
            BOOST_REQUIRE((back.image->format() == Image::Format::Grey));
            checkValues(*back.image, values);
        }
    }
    // a bmp is always read as colour
    checkValues(*written(*image, "bmp").image, std::vector<std::uint8_t> { 200, 200, 200, 10, 10, 10 });
    BOOST_TEST((written(*image, "exr").image->format() == Image::Format::Grey));
    BOOST_TEST((written(*image, "hdr").image->format() == Image::Format::RGB));
}

BOOST_AUTO_TEST_CASE(a_16_bit_image_keeps_its_depth_where_the_format_has_it_test) {
    const std::vector<std::uint16_t> values = { 65535, 300, 257 * 9, 128, 129, 0 };
    const boost::shared_ptr<Image> image = made(Image::Format::RGB, Image::ChannelType::Integer16, values);
    checkValues(*written(*image, "png").image, values);
    checkValues(*written(*image, "tif").image, values);
    // each is rounded to the nearest of 257 steps
    checkValues(*written(*image, "tga").image, std::vector<std::uint8_t> { 255, 1, 9, 0, 1, 0 });
    const production::Picture back = written(*image, "exr");
    BOOST_REQUIRE((back.image->channelType() == Image::ChannelType::Float));
    BOOST_TEST(back.image->values<float>()[1] == 300.0F / 65535.0F, boost::test_tools::tolerance(1.0e-6F));
}

BOOST_AUTO_TEST_CASE(halves_and_floats_are_written_as_they_are_test) {
    const std::vector<float> values = { -0.5F, 4.0F, 0.1F, 100000.0F, 0.0F, 1.0F };
    const boost::shared_ptr<Image> image = made(Image::Format::RGB, Image::ChannelType::Float, values);
    checkValues(*written(*image, "exr").image, values);
    checkValues(*written(*image, "tif").image, values);
    const std::vector<std::uint16_t> bits = { glm::packHalf1x16(-0.5F), glm::packHalf1x16(4.0F) };
    const boost::shared_ptr<Image> halves = made(Image::Format::Grey, Image::ChannelType::Half, bits);
    checkValues(*written(*halves, "exr").image, bits);
    checkValues(*written(*halves, "tif").image, bits);
}

BOOST_AUTO_TEST_CASE(a_format_of_integers_refuses_halves_and_floats_test) {
    const boost::shared_ptr<Image> image = made(Image::Format::Grey, Image::ChannelType::Float, std::vector<float> { 0.0F, 1.0F });
    for (const std::string_view kind : { "bmp", "jpg", "png", "tga" }) {
        const v3d::image::Encoded encoded = production::encode(*image, kind, "");
        BOOST_REQUIRE(!encoded.has_value());
        BOOST_TEST(encoded.error().reason == "a " + std::string(kind) + " holds integers, and the image holds halves or floats");
    }
}

// An exr holds premultiplied colour, and the image given is left as it was
BOOST_AUTO_TEST_CASE(a_straight_image_is_multiplied_by_its_alpha_for_an_exr_test) {
    const std::vector<float> values = { 1.0F, 0.5F, 2.0F, 0.5F, 0.25F, 0.5F, 1.0F, 1.0F };
    const boost::shared_ptr<Image> image = made(Image::Format::RGBA, Image::ChannelType::Float, values);
    const production::Picture back = written(*image, "exr");
    BOOST_TEST((back.image->alpha() == Image::Alpha::Premultiplied));
    checkValues(*back.image, std::vector<float> { 0.5F, 0.25F, 1.0F, 0.5F, 0.25F, 0.5F, 1.0F, 1.0F });
    checkValues(*image, values);
    BOOST_TEST((image->alpha() == Image::Alpha::Straight));
}

BOOST_AUTO_TEST_CASE(a_premultiplied_image_is_divided_by_its_alpha_for_a_png_and_kept_for_a_tif_test) {
    const std::vector<std::uint8_t> values = { 200, 100, 7, 255, 64, 0, 128, 128 };
    const boost::shared_ptr<Image> image = made(Image::Format::RGBA, Image::ChannelType::Integer8, values);
    image->alpha(Image::Alpha::Premultiplied);
    checkValues(*written(*image, "png").image, std::vector<std::uint8_t> { 200, 100, 7, 255, 128, 0, 255, 128 });
    const production::Picture back = written(*image, "tif");
    BOOST_TEST((back.image->alpha() == Image::Alpha::Premultiplied));
    checkValues(*back.image, values);
}

BOOST_AUTO_TEST_CASE(a_jpg_and_an_hdr_are_written_without_the_alpha_test) {
    const boost::shared_ptr<Image> image = made(Image::Format::RGBA, Image::ChannelType::Integer8, std::vector<std::uint8_t> { 128, 128, 128, 0, 128, 128, 128, 9 });
    for (const std::string kind : { "jpg", "hdr" }) {
        BOOST_TEST_CONTEXT(kind) {
            BOOST_TEST((written(*image, kind).image->format() == Image::Format::RGB));
        }
    }
    const production::Picture back = written(*image, "jpg");
    for (const std::uint8_t value : back.image->values<std::uint8_t>()) {
        BOOST_TEST(std::abs(static_cast<int>(value) - 128) <= 1);
    }
}

BOOST_AUTO_TEST_CASE(the_space_given_is_the_one_the_file_states_test) {
    const boost::shared_ptr<Image> image = made(Image::Format::RGB, Image::ChannelType::Integer16, std::vector<std::uint16_t> { 1, 2, 3, 4, 5, 6 });
    for (const std::string space : { "lin_ap1_scene", "lin_rec709_scene", "srgb_rec709_scene", "data" }) {
        BOOST_TEST(written(*image, "exr", space).header.colourSpace == space);
    }
    BOOST_TEST(written(*image, "exr").header.colourSpace.empty());
    BOOST_TEST(written(*image, "png", "srgb_rec709_scene").header.colourSpace == "srgb_rec709_scene");
    BOOST_TEST(written(*image, "png", "pq_rec2020_display").header.colourSpace == "pq_rec2020_display");
    BOOST_TEST(written(*image, "tif", "srgb_rec709_scene").header.colourSpace == "srgb_rec709_scene");
    BOOST_TEST(written(*image, "tif", "lin_ap1_scene").header.colourSpace.empty());
}

BOOST_AUTO_TEST_CASE(what_cannot_be_encoded_says_why_test) {
    const Image nothing;
    BOOST_TEST(production::encode(nothing, "png", "").error().reason == "an image with no texels cannot be encoded");
    const boost::shared_ptr<Image> image = made(Image::Format::RGBA, Image::ChannelType::Integer8, bytes());
    for (const std::string_view kind : { "psd", "dds", "gif", "" }) {
        BOOST_TEST(!production::writes(kind));
        BOOST_TEST(production::encode(*image, kind, "").error().reason == "nothing encodes the image format " + std::string(kind));
    }
}

};  // namespace
