/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Factory.h>
#include <api/image/Image.h>
#include <api/image/Reader.h>
#include <api/image/production/Header.h>
#include <api/image/production/Picture.h>
#include <api/image/production/Read.h>
#include <api/type/Failure.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <vector>

#include <boost/filesystem/operations.hpp>
#include <boost/test/unit_test.hpp>

#include <glm/gtc/packing.hpp>
#include <glm/vec2.hpp>

namespace {

namespace production = v3d::image::production;

using v3d::image::Image;

/** The size every fixture made for this library has. **/
constexpr std::uint32_t WIDTH = 3;
constexpr std::uint32_t HEIGHT = 2;

/** What a fixture is expected to say of itself. **/
struct Expected {
    std::string file;
    std::string kind;
    Image::Format format;
    Image::ChannelType type;
    std::uint32_t channels;
    std::string space;
    Image::Alpha alpha = Image::Alpha::Straight;
};

constexpr Image::Format GREY = Image::Format::Grey;
constexpr Image::Format RGB = Image::Format::RGB;
constexpr Image::Format RGBA = Image::Format::RGBA;
constexpr Image::ChannelType BYTE = Image::ChannelType::Integer8;
constexpr Image::ChannelType WORD = Image::ChannelType::Integer16;
constexpr Image::ChannelType HALF = Image::ChannelType::Half;
constexpr Image::ChannelType FLOAT = Image::ChannelType::Float;
constexpr Image::Alpha PREMULTIPLIED = Image::Alpha::Premultiplied;

/** Every fixture whose values the generator's own rule gives. **/
const std::vector<Expected> & fixtures() {
    static const std::vector<Expected> every = {
        { .file = "rgb8_srgb.tif", .kind = "tif", .format = RGB, .type = BYTE, .channels = 3, .space = "srgb_rec709_scene" },
        { .file = "grey8.tif", .kind = "tif", .format = GREY, .type = BYTE, .channels = 1, .space = "" },
        { .file = "grey_alpha8.tif", .kind = "tif", .format = RGBA, .type = BYTE, .channels = 2, .space = "" },
        { .file = "rgba8_premultiplied.tif", .kind = "tif", .format = RGBA, .type = BYTE, .channels = 4, .space = "", .alpha = PREMULTIPLIED },
        { .file = "rgba16.tif", .kind = "tif", .format = RGBA, .type = WORD, .channels = 4, .space = "" },
        { .file = "rgb_half.tif", .kind = "tif", .format = RGB, .type = HALF, .channels = 3, .space = "" },
        { .file = "grey_float.tif", .kind = "tif", .format = GREY, .type = FLOAT, .channels = 1, .space = "" },
        { .file = "rgba_half.exr", .kind = "exr", .format = RGBA, .type = HALF, .channels = 4, .space = "", .alpha = PREMULTIPLIED },
        { .file = "rgb_float_acescg.exr", .kind = "exr", .format = RGB, .type = FLOAT, .channels = 3, .space = "lin_ap1_scene" },
        { .file = "rgb_half_unnamed.exr", .kind = "exr", .format = RGB, .type = HALF, .channels = 3, .space = "" },
        { .file = "rgb_half_srgb.exr", .kind = "exr", .format = RGB, .type = HALF, .channels = 3, .space = "srgb_rec709_scene" },
        { .file = "rgb_half_data.exr", .kind = "exr", .format = RGB, .type = HALF, .channels = 3, .space = "data" },
        { .file = "grey_half.exr", .kind = "exr", .format = GREY, .type = HALF, .channels = 1, .space = "" },
        { .file = "layers.exr", .kind = "exr", .format = RGB, .type = HALF, .channels = 3, .space = "" },
        { .file = "rgb8.psd", .kind = "psd", .format = RGB, .type = BYTE, .channels = 3, .space = "" },
        { .file = "rgb16.psd", .kind = "psd", .format = RGB, .type = WORD, .channels = 3, .space = "" },
        { .file = "grey8.psd", .kind = "psd", .format = GREY, .type = BYTE, .channels = 1, .space = "" },
        { .file = "rgba8.dds", .kind = "dds", .format = RGBA, .type = BYTE, .channels = 4, .space = "" },
        { .file = "grey8.tga", .kind = "tga", .format = GREY, .type = BYTE, .channels = 1, .space = "" },
        { .file = "grey_alpha8.tga", .kind = "tga", .format = RGBA, .type = BYTE, .channels = 2, .space = "" },
        { .file = "rgba8.tga", .kind = "tga", .format = RGBA, .type = BYTE, .channels = 4, .space = "" },
        { .file = "rgba8_premultiplied.tga", .kind = "tga", .format = RGBA, .type = BYTE, .channels = 4, .space = "", .alpha = PREMULTIPLIED },
        { .file = "grey_alpha8.png", .kind = "png", .format = RGBA, .type = BYTE, .channels = 2, .space = "srgb_rec709_scene" },
        { .file = "rgb8_gamma22.png", .kind = "png", .format = RGB, .type = BYTE, .channels = 3, .space = "srgb_rec709_scene" },
        { .file = "rgb16_linear.png", .kind = "png", .format = RGB, .type = WORD, .channels = 3, .space = "lin_rec709_scene" },
        { .file = "rgb16_rec2100_pq.png", .kind = "png", .format = RGB, .type = WORD, .channels = 3, .space = "pq_rec2020_display" },
    };
    return every;
}

/** The value the fixtures' generator gives a channel, as a float whatever the type. **/
float valueOf(Image::ChannelType type, std::size_t channel, const glm::uvec2 & texel) {
    const auto across = static_cast<float>(texel.x);
    const auto down = static_cast<float>(texel.y);
    if (type == HALF || type == FLOAT) {
        const float values[] = { (0.5F * across) - 0.25F, 4.0F * down, 0.125F, 1.0F - (0.25F * across) };
        return values[channel];
    }
    const float bytes[] = { 10.0F + (40.0F * across), 20.0F + (90.0F * down), 7.0F, 255.0F - (64.0F * across) };
    if (type == BYTE) {
        return bytes[channel];
    }
    return (bytes[channel] * 257.0F) + (channel == 3 ? 0.0F : 3.0F);
}

/** An image's channels as floats, an integer keeping its own value. **/
std::vector<float> valuesOf(const Image & image) {
    std::vector<float> out;
    const auto each = [&out](const auto & values, const auto & asFloat) {
        std::ranges::transform(values, std::back_inserter(out), asFloat);
    };
    switch (image.channelType()) {
    case BYTE:
        each(image.values<std::uint8_t>(), [](std::uint8_t value) { return static_cast<float>(value); });
        break;
    case WORD:
        each(image.values<std::uint16_t>(), [](std::uint16_t value) { return static_cast<float>(value); });
        break;
    case HALF:
        each(image.values<std::uint16_t>(), [](std::uint16_t bits) { return glm::unpackHalf1x16(bits); });
        break;
    case FLOAT:
        each(image.values<float>(), [](float value) { return value; });
        break;
    }
    return out;
}

/** The values the generator gives a fixture, in the order its image holds them. **/
std::vector<float> generated(const Expected & expected) {
    std::vector<float> out;
    const bool grey = expected.channels < 3;
    for (std::uint32_t y = 0; y < HEIGHT; ++y) {
        for (std::uint32_t x = 0; x < WIDTH; ++x) {
            for (std::size_t channel = 0; channel < static_cast<std::size_t>(expected.format); ++channel) {
                out.push_back(valueOf(expected.type, grey && channel < 3 ? 0 : channel, glm::uvec2(x, y)));
            }
        }
    }
    return out;
}

void checkHeader(const production::Header & header, const Expected & expected) {
    BOOST_TEST(header.size.x == WIDTH);
    BOOST_TEST(header.size.y == HEIGHT);
    BOOST_TEST(header.kind == expected.kind);
    BOOST_TEST((header.format == expected.format));
    BOOST_TEST((header.type == expected.type));
    BOOST_TEST((header.alpha == expected.alpha));
    BOOST_TEST(header.channels == expected.channels);
    BOOST_TEST(header.colourSpace == expected.space);
}

/** Why a file is not read, or nothing when it is. **/
std::string refusalOf(const std::string & file) {
    const std::expected<production::Picture, v3d::type::Failure> read = production::read(file);
    return read ? std::string() : read.error().reason;
}

BOOST_AUTO_TEST_CASE(each_format_and_depth_reads_its_texels_and_its_space_test) {
    for (const Expected & expected : fixtures()) {
        BOOST_TEST_CONTEXT(expected.file) {
            const std::expected<production::Picture, v3d::type::Failure> read = production::read("production/" + expected.file);
            BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().reason));
            checkHeader(read->header, expected);
            BOOST_TEST((read->image->format() == expected.format));
            BOOST_TEST((read->image->channelType() == expected.type));
            BOOST_TEST((read->image->alpha() == expected.alpha));
            BOOST_TEST(valuesOf(*read->image) == generated(expected), boost::test_tools::per_element());
        }
    }
}

