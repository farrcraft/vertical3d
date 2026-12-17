/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/geometry/Bound2D.h>
#include <api/ui/Arranger.h>
#include <api/ui/Component.h>
#include <api/ui/Length.h>
#include <api/ui/component/CheckBox.h>
#include <api/ui/component/HorizontalBox.h>
#include <api/ui/component/Label.h>
#include <api/ui/component/Panel.h>
#include <api/ui/component/Scrollbar.h>
#include <api/ui/component/SelectList.h>
#include <api/ui/component/TabBar.h>
#include <api/ui/component/TabPage.h>
#include <api/ui/component/VerticalBox.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/paint/Dressing.h>
#include <api/ui/paint/Text.h>
#include <api/ui/style/Resolver.h>
#include <api/ui/style/Selector.h>
#include <api/ui/style/Style.h>
#include <api/ui/style/Theme.h>
#include <api/ui/style/property/Number.h>
#include <api/ui/paint/Type.h>
#include <api/ui/tests/support/Typeset.h>

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <boost/make_shared.hpp>
#include <entt/entt.hpp>

namespace {

const float characterWidth = 10.0F;

/** A label's name, and the text it shows. **/
struct Labelled {
    std::string name;
    std::string text;
};

/** How wide a wrapping row is, and how many cells it holds. **/
struct Row {
    float width = 0.0F;
    std::size_t cells = 0;
};

v3d::ui::paint::Type measure() {
    return v3d::ui::typeset::body();
}

boost::shared_ptr<v3d::ui::component::Label> label(const Labelled& spec) {
    boost::shared_ptr<v3d::ui::component::Label> made =
        boost::make_shared<v3d::ui::component::Label>();
    made->name(spec.name);
    made->text(spec.text);
    return made;
}

v3d::type::geometry::Bound2D canvasArea(float width, float height) {
    return v3d::type::geometry::Bound2D({.position = glm::vec2(0.0F, 0.0F), .size = glm::vec2(width, height)});
}

/**
 * A cell of a fixed size, as an inventory slot is.
 **/
boost::shared_ptr<v3d::ui::component::Panel> cell(const glm::vec2& size) {
    boost::shared_ptr<v3d::ui::component::Panel> made = boost::make_shared<v3d::ui::component::Panel>();
    made->layout().width = v3d::ui::Length(size.x, v3d::ui::Length::Unit::Pixels);
    made->layout().height = v3d::ui::Length(size.y, v3d::ui::Length::Unit::Pixels);
    return made;
}

/**
 * A row that wraps, at a width, holding a number of 48 pixel cells 8 pixels apart.
 **/
boost::shared_ptr<v3d::ui::component::HorizontalBox> grid(const Row& row,
    std::vector<boost::shared_ptr<v3d::ui::component::Panel>>* made) {
    const float width = row.width;
    const std::size_t cells = row.cells;
    boost::shared_ptr<v3d::ui::component::HorizontalBox> box = boost::make_shared<v3d::ui::component::HorizontalBox>();
    box->wrap(true);
    box->spacing(8.0F);
    box->layout().width = v3d::ui::Length(width, v3d::ui::Length::Unit::Pixels);
    for (std::size_t index = 0; index < cells; index++) {
        made->push_back(cell(glm::vec2(48.0F, 48.0F)));
        box->add(made->back());
    }
    return box;
}

BOOST_AUTO_TEST_SUITE(arranger_test)

/**
 * A tree can be laid out with no canvas and nothing to paint it.
 **/
BOOST_AUTO_TEST_CASE(a_tree_is_laid_out_without_being_drawn) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);

    const boost::shared_ptr<v3d::ui::component::Panel> plate =
        boost::make_shared<v3d::ui::component::Panel>();
    plate->layout().x = v3d::ui::Length(10.0F, v3d::ui::Length::Unit::Pixels);
    plate->layout().y = v3d::ui::Length(20.0F, v3d::ui::Length::Unit::Pixels);
    plate->layout().width = v3d::ui::Length(50.0F, v3d::ui::Length::Unit::Percent);
    plate->layout().height = v3d::ui::Length(80.0F, v3d::ui::Length::Unit::Pixels);

    const boost::shared_ptr<v3d::ui::component::Label> inner = label({.name = "inner", .text = "abc"});
    inner->layout().x = v3d::ui::Length(4.0F, v3d::ui::Length::Unit::Pixels);
    plate->add(inner);

    // no canvas, no paint
    arranger.walk(nullptr, plate,
        plate->layout().resolve(canvasArea(400.0F, 200.0F), arranger.natural(*plate, canvasArea(400.0F, 200.0F))),
        v3d::ui::Arranger::Paint());

    BOOST_CHECK_CLOSE(plate->position().x, 10.0F, 0.001F);
    BOOST_CHECK_CLOSE(plate->size().x, 200.0F, 0.001F);
    BOOST_CHECK_CLOSE(plate->size().y, 80.0F, 0.001F);
    // and the child was placed inside it, and sized from the text it holds
    BOOST_CHECK_CLOSE(inner->position().x, 14.0F, 0.001F);
    BOOST_CHECK_CLOSE(inner->size().x, 3.0F * characterWidth, 0.001F);
}

