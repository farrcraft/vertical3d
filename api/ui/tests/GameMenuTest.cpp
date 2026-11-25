/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Commands.h>
#include <api/event/Router.h>
#include <api/event/Event.h>
#include <api/event/State.h>
#include <api/event/Type.h>
#include <api/log/Logger.h>
#include <api/ui/Component.h>
#include <api/ui/Container.h>
#include <api/ui/Interface.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/shell/GameMenu.h>

#include <string>
#include <variant>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <entt/entt.hpp>

namespace {

/**
 * Every command the ui sends, in order.
 **/
struct Sent final {
    std::vector<v3d::event::Event> events;
    void receive(const v3d::event::Event& event) {
        events.push_back(event);
    }
};

/**
 * A menu of two items inside a submenu, which a toggle has to step back out of one
 * level at a time.
 **/
const char* const document = R"({
  "themes": [ { "name": "default" } ],
  "containers": [
    {
      "name": "game-menu",
      "visible": false,
      "components": [
        {
          "name": "main-menu",
          "type": "menu",
          "items": [
            { "label": "Resume", "command": "showGameMenu", "context": "ui", "type": "action" },
            {
              "label": "Options",
              "type": "submenu",
              "items": [
                { "label": "Back", "command": "showGameMenu", "context": "ui", "type": "action" }
              ]
            }
          ]
        }
      ]
    }
  ]
})";

/**
 * A menu whose first item captures a key and whose second is an ordinary action, which is
 * the shape pong's Options screen has.
 **/
const char* const bindings = R"({
  "themes": [ { "name": "default" } ],
  "containers": [
    {
      "name": "game-menu",
      "visible": false,
      "components": [
        {
          "name": "main-menu",
          "type": "menu",
          "items": [
            { "label": "Player 1 Up: ", "command": "setLeftPaddleUpKey", "context": "ui", "type": "key_input" },
            { "label": "Resume", "command": "showGameMenu", "context": "ui", "type": "action" }
          ]
        }
      ]
    }
  ]
})";

/**
 * A settings screen: a slider for the rounds inside a submenu, and an action.
 **/
const char* const settings = R"({
  "themes": [ { "name": "default" } ],
  "containers": [
    {
      "name": "game-menu",
      "visible": false,
      "components": [
        {
          "name": "main-menu",
          "type": "menu",
          "items": [
            {
              "label": "Options",
              "type": "submenu",
              "items": [
                { "label": "Rounds", "command": "setRounds", "context": "ui", "type": "slider",
                  "minimum": 1, "maximum": 3, "value": 2 }
              ]
            },
            { "label": "Quit", "command": "quit", "context": "ui", "type": "action" }
          ]
        }
      ]
    }
  ]
})";

/**
 * A ui::Interface over a document written inline, which is all a config file amounts to by
 * the time it reaches the loader.
 **/
boost::shared_ptr<v3d::ui::Interface> load(const std::string& config) {
    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    boost::shared_ptr<v3d::ui::Interface> ui = boost::make_shared<v3d::ui::Interface>(
        boost::make_shared<v3d::event::Router>(dispatcher),
        dispatcher,
        boost::make_shared<v3d::log::Logger>());

    BOOST_REQUIRE(ui->load(boost::json::parse(config).as_object()));
    return ui;
}

/**
 * The menu's active item, by label, which navigation moves.
 **/
std::string active(const boost::shared_ptr<v3d::ui::Interface>& ui) {
    const boost::shared_ptr<v3d::ui::component::menu::Menu> menu =
        boost::dynamic_pointer_cast<v3d::ui::component::menu::Menu>(ui->container("game-menu")->get("main-menu"));
    const boost::shared_ptr<v3d::ui::component::menu::Menu> level = menu->level();
    if (!level || !level->active()) {
        return std::string();
    }
    return std::string(level->active()->label());
}

BOOST_AUTO_TEST_SUITE(game_menu_test)

/**
 * The container is what is shown and hidden, and the game is suspended for exactly as long
 * as it is up. The container dims the game behind it, though its document does not ask.
 **/
