/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Router.h>
#include <api/log/Logger.h>
#include <api/ui/Component.h>
#include <api/ui/Container.h>
#include <api/ui/DrawOrder.h>
#include <api/ui/Interface.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/Panel.h>
#include <api/ui/component/Toolbar.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>

#include <string>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <entt/entt.hpp>

namespace {

/**
 * A container holding a toolbar of one button and a menu bar of one menu, whose one item opens
 * a submenu of one item. Every item is named after what it is.
 **/
struct Strips final {
    Strips() :
        dispatcher(boost::make_shared<entt::dispatcher>()),
        container("editor", true),
        toolbar(boost::make_shared<v3d::ui::component::Toolbar>(v3d::ui::component::Toolbar::Edge::Top)),
        button(boost::make_shared<v3d::ui::component::Button>()),
        bar(boost::make_shared<v3d::ui::component::menu::Bar>()),
        menu(boost::make_shared<v3d::ui::component::menu::Menu>(dispatcher)),
        item(boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Submenu, "Recent")),
        submenu(boost::make_shared<v3d::ui::component::menu::Menu>(dispatcher)),
        deepest(boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Action, "First")) {
        button->name("select");
        toolbar->add(button);
        menu->name("file");
        item->name("recent");
        submenu->name("recent-files");
        deepest->name("first");
        submenu->addItem(deepest);
        item->menu(menu);
        item->submenu(submenu);
        menu->addItem(item);
        bar->add("File", menu);
        container.add(toolbar);
        container.add(bar);
    }

    boost::shared_ptr<entt::dispatcher> dispatcher;
    v3d::ui::Container container;
    boost::shared_ptr<v3d::ui::component::Toolbar> toolbar;
    boost::shared_ptr<v3d::ui::component::Button> button;
    boost::shared_ptr<v3d::ui::component::menu::Bar> bar;
    boost::shared_ptr<v3d::ui::component::menu::Menu> menu;
    boost::shared_ptr<v3d::ui::component::menu::Item> item;
    boost::shared_ptr<v3d::ui::component::menu::Menu> submenu;
    boost::shared_ptr<v3d::ui::component::menu::Item> deepest;
};

boost::shared_ptr<v3d::ui::Interface> interface() {
    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    return boost::make_shared<v3d::ui::Interface>(
        boost::make_shared<v3d::event::Router>(dispatcher), dispatcher, boost::make_shared<v3d::log::Logger>());
}

BOOST_AUTO_TEST_SUITE(held_test)

/**
 * A container finds by name a toolbar's button, a menu bar's menu, a menu's item, and what a
 * submenu holds, though none of them is a child.
 **/
BOOST_AUTO_TEST_CASE(a_held_item_is_found_by_its_name) {
    const Strips strips;
    BOOST_TEST(strips.container.get("select") == strips.button);
    BOOST_TEST(strips.container.get("file") == strips.menu);
    BOOST_TEST(strips.container.get("recent") == strips.item);
    BOOST_TEST(strips.container.get("recent-files") == strips.submenu);
    BOOST_TEST(strips.container.get("first") == strips.deepest);
    BOOST_TEST(!strips.container.get("nothing"));
}

/**
 * forEachHeld() visits a component's children and the items it holds outside them, each
 * once.
 **/
BOOST_AUTO_TEST_CASE(each_held_item_is_visited_once) {
    const Strips strips;
    const boost::shared_ptr<v3d::ui::component::Panel> badge = boost::make_shared<v3d::ui::component::Panel>();
    // Toolbar::add() takes a button, so the badge is added as a child through the base
    static_cast<v3d::ui::Component&>(*strips.toolbar).add(badge);

    std::vector<boost::shared_ptr<v3d::ui::Component>> visited;
    v3d::ui::forEachHeld(*strips.toolbar, [&visited](const boost::shared_ptr<v3d::ui::Component>& held) { visited.push_back(held); });
    BOOST_REQUIRE_EQUAL(visited.size(), 2U);
    BOOST_TEST(visited[0] == badge);
    BOOST_TEST(visited[1] == strips.button);

    visited.clear();
    v3d::ui::forEachHeld(*strips.item, [&visited](const boost::shared_ptr<v3d::ui::Component>& held) { visited.push_back(held); });
    BOOST_REQUIRE_EQUAL(visited.size(), 1U);
    BOOST_TEST(visited[0] == strips.submenu);
}

/**
 * Removing a container lets go of a toolbar button it held under the cursor, so its tooltip
 * is no longer drawn, though the app still holds the button.
 **/
BOOST_AUTO_TEST_CASE(removing_a_container_lets_go_of_a_hovered_held_button) {
    const boost::shared_ptr<v3d::ui::Interface> ui = interface();
    BOOST_REQUIRE(ui->load(boost::json::parse(R"({ "themes": [], "containers": [ { "name": "editor", "visible": true,
        "components": [ { "type": "toolbar", "name": "tools", "edge": "top", "buttons": [
            { "label": "Select", "name": "select" }
        ] } ] } ] })").as_object()));
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        boost::dynamic_pointer_cast<v3d::ui::component::Toolbar>(ui->container("editor")->get("tools"));
    BOOST_REQUIRE(bar);
    const boost::shared_ptr<v3d::ui::component::Button> kept = bar->button(0);
    ui->hovered(kept);
    BOOST_REQUIRE(ui->hovered() == kept);

    BOOST_TEST(ui->remove("editor"));
    BOOST_TEST(!ui->hovered());
}

/**
 * A document that names two containers alike is refused, by load() and by add(), since only
 * the first of them could be reached by its name.
 **/
BOOST_AUTO_TEST_CASE(a_document_with_two_containers_of_one_name_is_refused) {
    const char* const twice = R"({ "themes": [], "containers": [
        { "name": "hud", "visible": true, "components": [] },
        { "name": "hud", "visible": false, "components": [] } ] })";
    BOOST_TEST(!interface()->load(boost::json::parse(twice).as_object()));

    const boost::shared_ptr<v3d::ui::Interface> ui = interface();
    BOOST_REQUIRE(ui->load(boost::json::parse(R"({ "themes": [], "containers": [] })").as_object()));
    BOOST_TEST(!ui->add(boost::json::parse(twice).as_object()));
    BOOST_TEST(ui->containers().empty());
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