BOOST_AUTO_TEST_CASE(a_header_says_what_reading_the_file_does_test) {
    for (const Expected & expected : fixtures()) {
        BOOST_TEST_CONTEXT(expected.file) {
            const std::expected<production::Header, v3d::type::Failure> header = production::readHeader("production/" + expected.file);
            BOOST_REQUIRE(header.has_value());
            checkHeader(*header, expected);
        }
    }
}

// a shared exponent keeps each of these values whole
BOOST_AUTO_TEST_CASE(an_hdr_reads_as_floats_of_linear_rec_709_test) {
    const std::expected<production::Picture, v3d::type::Failure> read = production::read("production/rgb.hdr");
    BOOST_REQUIRE(read.has_value());
    BOOST_TEST(read->header.kind == "hdr");
    BOOST_TEST(read->header.colourSpace == "lin_rec709_scene");
    BOOST_REQUIRE((read->image->channelType() == FLOAT));
    const std::vector<float> expected = {
        0.5F, 0.0F, 0.125F, 1.0F, 0.0F, 0.125F, 1.5F, 0.0F, 0.125F,
        0.5F, 4.0F, 0.125F, 1.0F, 4.0F, 0.125F, 1.5F, 4.0F, 0.125F,
    };
    BOOST_TEST(valuesOf(*read->image) == expected, boost::test_tools::tolerance(0.02F) << boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(chromaticities_of_no_known_space_are_told_from_none_test) {
    BOOST_TEST(production::readHeader("production/rgb_half_unnamed.exr").value().unnamedSpace);
    BOOST_TEST(!production::readHeader("production/rgba_half.exr").value().unnamedSpace);
    BOOST_TEST(!production::readHeader("production/rgb_float_acescg.exr").value().unnamedSpace);
}

// both libraries read a png, bmp or tga of colour to the same values
BOOST_AUTO_TEST_CASE(a_file_the_image_library_reads_gives_the_same_texels_test) {
    v3d::image::Factory factory(v3d::image::Reader::Depth::Stored);
    for (const char * const name : { "2x2x24_blue.png", "2x2x48_rgb.png", "2x2x64_rgba.png", "2x2x24_red.bmp", "2x2x32_green.bmp", "2x2x24_blue.tga", "2x2x24_rows.tga" }) {
        BOOST_TEST_CONTEXT(name) {
            const std::string file = std::string("data/") + name;
            const v3d::image::Decoded own = factory.read(file);
            const std::expected<production::Picture, v3d::type::Failure> read = production::read(file);
            BOOST_REQUIRE(own.has_value());
            BOOST_REQUIRE(read.has_value());
            BOOST_REQUIRE(((*own)->format() == read->image->format()));
            BOOST_REQUIRE(((*own)->channelType() == read->image->channelType()));
            BOOST_TEST(valuesOf(**own) == valuesOf(*read->image), boost::test_tools::per_element());
        }
    }
}

// two decoders of a jpeg may round apart by a value or two
BOOST_AUTO_TEST_CASE(a_jpeg_reads_as_srgb_colour_test) {
    v3d::image::Factory factory;
    const v3d::image::Decoded own = factory.read("data/2x2x24_green.jpg");
    const std::expected<production::Picture, v3d::type::Failure> read = production::read("data/2x2x24_green.jpg");
    BOOST_REQUIRE(own.has_value());
    BOOST_REQUIRE(read.has_value());
    BOOST_TEST(read->header.kind == "jpg");
    BOOST_TEST(read->header.colourSpace == "srgb_rec709_scene");
    const std::vector<float> theirs = valuesOf(**own);
    const std::vector<float> ours = valuesOf(*read->image);
    BOOST_REQUIRE(theirs.size() == ours.size());
    for (std::size_t i = 0; i < ours.size(); ++i) {
        BOOST_TEST(std::abs(ours[i] - theirs[i]) <= 2.0F);
    }
}

BOOST_AUTO_TEST_CASE(a_file_is_told_by_its_contents_when_its_extension_does_not_test) {
    const boost::filesystem::path copy = "renamed.picture";
    boost::filesystem::copy_file("production/rgba16.tif", copy, boost::filesystem::copy_options::overwrite_existing);
    const std::expected<production::Header, v3d::type::Failure> header = production::readHeader(copy.string());
    BOOST_REQUIRE(header.has_value());
    BOOST_TEST(header->kind == "tif");
}

/** The value the merged pictures of the layered fixtures have, 0 where they are clear. **/
float mergedOf(Image::ChannelType type, std::size_t channel, const glm::uvec2 & texel) {
    if (texel.x >= 4) {
        return 0.0F;
    }
    const float byte = 20.0F + (40.0F * static_cast<float>(texel.x)) + (10.0F * static_cast<float>(texel.y)) + (5.0F * static_cast<float>(channel));
    switch (type) {
    case WORD:
        return channel == 3 ? 65535.0F : (byte * 257.0F) + 3.0F;
    case FLOAT:
        return channel == 3 ? 1.0F : (byte / 128.0F) - 0.25F;
    default:
        return channel == 3 ? 255.0F : byte;
    }
}

// OpenImageIO refuses a file with a group, whose records have no size
BOOST_AUTO_TEST_CASE(a_layered_file_with_a_group_reads_as_its_merged_picture_test) {
    const std::vector<Expected> files = {
        { .file = "merged8.psd", .kind = "psd", .format = RGB, .type = BYTE, .channels = 3, .space = "" },
        { .file = "merged16.psb", .kind = "psd", .format = RGB, .type = WORD, .channels = 3, .space = "" },
        { .file = "merged_grey16.psd", .kind = "psd", .format = GREY, .type = WORD, .channels = 1, .space = "" },
        { .file = "merged_alpha8.psb", .kind = "psd", .format = RGBA, .type = BYTE, .channels = 4, .space = "" },
        { .file = "merged_alpha16.psd", .kind = "psd", .format = RGBA, .type = WORD, .channels = 4, .space = "" },
        { .file = "merged_alpha32.psb", .kind = "psd", .format = RGBA, .type = FLOAT, .channels = 4, .space = "" },
        { .file = "merged_grey_alpha8.psd", .kind = "psd", .format = RGBA, .type = BYTE, .channels = 2, .space = "" },
    };
    for (const Expected & expected : files) {
        BOOST_TEST_CONTEXT(expected.file) {
            const std::string file = "production/layers/" + expected.file;
            const std::expected<production::Header, v3d::type::Failure> header = production::readHeader(file);
            const std::expected<production::Picture, v3d::type::Failure> read = production::read(file);
            BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().reason));
            BOOST_REQUIRE(header.has_value());
            BOOST_TEST((header->size == glm::uvec2(8U, 6U)));
            BOOST_TEST((read->header.size == header->size));
            BOOST_TEST((header->format == expected.format));
            BOOST_TEST((header->type == expected.type));
            BOOST_TEST((header->alpha == expected.alpha));
            BOOST_TEST(header->channels == expected.channels);
            BOOST_TEST(header->kind == expected.kind);
            const std::vector<float> values = valuesOf(*read->image);
            const auto channels = static_cast<std::size_t>(expected.format);
            const bool clears = expected.format == RGBA;
            BOOST_REQUIRE(values.size() == 48 * channels);
            for (std::size_t i = 0; i < values.size(); ++i) {
                const std::size_t channel = i % channels;
                const glm::uvec2 texel(static_cast<std::uint32_t>((i / channels) % 8), static_cast<std::uint32_t>(i / channels / 8));
                const std::size_t stored = expected.channels < 3 && channel < 3 ? 0 : channel;
                // the generator stores black as 3 in 16 bits, and a clear texel reads as 0
                const float black = expected.type == WORD && !clears && texel.x >= 4 ? 3.0F : 0.0F;
                BOOST_TEST(values[i] == mergedOf(expected.type, stored, texel) + black);
            }
        }
    }
}

