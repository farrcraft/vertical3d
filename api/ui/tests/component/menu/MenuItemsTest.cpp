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

#include <string>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace v3d::ui::menubar {
namespace {

BOOST_AUTO_TEST_SUITE(menu_bar_test)

/**
 * An item is findable by the command it sends, however deep it is, and an unbound one is
 * skipped. A submenu item has no event.
 **/
BOOST_AUTO_TEST_CASE(an_item_is_found_by_the_command_it_sends) {
    Fixture fixture;
    build(&fixture);

    BOOST_CHECK(fixture.bar->find("test::open"));
    BOOST_CHECK(fixture.bar->find("test::flat"));
    BOOST_CHECK(!fixture.bar->find("test::nothing"));
}

/**
 * A null menu is not added, so the row holds only real menus and opening any of them shows one.
 **/
BOOST_AUTO_TEST_CASE(a_null_menu_is_not_added) {
    Fixture fixture;
    fixture.bar->add("Empty", boost::shared_ptr<v3d::ui::component::menu::Menu>());
    BOOST_CHECK_EQUAL(fixture.bar->count(), 0U);

    build(&fixture);
    BOOST_REQUIRE_EQUAL(fixture.bar->count(), 2U);
    BOOST_CHECK_EQUAL(fixture.bar->label(0), "File");
    fixture.draw();

    BOOST_CHECK(fixture.press(fixture.label(0)));
    BOOST_CHECK_EQUAL(fixture.bar->open(), 0);
    BOOST_REQUIRE_EQUAL(fixture.bar->panels().size(), 1U);
    BOOST_CHECK(fixture.bar->panels().front() == fixture.bar->menu(0));
}

/**
 * An item an app still holds after its menu is gone names no parent, so asking whether it is
 * usable does not walk into the menu that was destroyed.
 **/
BOOST_AUTO_TEST_CASE(an_item_outlives_its_menu) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::menu::Item> kept =
        fixture.item(v3d::ui::component::menu::ItemType::Action, {.label = "Open", .name = "open"});
    {
        const boost::shared_ptr<v3d::ui::component::menu::Menu> menu = fixture.menu();
        menu->addItem(kept);
        BOOST_TEST(kept->parent() == menu.get());
    }
    BOOST_TEST(kept->parent() == nullptr);
    BOOST_TEST(v3d::ui::usable(*kept));
}

/**
 * A submenu that is replaced no longer names the item as its parent, so it does not walk into
 * the item once the item is gone. A null submenu removes the one there was.
 **/
BOOST_AUTO_TEST_CASE(a_replaced_submenu_is_let_go) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::menu::Menu> first = fixture.menu();
    const boost::shared_ptr<v3d::ui::component::menu::Menu> second = fixture.menu();
    {
        const boost::shared_ptr<v3d::ui::component::menu::Item> deeper =
            fixture.item(v3d::ui::component::menu::ItemType::Submenu, {.label = "Shading", .name = ""});
        deeper->submenu(first);
        BOOST_TEST(static_cast<const v3d::ui::Component&>(*first).parent() == deeper.get());
        deeper->submenu(second);
        BOOST_TEST(static_cast<const v3d::ui::Component&>(*first).parent() == nullptr);
        BOOST_TEST(static_cast<const v3d::ui::Component&>(*second).parent() == deeper.get());
        deeper->submenu(boost::shared_ptr<v3d::ui::component::menu::Menu>());
        BOOST_TEST(static_cast<const v3d::ui::Component&>(*second).parent() == nullptr);
    }
    BOOST_TEST(v3d::ui::usable(*first));
}

/**
 * Taking a menu's items from an index on leaves the ones before it, releases the ones taken, and
 * clears the active item when it was taken. An index past the end takes nothing.
 **/
BOOST_AUTO_TEST_CASE(a_menu_takes_its_last_items_out) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::menu::Menu> menu = fixture.menu();
    std::vector<boost::shared_ptr<v3d::ui::component::menu::Item>> items;
    for (const char* label : { "Front", "Wide", "Close" }) {
        items.push_back(fixture.item(v3d::ui::component::menu::ItemType::Radio, { .label = label, .name = std::string() }));
        menu->addItem(items.back());
    }
    menu->active(2);
    BOOST_CHECK(items[2]->parent() == menu.get());

    menu->removeFrom(5);
    BOOST_CHECK_EQUAL(menu->count(), 3U);
    menu->removeFrom(1);
    BOOST_REQUIRE_EQUAL(menu->count(), 1U);
    BOOST_CHECK((*menu)[0] == items[0]);
    BOOST_CHECK(!menu->active());
    BOOST_CHECK(items[2]->parent() == nullptr);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace

};  // namespace v3d::ui::menubar
