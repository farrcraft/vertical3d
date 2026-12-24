/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/ui/Immediate.h>
#include <api/ui/immediate/Picker.h>
#include <api/ui/tests/support/Layer.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <glm/geometric.hpp>
#include <glm/vec3.hpp>

namespace v3d::ui::layer {
namespace {

/**
 * A panel of one colour over a button, and what each frame of it answered.
 **/
struct Swatch final {
    Swatch() :
        ui(build(&written)) {
        canvas.resize(glm::uvec2(400, 400));
    }

    void frame(const v3d::ui::Immediate::Input& input) {
        canvas.clear();
        written.clear();
        layer::frame(&ui, &canvas, input, [this]() {
            changed = ui.colour("Base", &value, look);
            finished = ui.itemFinished();
            pressed = ui.button("Under") || pressed;
        });
        edits += changed ? 1 : 0;
        ends += finished ? 1 : 0;
    }

    void click(const glm::vec2& at) {
        frame(hover(at));
        frame(press(at));
        frame(release(at));
    }

    /** Open the picker, and draw it once. **/
    void open() {
        click(firstRow);
        frame(hover(away));
        frame(hover(away));
    }

    bool shown() const {
        return wrote(written, "R") && wrote(written, "V");
    }

    /** Where a number's label was written, which is inside its field. **/
    glm::vec2 field(const std::string& label) const {
        const auto found = std::ranges::find(written, label, &Written::text);
        BOOST_REQUIRE(found != written.end());
        return found->pen;
    }

    /** Type into one of the picker's numbers and enter it. **/
    void type(const std::string& label, std::string_view text) {
        const glm::vec2 at = field(label) - glm::vec2(0.0F, 2.0F);
        click(at);
        BOOST_REQUIRE(ui.typing());
        BOOST_CHECK(ui.typed(text));
        BOOST_CHECK(ui.press("return"));
        frame(hover(at));
        frame(hover(at));
    }

    // away from the picker, which opens under the swatch at the left of the canvas
    static constexpr glm::vec2 away{ 390.0F, 390.0F };
    // the plane's top left corner and its side at a scale of 1, with no space named: a bar and a
    // padding down, and 8 lines
    static constexpr glm::vec2 plane{ 6.0F, 28.0F };
    static constexpr float side = 144.0F;

