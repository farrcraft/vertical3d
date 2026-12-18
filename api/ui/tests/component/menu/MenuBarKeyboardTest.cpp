/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/ui/Component.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>
#include <api/ui/tests/component/menu/Bars.h>

#include <algorithm>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::ui::menubar {
namespace {

BOOST_AUTO_TEST_SUITE(menu_bar_test)

/**
 * The keys step over a separator, at either end of the menu too.
 **/
BOOST_AUTO_TEST_CASE(the_keys_step_over_a_separator) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::menu::Menu> menu = fixture.menu();
    menu->addItem(fixture.item(v3d::ui::component::menu::ItemType::Separator, {.label = "", .name = ""}));
    menu->addItem(fixture.item(v3d::ui::component::menu::ItemType::Action, {.label = "One", .name = "one"}));
    menu->addItem(fixture.item(v3d::ui::component::menu::ItemType::Separator, {.label = "", .name = ""}));
    menu->addItem(fixture.item(v3d::ui::component::menu::ItemType::Action, {.label = "Two", .name = "two"}));
    menu->level(menu);
    menu->active(1);

    menu->next();
    BOOST_CHECK_EQUAL(menu->active()->label(), "Two");
    menu->next();
    BOOST_CHECK_EQUAL(menu->active()->label(), "One");
    menu->previous();
    BOOST_CHECK_EQUAL(menu->active()->label(), "Two");
    menu->previous();
    BOOST_CHECK_EQUAL(menu->active()->label(), "One");
}

/**
 * A submenu inherits from the item that opens it. Disabling the item disables what the
 * submenu holds, and keyboard navigation does not open it.
 **/
BOOST_AUTO_TEST_CASE(a_disabled_submenu_item_disables_its_submenu) {
    Fixture fixture;
    boost::shared_ptr<v3d::ui::component::menu::Menu> shading = fixture.menu();
    shading->addItem(fixture.item(v3d::ui::component::menu::ItemType::Action, {.label = "Flat", .name = "flat"}));
    const boost::shared_ptr<v3d::ui::component::menu::Item> deeper =
        fixture.item(v3d::ui::component::menu::ItemType::Submenu, {.label = "Shading", .name = ""});
    boost::shared_ptr<v3d::ui::component::menu::Menu> view = fixture.menu();
    deeper->menu(view);
    deeper->submenu(shading);
    view->addItem(deeper);
    view->level(view);
    view->active(0);

    BOOST_TEST(v3d::ui::usable(*(*shading)[0]));
    deeper->enabled(false);
    BOOST_TEST(!v3d::ui::usable(*(*shading)[0]));
    BOOST_TEST(!view->down());
    BOOST_TEST(view->level() == view);

    deeper->enabled(true);
    BOOST_TEST(view->down());
    BOOST_TEST(view->level() == shading);
}

/**
 * The arrows walk an open bar. Down and up move through the deepest panel, stepping over a
 * separator and wrapping. Right enters a submenu at once, and left comes back out of it and
 * across to the other menu.
 * Return sends the chosen item and closes the bar. A closed bar takes no key.
 **/
BOOST_AUTO_TEST_CASE(the_arrows_walk_an_open_bar) {
    Fixture fixture;
    build(&fixture);
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = fixture.bar->menu(0);
    file->addItem(fixture.item(v3d::ui::component::menu::ItemType::Separator, {.label = "", .name = ""}));
    file->addItem(fixture.item(v3d::ui::component::menu::ItemType::Action, {.label = "Quit", .name = "quit"}));
    fixture.draw();
    BOOST_CHECK(!fixture.key("arrow_down"));

    BOOST_REQUIRE(fixture.press(fixture.label(0)));
    BOOST_CHECK(fixture.key("arrow_down"));
    BOOST_CHECK_EQUAL(file->active()->label(), "Open");
    fixture.key("arrow_down");
    fixture.key("arrow_down");
    BOOST_CHECK_EQUAL(file->active()->label(), "Quit");
    fixture.key("arrow_down");
    BOOST_CHECK_EQUAL(file->active()->label(), "Open");
    fixture.key("arrow_up");
    BOOST_CHECK_EQUAL(file->active()->label(), "Quit");

    // Quit has no submenu, so the right arrow moves to View and chooses its first item
    BOOST_CHECK(fixture.key("arrow_right"));
    BOOST_CHECK_EQUAL(fixture.bar->open(), 1);
    BOOST_REQUIRE_EQUAL(fixture.bar->panels().size(), 1U);
    BOOST_CHECK_EQUAL(fixture.bar->panels()[0]->active()->label(), "Shading");
    fixture.key("arrow_right");
    BOOST_REQUIRE_EQUAL(fixture.bar->panels().size(), 2U);
    BOOST_CHECK_EQUAL(fixture.bar->panels()[1]->active()->label(), "Flat");
    fixture.key("arrow_left");
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 1U);
    fixture.key("arrow_left");
    BOOST_CHECK_EQUAL(fixture.bar->open(), 0);
    BOOST_CHECK_EQUAL(file->active()->label(), "Open");

    BOOST_CHECK(fixture.key("return"));
    BOOST_CHECK(!fixture.bar->active());
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::open");
}

