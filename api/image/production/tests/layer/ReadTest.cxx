/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <api/image/production/layer/Attributes.h>
#include <api/image/production/layer/BlendMode.h>
#include <api/image/production/layer/Layer.h>
#include <api/image/production/layer/Mask.h>
#include <api/image/production/layer/Omission.h>
#include <api/image/production/layer/Painting.h>
#include <api/image/production/layer/Read.h>
#include <api/type/Failure.h>
#include <OpenImageIO/imageio.h>
#include <OpenImageIO/typedesc.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <fstream>
#include <ios>
#include <iterator>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/vec2.hpp>

namespace {

namespace layer = v3d::image::production::layer;

using layer::BlendMode;
using layer::Omission;
using v3d::image::Image;

const char* const DIRECTORY = "production/layers/";

/** What a sample of a channel type is to OpenImageIO, its bytes, and its value when it is full. **/
struct Sample {
    OIIO::TypeDesc type;
    std::size_t bytes { 0 };
    float one { 0.0F };
};

/** The seed a mask is generated from, and the density applied to it, from 0 to 1. **/
struct Drawn {
    int seed { 0 };
    float density { 1.0F };
};

std::vector<std::uint8_t> bytesOf(const std::string & name) {
    std::ifstream file(DIRECTORY + name, std::ios::binary);
    return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

layer::Painting reading(const std::string & name) {
    std::expected<layer::Painting, v3d::type::Failure> read = layer::read(DIRECTORY + name);
    BOOST_REQUIRE_MESSAGE(read.has_value(), (read ? std::string() : read.error().reason));
    return std::move(*read);
}

/** Why bytes are not read, or nothing when they are. **/
std::string refusalOf(std::span<const std::uint8_t> bytes) {
    const std::expected<layer::Painting, v3d::type::Failure> read = layer::decode(bytes);
    return read ? std::string() : read.error().reason;
}

/** An image's channels as floats, an integer keeping its own value. **/
std::vector<float> valuesOf(const Image & image) {
    std::vector<float> out;
    const auto each = [&out](const auto & values) {
        std::ranges::transform(values, std::back_inserter(out), [](auto value) { return static_cast<float>(value); });
    };
    switch (image.channelType()) {
    case Image::ChannelType::Integer8:
        each(image.values<std::uint8_t>());
        break;
    case Image::ChannelType::Integer16:
    case Image::ChannelType::Half:
        each(image.values<std::uint16_t>());
        break;
    case Image::ChannelType::Float:
        each(image.values<float>());
        break;
    }
    return out;
}

/** The value the fixtures' generator gives a sample, where channel 3 is the alpha. **/
float valueOf(Image::ChannelType type, int seed, int channel, const glm::ivec2 & at) {
    const bool alpha = channel == 3;
    const int byte = alpha ? 255 - (60 * at.y) : (seed + (40 * at.x) + (90 * at.y) + (50 * channel)) % 256;
    if (type == Image::ChannelType::Integer8) {
        return static_cast<float>(byte);
    }
    if (type == Image::ChannelType::Integer16) {
        return static_cast<float>(std::min((byte * 257) + (alpha ? 0 : 3), 65535));
    }
    return (static_cast<float>(byte) / 128.0F) - (alpha ? 0.0F : 0.25F);
}

/** The samples the generator gives an image, of the channels named. **/
std::vector<float> generated(const Image & image, int seed, const std::vector<int> & channels) {
    std::vector<float> out;
    for (int y = 0; y < static_cast<int>(image.height()); ++y) {
        for (int x = 0; x < static_cast<int>(image.width()); ++x) {
            for (const int channel : channels) {
                out.push_back(valueOf(image.channelType(), seed, channel, { x, y }));
            }
        }
    }
    return out;
}

const std::vector<int> & rgba() {
    static const std::vector<int> channels = { 0, 1, 2, 3 };
    return channels;
}

const layer::Layer & named(const layer::Painting & painting, const char* name) {
    const auto found = std::ranges::find_if(painting.layers, [name](const layer::Layer & held) { return held.attributes.name == name; });
    BOOST_REQUIRE_MESSAGE(found != painting.layers.end(), name);
    return *found;
}

void checkSize(const Image & image, std::uint32_t width, std::uint32_t height) {
    BOOST_TEST(image.width() == width);
    BOOST_TEST(image.height() == height);
}

void checkPlace(const glm::ivec2 & place, int x, int y) {
    BOOST_TEST(place.x == x);
    BOOST_TEST(place.y == y);
}

void checkOmissions(const layer::Attributes & attributes, const std::vector<Omission> & expected) {
    BOOST_TEST_CONTEXT(attributes.name) {
        BOOST_TEST((attributes.omissions == expected));
    }
}

/** The mask of a layer or a group, which has to have one. **/
const layer::Mask & maskOf(const layer::Attributes & attributes) {
    if (!attributes.mask) {
        throw std::runtime_error(attributes.name + " has no mask");
    }
    return *attributes.mask;
}

Sample sampleOf(Image::ChannelType type) {
    switch (type) {
    case Image::ChannelType::Integer8:
        return { .type = OIIO::TypeUInt8, .bytes = 1, .one = 255.0F };
    case Image::ChannelType::Integer16:
        return { .type = OIIO::TypeUInt16, .bytes = 2, .one = 65535.0F };
    case Image::ChannelType::Half:
        return { .type = OIIO::TypeHalf, .bytes = 2, .one = 1.0F };
    case Image::ChannelType::Float:
        break;
    }
    return { .type = OIIO::TypeFloat, .bytes = 4, .one = 1.0F };
}

/** A layer's pixels as OpenImageIO reads them from the same file. **/
std::vector<float> theirs(const std::string & name, int index, const Image & like) {
    OIIO::ImageSpec config;
    config.attribute("oiio:UnassociatedAlpha", 1);
    const std::unique_ptr<OIIO::ImageInput> input = OIIO::ImageInput::open(DIRECTORY + name, &config);
    BOOST_REQUIRE(input);
    // the first image is the merged one
    BOOST_REQUIRE(input->seek_subimage(index + 1, 0));
    const OIIO::ImageSpec spec = input->spec_dimensions(index + 1);
    BOOST_REQUIRE(spec.width == static_cast<int>(like.width()));
    BOOST_REQUIRE(spec.height == static_cast<int>(like.height()));
    BOOST_REQUIRE(spec.nchannels == 4);
    Image out({ like.width(), like.height() }, Image::Format::RGBA, like.channelType());
    BOOST_REQUIRE_MESSAGE(input->read_image(index + 1, 0, 0, 4, sampleOf(like.channelType()).type, out.data()), input->geterror());
    return valuesOf(out);
}

void checkFigure(const layer::Painting & painting) {
    BOOST_TEST(painting.size.x == 8U);
    BOOST_TEST(painting.size.y == 6U);
    BOOST_TEST((painting.type == Image::ChannelType::Integer8));
    std::vector<std::string> names;
    std::ranges::transform(painting.layers, std::back_inserter(names), [](const layer::Layer & held) { return held.attributes.name; });
    const std::vector<std::string> expected = {
        "Background", "Arm", "\xC5\x92il \xE7\x9B\xAE \xF0\x9D\x84\x9E", "Shine", "Plain", "Old", "Curves", "Colour", "Nothing",
        "F\xC3\xB6o", "Fu\xC3\x9F",
    };
    BOOST_TEST(names == expected, boost::test_tools::per_element());
}

BOOST_AUTO_TEST_CASE(layers_read_from_the_bottom_up_with_their_names_and_ids_test) {
    const layer::Painting painting = reading("figure.psd");
    checkFigure(painting);
    BOOST_TEST((painting.layers[0].attributes.id == 1U));
    BOOST_TEST((painting.layers[2].attributes.id == 3U));
    BOOST_TEST(!painting.layers.back().attributes.id.has_value());
}

BOOST_AUTO_TEST_CASE(groups_nest_and_keep_what_is_said_of_them_test) {
    const layer::Painting painting = reading("figure.psd");
    BOOST_REQUIRE(painting.groups.size() == 2U);
    const layer::Attributes & body = painting.groups[0];
    const layer::Attributes & head = painting.groups[1];
    BOOST_TEST(body.name == "Body");
    BOOST_TEST((body.id == 5U));
    BOOST_TEST(!body.group.has_value());
    BOOST_TEST(body.visible);
    BOOST_TEST(body.opacity == 0.2F);
    BOOST_TEST((body.blend == BlendMode::PassThrough));
    const layer::Mask & mask = maskOf(body);
    checkPlace(mask.place, 1, 1);
    BOOST_TEST(valuesOf(*mask.pixels) == generated(*mask.pixels, 20, { 0 }), boost::test_tools::per_element());
    BOOST_TEST(head.name == "Head");
    BOOST_TEST((head.group == 0U));
    BOOST_TEST(!head.visible);
    BOOST_TEST((head.blend == BlendMode::Multiply));

    BOOST_TEST(!painting.layers[0].attributes.group.has_value());
    BOOST_TEST((painting.layers[1].attributes.group == 0U));
    BOOST_TEST((painting.layers[2].attributes.group == 1U));
    BOOST_TEST(!painting.layers[3].attributes.group.has_value());
}

BOOST_AUTO_TEST_CASE(a_layer_keeps_its_place_opacity_and_blend_mode_test) {
    const layer::Painting painting = reading("figure.psd");
    const layer::Layer & arm = named(painting, "Arm");
    checkPlace(arm.place, -2, -1);
    checkSize(*arm.pixels, 5, 4);
    BOOST_TEST(arm.attributes.visible);
    BOOST_TEST(arm.attributes.opacity == 0.4F * 128.0F / 255.0F, boost::test_tools::tolerance(1e-6F));
    BOOST_TEST((arm.attributes.blend == BlendMode::Normal));
    BOOST_TEST(valuesOf(*arm.pixels) == generated(*arm.pixels, 60, rgba()), boost::test_tools::per_element());
    BOOST_TEST((painting.layers[2].attributes.blend == BlendMode::Screen));
    BOOST_TEST((named(painting, "Nothing").attributes.blend == BlendMode::Difference));
    BOOST_TEST((named(painting, "Shine").attributes.blend == BlendMode::Unknown));
}

BOOST_AUTO_TEST_CASE(a_layer_without_alpha_is_opaque_and_one_without_paint_has_no_pixels_test) {
    const layer::Painting painting = reading("figure.psd");
    const std::vector<float> values = valuesOf(*named(painting, "Background").pixels);
    BOOST_REQUIRE(values.size() == 192U);
    for (std::size_t i = 3; i < values.size(); i += 4) {
        BOOST_TEST(values[i] == 255.0F);
    }
    BOOST_TEST(!named(painting, "Nothing").pixels);
    checkOmissions(named(painting, "Nothing").attributes, {});
}

BOOST_AUTO_TEST_CASE(what_is_not_given_is_named_test) {
    const layer::Painting painting = reading("figure.psd");
    checkOmissions(named(painting, "Shine").attributes, { Omission::Clipping, Omission::Effects });
    // effects that are switched off as a whole are not reported
    checkOmissions(named(painting, "Plain").attributes, {});
    checkOmissions(named(painting, "Old").attributes, { Omission::Effects });
    checkOmissions(named(painting, "Curves").attributes, { Omission::Adjustment });
    checkOmissions(named(painting, "Colour").attributes, { Omission::Fill });
    BOOST_TEST(layer::nameOf(Omission::Clipping) == "a clipping group");
    BOOST_TEST(layer::nameOf(Omission::MaskSettings) == "a mask's feather or density");
}

BOOST_AUTO_TEST_CASE(an_artboard_is_a_group_that_says_so_test) {
    const layer::Painting painting = reading("artboards.psd");
    BOOST_REQUIRE(painting.groups.size() == 2U);
    BOOST_TEST(painting.groups[0].name == "Artboard");
    checkOmissions(painting.groups[0], { Omission::Artboard });
    checkOmissions(painting.groups[1], {});
    BOOST_TEST((named(painting, "Drawing").attributes.group == 0U));
    BOOST_TEST(layer::nameOf(Omission::Artboard) == "an artboard");
}

BOOST_AUTO_TEST_CASE(a_psb_reads_as_the_psd_does_test) {
    const layer::Painting narrow = reading("figure.psd");
    const layer::Painting wide = reading("figure.psb");
    checkFigure(wide);
    BOOST_TEST(wide.groups.size() == narrow.groups.size());
    BOOST_REQUIRE(wide.layers.size() == narrow.layers.size());
    for (std::size_t i = 0; i < wide.layers.size(); ++i) {
        BOOST_REQUIRE((wide.layers[i].pixels == nullptr) == (narrow.layers[i].pixels == nullptr));
        if (wide.layers[i].pixels) {
            BOOST_TEST(valuesOf(*wide.layers[i].pixels) == valuesOf(*narrow.layers[i].pixels), boost::test_tools::per_element());
        }
    }
}

BOOST_AUTO_TEST_CASE(each_depth_and_compression_reads_as_openimageio_reads_it_test) {
    for (const std::string & name : { std::string("rgb8.psd"), std::string("rgb16.psd"), std::string("rgb32.psd"), std::string("rgb16.psb") }) {
        const layer::Painting painting = reading(name);
        BOOST_REQUIRE(painting.layers.size() == 4U);
        for (int i = 0; i < 4; ++i) {
            const layer::Layer & held = painting.layers[static_cast<std::size_t>(i)];
            BOOST_TEST_CONTEXT(name << " " << held.attributes.name) {
                checkPlace(held.place, -i, i);
                checkSize(*held.pixels, 6, 4);
                BOOST_TEST((held.pixels->channelType() == painting.type));
                BOOST_TEST((held.pixels->alpha() == Image::Alpha::Straight));
                const std::vector<float> values = valuesOf(*held.pixels);
                BOOST_TEST(values == generated(*held.pixels, 17 * i, rgba()), boost::test_tools::per_element());
                // OpenImageIO does not put the bytes of deep samples from plain ZIP in order
                if (held.attributes.name != "zip" || painting.type == Image::ChannelType::Integer8) {
                    BOOST_TEST(values == theirs(name, i, *held.pixels), boost::test_tools::per_element());
                }
                const Image & mask = *maskOf(held.attributes).pixels;
                BOOST_TEST(valuesOf(mask) == generated(mask, 11, { 0 }), boost::test_tools::per_element());
            }
        }
    }
}

BOOST_AUTO_TEST_CASE(a_grey_file_reads_with_its_grey_repeated_test) {
    for (const char* const name : { "grey8.psd", "grey16.psd" }) {
        const layer::Painting painting = reading(name);
        BOOST_REQUIRE(painting.layers.size() == 4U);
        for (int i = 0; i < 4; ++i) {
            const Image & pixels = *painting.layers[static_cast<std::size_t>(i)].pixels;
            BOOST_TEST((pixels.format() == Image::Format::RGBA));
            BOOST_TEST(valuesOf(pixels) == generated(pixels, 17 * i, { 0, 0, 0, 3 }), boost::test_tools::per_element());
        }
    }
}

/** Check a mask's pixels against its generated ones, with the density applied. **/
void checkMask(const layer::Mask & mask, const Drawn & drawn) {
    BOOST_REQUIRE(mask.pixels);
    BOOST_TEST((mask.pixels->format() == Image::Format::Grey));
    const float one = sampleOf(mask.pixels->channelType()).one;
    const std::vector<float> values = valuesOf(*mask.pixels);
    const std::vector<float> whole = generated(*mask.pixels, drawn.seed, { 0 });
    BOOST_REQUIRE(values.size() == whole.size());
    for (std::size_t i = 0; i < values.size(); ++i) {
        const float expected = one - (drawn.density * (one - whole[i]));
        BOOST_TEST(values[i] - expected <= (one > 1.0F ? 0.51F : 1e-5F));
        BOOST_TEST(expected - values[i] <= (one > 1.0F ? 0.51F : 1e-5F));
    }
}

BOOST_AUTO_TEST_CASE(a_mask_reads_with_its_place_and_its_density_applied_test) {
    constexpr float half = 128.0F / 255.0F;
    for (const char* const name : { "masks.psd", "masks16.psd", "masks32.psd" }) {
        BOOST_TEST_CONTEXT(name) {
            const layer::Painting painting = reading(name);
            const layer::Mask & painted = maskOf(named(painting, "painted").attributes);
            checkPlace(painted.place, -1, 1);
            checkSize(*painted.pixels, 5, 2);
            BOOST_TEST(painted.outside == 1.0F);
            BOOST_TEST(painted.enabled);
            checkMask(painted, { .seed = 70 });
            BOOST_TEST(!maskOf(named(painting, "disabled").attributes).enabled);
            for (const char* const softened : { "half painted", "half path", "path and idle" }) {
                const layer::Attributes & held = named(painting, softened).attributes;
                checkMask(maskOf(held), { .seed = 70, .density = half });
                BOOST_TEST(maskOf(held).outside == 1.0F - half, boost::test_tools::tolerance(1e-5F));
                checkOmissions(held, {});
            }
            const layer::Mask & one = maskOf(named(painting, "one value").attributes);
            BOOST_TEST(!one.pixels);
            BOOST_TEST(one.outside == 0.0F);
        }
    }
}

BOOST_AUTO_TEST_CASE(a_layer_with_a_path_and_a_painted_mask_gives_the_one_drawn_from_both_test) {
    const layer::Painting painting = reading("masks.psd");
    const layer::Attributes & both = named(painting, "both").attributes;
    checkMask(maskOf(both), { .seed = 70 });
    BOOST_TEST(maskOf(both).enabled);
    checkOmissions(both, {});
    checkOmissions(named(painting, "both and half").attributes, { Omission::MaskSettings });
    checkOmissions(named(painting, "feathered").attributes, { Omission::MaskSettings });
    checkOmissions(named(painting, "path alone").attributes, { Omission::VectorMask });
    checkOmissions(named(painting, "path off").attributes, {});
}

BOOST_AUTO_TEST_CASE(a_shape_layer_gives_its_painted_mask_and_not_its_path_test) {
    const layer::Painting painting = reading("masks.psd");
    BOOST_TEST(!named(painting, "shape").attributes.mask.has_value());
    const layer::Attributes & painted = named(painting, "shape and painted").attributes;
    checkMask(maskOf(painted), { .seed = 140, .density = 128.0F / 255.0F });
    checkPlace(maskOf(painted).place, 0, 0);
    BOOST_TEST(!maskOf(painted).enabled);
    checkOmissions(painted, {});
}

BOOST_AUTO_TEST_CASE(a_file_with_only_its_merged_picture_has_no_layers_test) {
    const std::expected<layer::Painting, v3d::type::Failure> read = layer::read("production/rgb8.psd");
    BOOST_REQUIRE(read.has_value());
    BOOST_TEST(read->layers.empty());
    BOOST_TEST(read->size.x == 3U);
}

BOOST_AUTO_TEST_CASE(a_file_of_another_kind_is_refused_test) {
    const std::vector<std::uint8_t> whole = bytesOf("rgb8.psd");
    const auto changed = [&whole](std::size_t at, std::uint8_t value) {
        std::vector<std::uint8_t> bytes = whole;
        bytes.at(at) = value;
        return refusalOf(bytes);
    };
    constexpr std::size_t version = 5;
    constexpr std::size_t height = 17;
    constexpr std::size_t bits = 23;
    constexpr std::size_t mode = 25;
    BOOST_TEST(changed(0, 'x') == "it is neither a PSD nor a PSB");
    BOOST_TEST(changed(version, 3) == "it is of the unknown version 3");
    BOOST_TEST(changed(height, 0) == "its canvas is 8 by 0 pixels");
    BOOST_TEST(changed(bits, 1) == "its channels are of 1 bits, and only 8, 16 and 32 are read");
    BOOST_TEST(changed(mode, 2) == "it is an indexed file, and only RGB and grey are read");
    BOOST_TEST(changed(mode, 4) == "it is a CMYK file, and only RGB and grey are read");
    BOOST_TEST(changed(mode, 9) == "it is a Lab file, and only RGB and grey are read");
    BOOST_TEST(changed(mode, 6) == "it is of the unknown colour mode 6, and only RGB and grey are read");
    const std::expected<layer::Painting, v3d::type::Failure> absent = layer::read("absent.psd");
    BOOST_REQUIRE(!absent.has_value());
    BOOST_TEST(absent.error().reason == "absent.psd cannot be read as layers: it could not be opened");
}

// each size is refused by what the data can hold, so nothing of that size is allocated
BOOST_AUTO_TEST_CASE(a_layer_larger_than_its_data_can_unpack_to_is_refused_test) {
    const std::string refused = "layer \"huge\": a channel's data is too short for its size";
    BOOST_TEST(refusalOf(bytesOf("huge_raw.psb")) == refused);
    BOOST_TEST(refusalOf(bytesOf("huge_runs.psb")) == refused);
    BOOST_TEST(refusalOf(bytesOf("huge_zip.psb")) == refused);
    BOOST_TEST(refusalOf(bytesOf("too_large.psb")) == "layer \"huge\": it is 300001 by 300001 pixels");
}

BOOST_AUTO_TEST_CASE(damaged_pixels_and_groups_are_refused_test) {
    const std::string zip = "layer \"flawed\": a channel's ZIP data does not unpack to its size";
    const std::string runs = "layer \"flawed\": a channel's row does not unpack to its width";
    BOOST_TEST(refusalOf(bytesOf("zip_short.psd")) == zip);
    BOOST_TEST(refusalOf(bytesOf("zip_long.psd")) == zip);
    BOOST_TEST(refusalOf(bytesOf("runs_short.psd")) == runs);
    BOOST_TEST(refusalOf(bytesOf("runs_long.psd")) == runs);
    BOOST_TEST(refusalOf(bytesOf("unknown_compression.psd")) == "layer \"flawed\": a channel has the unknown compression 9");
    BOOST_TEST(refusalOf(bytesOf("group_without_end.psd")) == "layer \"Open\": it is the start of a group that has no end");
    BOOST_TEST(refusalOf(bytesOf("group_without_start.psd")) == "it holds the end of a group and not its start");
}

BOOST_AUTO_TEST_CASE(a_file_cut_short_anywhere_in_its_layers_is_refused_test) {
    for (const char* const name : { "figure.psd", "figure.psb", "rgb16.psd", "rgb32.psd" }) {
        const std::vector<std::uint8_t> whole = bytesOf(name);
        const layer::Painting painting = reading(name);
        const std::size_t samples = std::size_t { painting.size.x } * painting.size.y * 3 * sampleOf(painting.type).bytes;
        // the merged picture is last, after its compression
        const std::size_t layers = whole.size() - samples - 2;
        std::size_t read = 0;
        for (std::size_t length = 0; length < layers; ++length) {
            read += refusalOf(std::span(whole).first(length)).empty() ? 1U : 0U;
        }
        BOOST_TEST(read == 0U, name);
        BOOST_TEST(refusalOf(std::span(whole).first(layers)).empty());
    }
}

};  // namespace
