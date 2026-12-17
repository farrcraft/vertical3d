/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/asset/Manager.h>
#include <api/font/text/Paragraph.h>
#include <api/font/text/style/Style.h>
#include <api/font/text/style/Effect.h>
#include <api/log/Logger.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/paint/GlyphPages.h>
#include <api/ui/paint/Text.h>
#include <api/ui/paint/TextRenderer.h>
#include <api/ui/paint/Type.h>
#include <api/ui/tests/support/Typeset.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace {

// e with an acute accent, U+00E9, as UTF-8
const char* const eAcute = "\xC3\xA9";

/**
 * What the glyph pages asked of the device.
 **/
struct Device {
    std::size_t created = 0;
    std::size_t updated = 0;
    std::size_t colourPages = 0;  /**< the pages made of four channels **/
};

/**
 * The handle a page of a number of channels is given, so a case can tell colour pages apart.
 **/
std::uint32_t pageHandle(std::uint32_t channels) {
    return channels == 4 ? 4 : 1;
}

/**
 * A renderer over the shared font whose pages are handed back without a device, since nothing
 * here draws to one.
 **/
boost::shared_ptr<v3d::ui::paint::TextRenderer> renderer(const v3d::ui::paint::TextRenderer::Faces& faces = v3d::ui::paint::TextRenderer::Faces(),
    Device* device = nullptr) {
    const boost::shared_ptr<v3d::log::Logger> logger = boost::make_shared<v3d::log::Logger>();
    const boost::shared_ptr<v3d::asset::Manager> assets = boost::make_shared<v3d::asset::Manager>("data", logger);
    v3d::ui::paint::GlyphPages pages(
        [device](const unsigned char*, std::uint32_t, std::uint32_t channels) {
            if (device != nullptr) {
                device->created++;
                device->colourPages += channels == 4 ? 1 : 0;
            }
            return v3d::render::realtime::resource::TextureHandle(pageHandle(channels));
        },
        [device](const v3d::render::realtime::resource::TextureHandle&, const glm::uvec2&, const unsigned char*, const glm::uvec2&, std::uint32_t) {
            if (device != nullptr) {
                device->updated++;
            }
        },
        [](const v3d::render::realtime::resource::TextureHandle&) {});
    return boost::make_shared<v3d::ui::paint::TextRenderer>(assets, logger, std::move(pages), v3d::ui::paint::TextRenderer::baseSize, faces);
}

/**
 * @return the top left corner of each quad a canvas holds
 **/
std::vector<glm::vec2> corners(const v3d::render::realtime::canvas::Canvas& canvas) {
    std::vector<glm::vec2> found;
    for (std::size_t vertex = 0; vertex < canvas.vertices().size(); vertex += 4) {
        found.push_back(canvas.vertices()[vertex].position);
    }
    return found;
}

BOOST_AUTO_TEST_SUITE(text_renderer_test)

/**
 * Any character the faces have is measured and drawn, with no set of glyphs named up front, and
 * one written as several UTF-8 bytes is one glyph.
 **/
BOOST_AUTO_TEST_CASE(any_character_is_drawn) {
    Device device;
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer(v3d::ui::paint::TextRenderer::Faces(), &device);
    BOOST_REQUIRE(text->loaded());
    const float accent = text->width(eAcute);
    BOOST_REQUIRE(accent > 0.0F);
    BOOST_CHECK_CLOSE(text->width(std::string(eAcute) + eAcute), accent * 2.0F, 0.01F);

    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(640, 480));
    text->draw(&canvas, std::string("a ") + eAcute, glm::vec2(10.0F, 100.0F), glm::vec4(1.0F));
    // a quad for each letter, and none for the space between them
    BOOST_CHECK_EQUAL(canvas.vertices().size(), 8U);
    BOOST_CHECK_EQUAL(device.created, 1U);
    // a space at the end of a string counts towards its width
    BOOST_CHECK_GT(text->width("a "), text->width("a"));
}

/**
 * A glyph lands on whole pixels, with the baseline rounded to one, and a pen a quarter of a
 * pixel on is drawn from another rasterization of the glyph.
 **/
BOOST_AUTO_TEST_CASE(glyphs_land_on_whole_pixels) {
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer();
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(640, 480));
    text->draw(&canvas, "l", glm::vec2(10.0F, 100.4F), glm::vec4(1.0F), 12.0F);
    text->draw(&canvas, "l", glm::vec2(10.3F, 100.4F), glm::vec4(1.0F), 12.0F);
    const std::vector<glm::vec2> placed = corners(canvas);
    BOOST_REQUIRE_EQUAL(placed.size(), 2U);
    for (const glm::vec2& corner : placed) {
        BOOST_CHECK_EQUAL(corner.x, std::floor(corner.x));
        BOOST_CHECK_EQUAL(corner.y, std::floor(corner.y));
    }
    // the quarter step may carry the glyph's left edge over into the next pixel
    BOOST_CHECK(placed[1].x - placed[0].x == 0.0F || placed[1].x - placed[0].x == 1.0F);
    // the two steps are separate glyphs, so they sample different places in the page
    BOOST_CHECK(canvas.vertices()[0].uv != canvas.vertices()[4].uv);
}