/**
 * The paint is called once per component, in the order the layout pass reaches them: a parent
 * before what it holds, so a child is drawn over its parent.
 **/
BOOST_AUTO_TEST_CASE(the_paint_is_called_once_per_component_parent_first) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);

    const boost::shared_ptr<v3d::ui::component::VerticalBox> box =
        boost::make_shared<v3d::ui::component::VerticalBox>();
    box->name("rows");
    box->layout().width = v3d::ui::Length(120.0F, v3d::ui::Length::Unit::Pixels);
    box->layout().height = v3d::ui::Length(90.0F, v3d::ui::Length::Unit::Pixels);
    box->add(label({.name = "first", .text = "a"}));
    box->add(label({.name = "second", .text = "b"}));

    std::vector<std::string> painted;
    arranger.walk(nullptr, box,
        box->layout().resolve(canvasArea(400.0F, 200.0F), arranger.natural(*box, canvasArea(400.0F, 200.0F))),
        [&painted](v3d::render::realtime::canvas::Canvas*, const boost::shared_ptr<v3d::ui::Component>& each) {
            painted.push_back(std::string(each->name()));
        });

    BOOST_REQUIRE_EQUAL(painted.size(), 3U);
    BOOST_CHECK_EQUAL(painted[0], "rows");
    BOOST_CHECK_EQUAL(painted[1], "first");
    BOOST_CHECK_EQUAL(painted[2], "second");
}

/**
 * A hidden component is neither placed nor painted, and nothing it holds is either.
 **/
BOOST_AUTO_TEST_CASE(a_hidden_component_is_not_walked) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);

    const boost::shared_ptr<v3d::ui::component::Panel> plate =
        boost::make_shared<v3d::ui::component::Panel>();
    plate->visible(false);
    plate->add(label({.name = "inner", .text = "abc"}));

    unsigned int painted = 0;
    arranger.walk(nullptr, plate, canvasArea(400.0F, 200.0F),
        [&painted](v3d::render::realtime::canvas::Canvas*, const boost::shared_ptr<v3d::ui::Component>&) {
            painted++;
        });

    BOOST_CHECK_EQUAL(painted, 0U);
}

/**
 * A check box asks for room from its own style class, not from the base.
 *
 * The mark is drawn at the size the "checkbox" class names, so sizing the row from the base
 * would leave a themed box laid out for one mark and drawn with another.
 **/