BOOST_AUTO_TEST_CASE(a_toggle_shows_the_container_and_suspends_the_game) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(document);
    std::vector<bool> suspended;
    v3d::ui::shell::GameMenu menu(ui, [&suspended](bool state) { suspended.push_back(state); });

    BOOST_TEST(!menu.visible());
    BOOST_TEST(!ui->container("game-menu")->backdrop());

    menu.toggle();
    BOOST_TEST(menu.visible());
    BOOST_TEST(ui->container("game-menu")->visible());
    BOOST_TEST(ui->container("game-menu")->backdrop());
    BOOST_REQUIRE_EQUAL(suspended.size(), 1U);
    BOOST_TEST(suspended[0]);

    menu.toggle();
    BOOST_TEST(!menu.visible());
    BOOST_TEST(!ui->container("game-menu")->visible());
    BOOST_REQUIRE_EQUAL(suspended.size(), 2U);
    BOOST_TEST(!suspended[1]);
}

/**
 * Going back up out of a submenu leaves the menu open. Only closing the top level resumes
 * the game, so a toggle inside a submenu is not a close.
 **/
BOOST_AUTO_TEST_CASE(a_toggle_inside_a_submenu_only_goes_up_a_level) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(document);
    std::vector<bool> suspended;
    v3d::ui::shell::GameMenu menu(ui, [&suspended](bool state) { suspended.push_back(state); });

    menu.toggle();
    BOOST_TEST(menu.navigate("menuNext"));
    BOOST_TEST(active(ui) == "Options");
    // descend into the submenu the way activating it does
    BOOST_TEST(menu.navigate("selectMenu"));
    BOOST_TEST(active(ui) == "Back");

    menu.toggle();
    BOOST_TEST(menu.visible());
    BOOST_TEST(active(ui) == "Options");
    // still one suspend, from putting the menu up
    BOOST_REQUIRE_EQUAL(suspended.size(), 1U);

    menu.toggle();
    BOOST_TEST(!menu.visible());
    BOOST_REQUIRE_EQUAL(suspended.size(), 2U);
    BOOST_TEST(!suspended[1]);
}

/**
 * Navigation moves the active item, and wraps at each end.
 **/
BOOST_AUTO_TEST_CASE(navigation_moves_the_active_item) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(document);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());
    menu.toggle();

    BOOST_TEST(active(ui) == "Resume");
    BOOST_TEST(menu.navigate("menuNext"));
    BOOST_TEST(active(ui) == "Options");
    BOOST_TEST(menu.navigate("menuPrevious"));
    BOOST_TEST(active(ui) == "Resume");
}

/**
 * A command that is not one of the three is left for the app to act on itself.
 **/
BOOST_AUTO_TEST_CASE(an_unrelated_command_is_not_taken) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(document);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());
    menu.toggle();

    BOOST_TEST(!menu.navigate("moveForward"));
}

/**
 * Nothing is navigated while the menu is down: the same key that moves a menu item plays
 * the game when there is no menu over it.
 **/
BOOST_AUTO_TEST_CASE(nothing_is_navigated_while_the_menu_is_down) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(document);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());

    BOOST_TEST(!menu.navigate("menuNext"));
    BOOST_TEST(active(ui) == "Resume");
}

/**
 * A menu hidden or disabled inside its shown container takes no keys, as it takes no press.
 * Selecting sends nothing and the choice stays where it was.
 **/
BOOST_AUTO_TEST_CASE(a_hidden_or_disabled_menu_is_not_navigated) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(document);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());
    Sent sent;
    ui->dispatcher()->sink<v3d::event::Event>().connect<&Sent::receive>(sent);
    menu.toggle();
    const boost::shared_ptr<v3d::ui::Component> held = ui->container("game-menu")->get("main-menu");
    BOOST_REQUIRE(held);

    held->visible(false);
    BOOST_TEST(!menu.navigate("selectMenu"));
    BOOST_TEST(!menu.navigate("menuNext"));
    held->visible(true);
    held->enabled(false);
    BOOST_TEST(!menu.navigate("selectMenu"));
    BOOST_TEST(sent.events.empty());
    BOOST_TEST(active(ui) == "Resume");
}

/**
 * A config that names no such container leaves every call doing nothing, and none of them
 * fails. A game whose ui carries no menu still runs, without one.
 **/
