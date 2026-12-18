/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/type/geometry/Bound2D.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/paint/ComponentRenderer.h>
#include <api/ui/paint/Dressing.h>
#include <api/ui/tests/component/menu/Bars.h>

#include <cstdint>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <glm/vec2.hpp>

namespace v3d::ui::menubar {
namespace {

BOOST_AUTO_TEST_SUITE(menu_bar_test)

/**
 * Nothing is hit until something has been drawn: the bounds a click is tested against are
 * what the last draw left on the components.
 **/
BOOST_AUTO_TEST_CASE(a_bar_that_has_not_been_drawn_takes_no_press) {
    Fixture fixture;
    build(&fixture);

    BOOST_CHECK(!fixture.press(glm::vec2(20.0F, 10.0F)));
    BOOST_CHECK(!fixture.bar->active());
}

/**
 * A closed bar takes a press only on a label, so the rest of its band is left for what sits
 * beside the labels. An open bar takes a press there.
 **/
BOOST_AUTO_TEST_CASE(a_closed_bar_takes_a_press_only_on_a_label) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    const glm::vec2 beside = fixture.bar->position() + glm::vec2(fixture.bar->size().x - 2.0F, fixture.bar->size().y / 2.0F);
    const v3d::type::geometry::Bound2D last = fixture.bar->bound(fixture.bar->count() - 1);
    BOOST_REQUIRE_GT(beside.x, last.position().x + last.size().x);
    BOOST_CHECK(!fixture.press(beside));
    BOOST_CHECK(fixture.press(fixture.label(0)));
    BOOST_CHECK(fixture.press(beside));
}

/**
 * A press on a label opens that menu, and a second press on the same label closes it.
 **/
BOOST_AUTO_TEST_CASE(a_press_on_a_label_opens_and_closes_the_menu) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    const glm::vec2 file = fixture.label(0);
    BOOST_CHECK(fixture.press(file));
    BOOST_CHECK_EQUAL(fixture.bar->open(), 0);
    BOOST_REQUIRE_EQUAL(fixture.bar->panels().size(), 1);

    fixture.draw();
    BOOST_REQUIRE_EQUAL(fixture.written.size(), 4);
    BOOST_CHECK_EQUAL(fixture.written[2].text, "Open");
    BOOST_CHECK_EQUAL(fixture.written[3].text, "Grid");

    BOOST_CHECK(fixture.press(file));
    BOOST_CHECK_EQUAL(fixture.bar->open(), -1);
    BOOST_CHECK(fixture.bar->panels().empty());
}

/**
 * Sliding across the bar with a menu open opens the one the cursor reaches, without a press.
 **/
BOOST_AUTO_TEST_CASE(the_cursor_slides_between_open_menus) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    fixture.press(fixture.label(0));
    BOOST_CHECK_EQUAL(fixture.bar->open(), 0);

    fixture.draw();
    BOOST_CHECK(fixture.bar->motion(fixture.label(1)));
    BOOST_CHECK_EQUAL(fixture.bar->open(), 1);

    // and a closed bar only hovers, because sliding across it is not what opens it
    fixture.bar->close();
    fixture.draw();
    BOOST_CHECK(fixture.bar->motion(fixture.label(0)));
    BOOST_CHECK_EQUAL(fixture.bar->hover(), 0);
    BOOST_CHECK(!fixture.bar->active());
}

/**
 * A press on an action item sends that item's command and closes the bar, so the click that
 * invokes a menu item does not leave the menu standing open over what it did.
 **/
BOOST_AUTO_TEST_CASE(a_press_on_an_item_sends_its_command_and_closes) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    fixture.press(fixture.label(0));
    fixture.draw();

    const boost::shared_ptr<v3d::ui::component::menu::Menu> panel = fixture.bar->panels().front();
    BOOST_CHECK(fixture.press(Fixture::centre(*(*panel)[0])));

    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::open");
    BOOST_CHECK(!fixture.bar->active());
}

/**
 * The cursor crossing a submenu item drops its flyout, out of the right hand edge of the
 * panel it came from and level with the item.
 **/