/**
 * A larger size is rasterized at that size rather than scaled, so a letter half as tall again
 * is within a pixel of half as tall again.
 **/
BOOST_AUTO_TEST_CASE(a_new_size_is_rasterized_at_that_size) {
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer();
    const auto height = [&text](float size) {
        v3d::render::realtime::canvas::Canvas canvas;
        canvas.resize(glm::uvec2(640, 480));
        text->draw(&canvas, "H", glm::vec2(10.0F, 100.0F), glm::vec4(1.0F), size);
        BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4U);
        return canvas.vertices()[2].position.y - canvas.vertices()[0].position.y;
    };
    const float small = height(12.0F);
    const float large = height(18.0F);
    BOOST_CHECK(std::abs(large - (small * 1.5F)) <= 1.5F);
    BOOST_CHECK(large > small);
}

/**
 * The renderer draws semibold text in its own face, wider than regular text.
 **/
BOOST_AUTO_TEST_CASE(semibold_text_is_set_in_its_own_face) {
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer();
    BOOST_REQUIRE(text->loaded());

    const float regular = text->width("Settings");
    const float semiBold = text->width("Settings", 0.0F, v3d::ui::paint::Weight::SemiBold);
    BOOST_CHECK_GT(semiBold, regular);
}

/**
 * A glyph its face draws in colour is painted onto a page of four channels, and drawn there as a
 * picture in its own colours, faded by the text's alpha, beside text drawn as coverage.
 **/
BOOST_AUTO_TEST_CASE(a_colour_glyph_is_drawn_from_a_colour_page) {
    // Inter has a glyph of its own at U+E000, so the fixture is the first face and draws it, and
    // Inter sets the A after it
    v3d::ui::paint::TextRenderer::Faces faces;
    faces.regular = "../fonts/colr0.ttf";
    faces.semiBold.clear();
    faces.fallback = v3d::ui::paint::TextRenderer::defaultFont;
    Device device;
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer(faces, &device);
    BOOST_REQUIRE(text->loaded());
    v3d::render::realtime::canvas::Canvas canvas;
    // the fixture's U+E000, red on the left and blue on the right, then an A
    text->draw(&canvas, "\uE000A", glm::vec2(10.0F, 50.0F), glm::vec4(0.0F, 0.0F, 0.0F, 0.5F), 20.0F);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 8U);
    BOOST_CHECK_EQUAL(canvas.vertices()[0].contrast, -1.0F);
    BOOST_CHECK(canvas.vertices()[0].colour == glm::vec4(1.0F, 1.0F, 1.0F, 0.5F));
    BOOST_CHECK_GE(canvas.vertices()[4].contrast, 0.0F);
    // the em square is 20 pixels, from 4 below the baseline
    BOOST_CHECK_CLOSE(canvas.vertices()[2].position.y - canvas.vertices()[0].position.y, 20.0F, 0.01F);
    BOOST_CHECK_EQUAL(device.colourPages, 1U);
    BOOST_REQUIRE_EQUAL(canvas.batches().size(), 2U);
    BOOST_CHECK_EQUAL(canvas.batches()[0].texture.id(), pageHandle(4));
}

/**
 * An emoji the text faces lack is drawn from the emoji face, its sequence one glyph in colour.
 **/
BOOST_AUTO_TEST_CASE(an_emoji_is_drawn_in_colour_from_the_emoji_face) {
    Device device;
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer(v3d::ui::paint::TextRenderer::Faces(), &device);
    BOOST_REQUIRE(text->loaded());
    v3d::render::realtime::canvas::Canvas canvas;
    // a woman and a laptop, joined by a zero width joiner
    text->draw(&canvas, "\U0001F469\u200D\U0001F4BB", glm::vec2(10.0F, 50.0F), glm::vec4(1.0F), 20.0F);
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4U);
    BOOST_CHECK_EQUAL(canvas.vertices()[0].contrast, -1.0F);
    BOOST_CHECK_EQUAL(device.colourPages, 1U);
}

/**
 * A character the regular face lacks is drawn from the fallback, and measures as it does in a
 * renderer of the fallback's face alone.
 **/