BOOST_AUTO_TEST_CASE(a_missing_container_leaves_the_menu_inert) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(R"({"themes": [], "containers": []})");
    std::vector<bool> suspended;
    v3d::ui::shell::GameMenu menu(ui, [&suspended](bool state) { suspended.push_back(state); });

    menu.toggle();
    BOOST_TEST(!menu.visible());
    BOOST_TEST(!menu.navigate("menuNext"));
    BOOST_TEST(suspended.empty());
}

/**
 * Activating a key input captures rather than dispatching, and the key it is then given is
 * the whole value.
 **/
BOOST_AUTO_TEST_CASE(a_key_input_item_captures_a_key_and_sends_it) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(bindings);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());

    menu.toggle();
    BOOST_TEST(active(ui) == "Player 1 Up: ");
    BOOST_TEST(!menu.capturing());

    // activating it opens the capture rather than sending the command
    BOOST_TEST(menu.navigate("selectMenu"));
    BOOST_TEST(menu.capturing());

    // and while it is open the menu does not move under it
    BOOST_TEST(menu.navigate("menuNext"));
    BOOST_TEST(active(ui) == "Player 1 Up: ");

    // one key is the whole of a binding, so giving it closes the capture
    BOOST_TEST(menu.capture(std::string("w")));
    BOOST_TEST(!menu.capturing());

    // the item carries what it captured, and its event goes out with it
    const boost::shared_ptr<v3d::ui::component::menu::Menu> component =
        boost::dynamic_pointer_cast<v3d::ui::component::menu::Menu>(ui->container("game-menu")->get("main-menu"));
    boost::optional<v3d::event::EventData> value = (*component)[0]->value();
    BOOST_REQUIRE(value);
    BOOST_TEST(std::get<std::string>(value.get()) == "w");

    // and the label shows it, so a rebinding screen shows the current key
    BOOST_TEST((*component)[0]->text() == "Player 1 Up: w");
}

/**
 * Nothing takes a value when no capture is open, so a key pressed over an action item is
 * not quietly recorded onto it.
 **/
BOOST_AUTO_TEST_CASE(a_capture_takes_nothing_until_it_is_open) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(bindings);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());

    // not even while the menu is down
    BOOST_TEST(!menu.capture(std::string("w")));

    menu.toggle();
    BOOST_TEST(!menu.capture(std::string("w")));

    const boost::shared_ptr<v3d::ui::component::menu::Menu> component =
        boost::dynamic_pointer_cast<v3d::ui::component::menu::Menu>(ui->container("game-menu")->get("main-menu"));
    BOOST_TEST(!(*component)[0]->value());
}

/**
 * Activating a disabled input item opens no capture, so the next key is not swallowed and
 * the item is not given a value.
 **/
BOOST_AUTO_TEST_CASE(a_disabled_input_item_opens_no_capture) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(bindings);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());
    const boost::shared_ptr<v3d::ui::component::menu::Menu> component =
        boost::dynamic_pointer_cast<v3d::ui::component::menu::Menu>(ui->container("game-menu")->get("main-menu"));
    (*component)[0]->enabled(false);

    menu.toggle();
    BOOST_TEST(active(ui) == "Player 1 Up: ");
    BOOST_TEST(menu.navigate("selectMenu"));
    BOOST_TEST(!menu.capturing());

    BOOST_TEST(!menu.capture(std::string("w")));
    BOOST_TEST(!(*component)[0]->value());
}

/**
 * Backing out of a capture abandons it, and leaves the menu where it was rather than
 * leaving the level the item sits on.
 **/
BOOST_AUTO_TEST_CASE(a_toggle_during_a_capture_abandons_it) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(bindings);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());

    menu.toggle();
    BOOST_TEST(menu.navigate("selectMenu"));
    BOOST_REQUIRE(menu.capturing());

    menu.toggle();
    BOOST_TEST(!menu.capturing());
    // the menu is still up, and nothing was captured
    BOOST_TEST(menu.visible());

    const boost::shared_ptr<v3d::ui::component::menu::Menu> component =
        boost::dynamic_pointer_cast<v3d::ui::component::menu::Menu>(ui->container("game-menu")->get("main-menu"));
    BOOST_TEST(!(*component)[0]->value());

    // and navigation moves again
    BOOST_TEST(menu.navigate("menuNext"));
    BOOST_TEST(active(ui) == "Resume");
}