/**
 * Escape closes the deepest submenu, and then the bar. A key that walks nothing is not taken.
 **/
BOOST_AUTO_TEST_CASE(escape_backs_out_of_an_open_bar) {
    Fixture fixture;
    build(&fixture);
    fixture.draw();
    BOOST_REQUIRE(fixture.press(fixture.label(1)));
    fixture.key("arrow_down");
    fixture.key("return");
    BOOST_REQUIRE_EQUAL(fixture.bar->panels().size(), 2U);
    BOOST_CHECK(!fixture.key("a"));
    BOOST_CHECK(fixture.key("escape"));
    BOOST_CHECK_EQUAL(fixture.bar->panels().size(), 1U);
    BOOST_CHECK(fixture.key("escape"));
    BOOST_CHECK(!fixture.bar->active());
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * The arrows step over a disabled item, as the cursor does, so return never lands on one.
 **/
BOOST_AUTO_TEST_CASE(the_arrows_step_over_a_disabled_item) {
    Fixture fixture;
    build(&fixture);
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = fixture.bar->menu(0);
    file->addItem(fixture.item(v3d::ui::component::menu::ItemType::Action, {.label = "Quit", .name = "quit"}));
    (*file)[1]->enabled(false);
    fixture.draw();

    BOOST_REQUIRE(fixture.press(fixture.label(0)));
    fixture.key("arrow_down");
    BOOST_CHECK_EQUAL(file->active()->label(), "Open");
    fixture.key("arrow_down");
    BOOST_CHECK_EQUAL(file->active()->label(), "Quit");
    fixture.key("arrow_up");
    BOOST_CHECK_EQUAL(file->active()->label(), "Open");
    fixture.key("return");
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::open");
}

/**
 * An input item chosen in a bar captures its value, as one chosen in a menu does, rather than
 * sending its command at once. The bar stays open, shows that the item waits, and takes what is
 * typed. Return sends the command with the value, and escape ends the capture unsent.
 **/
BOOST_AUTO_TEST_CASE(an_input_item_in_a_bar_captures_its_value) {
    Fixture fixture;
    build(&fixture);
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = fixture.bar->menu(0);
    const boost::shared_ptr<v3d::ui::component::menu::Item> rename =
        fixture.item(v3d::ui::component::menu::ItemType::Input, {.label = "Rename", .name = "rename"});
    file->addItem(rename);
    fixture.draw();

    BOOST_REQUIRE(fixture.press(fixture.label(0)));
    fixture.draw();
    BOOST_REQUIRE(fixture.press(Fixture::centre(*rename)));
    BOOST_CHECK(fixture.sent.empty());
    BOOST_CHECK(fixture.bar->active());
    BOOST_CHECK(fixture.bar->capturing() == rename);
    fixture.draw();
    BOOST_CHECK(std::ranges::any_of(fixture.written, [](const Written& line) { return line.text == "..."; }));

    BOOST_CHECK(fixture.bar->type("ab"));
    BOOST_CHECK(fixture.bar->type("c"));
    BOOST_CHECK(fixture.key("x"));
    BOOST_CHECK(fixture.sent.empty());
    BOOST_CHECK(fixture.key("return"));
    BOOST_CHECK(!fixture.bar->active());
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::rename");
    BOOST_CHECK_EQUAL(fixture.carried[0], "abc");

    BOOST_REQUIRE(fixture.press(fixture.label(0)));
    fixture.draw();
    BOOST_REQUIRE(fixture.press(Fixture::centre(*rename)));
    BOOST_CHECK(fixture.key("escape"));
    BOOST_CHECK(!fixture.bar->capturing());
    BOOST_CHECK(fixture.bar->active());
    BOOST_CHECK(!fixture.bar->type("d"));
    BOOST_CHECK_EQUAL(fixture.sent.size(), 1U);
}

/**
 * A key input item in a bar takes the next key's name as its value, and sends it with that.
 **/
BOOST_AUTO_TEST_CASE(a_key_input_item_in_a_bar_takes_the_next_key) {
    Fixture fixture;
    build(&fixture);
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = fixture.bar->menu(0);
    file->addItem(fixture.item(v3d::ui::component::menu::ItemType::KeyInput, {.label = "Jump", .name = "bind"}));
    fixture.draw();

    BOOST_REQUIRE(fixture.press(fixture.label(0)));
    fixture.key("arrow_up");
    BOOST_CHECK_EQUAL(file->active()->label(), "Jump");
    BOOST_CHECK(fixture.key("return"));
    BOOST_CHECK(fixture.sent.empty());
    BOOST_CHECK(fixture.key("w"));
    BOOST_CHECK(!fixture.bar->active());
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::bind");
    BOOST_CHECK_EQUAL(fixture.carried[0], "w");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::ui::menubar