BOOST_AUTO_TEST_CASE(the_cursor_opens_a_flyout_from_a_submenu_item) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    fixture.press(fixture.label(1));
    fixture.draw();

    const boost::shared_ptr<v3d::ui::component::menu::Menu> panel = fixture.bar->panels().front();
    const boost::shared_ptr<v3d::ui::component::menu::Item> shading = (*panel)[0];
    BOOST_CHECK(fixture.bar->motion(Fixture::centre(*shading)));
    BOOST_REQUIRE_EQUAL(fixture.bar->panels().size(), 2);

    fixture.draw();
    const boost::shared_ptr<v3d::ui::component::menu::Menu>& flyout = fixture.bar->panels().back();
    const v3d::type::geometry::Bound2D bounds = panel->bound();
    BOOST_CHECK_CLOSE(flyout->position().x, bounds.position().x + bounds.size().x, 0.01F);
    BOOST_CHECK_CLOSE(flyout->position().y, shading->position().y, 0.01F);

    // the item in the flyout is drawn, and a press on it sends its command
    BOOST_CHECK(fixture.press(Fixture::centre(*(*flyout)[0])));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::flat");
}

/**
 * With a clock, a submenu waits for the cursor to rest on its item for the delay before it
 * opens. The wait starts on the first frame drawn after the cursor arrives.
 **/
BOOST_AUTO_TEST_CASE(a_submenu_waits_for_the_cursor_to_rest) {
    Fixture fixture;
    build(&fixture);
    fixture.renderer.dressing().submenuDelay = 0.2F;
    const auto drawAt = [&fixture](float now, std::uint64_t frame) {
        fixture.renderer.clock({.now = now, .frame = frame});
        fixture.draw();
    };
    drawAt(0.0F, 1);
    fixture.press(fixture.label(1));
    drawAt(0.0F, 2);

    const boost::shared_ptr<v3d::ui::component::menu::Menu> panel = fixture.bar->panels().front();
    fixture.bar->motion(Fixture::centre(*(*panel)[0]));
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 1U);
    drawAt(1.0F, 3);
    drawAt(1.15F, 4);
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 1U);
    drawAt(1.25F, 5);
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 2U);
}

/**
 * A press on a submenu's item opens it at once, whatever the delay.
 **/
BOOST_AUTO_TEST_CASE(a_press_opens_a_submenu_at_once) {
    Fixture fixture;
    build(&fixture);
    fixture.renderer.dressing().submenuDelay = 0.2F;
    fixture.renderer.clock({.now = 0.0F, .frame = 1});
    fixture.draw();
    fixture.press(fixture.label(1));
    fixture.draw();

    const boost::shared_ptr<v3d::ui::component::menu::Menu> panel = fixture.bar->panels().front();
    fixture.press(Fixture::centre(*(*panel)[0]));
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 2U);
}

/**
 * Moving off a submenu item onto one of its siblings closes the flyout, so two of them never
 * stand open over each other.
 **/
BOOST_AUTO_TEST_CASE(leaving_a_submenu_item_closes_its_flyout) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    fixture.press(fixture.label(0));
    fixture.draw();
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = fixture.bar->panels().front();

    // File holds no submenu, so crossing either of its items leaves one panel standing
    fixture.bar->motion(Fixture::centre(*(*file)[0]));
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 1);

    fixture.press(fixture.label(1));
    fixture.draw();
    const boost::shared_ptr<v3d::ui::component::menu::Menu> view = fixture.bar->panels().front();
    fixture.bar->motion(Fixture::centre(*(*view)[0]));
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 2);

    // back onto the strip, which is not one of the panels
    fixture.draw();
    fixture.bar->motion(fixture.label(1));
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 1);
}

/**
 * A press away from an open bar closes it and is taken, so the click that dismisses a menu
 * does nothing else. The same press with the bar closed is not taken at all.
 **/
BOOST_AUTO_TEST_CASE(a_press_elsewhere_dismisses_an_open_bar_and_nothing_more) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    const glm::vec2 elsewhere(400.0F, 400.0F);
    BOOST_CHECK(!fixture.press(elsewhere));

    fixture.press(fixture.label(0));
    fixture.draw();
    BOOST_CHECK(fixture.press(elsewhere));
    BOOST_CHECK(!fixture.bar->active());
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * A disabled item is not lit and sends nothing, as a disabled button does not.
 **/
BOOST_AUTO_TEST_CASE(a_disabled_item_sends_nothing) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();

    fixture.press(fixture.label(0));
    fixture.draw();

    const boost::shared_ptr<v3d::ui::component::menu::Menu> panel = fixture.bar->panels().front();
    (*panel)[0]->enabled(false);
    fixture.press(Fixture::centre(*(*panel)[0]));
    BOOST_CHECK(fixture.sent.empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::ui::menubar