BOOST_AUTO_TEST_CASE(a_check_box_asks_for_room_from_its_own_class) {
    const boost::shared_ptr<v3d::ui::style::Theme> theme =
        boost::make_shared<v3d::ui::style::Theme>("dark");
    const boost::shared_ptr<v3d::ui::style::Style> styled =
        boost::make_shared<v3d::ui::style::Style>(v3d::ui::style::Selector{.name = "big", .className = "checkbox"});
    styled->addProperty(boost::make_shared<v3d::ui::style::property::Number>("mark-size", 40.0F), "number");
    theme->addStyle(styled);

    const boost::shared_ptr<v3d::ui::component::CheckBox> box =
        boost::make_shared<v3d::ui::component::CheckBox>();
    box->style("big");

    // with no theme, the base is all there is
    v3d::ui::style::Resolver bare;
    bare.base().markSize = 16.0F;
    BOOST_CHECK_CLOSE(v3d::ui::Arranger(measure(), bare).natural(*box, canvasArea(400.0F, 200.0F)).x, 16.0F, 0.001F);

    // with one, the row is sized for the mark that will be drawn in it rather than for the
    // base
    v3d::ui::style::Resolver styles;
    styles.base().markSize = 16.0F;
    styles.theme(theme);
    BOOST_CHECK_CLOSE(v3d::ui::Arranger(measure(), styles).natural(*box, canvasArea(400.0F, 200.0F)).x, 40.0F, 0.001F);
}

/**
 * A component that makes nothing of itself takes the room it is in, and takes it on the very
 * first pass, because layout never reads a box an earlier pass wrote.
 **/
BOOST_AUTO_TEST_CASE(an_auto_extent_is_the_room_on_the_first_walk) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);

    const boost::shared_ptr<v3d::ui::component::Panel> plate =
        boost::make_shared<v3d::ui::component::Panel>();

    arranger.walk(nullptr, plate, canvasArea(400.0F, 200.0F), v3d::ui::Arranger::Paint());

    BOOST_CHECK_CLOSE(plate->size().x, 400.0F, 0.001F);
    BOOST_CHECK_CLOSE(plate->size().y, 200.0F, 0.001F);
}

/**
 * A component that names neither x nor y sits at the corner it is anchored to. That corner
 * is its parent's rather than the canvas's, so a child of a panel away from the origin is
 * inside that panel.
 **/
BOOST_AUTO_TEST_CASE(an_auto_position_is_the_corner_of_the_parent) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);

    const boost::shared_ptr<v3d::ui::component::Panel> plate =
        boost::make_shared<v3d::ui::component::Panel>();
    plate->layout().x = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);
    plate->layout().y = v3d::ui::Length(50.0F, v3d::ui::Length::Unit::Pixels);
    plate->layout().width = v3d::ui::Length(200.0F, v3d::ui::Length::Unit::Pixels);
    plate->layout().height = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);

    const boost::shared_ptr<v3d::ui::component::Label> inner = label({.name = "inner", .text = "abc"});
    plate->add(inner);

    arranger.walk(nullptr, plate,
        plate->layout().resolve(canvasArea(400.0F, 200.0F), arranger.natural(*plate, canvasArea(400.0F, 200.0F))),
        v3d::ui::Arranger::Paint());

    BOOST_CHECK_CLOSE(inner->position().x, 100.0F, 0.001F);
    BOOST_CHECK_CLOSE(inner->position().y, 50.0F, 0.001F);
}

/**
 * A scrollbar decides how thick it is and nothing about how long, so its Auto length is the
 * box it runs down, and it is that on the first pass.
 **/
BOOST_AUTO_TEST_CASE(a_scrollbar_is_as_long_as_the_box_it_runs_down) {
    v3d::ui::style::Resolver styles;
    styles.base().scrollbarWidth = 12.0F;
    const v3d::ui::Arranger arranger(measure(), styles);

    const boost::shared_ptr<v3d::ui::component::Panel> plate =
        boost::make_shared<v3d::ui::component::Panel>();
    const boost::shared_ptr<v3d::ui::component::Scrollbar> bar =
        boost::make_shared<v3d::ui::component::Scrollbar>();
    bar->layout().anchor = v3d::ui::Layout::Anchor::TopRight;
    plate->add(bar);

    arranger.walk(nullptr, plate, canvasArea(400.0F, 200.0F), v3d::ui::Arranger::Paint());

    BOOST_CHECK_CLOSE(bar->size().x, 12.0F, 0.001F);
    BOOST_CHECK_CLOSE(bar->size().y, 200.0F, 0.001F);
}

/**
 * Along the line a flow box lays out, the children share the room, so an Auto extent there
 * is what the child makes of itself and a panel that makes nothing of itself asks for
 * nothing. Across the line it is offered the whole width.
 **/
