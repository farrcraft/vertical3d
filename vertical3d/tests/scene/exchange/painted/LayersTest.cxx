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
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/exchange/painted/Layers.h>
#include <vertical3d/src/scene/item/flat/Blend.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace layer = v3d::image::production::layer;
namespace painted = v3d::editor::scene::exchange::painted;
using v3d::editor::scene::item::flat::Blend;
using v3d::image::Image;

/**
 * An image of a size with the same number in every channel.
 **/
template <typename Value>
boost::shared_ptr<Image> filled(const glm::uvec2& size, Image::Format format, Image::ChannelType type, Value value) {
    const boost::shared_ptr<Image> made = boost::make_shared<Image>(size, format, type);
    std::ranges::fill(made->values<Value>(), value);
    return made;
}

/**
 * A layer of three pixels by one, of 200 in each channel, whose top left corner is at -1, 2.
 **/
layer::Layer strip(const layer::Attributes& attributes) {
    return { .attributes = attributes, .place = glm::ivec2(-1, 2),
        .pixels = filled<std::uint8_t>(glm::uvec2(3U, 1U), Image::Format::RGBA, Image::ChannelType::Integer8, 200U) };
}

/**
 * The alpha of each pixel of a layer of 8 bits.
 **/
std::vector<int> alphas(const painted::Layer& made) {
    std::vector<int> found;
    const auto values = std::as_const(*made.pixels).values<std::uint8_t>();
    for (std::size_t index = 3; index < values.size(); index += 4) {
        found.push_back(values[index]);
    }
    return found;
}

BOOST_AUTO_TEST_SUITE(painted_layers_test)

/**
 * A mask hides what it says of its layer, on its own pixels and beyond them, and so does that of
 * each group above. One that is turned off hides nothing. The colours and the file's own pixels
 * stay as they were.
 **/
BOOST_AUTO_TEST_CASE(the_masks_are_in_the_alpha) {
    const auto grey = [](std::uint8_t value) { return filled<std::uint8_t>(glm::uvec2(1U), Image::Format::Grey, Image::ChannelType::Integer8, value); };
    // it is on the middle pixel, and half of the layer shows beyond it
    const layer::Mask own{ .place = glm::ivec2(0, 2), .pixels = grey(51U), .outside = 0.5F };
    // it is on the last pixel
    const layer::Mask above{ .place = glm::ivec2(1, 2), .pixels = grey(0U), .outside = 1.0F };
    layer::Painting painting{ .size = glm::uvec2(8U) };
    painting.groups = { { .name = "outer", .mask = above }, { .name = "inner", .mask = layer::Mask{ .outside = 0.5F }, .group = 0U } };
    painting.layers = { strip({ .name = "own", .mask = own }), strip({ .name = "both", .mask = own, .group = 1U }),
        strip({ .name = "off", .mask = layer::Mask{ .outside = 0.0F, .enabled = false } }) };
    std::vector<std::string> notes;
    const std::vector<painted::Layer> made = painted::layersOf(painting, &notes);
    BOOST_REQUIRE_EQUAL(made.size(), 3U);
    BOOST_TEST(alphas(made[0]) == (std::vector<int>{ 100, 40, 100 }), boost::test_tools::per_element());
    BOOST_TEST(alphas(made[1]) == (std::vector<int>{ 50, 20, 0 }), boost::test_tools::per_element());
    BOOST_TEST(alphas(made[2]) == (std::vector<int>{ 200, 200, 200 }), boost::test_tools::per_element());
    BOOST_CHECK_EQUAL(int{ std::as_const(*made[1].pixels).values<std::uint8_t>()[4] }, 200);
    BOOST_CHECK_EQUAL(int{ std::as_const(*painting.layers[1].pixels).values<std::uint8_t>()[3] }, 200);
    BOOST_CHECK(made[0].frame.corner == glm::ivec2(-1, 2));
    BOOST_CHECK(made[0].frame.size == glm::uvec2(3U, 1U));
    BOOST_CHECK(notes.empty());
}

/**
 * A layer has its opacity and its visibility together with those of each group above it.
 **/