    std::vector<Written> written;
    v3d::render::realtime::canvas::Canvas canvas;
    v3d::ui::Immediate ui;
    v3d::ui::Immediate::ColourLook look;
    glm::vec3 value{ 0.8F, 0.2F, 0.2F };
    bool changed = false;
    bool finished = false;
    bool pressed = false;
    int edits = 0;
    int ends = 0;
};

void checkClose(const glm::vec3& actual, const glm::vec3& expected) {
    BOOST_CHECK_MESSAGE(glm::distance(actual, expected) < 0.002F, actual.r << " " << actual.g << " " << actual.b << " is not "
        << expected.r << " " << expected.g << " " << expected.b);
}

BOOST_AUTO_TEST_SUITE(immediate_colour_test)

/**
 * A colour goes to hue, saturation and value and back, those outside a display's gamut
 * included, and a grey keeps the hue it had.
 **/
BOOST_AUTO_TEST_CASE(a_colour_survives_hue_saturation_and_value) {
    using v3d::ui::immediate::Picker;
    const std::vector<glm::vec3> colours = { { 1.0F, 0.0F, 0.0F }, { 0.2F, 0.7F, 0.1F }, { 0.1F, 0.3F, 0.9F }, { 0.9F, 0.1F, 0.6F },
        { 0.5F, 0.5F, 0.5F }, { 4.0F, 2.0F, 1.0F }, { 0.6F, -0.1F, 0.2F } };
    for (const glm::vec3& colour : colours) {
        checkClose(Picker::toRgb(Picker::toHsv(colour, glm::vec3(0.0F))), colour);
    }
    checkClose(Picker::toHsv({ 0.0F, 1.0F, 0.0F }, glm::vec3(0.0F)), { 120.0F, 1.0F, 1.0F });
    checkClose(Picker::toHsv(glm::vec3(0.25F), { 200.0F, 0.5F, 0.5F }), { 200.0F, 0.0F, 0.25F });
    checkClose(Picker::toHsv(glm::vec3(0.0F), { 200.0F, 0.5F, 0.5F }), { 200.0F, 0.5F, 0.0F });
}

/**
 * A click on the swatch opens the picker over what is under it, and another click closes it.
 **/
BOOST_AUTO_TEST_CASE(a_click_on_the_swatch_opens_and_closes_the_picker) {
    Swatch swatch;
    swatch.frame(hover(firstRow));
    BOOST_CHECK(!swatch.shown());
    swatch.open();
    BOOST_CHECK(swatch.shown());

    // the button is under the picker, so the click lands on the plane
    swatch.click(glm::vec2(20.0F, 35.0F));
    BOOST_CHECK(!swatch.pressed);
    BOOST_CHECK(swatch.shown());

    swatch.click(firstRow);
    swatch.frame(hover(Swatch::away));
    BOOST_CHECK(!swatch.shown());
    swatch.click(glm::vec2(20.0F, 35.0F));
    BOOST_CHECK(swatch.pressed);
}

/**
 * A press outside the picker closes it, and so does an escape, which reaches no binding. With no
 * picker open an escape is the app's.
 **/
BOOST_AUTO_TEST_CASE(a_press_outside_or_an_escape_closes_the_picker) {
    Swatch swatch;
    BOOST_CHECK(!swatch.ui.press("escape"));
    swatch.open();
    swatch.frame(press(Swatch::away));
    swatch.frame(release(Swatch::away));
    BOOST_CHECK(!swatch.shown());

    swatch.open();
    BOOST_CHECK(swatch.shown());
    BOOST_CHECK(!swatch.ui.press("e"));
    BOOST_CHECK(swatch.ui.press("escape"));
    swatch.frame(hover(Swatch::away));
    swatch.frame(hover(Swatch::away));
    BOOST_CHECK(!swatch.shown());
    BOOST_CHECK(!swatch.ui.press("escape"));
    BOOST_CHECK_EQUAL(swatch.edits, 0);
}

/**
 * A number typed for a channel sets that channel, and one typed for the value keeps the hue and
 * the saturation. Each is one finished edit, and a number past the range stops at its end.
 **/
BOOST_AUTO_TEST_CASE(the_fields_set_the_colour) {
    Swatch swatch;
    swatch.open();
    swatch.type("G", "0.5");
    checkClose(swatch.value, { 0.8F, 0.5F, 0.2F });
    BOOST_CHECK_EQUAL(swatch.edits, 1);
    BOOST_CHECK_EQUAL(swatch.ends, 1);

    swatch.type("V", "0.4");
    checkClose(swatch.value, { 0.4F, 0.25F, 0.1F });
    BOOST_CHECK_EQUAL(swatch.ends, 2);

    swatch.type("H", "240");
    checkClose(swatch.value, { 0.1F, 0.1F, 0.4F });
    swatch.type("R", "7");
    checkClose(swatch.value, { 1.0F, 0.1F, 0.4F });
}

/**
 * A drag over the plane sets the saturation across it and the value up it, and one down the strip
 * sets the hue. The whole drag is one finished edit, wherever the cursor goes.
 **/
BOOST_AUTO_TEST_CASE(a_drag_sets_the_colour) {
    Swatch swatch;
    swatch.open();
    const glm::vec2 middle = Swatch::plane + glm::vec2(Swatch::side * 0.5F);
    swatch.frame(hover(middle));
    swatch.frame(press(middle));
    swatch.frame(hold(middle));
    checkClose(swatch.value, { 0.5F, 0.25F, 0.25F });
    BOOST_CHECK_EQUAL(swatch.ends, 0);

    // past the top right corner, which is the hue at its strongest
    const glm::vec2 past = Swatch::plane + glm::vec2(Swatch::side + 60.0F, -20.0F);
    swatch.frame(hold(past));
    swatch.frame(release(past));
    swatch.frame(hover(Swatch::away));
    checkClose(swatch.value, { 1.0F, 0.0F, 0.0F });
    BOOST_CHECK_EQUAL(swatch.ends, 1);

    // a third of the way down the strip, a gap past the plane, is green
    swatch.click(glm::vec2(Swatch::plane.x + Swatch::side + 10.0F, Swatch::plane.y + (Swatch::side / 3.0F)));
    swatch.frame(hover(Swatch::away));
    checkClose(swatch.value, { 0.0F, 1.0F, 0.0F });
    BOOST_CHECK_EQUAL(swatch.ends, 2);
}

/**
 * A colour taken to black and back in one drag keeps its hue.
 **/
BOOST_AUTO_TEST_CASE(a_drag_through_black_keeps_the_hue) {
    Swatch swatch;
    swatch.value = glm::vec3(0.0F, 0.0F, 1.0F);
    swatch.open();
    const glm::vec2 bottom = Swatch::plane + glm::vec2(Swatch::side, Swatch::side + 4.0F);
    const glm::vec2 inside = Swatch::plane + glm::vec2(Swatch::side - 1.0F, Swatch::side - 1.0F);
    swatch.frame(hover(inside));
    swatch.frame(press(inside));
    swatch.frame(hold(bottom));
    swatch.frame(hold(bottom));
    checkClose(swatch.value, glm::vec3(0.0F));
    const glm::vec2 top = Swatch::plane + glm::vec2(Swatch::side, 0.0F);
    swatch.frame(hold(top));
    swatch.frame(release(top));
    swatch.frame(hover(Swatch::away));
    checkClose(swatch.value, { 0.0F, 0.0F, 1.0F });
}

/**
 * The colour is drawn through the caller's conversion, and the numbers are the space's own. The
 * space is named in the picker.
 **/
BOOST_AUTO_TEST_CASE(a_colour_is_drawn_through_its_space) {
    Swatch swatch;
    swatch.value = glm::vec3(0.25F);
    swatch.look.space = "lin_ap1_scene";
    swatch.look.shown = [](const glm::vec3& colour) { return glm::vec3(colour.r * 2.0F, colour.g, 5.0F); };
    swatch.open();
    BOOST_CHECK(wrote(swatch.written, "lin_ap1_scene"));
    BOOST_CHECK(wrote(swatch.written, "0.25"));
    const auto& vertices = swatch.canvas.vertices();
    BOOST_CHECK(std::ranges::any_of(vertices, [](const auto& vertex) { return vertex.colour == glm::vec4(0.5F, 0.25F, 1.0F, 1.0F); }));
    BOOST_CHECK(std::ranges::none_of(vertices, [](const auto& vertex) { return vertex.colour == glm::vec4(0.25F, 0.25F, 0.25F, 1.0F); }));
}

/**
 * At twice the scale the picker is twice the size, and near the bottom of the canvas it opens
 * over its swatch.
 **/
BOOST_AUTO_TEST_CASE(the_picker_follows_the_scale_and_stays_on_the_canvas) {
    Swatch swatch;
    swatch.canvas.resize(glm::uvec2(800, 800));
    swatch.open();
    const glm::vec2 red = swatch.field("R");
    const glm::vec2 blue = swatch.field("B");
    swatch.ui.scale(2.0F);
    BOOST_CHECK_EQUAL(swatch.ui.scale(), 2.0F);
    swatch.frame(hover(Swatch::away));
    BOOST_CHECK_CLOSE(swatch.field("B").y - swatch.field("R").y, (blue.y - red.y) * 2.0F, 0.01F);

    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(400, 400));
    std::vector<Written> written;
    v3d::ui::Immediate ui = build(&written);
    glm::vec3 value(0.5F);
    const auto panel = [&]() {
        ui.region("low", { .position = glm::vec2(0.0F, 360.0F), .size = glm::vec2(400.0F, 40.0F) }, 1.0F);
        ui.colour("Base", &value, {});
        ui.endRegion();
    };
    click(&ui, &canvas, glm::vec2(100.0F, 370.0F), panel);
    frame(&ui, &canvas, hover(glm::vec2(1.0F)), panel);
    written.clear();
    frame(&ui, &canvas, hover(glm::vec2(1.0F)), panel);
    const auto found = std::ranges::find(written, "B", &Written::text);
    BOOST_REQUIRE(found != written.end());
    BOOST_CHECK(found->pen.y < 364.0F);
}

/**
 * A swatch that stops being drawn takes its picker with it, and a disabled one opens none.
 **/
BOOST_AUTO_TEST_CASE(a_picker_needs_its_swatch) {
    Swatch swatch;
    swatch.open();
    frame(&swatch.ui, &swatch.canvas, hover(Swatch::away), []() {});
    swatch.frame(hover(Swatch::away));
    BOOST_CHECK(!swatch.shown());

    v3d::ui::Immediate ui = build(&swatch.written);
    const auto panel = [&]() {
        ui.beginDisabled();
        ui.colour("Base", &swatch.value, {});
        ui.endDisabled();
    };
    click(&ui, &swatch.canvas, firstRow, panel);
    swatch.written.clear();
    frame(&ui, &swatch.canvas, hover(Swatch::away), panel);
    frame(&ui, &swatch.canvas, hover(Swatch::away), panel);
    BOOST_CHECK(!swatch.shown());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
};  // namespace v3d::ui::layer