/**
 * The menu registers its own commands, so an app's handlers do not route the toggle and the
 * navigation to it, and a command of another context is not its. Each command is registered
 * before the menu exists and does nothing until the app holds one.
 **/
BOOST_AUTO_TEST_CASE(the_menu_declares_its_own_commands) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(document);
    boost::shared_ptr<v3d::event::Router> events = boost::make_shared<v3d::event::Router>(ui->dispatcher());
    boost::shared_ptr<v3d::ui::shell::GameMenu> menu;
    v3d::event::Commands commands;
    v3d::ui::shell::GameMenu::declare(commands, menu);

    auto send = [&](const std::string& context, const std::string& name, bool repeat) {
        v3d::event::Event command(name, events->resolveContext(context));
        command.type(v3d::event::Type::Destination);
        command.state(v3d::event::State::Pressed);
        command.repeat(repeat);
        return commands.invoke(command);
    };

    BOOST_TEST(send("ui", v3d::ui::shell::GameMenu::toggleCommand, false));

    menu = boost::make_shared<v3d::ui::shell::GameMenu>(ui, [](bool) {});
    BOOST_TEST(!send("game", v3d::ui::shell::GameMenu::toggleCommand, false));
    BOOST_TEST(!menu->visible());

    BOOST_TEST(send("ui", v3d::ui::shell::GameMenu::toggleCommand, false));
    BOOST_TEST(menu->visible());

    const std::string before = active(ui);
    BOOST_TEST(send("ui", "menuNext", false));
    BOOST_TEST(active(ui) != before);

    // a held key's repeats do not flick the menu shut
    BOOST_TEST(send("ui", v3d::ui::shell::GameMenu::toggleCommand, true));
    BOOST_TEST(menu->visible());
}

/**
 * The left and right commands step the chosen slider within its range, and each step that
 * moves it sends the item's command carrying the new value. A step past an end sends nothing.
 **/
BOOST_AUTO_TEST_CASE(less_and_more_step_the_chosen_slider) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(settings);
    Sent sent;
    ui->dispatcher()->sink<v3d::event::Event>().connect<&Sent::receive>(sent);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());
    menu.toggle();
    BOOST_TEST(menu.navigate("selectMenu"));
    BOOST_TEST(active(ui) == "Rounds");

    BOOST_TEST(menu.navigate("menuMore"));
    BOOST_TEST(menu.navigate("menuMore"));
    BOOST_TEST(menu.navigate("menuLess"));
    BOOST_REQUIRE_EQUAL(sent.events.size(), 2U);
    BOOST_TEST(sent.events[0].name() == "setRounds");
    BOOST_TEST(std::get<int>(sent.events[0].data().get()) == 3);
    BOOST_TEST(std::get<int>(sent.events[1].data().get()) == 2);
}

/**
 * Left and right on an item that is not a slider move nothing and send nothing.
 **/
BOOST_AUTO_TEST_CASE(less_and_more_leave_any_other_item_alone) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(settings);
    Sent sent;
    ui->dispatcher()->sink<v3d::event::Event>().connect<&Sent::receive>(sent);
    v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());
    menu.toggle();
    BOOST_TEST(menu.navigate("menuMore"));
    BOOST_TEST(active(ui) == "Options");
    BOOST_TEST(sent.events.empty());
}

/**
 * An app finds a setting's item by the command it sends, inside a submenu too, to give it
 * the value the game holds.
 **/
BOOST_AUTO_TEST_CASE(an_item_is_found_by_its_command) {
    const boost::shared_ptr<v3d::ui::Interface> ui = load(settings);
    const v3d::ui::shell::GameMenu menu(ui, v3d::ui::shell::GameMenu::Suspend());
    const boost::shared_ptr<v3d::ui::component::menu::Item> rounds = menu.item("setRounds");
    BOOST_REQUIRE(rounds);
    BOOST_TEST(rounds->label() == "Rounds");
    BOOST_TEST(std::get<int>(rounds->value().get()) == 2);
    BOOST_TEST(menu.item("quit"));
    BOOST_TEST(!menu.item("nothing"));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