// the picture is apart from the layers, so what is wrong with one says nothing of the other
BOOST_AUTO_TEST_CASE(a_fault_in_a_layer_leaves_the_merged_picture_readable_test) {
    for (const char * const name : { "zip_short.psd", "runs_long.psd", "unknown_compression.psd", "group_without_end.psd", "huge_zip.psb" }) {
        BOOST_TEST(refusalOf(std::string("production/layers/") + name) == "", name);
    }
}

BOOST_AUTO_TEST_CASE(a_layered_file_is_told_by_its_contents_test) {
    const boost::filesystem::path copy = "layered.png";
    boost::filesystem::copy_file("production/layers/merged8.psd", copy, boost::filesystem::copy_options::overwrite_existing);
    const std::expected<production::Header, v3d::type::Failure> header = production::readHeader(copy.string());
    BOOST_REQUIRE(header.has_value());
    BOOST_TEST(header->kind == "psd");
}

/**
 * A layered file is read through a stand-in for the part that holds its layers, and one that is cut
 * short is refused wherever the cut is.
 *
 * Passes before the change: a file with a layer group was refused whether or not it was whole.
 **/
BOOST_AUTO_TEST_CASE(a_layered_file_cut_short_is_refused_test) {
    std::ifstream whole("production/layers/merged_alpha16.psd", std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(whole)), std::istreambuf_iterator<char>());
    // in the header, in the layers, before the picture and in its last row
    for (const std::size_t length : { std::size_t { 20 }, std::size_t { 200 }, bytes.size() - 386, bytes.size() - 10 }) {
        {
            std::ofstream file("cut.psd", std::ios::binary);
            file.write(bytes.data(), static_cast<std::streamsize>(length));
        }
        BOOST_TEST(refusalOf("cut.psd").starts_with("cut.psd cannot be read as an image: "), length);
    }
}

