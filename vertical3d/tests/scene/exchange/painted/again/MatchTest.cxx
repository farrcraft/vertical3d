/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/image/Image.h>
#include <vertical3d/src/scene/exchange/painted/again/Match.h>
#include <vertical3d/src/scene/exchange/painted/again/Paint.h>
#include <vertical3d/src/scene/exchange/painted/Layer.h>
#include <vertical3d/src/scene/image/Frame.h>
#include <vertical3d/src/scene/image/Layer.h>
#include <vertical3d/src/scene/image/Part.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace {

namespace again = v3d::editor::scene::exchange::painted::again;
namespace image = v3d::editor::scene::image;
namespace painted = v3d::editor::scene::exchange::painted;
using again::Match;
using v3d::image::Image;

/** What a file has of a layer: its id, its name and its paint. **/
struct Said final {
    std::optional<std::uint32_t> id;
    std::string name;
    unsigned char paint = 0;
};

/** What a file had when it was read, and what it has now. **/
struct Painted final {
    std::vector<Said> before;
    std::vector<Said> after;
};

/**
 * An image with one painted pixel for each channel value given, side by side from a column.
 **/
boost::shared_ptr<Image> strip(const glm::uvec2& size, unsigned int column, const std::vector<unsigned char>& values, unsigned char clear = 0) {
    boost::shared_ptr<Image> made = boost::make_shared<Image>(size, Image::Format::RGBA, Image::ChannelType::Integer8);
    for (std::size_t each = 0; each < made->size(); each++) {
        made->data()[each] = each % 4 == 3 ? 0 : clear;
    }
    for (std::size_t each = 0; each < values.size(); each++) {
        unsigned char* const pixel = made->data() + ((column + each) * 4);
        pixel[0] = values[each];
        pixel[1] = 0;
        pixel[2] = 0;
        pixel[3] = 255;
    }
    return made;
}

/**
 * Match the layers of one file to those of another, in words: each layer's name, the name the part
 * had and what told it.
 **/
std::string matched(const Painted& file) {
    const std::vector<Said>& before = file.before;
    const std::vector<Said>& after = file.after;
    std::vector<image::Part> parts{ { .id = 1, .name = "a rectangle" } };
    for (const Said& each : before) {
        parts.push_back({ .id = static_cast<std::int64_t>(parts.size()) + 1, .name = "part", .layer = image::Layer{ .id = each.id, .name = each.name } });
    }
    std::vector<painted::Layer> layers(after.size());
    for (std::size_t each = 0; each < after.size(); each++) {
        layers[each].id = after[each].id;
        layers[each].name = after[each].name;
        layers[each].pixels = strip(glm::uvec2(3U, 1U), 1, { after[each].paint });
    }
    const std::vector<Match> made = Match::of(parts, layers, [&before](std::size_t part) {
        return before[part - 1].paint == 0 ? boost::shared_ptr<Image>() : strip(glm::uvec2(2U, 1U), 0, { before[part - 1].paint });
    });
    std::string said;
    for (std::size_t each = 0; each < made.size(); each++) {
        said += (each == 0 ? "" : ", ") + layers[each].name;
        if (!made[each].part) {
            said += " new";
            continue;
        }
        said += " " + parts[*made[each].part].layer.value_or(image::Layer()).name;
        switch (made[each].by) {
            case Match::By::IdAndName: said += " id+name"; break;
            case Match::By::Name: said += " name"; break;
            case Match::By::Pixels: said += " pixels"; break;
            case Match::By::Id: said += " id"; break;
            case Match::By::Hand: said += " hand"; break;
        }
    }
    return said;
}

BOOST_AUTO_TEST_SUITE(painted_again_match_test)

/**
 * An id and a name together come before the name alone, and a name counts only when one layer and
 * one part have it.
 **/