BOOST_AUTO_TEST_CASE(a_character_the_face_lacks_comes_from_the_fallback) {
    // U+01C4, which Noto Sans has and Inter does not
    const std::string dzCaron = "\xC7\x84";
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer();
    v3d::ui::paint::TextRenderer::Faces alone;
    alone.regular = v3d::ui::paint::TextRenderer::fallbackFont;
    alone.semiBold.clear();
    alone.fallback.clear();
    alone.emoji.clear();
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> noto = renderer(alone);
    BOOST_REQUIRE(text->loaded());
    BOOST_REQUIRE(noto->loaded());

    BOOST_CHECK_GT(text->width(dzCaron), 0.0F);
    BOOST_CHECK_CLOSE(text->width(dzCaron), noto->width(dzCaron), 0.01F);
    BOOST_CHECK_CLOSE(text->width(dzCaron, 0.0F, v3d::ui::paint::Weight::SemiBold), noto->width(dzCaron), 0.01F);
}

/**
 * A semibold face or a fallback that cannot be loaded leaves the renderer working: semibold
 * text is set in the regular face.
 **/
BOOST_AUTO_TEST_CASE(a_missing_semibold_face_sets_semibold_text_regular) {
    v3d::ui::paint::TextRenderer::Faces missing;
    missing.semiBold = "fonts/missing.ttf";
    missing.fallback = "fonts/missing.ttf";
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer(missing);
    BOOST_REQUIRE(text->loaded());
    BOOST_CHECK_CLOSE(text->width("Settings", 0.0F, v3d::ui::paint::Weight::SemiBold), text->width("Settings"), 0.01F);
}

/**
 * A theme's weight number is read as CSS reads it: below 500 regular, 500 and above semibold.
 **/
BOOST_AUTO_TEST_CASE(a_weight_number_names_regular_or_semibold) {
    BOOST_CHECK(v3d::ui::paint::weight(400.0F) == v3d::ui::paint::Weight::Regular);
    BOOST_CHECK(v3d::ui::paint::weight(499.0F) == v3d::ui::paint::Weight::Regular);
    BOOST_CHECK(v3d::ui::paint::weight(500.0F) == v3d::ui::paint::Weight::SemiBold);
    BOOST_CHECK(v3d::ui::paint::weight(700.0F) == v3d::ui::paint::Weight::SemiBold);
}

/**
 * A paragraph is drawn in its style's colour, with its effects beneath it: every glyph's first
 * effect, then every glyph's second, then the glyphs. An outline's quad holds its glyph's, and
 * a shadow's is moved by its offset.
 **/
BOOST_AUTO_TEST_CASE(effects_are_drawn_beneath_a_paragraph) {
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer();
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(640, 480));
    v3d::font::text::style::Style style = text->style(24.0F);
    style.colour = glm::vec4(1.0F, 0.5F, 0.0F, 1.0F);
    style.effects = { v3d::font::text::style::Effect{ .colour = glm::vec4(0.0F, 0.0F, 0.0F, 0.25F), .width = 1.5F, .offset = glm::vec2(2.0F, 3.0F) },
        v3d::font::text::style::Effect{ .width = 1.5F } };
    text->draw(&canvas, v3d::font::text::Paragraph(text->shaping(), "lo", style), glm::vec2(10.0F, 100.0F));

    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 24U);
    BOOST_REQUIRE_GE(canvas.batches().size(), 2U);
    BOOST_CHECK(canvas.batches().front().text);
    BOOST_CHECK(!canvas.batches().back().text);
    const std::vector<glm::vec2> placed = corners(canvas);
    BOOST_CHECK_EQUAL(canvas.vertices()[0].colour.a, 0.25F);
    BOOST_CHECK_EQUAL(canvas.vertices()[4].colour.a, 0.25F);
    BOOST_CHECK_EQUAL(canvas.vertices()[8].colour.a, 1.0F);
    BOOST_CHECK(canvas.vertices()[16].colour == style.colour);
    // the shadow of l, as wide as the outline and so from one field, then its outline, then l
    BOOST_CHECK_CLOSE(placed[0].x - 2.0F, placed[2].x, 0.01F);
    BOOST_CHECK_CLOSE(placed[0].y - 3.0F, placed[2].y, 0.01F);
    BOOST_CHECK_LT(placed[2].x, placed[4].x);
    BOOST_CHECK_LT(placed[2].y, placed[4].y);
    BOOST_CHECK_GT(canvas.vertices()[10].position.x, canvas.vertices()[18].position.x);
    BOOST_CHECK_GT(canvas.vertices()[10].position.y, canvas.vertices()[18].position.y);
}

/**
 * A glyph carries its style's contrast, which marks it as text, and an effect carries none.
 **/