BOOST_AUTO_TEST_CASE(an_auto_extent_along_a_flow_is_not_the_whole_line) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);

    const boost::shared_ptr<v3d::ui::component::VerticalBox> column =
        boost::make_shared<v3d::ui::component::VerticalBox>();
    const boost::shared_ptr<v3d::ui::component::Panel> first =
        boost::make_shared<v3d::ui::component::Panel>();
    first->layout().height = v3d::ui::Length(30.0F, v3d::ui::Length::Unit::Pixels);
    const boost::shared_ptr<v3d::ui::component::Panel> second =
        boost::make_shared<v3d::ui::component::Panel>();
    column->add(first);
    column->add(second);

    arranger.walk(nullptr, column, canvasArea(400.0F, 200.0F), v3d::ui::Arranger::Paint());

    BOOST_CHECK_CLOSE(first->size().y, 30.0F, 0.001F);
    // the second asks for nothing along the line rather than for the whole of it
    BOOST_CHECK_SMALL(second->size().y, 0.001F);
    BOOST_CHECK_CLOSE(second->position().y, 30.0F, 0.001F);
    // and across it, each is offered the whole width
    BOOST_CHECK_CLOSE(second->size().x, 400.0F, 0.001F);
}

/**
 * Layout never reads the box a previous pass wrote, so the same tree laid out twice lands
 * in the same place. A tree laid out against a new canvas lands against that one rather
 * than against the size before it.
 **/
BOOST_AUTO_TEST_CASE(a_second_walk_lands_where_the_first_did) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);

    const boost::shared_ptr<v3d::ui::component::Panel> plate =
        boost::make_shared<v3d::ui::component::Panel>();
    plate->layout().width = v3d::ui::Length(50.0F, v3d::ui::Length::Unit::Percent);
    const boost::shared_ptr<v3d::ui::component::Panel> inner =
        boost::make_shared<v3d::ui::component::Panel>();
    plate->add(inner);

    arranger.walk(nullptr, plate, canvasArea(400.0F, 200.0F), v3d::ui::Arranger::Paint());
    const glm::vec2 once = inner->size();
    arranger.walk(nullptr, plate, canvasArea(400.0F, 200.0F), v3d::ui::Arranger::Paint());

    BOOST_CHECK_CLOSE(inner->size().x, once.x, 0.001F);
    BOOST_CHECK_CLOSE(inner->size().y, once.y, 0.001F);

    // and the frame after a resize is against the new canvas, not the one before it
    arranger.walk(nullptr, plate, canvasArea(800.0F, 200.0F), v3d::ui::Arranger::Paint());
    BOOST_CHECK_CLOSE(inner->size().x, 800.0F, 0.001F);
}

/**
 * A label given a width wraps to it, and its Auto height becomes the rows it came to. A
 * measure of one unit per character makes where the breaks fall arithmetic.
 **/
