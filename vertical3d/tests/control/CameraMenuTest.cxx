/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Event.h>
#include <api/event/Router.h>
#include <api/log/Logger.h>
#include <api/ui/Container.h>
#include <api/ui/Interface.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>
#include <vertical3d/src/control/chrome/Area.h>
#include <vertical3d/src/control/chrome/CameraMenu.h>

#include <cstddef>
#include <string>
#include <variant>
#include <vector>

#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <boost/pointer_cast.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>
#include <entt/entt.hpp>

namespace {

using v3d::editor::control::chrome::CameraMenu;

/**
 * A menu bar whose View menu has a Camera submenu of two fixed views, Front and Top.
 **/
struct Menus {
    Menus() :
        dispatcher(boost::make_shared<entt::dispatcher>()),
        ui(boost::make_shared<v3d::ui::Interface>(boost::make_shared<v3d::event::Router>(dispatcher), dispatcher,
            boost::make_shared<v3d::log::Logger>())) {
        BOOST_REQUIRE(ui->load(boost::json::parse(R"({ "themes": [], "containers": [
            { "name": "editor", "visible": true, "components": [ { "type": "menubar", "name": "menu", "menus": [
                { "label": "View", "items": [
                    { "label": "Camera", "type": "submenu", "items": [
                        { "label": "Front", "type": "radio", "context": "view", "command": "camera::front" },
                        { "label": "Top", "type": "radio", "context": "view", "command": "camera::top" } ] } ] } ] } ] }
        ] })").as_object()));
        bar = boost::dynamic_pointer_cast<v3d::ui::component::menu::Bar>(ui->container("editor")->get("menu"));
        BOOST_REQUIRE(bar);
    }

    /**
     * @return the Camera submenu
     **/
    boost::shared_ptr<v3d::ui::component::menu::Menu> camera() const {
        const boost::shared_ptr<v3d::ui::component::menu::Item> front = bar->find("view::camera::front");
        BOOST_REQUIRE(front);
        return front->menu().lock();
    }

    /**
     * @return the label of each item of the Camera submenu, a separator as "-", and a checked
     *         item with a * after it
     **/
    std::vector<std::string> items() const {
        const boost::shared_ptr<v3d::ui::component::menu::Menu> menu = camera();
        std::vector<std::string> made;
        for (std::size_t index = 0; index < menu->count(); index++) {
            const boost::shared_ptr<v3d::ui::component::menu::Item>& item = (*menu)[index];
            made.push_back(item->itemType() == v3d::ui::component::menu::ItemType::Separator ? "-" : std::string(item->label()) + (item->checked() ? "*" : ""));
        }
        return made;
    }

    boost::shared_ptr<entt::dispatcher> dispatcher;
    boost::shared_ptr<v3d::ui::Interface> ui;
    boost::shared_ptr<v3d::ui::component::menu::Bar> bar;
};

BOOST_AUTO_TEST_SUITE(camera_menu_test)

/**
 * The scene's cameras follow the fixed views after a separator, each sending camera::scene with
 * its id, and the one the active view looks through is checked.
 **/
BOOST_FIXTURE_TEST_CASE(the_cameras_follow_the_fixed_views, Menus) {
    CameraMenu menu(bar);
    menu.sync({ { .id = 7, .name = "Shot" }, { .id = 9, .name = "Wide" } }, 9);
    BOOST_CHECK(items() == (std::vector<std::string>{ "Front", "Top", "-", "Shot", "Wide*" }));
    const boost::shared_ptr<v3d::ui::component::menu::Item> shot = (*camera())[3];
    BOOST_CHECK_EQUAL(shot->event().name(), "camera::scene");
    BOOST_CHECK(shot->event().data() && std::get<std::string>(*shot->event().data()) == "7");

    menu.sync({ { .id = 7, .name = "Shot" }, { .id = 9, .name = "Wide" } }, 0);
    BOOST_CHECK(items() == (std::vector<std::string>{ "Front", "Top", "-", "Shot", "Wide" }));
}

/**
 * A change to the cameras replaces those listed, and a scene with none lists none, with no
 * separator.
 **/
BOOST_FIXTURE_TEST_CASE(a_change_replaces_the_cameras, Menus) {
    CameraMenu menu(bar);
    menu.sync({ { .id = 7, .name = "Shot" } }, 7);
    menu.sync({ { .id = 8, .name = "Close" } }, 7);
    BOOST_CHECK(items() == (std::vector<std::string>{ "Front", "Top", "-", "Close" }));
    menu.sync({}, 0);
    BOOST_CHECK(items() == (std::vector<std::string>{ "Front", "Top" }));
}

/**
 * A menu bar with no Camera submenu lists nothing, and is left as it is.
 **/
BOOST_AUTO_TEST_CASE(a_bar_without_the_submenu_is_left_alone) {
    CameraMenu none(nullptr);
    none.sync({ { .id = 7, .name = "Shot" } }, 7);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