BOOST_AUTO_TEST_CASE(a_layer_takes_what_its_groups_do_to_it) {
    layer::Painting painting{ .size = glm::uvec2(8U) };
    painting.groups = { { .name = "outer", .visible = false, .opacity = 0.5F, .blend = layer::BlendMode::PassThrough },
        { .name = "inner", .opacity = 0.5F, .blend = layer::BlendMode::PassThrough, .group = 0U } };
    painting.layers = { strip({ .id = 7U, .name = "in", .opacity = 0.5F, .group = 1U }), strip({ .name = "out", .opacity = 0.5F }) };
    std::vector<std::string> notes;
    const std::vector<painted::Layer> made = painted::layersOf(painting, &notes);
    BOOST_REQUIRE_EQUAL(made.size(), 2U);
    BOOST_CHECK(made[0].id == 7U);
    BOOST_CHECK_EQUAL(made[0].opacity, 0.125F);
    BOOST_CHECK(!made[0].visible);
    BOOST_CHECK(!made[1].id);
    BOOST_CHECK_EQUAL(made[1].opacity, 0.5F);
    BOOST_CHECK(made[1].visible);
}

/**
 * A painting of 32 bits is linear, so it is encoded as sRGB in 16 bits, and what is outside 0 to 1
 * is held to it. One of 16 bits is as it was.
 **/
BOOST_AUTO_TEST_CASE(a_linear_painting_is_encoded) {
    layer::Painting painting{ .size = glm::uvec2(8U), .type = Image::ChannelType::Float };
    const boost::shared_ptr<Image> linear = boost::make_shared<Image>(glm::uvec2(1U), Image::Format::RGBA, Image::ChannelType::Float);
    std::ranges::copy(std::vector<float>{ 0.21404114F, 4.0F, -1.0F, 0.5F }, linear->values<float>().begin());
    painting.layers = { { .attributes = { .name = "linear" }, .pixels = linear },
        { .attributes = { .name = "deep", .mask = layer::Mask{ .outside = 0.5F } },
            .pixels = filled<std::uint16_t>(glm::uvec2(1U), Image::Format::RGBA, Image::ChannelType::Integer16, 1000U) } };
    std::vector<std::string> notes;
    const std::vector<painted::Layer> made = painted::layersOf(painting, &notes);
    BOOST_REQUIRE_EQUAL(made.size(), 2U);
    BOOST_REQUIRE(made[0].pixels->channelType() == Image::ChannelType::Integer16);
    const auto encoded = std::as_const(*made[0].pixels).values<std::uint16_t>();
    BOOST_CHECK_LE(std::abs(int{ encoded[0] } - 32768), 2);
    BOOST_CHECK_EQUAL(encoded[1], 65535U);
    BOOST_CHECK_EQUAL(encoded[2], 0U);
    BOOST_CHECK_EQUAL(encoded[3], 32768U);
    const auto deep = std::as_const(*made[1].pixels).values<std::uint16_t>();
    BOOST_CHECK_EQUAL(deep[0], 1000U);
    BOOST_CHECK_EQUAL(deep[3], 500U);
}

/**
 * Each blend mode a slot has is the slot's. Any other is normal, and a note names the layer. Each
 * other thing a figure does not show has a note too, and a layer with no pixels is left out.
 **/
BOOST_AUTO_TEST_CASE(what_a_figure_cannot_show_is_noted) {
    using layer::BlendMode;
    layer::Painting painting{ .size = glm::uvec2(8U) };
    painting.groups = { { .name = "whole", .blend = BlendMode::Normal }, { .name = "dark", .blend = BlendMode::Multiply, .omissions = { layer::Omission::Artboard } },
        { .name = "plain", .blend = BlendMode::Normal } };
    painting.layers = { strip({ .name = "a", .blend = BlendMode::Multiply, .group = 0U }), strip({ .name = "b", .blend = BlendMode::Screen }),
        strip({ .name = "c", .blend = BlendMode::LinearDodge }), strip({ .name = "d", .blend = BlendMode::Overlay, .group = 2U }),
        strip({ .name = "e", .omissions = { layer::Omission::Clipping, layer::Omission::Effects } }), { .attributes = { .name = "f" } },
        { .attributes = { .name = "g", .omissions = { layer::Omission::Adjustment } } } };
    std::vector<std::string> notes;
    const std::vector<painted::Layer> made = painted::layersOf(painting, &notes);
    std::vector<Blend> blends;
    blends.reserve(made.size());
    for (const painted::Layer& each : made) {
        blends.push_back(each.blend);
    }
    BOOST_CHECK(blends == (std::vector<Blend>{ Blend::Multiply, Blend::Screen, Blend::Additive, Blend::Normal, Blend::Normal }));
    BOOST_TEST(notes == (std::vector<std::string>{ "the layer d has a blend mode that no slot has, so it is normal",
        "the layer e has a clipping group and layer effects, which the figure does not show", "the layer f has no pixels, so it is left out",
        "the layer g, with an adjustment layer, has no pixels, so it is left out",
        "the group whole blends its layers with each other alone, and the figure blends them with all behind them",
        "the group dark has an artboard, which the figure does not show", "the group dark has a blend mode, which its layers do not take" }),
        boost::test_tools::per_element());
}