BOOST_AUTO_TEST_CASE(a_label_with_a_width_wraps_to_it) {
    v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);
    const float line = styles.base().lineHeight;

    // "one two three four" is 18 characters; at 10 a character, 100 pixels holds "one two"
    // and then "three four"
    const boost::shared_ptr<v3d::ui::component::Label> wrapped = label({.name = "wrapped", .text = "one two three four"});
    wrapped->layout().width = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);

    const v3d::type::geometry::Bound2D room = canvasArea(400.0F, 200.0F);
    arranger.walk(nullptr, wrapped, wrapped->layout().resolve(room, arranger.natural(*wrapped, room)),
        v3d::ui::Arranger::Paint());
    BOOST_CHECK_CLOSE(wrapped->size().x, 100.0F, 0.001F);
    BOOST_CHECK_CLOSE(wrapped->size().y, 2.0F * line, 0.001F);

    // an Auto width is one line
    const boost::shared_ptr<v3d::ui::component::Label> single = label({.name = "single", .text = "one two three four"});
    arranger.walk(nullptr, single, single->layout().resolve(room, arranger.natural(*single, room)),
        v3d::ui::Arranger::Paint());
    BOOST_CHECK_CLOSE(single->size().x, 18.0F * characterWidth, 0.001F);
    BOOST_CHECK_CLOSE(single->size().y, line, 0.001F);

    // a percentage is a width like any other, and narrowing it takes more rows. Four characters
    // hold one word a row, and "three", wider than the row, breaks at its edge
    const boost::shared_ptr<v3d::ui::component::Label> shared = label({.name = "shared", .text = "one two three four"});
    shared->layout().width = v3d::ui::Length(10.0F, v3d::ui::Length::Unit::Percent);
    arranger.walk(nullptr, shared, shared->layout().resolve(room, arranger.natural(*shared, room)),
        v3d::ui::Arranger::Paint());
    BOOST_CHECK_CLOSE(shared->size().x, 40.0F, 0.001F);
    BOOST_CHECK_CLOSE(shared->size().y, 5.0F * line, 0.001F);

    // a named height is still the height it named - wrapping decides what Auto is offered
    const boost::shared_ptr<v3d::ui::component::Label> fixed = label({.name = "fixed", .text = "one two three four"});
    fixed->layout().width = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);
    fixed->layout().height = v3d::ui::Length(9.0F, v3d::ui::Length::Unit::Pixels);
    arranger.walk(nullptr, fixed, fixed->layout().resolve(room, arranger.natural(*fixed, room)),
        v3d::ui::Arranger::Paint());
    BOOST_CHECK_CLOSE(fixed->size().y, 9.0F, 0.001F);
}

/**
 * Twenty slots in a row 280 wide make four rows of five: five cells and four gaps are 272,
 * and a sixth would run to 328.
 **/
BOOST_AUTO_TEST_CASE(a_box_that_wraps_starts_a_new_line) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);
    std::vector<boost::shared_ptr<v3d::ui::component::Panel>> cells;
    const boost::shared_ptr<v3d::ui::component::HorizontalBox> box = grid({.width = 280.0F, .cells = 20}, &cells);

    const v3d::type::geometry::Bound2D room = canvasArea(800.0F, 600.0F);
    arranger.walk(nullptr, box, box->layout().resolve(room, arranger.natural(*box, room)), v3d::ui::Arranger::Paint());

    BOOST_CHECK_SMALL(cells[4]->position().y, 0.001F);
    BOOST_CHECK_CLOSE(cells[4]->position().x, 224.0F, 0.001F);
    BOOST_CHECK_SMALL(cells[5]->position().x, 0.001F);
    BOOST_CHECK_CLOSE(cells[5]->position().y, 56.0F, 0.001F);
    BOOST_CHECK_CLOSE(cells[19]->position().x, 224.0F, 0.001F);
    BOOST_CHECK_CLOSE(cells[19]->position().y, 168.0F, 0.001F);
}

/**
 * A box that wraps is as tall as its lines, so a grid of known cells needs no stated height:
 * four rows of 48 and three gaps of 8.
 **/
BOOST_AUTO_TEST_CASE(a_box_that_wraps_is_as_deep_as_its_lines) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);
    std::vector<boost::shared_ptr<v3d::ui::component::Panel>> cells;
    const boost::shared_ptr<v3d::ui::component::HorizontalBox> box = grid({.width = 280.0F, .cells = 20}, &cells);

    const v3d::type::geometry::Bound2D room = canvasArea(800.0F, 600.0F);
    const glm::vec2 natural = arranger.natural(*box, room);
    BOOST_CHECK_CLOSE(natural.x, 280.0F, 0.001F);
    BOOST_CHECK_CLOSE(natural.y, 216.0F, 0.001F);

    arranger.walk(nullptr, box, box->layout().resolve(room, natural), v3d::ui::Arranger::Paint());
    BOOST_CHECK_CLOSE(box->size().y, 216.0F, 0.001F);
}

/**
 * A cell longer than the line has a line of its own rather than being lost, and the line
 * after it starts below it.
 **/
