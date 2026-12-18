/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Event.h>
#include <api/render/realtime/resource/Handle.h>
#include <api/type/geometry/Bound2D.h>
#include <api/ui/Arranger.h>
#include <api/ui/Component.h>
#include <api/ui/Image.h>
#include <api/ui/Layout.h>
#include <api/ui/Length.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>
#include <api/ui/paint/ComponentRenderer.h>
#include <api/ui/paint/Dressing.h>
#include <api/ui/paint/Emphasis.h>
#include <api/ui/paint/Text.h>
#include <api/ui/paint/Type.h>
#include <api/ui/tests/component/menu/Bars.h>
#include <api/ui/tests/support/Typeset.h>

#include <algorithm>
#include <cstddef>
#include <string>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::ui::menubar {
namespace {

BOOST_AUTO_TEST_SUITE(menu_bar_test)

/**
 * A closed bar is the strip and one label per menu, and nothing of what the menus hold.
 **/
BOOST_AUTO_TEST_CASE(a_closed_bar_draws_only_its_labels) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    BOOST_REQUIRE_EQUAL(fixture.written.size(), 2);
    BOOST_CHECK_EQUAL(fixture.written[0].text, "File");
    BOOST_CHECK_EQUAL(fixture.written[1].text, "View");
    // the strip and the rule under it, and no panel
    BOOST_CHECK_EQUAL(v3d::ui::typeset::shapeVertices(fixture.canvas).size(), 2 * 4);
}

/**
 * A bar's strip is drawn at its opacity, which is held between none and whole.
 **/
BOOST_AUTO_TEST_CASE(a_bar_strip_is_drawn_at_its_opacity) {
    Fixture fixture;
    build(&fixture);
    fixture.bar->opacity(0.8F);
    fixture.draw();
    BOOST_CHECK_CLOSE(v3d::ui::typeset::shapeVertices(fixture.canvas)[0].colour.a, fixture.renderer.dressing().panel.a * 0.8F, 0.001F);

    fixture.bar->opacity(2.0F);
    BOOST_CHECK_EQUAL(fixture.bar->opacity(), 1.0F);
    fixture.bar->opacity(-1.0F);
    BOOST_CHECK_EQUAL(fixture.bar->opacity(), 0.0F);
}

/**
 * A title with a drop mark is wider by the mark and the gap before it, and draws the mark as
 * two strokes after its label. Each stroke is smoothed along its sides, so it is four lines of
 * two vertices.
 **/
BOOST_AUTO_TEST_CASE(a_drop_mark_follows_its_title) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();
    const float plain = fixture.bar->bound(0).size().x;
    const std::size_t drawn = v3d::ui::typeset::shapeVertices(fixture.canvas).size();

    fixture.bar->menu(0)->drop(true);
    fixture.draw();
    BOOST_CHECK_GT(fixture.bar->bound(0).size().x, plain);
    BOOST_CHECK_EQUAL(v3d::ui::typeset::shapeVertices(fixture.canvas).size(), drawn + std::size_t{16});
}

/**
 * A title keeps one width whether it is set apart or not, so setting it apart moves nothing
 * after it, even where the chosen item's setting is wider than the plain one.
 **/
BOOST_AUTO_TEST_CASE(emphasis_moves_nothing_after_a_title) {
    Fixture fixture;
    build(&fixture);
    v3d::ui::paint::Emphasis sets;
    sets.chosen.type = v3d::ui::paint::Type(v3d::ui::typeset::mono(&fixture.written), v3d::ui::typeset::monoSize * 1.5F);
    fixture.renderer.emphasis(sets);
    fixture.draw();
    const float plain = fixture.bar->bound(0).size().x;
    const float after = fixture.bar->bound(1).position().x;

    fixture.bar->menu(0)->emphasis(true);
    fixture.draw();
    BOOST_CHECK_EQUAL(fixture.bar->bound(0).size().x, plain);
    BOOST_CHECK_EQUAL(fixture.bar->bound(1).position().x, after);
}