BOOST_AUTO_TEST_CASE(glyphs_carry_their_style_contrast) {
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer();
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(640, 480));
    v3d::font::text::style::Style style = text->style(24.0F);
    style.contrast = 0.4F;
    style.effects = { v3d::font::text::style::Effect{ .width = 1.0F } };
    text->draw(&canvas, v3d::font::text::Paragraph(text->shaping(), "l", style), glm::vec2(10.0F, 100.0F));
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 8U);
    BOOST_CHECK_EQUAL(canvas.vertices()[0].contrast, 0.0F);
    BOOST_CHECK_EQUAL(canvas.vertices()[4].contrast, 0.4F);

    canvas.clear();
    text->draw(&canvas, "l", glm::vec2(10.0F, 100.0F), glm::vec4(1.0F));
    BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 4U);
    BOOST_CHECK_EQUAL(canvas.vertices()[0].contrast, 0.0F);
}

/**
 * The monospaced fixture sets every character ten pixels wide, which the ui's cases rely on.
 **/
BOOST_AUTO_TEST_CASE(the_monospaced_fixture_is_ten_pixels_a_character) {
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = v3d::ui::typeset::mono();
    BOOST_REQUIRE(text->loaded());
    BOOST_CHECK_EQUAL(text->width("a"), v3d::ui::typeset::characterWidth);
    BOOST_CHECK_EQUAL(text->width("Wil 24"), 6.0F * v3d::ui::typeset::characterWidth);
}

/**
 * A trace is told each line drawn: its text without the space at its end, where its baseline
 * starts, and its colour.
 **/
BOOST_AUTO_TEST_CASE(a_trace_is_told_each_line_drawn) {
    std::vector<v3d::ui::typeset::Written> written;
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = v3d::ui::typeset::mono(&written);
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(640, 480));
    const glm::vec4 red(1.0F, 0.0F, 0.0F, 1.0F);
    text->draw(&canvas, "one \ntwo", glm::vec2(10.0F, 100.0F), red);
    BOOST_REQUIRE_EQUAL(written.size(), 2U);
    BOOST_CHECK_EQUAL(written[0].text, "one");
    BOOST_CHECK_EQUAL(written[1].text, "two");
    BOOST_CHECK_EQUAL(written[0].pen.x, 10.0F);
    BOOST_CHECK_EQUAL(written[0].pen.y, 100.0F);
    BOOST_CHECK_GT(written[1].pen.y, written[0].pen.y);
    BOOST_CHECK(written[1].colour == red);
}

/**
 * In tabular figures every digit is one width, so a number that changes keeps its width, and
 * the letters around it are set as they are.
 **/
BOOST_AUTO_TEST_CASE(tabular_figures_are_one_width) {
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer();
    const v3d::ui::paint::Type figures = v3d::ui::paint::Type(text, 0.0F).tabular();
    BOOST_CHECK_CLOSE(figures.width("111"), figures.width("888"), 0.01F);
    BOOST_CHECK_CLOSE(figures.width("1"), figures.width("0"), 0.01F);
    BOOST_CHECK_CLOSE(figures.width("fps"), text->width("fps"), 0.01F);
}

/**
 * A variable face's glyphs and their effects' fields are made at the coordinates the style's
 * variations set: the fixture's bar is as wide in units as its weight.
 **/
BOOST_AUTO_TEST_CASE(a_variable_face_is_drawn_at_its_style_coordinates) {
    v3d::ui::paint::TextRenderer::Faces faces;
    faces.regular = "../fonts/variable.ttf";
    faces.semiBold.clear();
    const boost::shared_ptr<v3d::ui::paint::TextRenderer> text = renderer(faces);
    BOOST_REQUIRE(text->loaded());
    v3d::font::text::style::Style style = text->style(100.0F);
    style.effects = { v3d::font::text::style::Effect{ .width = 2.0F } };
    const auto widths = [&text, &style]() {
        v3d::render::realtime::canvas::Canvas canvas;
        text->draw(&canvas, "\uE000", glm::vec2(10.0F, 150.0F), style);
        BOOST_REQUIRE_EQUAL(canvas.vertices().size(), 8U);
        // the effect, then the glyph
        return glm::vec2(canvas.vertices()[2].position.x - canvas.vertices()[0].position.x,
            canvas.vertices()[6].position.x - canvas.vertices()[4].position.x);
    };
    const glm::vec2 regular = widths();
    style.variations = { { "wght", 650.0F } };
    const glm::vec2 varied = widths();
    BOOST_CHECK_CLOSE(varied.y - regular.y, 25.0F, 5.0F);
    BOOST_CHECK_CLOSE(varied.x - regular.x, 25.0F, 10.0F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