BOOST_AUTO_TEST_CASE(a_layer_is_matched_by_its_id_and_its_name) {
    BOOST_CHECK_EQUAL(matched({ { { 1, "arm", 10 }, { 2, "arm", 20 } }, { { 2, "arm", 1 }, { 1, "arm", 2 } } }), "arm arm id+name, arm arm id+name");
    BOOST_CHECK_EQUAL(matched({ { { 1, "arm", 10 }, { 2, "leg", 20 } }, { { 2, "arm", 1 }, { 1, "leg", 2 } } }), "arm arm name, leg leg name");
    BOOST_CHECK_EQUAL(matched({ { { {}, "arm", 10 } }, { { {}, "arm", 1 } } }), "arm arm name");
    BOOST_CHECK_EQUAL(matched({ { { {}, "arm", 10 }, { {}, "arm", 20 } }, { { {}, "arm", 1 }, { {}, "leg", 2 } } }), "arm new, leg new");
    BOOST_CHECK_EQUAL(matched({ { { {}, "arm", 10 } }, { { {}, "arm", 1 }, { {}, "arm", 2 } } }), "arm new, arm new");
}

/**
 * A renamed layer is matched by its paint, before its id, unless two have the same paint.
 **/
BOOST_AUTO_TEST_CASE(a_renamed_layer_is_matched_by_its_paint) {
    BOOST_CHECK_EQUAL(matched({ { { 1, "arm", 10 }, { 2, "leg", 20 } }, { { 1, "calf", 20 }, { 2, "hand", 10 } } }), "calf leg pixels, hand arm pixels");
    BOOST_CHECK_EQUAL(matched({ { { {}, "arm", 10 }, { {}, "leg", 10 } }, { { {}, "calf", 10 } } }), "calf new");
    BOOST_CHECK_EQUAL(matched({ { { {}, "arm", 10 } }, { { {}, "calf", 10 }, { {}, "hand", 10 } } }), "calf new, hand new");
    // a part whose PNG is lost has no paint to match by
    BOOST_CHECK_EQUAL(matched({ { { {}, "arm", 0 } }, { { {}, "calf", 10 } } }), "calf new");
}

/**
 * An id alone matches one layer to one part, when both are all that is left and the ids of the
 * layers matched by name did not change.
 **/
BOOST_AUTO_TEST_CASE(an_id_alone_matches_only_what_is_left_over) {
    BOOST_CHECK_EQUAL(matched({ { { 1, "arm", 10 }, { 2, "leg", 20 } }, { { 1, "arm", 1 }, { 2, "calf", 2 } } }), "arm arm id+name, calf leg id");
    BOOST_CHECK_EQUAL(matched({ { { 1, "arm", 10 } }, { { 2, "calf", 2 } } }), "calf new");
    BOOST_CHECK_EQUAL(matched({ { { {}, "arm", 10 } }, { { {}, "calf", 2 } } }), "calf new");
    // two are missing, and then two are new
    BOOST_CHECK_EQUAL(matched({ { { 1, "arm", 10 }, { 2, "leg", 20 } }, { { 2, "calf", 2 } } }), "calf new");
    BOOST_CHECK_EQUAL(matched({ { { 2, "leg", 20 } }, { { 2, "calf", 2 }, { 3, "hand", 3 } } }), "calf new, hand new");
    // the arm was numbered again, so the leg can have been too
    BOOST_CHECK_EQUAL(matched({ { { 1, "arm", 10 }, { 2, "leg", 20 } }, { { 3, "arm", 1 }, { 2, "calf", 2 } } }), "arm arm name, calf new");
}

/**
 * Paint is the same wherever it lies in its picture, whatever color the clear pixels have. A
 * picture with none is like no other.
 **/