/**
 * A title with a resolved icon draws the icon in place of its label, tinted the label's colour,
 * and is as wide as the icon and the padding.
 **/
BOOST_AUTO_TEST_CASE(an_icon_title_draws_in_place_of_its_label) {
    Fixture fixture;
    build(&fixture);
    fixture.renderer.dressing().iconSize = 16.0F;
    fixture.bar->menu(0)->icon("icon:viewport");
    fixture.bar->menu(0)->image(v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(3)));
    fixture.draw();

    BOOST_REQUIRE_EQUAL(fixture.written.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.written[0].text, "View");
    const v3d::ui::paint::Dressing& dressing = fixture.renderer.dressing();
    BOOST_CHECK_CLOSE(fixture.bar->bound(0).size().x, std::min(dressing.iconSize, dressing.barHeight) + dressing.padding, 0.001F);
    BOOST_CHECK(std::ranges::any_of(v3d::ui::typeset::shapes(fixture.canvas), [](const auto& batch) { return batch.texture.id() == 3U; }));
}

/**
 * A named icon's title shows its label too, semibold, after the icon. The title is wider by the
 * label and a gap.
 **/
BOOST_AUTO_TEST_CASE(a_named_icon_title_shows_its_label_after_the_icon) {
    Fixture fixture;
    build(&fixture);
    fixture.bar->menu(0)->image(v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(3)));
    fixture.draw();
    const float plain = fixture.bar->bound(0).size().x;
    BOOST_CHECK(std::ranges::none_of(fixture.written, [](const auto& line) { return line.text == "File"; }));

    fixture.bar->menu(0)->named(true);
    fixture.written.clear();
    fixture.draw();
    BOOST_CHECK_GT(fixture.bar->bound(0).size().x, plain);
    const auto file = std::ranges::find_if(fixture.written, [](const auto& line) { return line.text == "File"; });
    BOOST_REQUIRE(file != fixture.written.end());
    BOOST_CHECK(file->weight == v3d::ui::paint::Weight::SemiBold);
    BOOST_CHECK_GT(file->pen.x, fixture.bar->bound(0).position().x);
}

/**
 * A bar's note is drawn after its last title in the secondary text colour, and an empty one
 * draws nothing.
 **/
BOOST_AUTO_TEST_CASE(a_note_follows_the_last_title) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();
    const std::size_t plain = fixture.written.size();

    fixture.bar->note("Ctrl+Space restores the areas");
    fixture.written.clear();
    fixture.draw();
    BOOST_REQUIRE_EQUAL(fixture.written.size(), plain + 1U);
    const auto& note = fixture.written.back();
    BOOST_CHECK_EQUAL(note.text, "Ctrl+Space restores the areas");
    BOOST_CHECK(note.colour == fixture.renderer.dressing().secondaryText);
    const v3d::type::geometry::Bound2D last = fixture.bar->bound(1);
    BOOST_CHECK_GE(note.pen.x, last.position().x + last.size().x);
}

/**
 * A title's icon takes the label's colour, or the accent when the menu asks for it.
 **/
BOOST_AUTO_TEST_CASE(an_icon_title_may_take_the_accent) {
    Fixture fixture;
    build(&fixture);
    fixture.bar->menu(0)->image(v3d::ui::Image(v3d::render::realtime::resource::TextureHandle(3)));
    const glm::vec4 accent = fixture.renderer.dressing().fill;
    const auto tinted = [&fixture, &accent]() {
        return std::ranges::any_of(v3d::ui::typeset::shapeVertices(fixture.canvas), [&accent](const auto& vertex) { return vertex.colour == accent; });
    };
    fixture.draw();
    BOOST_CHECK(!tinted());

    fixture.bar->menu(0)->accent(true);
    fixture.draw();
    BOOST_CHECK(tinted());
}

/**
 * A title set apart is on a pill of the widget colour, and written in the bar's own setting, so
 * its text does not change as it is set apart and back.
 **/