BOOST_AUTO_TEST_CASE(a_file_that_is_not_an_image_it_reads_is_refused_by_name_test) {
    BOOST_TEST(refusalOf("absent.tif").starts_with("absent.tif cannot be read as an image: "));
    BOOST_TEST(refusalOf("production/depth.exr") == "production/depth.exr cannot be read as an image: it holds neither R, G and B nor Y");
    {
        std::ofstream file("words.png", std::ios::binary);
        file << "no image of any format";
    }
    BOOST_TEST(refusalOf("words.png").starts_with("words.png cannot be read as an image: "));
    // a pnm is one of the formats OpenImageIO opens and this library does not
    {
        std::ofstream file("grey.pgm", std::ios::binary);
        file << "P5 1 1 255\n" << 'x';
    }
    BOOST_TEST(refusalOf("grey.pgm") == "grey.pgm cannot be read as an image: nothing here reads the format pnm");
}

BOOST_AUTO_TEST_CASE(a_truncated_file_is_refused_test) {
    std::ifstream whole("production/rgba_half.exr", std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(whole)), std::istreambuf_iterator<char>());
    {
        std::ofstream file("truncated.exr", std::ios::binary);
        file.write(bytes.data(), static_cast<std::streamsize>(bytes.size() - 30));
    }
    BOOST_TEST(!refusalOf("truncated.exr").empty());
}

BOOST_AUTO_TEST_CASE(the_formats_read_are_a_closed_set_test) {
    for (const char * const kind : { "bmp", "dds", "exr", "hdr", "jpg", "jpeg", "png", "psb", "psd", "tga", "tif", "tiff" }) {
        BOOST_TEST(production::reads(kind));
    }
    for (const char * const kind : { "", "pgm", "gif", "openexr", "svg", "PNG" }) {
        BOOST_TEST(!production::reads(kind));
    }
}

};  // namespace