/**
 * A layer takes the tags of each group it is in, and of two slots or two skins the nearest. It
 * keeps the whole name, by which it is matched when the file is read again.
 **/
BOOST_AUTO_TEST_CASE(a_layer_takes_the_tags_of_its_groups) {
    layer::Painting painting{ .size = glm::uvec2(8U) };
    painting.groups = { { .name = "arms [slot] [mesh]" }, { .name = "red [skin]", .group = 0U } };
    painting.layers = { strip({ .name = "a", .group = 1U }), strip({ .name = "b [slot:own] [skin:blue]", .group = 1U }), strip({ .name = "[slot:hand]" }),
        strip({ .name = "" }) };
    std::vector<std::string> notes;
    const std::vector<painted::Layer> made = painted::layersOf(painting, &notes);
    BOOST_REQUIRE_EQUAL(made.size(), 4U);
    BOOST_CHECK(made[0].called == "a" && made[0].slot == "arms" && made[0].skin == "red" && made[0].mesh);
    BOOST_CHECK(made[1].called == "b" && made[1].slot == "own" && made[1].skin == "blue" && made[1].mesh);
    BOOST_CHECK_EQUAL(made[1].name, "b [slot:own] [skin:blue]");
    BOOST_CHECK(made[2].called == "hand" && made[2].slot == "hand" && !made[2].skin && !made[2].mesh);
    BOOST_CHECK(made[3].called == "Layer" && !made[3].slot);
    BOOST_CHECK(notes.empty());
}

/**
 * A layer that is hidden with its skin, or with a group around that, is visible in the skin. One
 * hidden on its own within it is not.
 **/
BOOST_AUTO_TEST_CASE(a_layer_can_be_hidden_with_its_skin) {
    layer::Painting painting{ .size = glm::uvec2(8U) };
    painting.groups = { { .name = "all", .visible = false }, { .name = "red [skin]", .visible = false, .group = 0U }, { .name = "part", .visible = false, .group = 1U } };
    painting.layers = { strip({ .name = "with", .group = 1U }), strip({ .name = "own", .visible = false, .group = 1U }), strip({ .name = "deep", .group = 2U }),
        strip({ .name = "self [skin]", .visible = false }), strip({ .name = "none", .group = 0U }), strip({ .name = "seen" }) };
    std::vector<std::string> notes;
    std::string visible;
    std::string within;
    for (const painted::Layer& each : painted::layersOf(painting, &notes)) {
        visible += each.visible ? "+" : "-";
        within += each.visibleInSkin ? "+" : "-";
    }
    BOOST_CHECK_EQUAL(visible, "-----+");
    BOOST_CHECK_EQUAL(within, "+--+-+");
}

/**
 * An ignored layer is left out with nothing said of it, and so is all in an ignored group. A tag
 * that cannot do what it says has a note.
 **/
BOOST_AUTO_TEST_CASE(an_ignored_layer_is_left_out) {
    layer::Painting painting{ .size = glm::uvec2(8U) };
    painting.groups = { { .name = "notes [ignore]" }, { .name = "dark", .blend = layer::BlendMode::Multiply, .group = 0U }, { .name = "[skin]" } };
    painting.layers = { strip({ .name = "a [ignore]", .blend = layer::BlendMode::Overlay }), strip({ .name = "b", .group = 1U }),
        { .attributes = { .name = "c", .group = 0U } }, strip({ .name = "d [mesh:e]", .group = 2U }) };
    std::vector<std::string> notes;
    const std::vector<painted::Layer> made = painted::layersOf(painting, &notes);
    BOOST_REQUIRE_EQUAL(made.size(), 1U);
    BOOST_CHECK(made[0].called == "d" && made[0].mesh && !made[0].skin);
    BOOST_TEST(notes == (std::vector<std::string>{ "the layer d [mesh:e] names a mesh to follow, which a figure from a painted file does not do",
        "the group [skin] has a tag with no value and no name to take, so the tag does nothing" }), boost::test_tools::per_element());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