BOOST_AUTO_TEST_CASE(paint_is_compared_without_what_is_clear) {
    const std::vector<std::byte> paint = again::paintIn(*strip(glm::uvec2(4U, 1U), 0, { 10, 20 }));
    BOOST_CHECK(!paint.empty());
    BOOST_CHECK(again::paintIn(*strip(glm::uvec2(5U, 2U), 3, { 10, 20 }, 99)) == paint);
    BOOST_CHECK(again::paintIn(*strip(glm::uvec2(4U, 1U), 0, { 10, 21 })) != paint);
    BOOST_CHECK(again::paintIn(*strip(glm::uvec2(4U, 1U), 0, { 10, 20, 20 })) != paint);
    BOOST_CHECK(again::paintIn(*strip(glm::uvec2(4U, 1U), 0, {})).empty());
    // the color of a clear pixel between two others does not count
    const boost::shared_ptr<Image> gap = strip(glm::uvec2(3U, 1U), 0, { 10, 50, 20 });
    const boost::shared_ptr<Image> other = strip(glm::uvec2(3U, 1U), 0, { 10, 60, 20 });
    gap->data()[7] = 0;
    other->data()[7] = 0;
    BOOST_CHECK(again::paintIn(*gap) == again::paintIn(*other));
    Image wide(glm::uvec2(2U, 1U), Image::Format::RGBA, Image::ChannelType::Integer16);
    wide.values<std::uint16_t>()[3] = 65535;
    Image narrow(glm::uvec2(2U, 1U), Image::Format::RGBA, Image::ChannelType::Integer8);
    narrow.values<std::uint8_t>()[3] = 255;
    BOOST_CHECK(!again::paintIn(wide).empty());
    BOOST_CHECK(again::paintIn(wide) != again::paintIn(narrow));
}

/**
 * A frame grows to hold a layer and never shrinks. What it adds is clear, in the color of the
 * nearest pixel of the layer.
 **/
BOOST_AUTO_TEST_CASE(a_frame_grows_around_its_layer) {
    const std::vector<image::Part> parts{ { .id = 1, .name = "arm",
        .layer = image::Layer{ .name = "arm", .frame = { .corner = glm::ivec2(-1, 0), .size = glm::uvec2(2U, 1U) } } } };
    painted::Layer layer;
    layer.name = "arm";
    layer.frame = { .corner = glm::ivec2(1, -1), .size = glm::uvec2(2U, 1U) };
    layer.pixels = strip(layer.frame.size, 0, { 10, 20 });
    const std::vector<Match> made = Match::of(parts, { layer }, [](std::size_t /*part*/) { return boost::shared_ptr<Image>(); });
    BOOST_REQUIRE_EQUAL(made.size(), 1U);
    BOOST_CHECK(made[0].frame == (image::Frame{ .corner = glm::ivec2(-1, -1), .size = glm::uvec2(4U, 2U) }));

    const auto framed = again::framed(layer, made[0].frame);
    BOOST_REQUIRE(framed.has_value());
    std::vector<int> reds;
    std::vector<int> alphas;
    for (std::size_t each = 0; each < 8; each++) {
        reds.push_back((*framed)->data()[each * 4]);
        alphas.push_back((*framed)->data()[(each * 4) + 3]);
    }
    BOOST_TEST(reds == (std::vector<int>{ 10, 10, 10, 20, 10, 10, 10, 20 }), boost::test_tools::per_element());
    BOOST_TEST(alphas == (std::vector<int>{ 0, 0, 255, 255, 0, 0, 0, 0 }), boost::test_tools::per_element());
    layer.pixels = boost::make_shared<Image>(layer.frame.size, Image::Format::RGBA, Image::ChannelType::Integer16);
    layer.pixels->values<std::uint16_t>()[4] = 40000;
    layer.pixels->values<std::uint16_t>()[7] = 65535;
    const auto deep = again::framed(layer, made[0].frame);
    BOOST_REQUIRE(deep.has_value());
    BOOST_CHECK_EQUAL((*deep)->values<std::uint16_t>()[12], 40000);
    BOOST_CHECK_EQUAL((*deep)->values<std::uint16_t>()[15], 65535);
    BOOST_CHECK(again::framed(layer, layer.frame).value_or(boost::shared_ptr<Image>()) == layer.pixels);
    const auto far = again::framed(layer, { .corner = glm::ivec2(-1000000, -1), .size = glm::uvec2(1000003U, 300U) });
    BOOST_REQUIRE(!far.has_value());
    BOOST_CHECK_EQUAL(far.error().reason, "the layer arm moved too far. A picture of where it was and where it is would have 1000003 by 300 pixels");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