BOOST_AUTO_TEST_CASE(a_title_set_apart_is_on_a_pill) {
    Fixture fixture;
    build(&fixture);
    v3d::ui::paint::Emphasis sets;
    sets.chosen.type = v3d::ui::typeset::body(&fixture.written).in(v3d::ui::paint::Weight::SemiBold);
    fixture.renderer.emphasis(sets);
    fixture.bar->menu(1)->emphasis(true);
    fixture.draw();

    BOOST_REQUIRE_EQUAL(fixture.written.size(), 2U);
    BOOST_CHECK_EQUAL(fixture.written[0].text, "File");
    BOOST_CHECK(fixture.written[0].weight == v3d::ui::paint::Weight::Regular);
    BOOST_CHECK_EQUAL(fixture.written[1].text, "View");
    BOOST_CHECK(fixture.written[1].weight == v3d::ui::paint::Weight::Regular);
    const glm::vec4 widget = fixture.renderer.dressing().widget;
    BOOST_CHECK(std::ranges::any_of(v3d::ui::typeset::shapeVertices(fixture.canvas), [&widget](const auto& vertex) { return vertex.colour == widget; }));
}

/**
 * A bar that is not docked is drawn where its layout puts it, its labels are hit there, and
 * its panel drops from its own bottom edge.
 **/
BOOST_AUTO_TEST_CASE(an_undocked_bar_sits_where_its_layout_puts_it) {
    Fixture fixture;
    build(&fixture);
    fixture.bar->docked(false);
    v3d::ui::Layout& layout = fixture.bar->layout();
    layout.x = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);
    layout.y = v3d::ui::Length(200.0F, v3d::ui::Length::Unit::Pixels);
    layout.width = v3d::ui::Length(300.0F, v3d::ui::Length::Unit::Pixels);
    layout.height = v3d::ui::Length(28.0F, v3d::ui::Length::Unit::Pixels);
    fixture.draw();

    BOOST_CHECK(fixture.bar->position() == glm::vec2(100.0F, 200.0F));
    BOOST_CHECK(fixture.bar->size() == glm::vec2(300.0F, 28.0F));
    BOOST_CHECK_GT(fixture.bar->bound(0).position().x, 100.0F);
    BOOST_CHECK_EQUAL(fixture.bar->bound(0).position().y, 200.0F);
    BOOST_REQUIRE_EQUAL(fixture.written.size(), 2U);
    BOOST_CHECK_GT(fixture.written[0].pen.y, 200.0F);

    BOOST_CHECK(!fixture.press(glm::vec2(20.0F, 10.0F)));
    BOOST_REQUIRE(fixture.press(fixture.label(0)));
    fixture.draw();
    BOOST_REQUIRE_EQUAL(fixture.bar->panels().size(), 1U);
    BOOST_CHECK_GE(fixture.bar->panels()[0]->position().y, 228.0F);
}

/**
 * A separator takes half a row, draws a rule and no text, and the cursor passes over it
 * without choosing it.
 **/
BOOST_AUTO_TEST_CASE(a_separator_is_a_rule_nothing_can_choose) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = fixture.menu();
    file->addItem(fixture.item(v3d::ui::component::menu::ItemType::Action, {.label = "Open", .name = "open"}));
    file->addItem(fixture.item(v3d::ui::component::menu::ItemType::Separator, {.label = "", .name = ""}));
    file->addItem(fixture.item(v3d::ui::component::menu::ItemType::Action, {.label = "Quit", .name = "quit"}));
    fixture.bar->add("File", file);
    fixture.draw();
    fixture.press(fixture.label(0));
    fixture.draw();

    const float line = fixture.renderer.dressing().lineHeight;
    const boost::shared_ptr<v3d::ui::component::menu::Item> rule = (*file)[1];
    BOOST_CHECK_CLOSE(rule->size().y, line * 0.5F, 0.01F);
    BOOST_CHECK_CLOSE((*file)[2]->position().y, (*file)[0]->position().y + (line * 1.5F), 0.01F);
    for (const Written& drawn : fixture.written) {
        BOOST_CHECK(!drawn.text.empty());
    }

    fixture.bar->motion(Fixture::centre(*rule));
    BOOST_CHECK(!file->active());
    BOOST_CHECK(fixture.press(Fixture::centre(*rule)));
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * An item shows the shortcut of its command right-aligned against the arrow column, and the
 * panel widens to make room for it.
 **/