BOOST_AUTO_TEST_CASE(a_child_longer_than_the_line_has_a_line_of_its_own) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);
    std::vector<boost::shared_ptr<v3d::ui::component::Panel>> cells;
    const boost::shared_ptr<v3d::ui::component::HorizontalBox> box = grid({.width = 100.0F, .cells = 1}, &cells);
    const boost::shared_ptr<v3d::ui::component::Panel> wide = cell(glm::vec2(300.0F, 20.0F));
    box->add(wide);
    const boost::shared_ptr<v3d::ui::component::Panel> after = cell(glm::vec2(48.0F, 48.0F));
    box->add(after);

    const v3d::type::geometry::Bound2D room = canvasArea(800.0F, 600.0F);
    arranger.walk(nullptr, box, box->layout().resolve(room, arranger.natural(*box, room)), v3d::ui::Arranger::Paint());

    BOOST_CHECK_SMALL(wide->position().x, 0.001F);
    BOOST_CHECK_CLOSE(wide->position().y, 56.0F, 0.001F);
    BOOST_CHECK_SMALL(after->position().x, 0.001F);
    BOOST_CHECK_CLOSE(after->position().y, 84.0F, 0.001F);
}

/**
 * A box that does not wrap still runs past its end, and still takes the room it is offered as
 * its natural size.
 **/
BOOST_AUTO_TEST_CASE(a_box_that_does_not_wrap_is_as_it_was) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);
    std::vector<boost::shared_ptr<v3d::ui::component::Panel>> cells;
    const boost::shared_ptr<v3d::ui::component::HorizontalBox> box = grid({.width = 280.0F, .cells = 6}, &cells);
    box->wrap(false);

    const v3d::type::geometry::Bound2D room = canvasArea(800.0F, 600.0F);
    const glm::vec2 natural = arranger.natural(*box, room);
    BOOST_CHECK_CLOSE(natural.y, 600.0F, 0.001F);
    arranger.walk(nullptr, box, box->layout().resolve(room, natural), v3d::ui::Arranger::Paint());
    BOOST_CHECK_CLOSE(cells[5]->position().x, 280.0F, 0.001F);
    BOOST_CHECK_SMALL(cells[5]->position().y, 0.001F);
}

/**
 * A list sized to its widest row measures it again under a new measure. Rescaling the ui
 * builds a new measure over the same tree, and the list's width has to follow it.
 **/
BOOST_AUTO_TEST_CASE(a_list_measures_its_rows_again_under_a_new_measure) {
    const v3d::ui::style::Resolver styles;
    const boost::shared_ptr<v3d::ui::component::SelectList> list =
        boost::make_shared<v3d::ui::component::SelectList>();
    list->items({"ab", "abcdef"});
    const v3d::type::geometry::Bound2D room = canvasArea(800.0F, 600.0F);

    const float before = v3d::ui::Arranger(measure(), styles).natural(*list, room).x;
    const v3d::ui::paint::Type doubled = v3d::ui::typeset::body().scaled(2.0F);
    const float after = v3d::ui::Arranger(doubled, styles).natural(*list, room).x;

    // the widest row is six characters, and the padding is the same under both
    BOOST_CHECK_CLOSE(after - before, 6.0F * characterWidth, 0.001F);
}

/**
 * The safe area is a share of the width in from each side and a share of the height in from
 * the top and the bottom.
 **/
BOOST_AUTO_TEST_CASE(the_safe_area_keeps_clear_of_the_edges) {
    const v3d::type::geometry::Bound2D area = v3d::ui::Arranger::safe(glm::vec2(1000.0F, 500.0F));
    BOOST_CHECK_CLOSE(area.position().x, 50.0F, 0.001F);
    BOOST_CHECK_CLOSE(area.position().y, 20.0F, 0.001F);
    BOOST_CHECK_CLOSE(area.size().x, 900.0F, 0.001F);
    BOOST_CHECK_CLOSE(area.size().y, 460.0F, 0.001F);
}

/**
 * A layout pass places a tab bar's tabs with no canvas and no paint, so a tab can be pressed
 * before the bar has been drawn. The tabs run from the bar's corner, each as wide as its label
 * set in the title weight and the padding.
 **/
BOOST_AUTO_TEST_CASE(a_layout_pass_places_the_tabs) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);
    const boost::shared_ptr<v3d::ui::component::TabBar> bar = boost::make_shared<v3d::ui::component::TabBar>();
    bar->layout().x = v3d::ui::Length(30.0F, v3d::ui::Length::Unit::Pixels);
    bar->layout().y = v3d::ui::Length(40.0F, v3d::ui::Length::Unit::Pixels);
    bar->layout().width = v3d::ui::Length(300.0F, v3d::ui::Length::Unit::Pixels);
    bar->layout().height = v3d::ui::Length(150.0F, v3d::ui::Length::Unit::Pixels);
    for (const std::string& name : {std::string("Turn"), std::string("Entities")}) {
        const boost::shared_ptr<v3d::ui::component::TabPage> page = boost::make_shared<v3d::ui::component::TabPage>();
        page->label(name);
        bar->add(page);
    }

    arranger.walk(nullptr, bar, bar->layout().resolve(canvasArea(800.0F, 600.0F), arranger.natural(*bar, canvasArea(800.0F, 600.0F))),
        v3d::ui::Arranger::Paint());

    const v3d::ui::paint::Dressing& dress = styles.resolve(v3d::ui::style::Resolver::Class::Tabs, bar->style());
    const v3d::ui::paint::Type strong = measure().in(v3d::ui::paint::weight(dress.titleWeight));
    const std::vector<v3d::type::geometry::Bound2D>& tabs = bar->tabs();
    BOOST_REQUIRE_EQUAL(tabs.size(), 2U);
    BOOST_CHECK_CLOSE(tabs[0].position().x, 30.0F, 0.001F);
    BOOST_CHECK_CLOSE(tabs[0].position().y, 40.0F, 0.001F);
    BOOST_CHECK_CLOSE(tabs[0].size().x, strong.width("Turn") + dress.padding, 0.001F);
    BOOST_CHECK_CLOSE(tabs[0].size().y, dress.barHeight, 0.001F);
    BOOST_CHECK_CLOSE(tabs[1].position().x, 30.0F + tabs[0].size().x, 0.001F);
    BOOST_CHECK_CLOSE(tabs[1].size().x, strong.width("Entities") + dress.padding, 0.001F);
}

/**
 * A menu bar and its titles are placed with no canvas. A docked bar runs the width of the room,
 * a strip high, and its titles follow one another from half a padding in. A note after them
 * starts half a padding past the last.
 **/
BOOST_AUTO_TEST_CASE(a_menu_bar_is_placed_without_being_drawn) {
    const v3d::ui::style::Resolver styles;
    const v3d::ui::Arranger arranger(measure(), styles);
    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    const boost::shared_ptr<v3d::ui::component::menu::Bar> bar = boost::make_shared<v3d::ui::component::menu::Bar>();
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = boost::make_shared<v3d::ui::component::menu::Menu>(dispatcher);
    const boost::shared_ptr<v3d::ui::component::menu::Menu> edit = boost::make_shared<v3d::ui::component::menu::Menu>(dispatcher);
    bar->add("File", file);
    bar->add("Edit", edit);

    const float note = arranger.bar(*bar, glm::vec2(800.0F, 600.0F));

    const v3d::ui::paint::Dressing& base = styles.base();
    BOOST_CHECK(bar->position() == glm::vec2(0.0F, 0.0F));
    BOOST_CHECK(bar->size() == glm::vec2(800.0F, base.barHeight));
    const float first = arranger.title(*file, "File", base.barHeight).extent;
    const float second = arranger.title(*edit, "Edit", base.barHeight).extent;
    BOOST_CHECK_CLOSE(first, measure().width("File") + base.padding, 0.001F);
    BOOST_CHECK_CLOSE(bar->bound(0).position().x, base.padding * 0.5F, 0.001F);
    BOOST_CHECK_CLOSE(bar->bound(0).size().x, first, 0.001F);
    BOOST_CHECK_CLOSE(bar->bound(1).position().x, (base.padding * 0.5F) + first, 0.001F);
    BOOST_CHECK_CLOSE(note, base.padding + first + second, 0.001F);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