BOOST_AUTO_TEST_CASE(an_item_shows_its_shortcut) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();
    fixture.press(fixture.label(0));
    fixture.draw();
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = fixture.bar->panels().front();
    const float narrow = static_cast<const v3d::ui::Component&>(*file).size().x;

    fixture.renderer.shortcuts([](const v3d::event::Event& command) {
        return command.str() == "test::open" ? std::string("Ctrl+O") : std::string();
    });
    fixture.draw();
    const glm::vec2 corner = file->position();
    const glm::vec2 size = static_cast<const v3d::ui::Component&>(*file).size();
    BOOST_CHECK_GT(size.x, narrow);

    const auto keys = std::ranges::find_if(fixture.written, [](const Written& line) { return line.text == "Ctrl+O"; });
    BOOST_REQUIRE(keys != fixture.written.end());
    const float column = fixture.renderer.dressing().lineHeight * v3d::ui::Arranger::markColumn;
    BOOST_CHECK_CLOSE(keys->pen.x + (6.0F * characterWidth), corner.x + size.x - column, 0.01F);
    BOOST_CHECK_CLOSE(keys->pen.y, (*file)[0]->position().y + (fixture.renderer.dressing().lineHeight * 0.75F), 0.01F);
    BOOST_CHECK(keys->colour == fixture.renderer.dressing().secondaryText);

    // on the chosen row it is drawn in the active text, which reads against the highlight
    fixture.bar->motion(Fixture::centre(*(*file)[0]));
    fixture.draw();
    const auto chosen = std::ranges::find_if(fixture.written, [](const Written& line) { return line.text == "Ctrl+O"; });
    BOOST_REQUIRE(chosen != fixture.written.end());
    BOOST_CHECK(chosen->colour == fixture.renderer.dressing().activeText);
}

/**
 * A check item draws its mark only when it is checked, and what checks it is whatever handles
 * its command rather than the item's own activation.
 **/
BOOST_AUTO_TEST_CASE(a_check_item_draws_a_mark_only_when_it_is_checked) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();
    fixture.press(fixture.label(0));

    fixture.draw();
    const std::size_t unchecked = v3d::ui::typeset::shapeVertices(fixture.canvas).size();

    const boost::shared_ptr<v3d::ui::component::menu::Item> grid = fixture.bar->find("test::grid");
    BOOST_REQUIRE(grid);
    BOOST_CHECK(!grid->checked());
    grid->checked(true);

    fixture.draw();
    BOOST_CHECK_EQUAL(v3d::ui::typeset::shapeVertices(fixture.canvas).size(), unchecked + 4);

    // activating it sends the command and leaves the mark where it was
    const boost::shared_ptr<v3d::ui::component::menu::Menu> panel = fixture.bar->panels().front();
    fixture.press(Fixture::centre(*(*panel)[1]));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::grid");
    BOOST_CHECK(grid->checked());
}

/**
 * Only a check or a radio item has a mark. An action item told it is checked still draws none.
 **/
BOOST_AUTO_TEST_CASE(an_action_item_draws_no_mark) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();
    fixture.press(fixture.label(0));

    fixture.draw();
    const std::size_t unmarked = v3d::ui::typeset::shapeVertices(fixture.canvas).size();

    const boost::shared_ptr<v3d::ui::component::menu::Item> open = fixture.bar->find("test::open");
    BOOST_REQUIRE(open);
    open->checked(true);
    BOOST_CHECK(!open->checked());

    fixture.draw();
    BOOST_CHECK_EQUAL(v3d::ui::typeset::shapeVertices(fixture.canvas).size(), unmarked);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::ui::menubar
