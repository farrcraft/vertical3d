/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Context.h>
#include <api/event/Router.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/ui/Container.h>
#include <api/ui/Interface.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/CheckBox.h>
#include <api/ui/component/Panel.h>
#include <api/ui/component/RadioButton.h>
#include <api/ui/component/Scrollbar.h>
#include <api/ui/component/SelectList.h>
#include <api/ui/component/TabBar.h>
#include <api/ui/component/TabPage.h>
#include <api/ui/component/TextBox.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>
#include <api/ui/input/Keys.h>

#include <string>
#include <string_view>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <entt/entt.hpp>

namespace {

/**
 * A ui::Interface holding one container, and an input::Keys over it. Nothing draws, because
 * the focus decides which component a key reaches, and the interface sets the focus without
 * reading any drawn box.
 **/
struct Fixture final {
    Fixture() :
        dispatcher(boost::make_shared<entt::dispatcher>()),
        context(boost::make_shared<v3d::event::Context>("test")) {
        dispatcher->sink<v3d::event::Event>().connect<&Fixture::receive>(*this);
        ui = boost::make_shared<v3d::ui::Interface>(
            boost::make_shared<v3d::event::Router>(dispatcher), dispatcher,
            boost::make_shared<v3d::log::Logger>());
        BOOST_REQUIRE(ui->load(boost::json::parse(R"({ "themes": [], "containers": [ { "name": "hud", "visible": true, "components": [] } ] })").as_object()));
        container = ui->container("hud");
        BOOST_REQUIRE(container);
        keys = boost::make_shared<v3d::ui::input::Keys>(ui, dispatcher);
    }

    void receive(const v3d::event::Event& event) {
        sent.push_back(event.str());
    }

    boost::shared_ptr<entt::dispatcher> dispatcher;
    boost::shared_ptr<v3d::event::Context> context;
    std::vector<std::string> sent;
    boost::shared_ptr<v3d::ui::Interface> ui;
    boost::shared_ptr<v3d::ui::Container> container;
    boost::shared_ptr<v3d::ui::input::Keys> keys;
};

boost::shared_ptr<v3d::ui::component::Button> button(Fixture* fixture, const std::string& name) {
    boost::shared_ptr<v3d::ui::component::Button> made =
        boost::make_shared<v3d::ui::component::Button>();
    made->name(name);
    made->event(v3d::event::Event(name, fixture->context));
    return made;
}

BOOST_AUTO_TEST_SUITE(keyboard_drive_test)

/**
 * A control is pickable and focusable from its own constructor, as a text box is.
 *
 * A screen holding nothing focusable cannot be tabbed through, so a control that takes a
 * click but not the focus would need a mouse.
 **/
BOOST_AUTO_TEST_CASE(a_control_is_focusable_and_pickable_without_being_asked) {
    BOOST_CHECK(boost::make_shared<v3d::ui::component::Button>()->focusable());
    BOOST_CHECK(boost::make_shared<v3d::ui::component::CheckBox>()->focusable());
    BOOST_CHECK(boost::make_shared<v3d::ui::component::RadioButton>()->focusable());
    BOOST_CHECK(boost::make_shared<v3d::ui::component::Scrollbar>()->focusable());
    BOOST_CHECK(boost::make_shared<v3d::ui::component::SelectList>()->focusable());
    BOOST_CHECK(boost::make_shared<v3d::ui::component::TabBar>()->focusable());
    BOOST_CHECK(boost::make_shared<v3d::ui::component::TextBox>()->focusable());

    BOOST_CHECK(boost::make_shared<v3d::ui::component::Button>()->pickable());
    BOOST_CHECK(boost::make_shared<v3d::ui::component::CheckBox>()->pickable());
    BOOST_CHECK(boost::make_shared<v3d::ui::component::Scrollbar>()->pickable());

    // a panel is what a control is not: laid over a scene, and taking neither
    BOOST_CHECK(!boost::make_shared<v3d::ui::component::Panel>()->focusable());
    BOOST_CHECK(!boost::make_shared<v3d::ui::component::Panel>()->pickable());
}

/**
 * focusFirst() is how a screen says it is keyboard driven.
 *
 * focusNext() leaves a ui with nothing focused alone, so without this only a press could
 * give out the first focus, and a keyboard driven screen has no mouse.
 **/
BOOST_AUTO_TEST_CASE(a_screen_is_started_off_by_focusing_its_first_control) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> first = button(&fixture, "one");
    const boost::shared_ptr<v3d::ui::component::Button> second = button(&fixture, "two");
    fixture.container->add(first);
    fixture.container->add(second);

    BOOST_CHECK(!fixture.ui->focused());
    // nothing is focused, so tab has nowhere to go from
    BOOST_CHECK(!fixture.keys->press("tab"));

    BOOST_CHECK(fixture.ui->focusFirst());
    BOOST_CHECK_EQUAL(fixture.ui->focused(), first);
    BOOST_CHECK(fixture.keys->press("tab"));
    BOOST_CHECK_EQUAL(fixture.ui->focused(), second);
}

/**
 * A ui holding nothing focusable stays as it was, so a hud leaves the movement keys alone.
 **/
BOOST_AUTO_TEST_CASE(a_screen_with_nothing_focusable_is_left_alone) {
    const Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Panel> plate =
        boost::make_shared<v3d::ui::component::Panel>();
    fixture.container->add(plate);

    BOOST_CHECK(!fixture.ui->focusFirst());
    BOOST_CHECK(!fixture.ui->focused());
}

/**
 * A return and a space send a focused button's command - the same command a click sends,
 * because input::Keys and input::Cursor both get it from input::command().
 **/
BOOST_AUTO_TEST_CASE(a_return_and_a_space_activate_a_button) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> start = button(&fixture, "start");
    fixture.container->add(start);
    fixture.ui->focus(start);

    BOOST_CHECK(fixture.keys->press("return"));
    BOOST_CHECK(fixture.keys->press("space"));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 2U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::start");
    BOOST_CHECK_EQUAL(fixture.sent[1], "test::start");
}

/**
 * A held return or space sends a button's command once. Its repeats are taken, so they reach
 * no binding, and send nothing. A held arrow still moves through a list at the repeat rate.
 **/
BOOST_AUTO_TEST_CASE(a_held_activation_key_sends_its_command_once) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> start = button(&fixture, "start");
    fixture.container->add(start);
    fixture.ui->focus(start);

    BOOST_CHECK(fixture.keys->press("return"));
    BOOST_CHECK(fixture.keys->press("return", false, false, true));
    BOOST_CHECK(fixture.keys->press("return", false, false, true));
    BOOST_CHECK(fixture.keys->press("space", false, false, true));
    BOOST_CHECK_EQUAL(fixture.sent.size(), 1U);

    const boost::shared_ptr<v3d::ui::component::SelectList> list =
        boost::make_shared<v3d::ui::component::SelectList>();
    list->items({"red", "green", "blue"});
    list->event(v3d::event::Event("chose", fixture.context));
    fixture.container->add(list);
    fixture.ui->focus(list);
    BOOST_CHECK(fixture.keys->press("arrow_down"));
    BOOST_CHECK(fixture.keys->press("arrow_down", false, false, true));
    BOOST_CHECK_EQUAL(list->selected(), 1);
}

/**
 * A letter reaching a focused button is not being typed, so it goes on to the app's bindings.
 *
 * The opposite of a text box, which takes every key that composes text so that typing "w"
 * does not also walk the player. A button that swallowed the same key would stop a game
 * being played for as long as anything was focused, which is most of a menu screen.
 **/
BOOST_AUTO_TEST_CASE(a_letter_reaching_a_button_still_reaches_the_game) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> start = button(&fixture, "start");
    fixture.container->add(start);
    fixture.ui->focus(start);

    BOOST_CHECK(!fixture.keys->press("w"));
    BOOST_CHECK(!fixture.keys->press("f3"));
    BOOST_CHECK(fixture.sent.empty());

    // and the same letter reaching a box is taken, which is the distinction
    const boost::shared_ptr<v3d::ui::component::TextBox> field =
        boost::make_shared<v3d::ui::component::TextBox>();
    fixture.container->add(field);
    fixture.ui->focus(field);
    BOOST_CHECK(fixture.keys->press("w"));
}

/**
 * A check box sends its command and marks nothing: whatever handles the command sets
 * checked(). A key activating one must not shortcut that, or a box driven by
 * the keyboard would show a state a box driven by the mouse does not.
 **/
BOOST_AUTO_TEST_CASE(a_key_does_not_mark_a_check_box_it_activates) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::CheckBox> box =
        boost::make_shared<v3d::ui::component::CheckBox>();
    box->event(v3d::event::Event("toggle", fixture.context));
    fixture.container->add(box);
    fixture.ui->focus(box);

    BOOST_CHECK(fixture.keys->press("space"));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::toggle");
    BOOST_CHECK(!box->checked());
}

/**
 * The arrows step through a list's rows and send its command, the way clicking a row does.
 *
 * A list owns which row is chosen, so the router moves the selection and then sends the
 * command.
 **/
BOOST_AUTO_TEST_CASE(the_arrows_step_through_a_list) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::SelectList> list =
        boost::make_shared<v3d::ui::component::SelectList>();
    list->items({"red", "green", "blue"});
    list->event(v3d::event::Event("chose", fixture.context));
    fixture.container->add(list);
    fixture.ui->focus(list);

    // nothing chosen steps onto the first row, so one arrow reaches a list nobody clicked in
    BOOST_CHECK_EQUAL(list->selected(), v3d::ui::component::SelectList::none);
    BOOST_CHECK(fixture.keys->press("arrow_down"));
    BOOST_CHECK_EQUAL(list->selected(), 0);
    BOOST_CHECK(fixture.keys->press("arrow_down"));
    BOOST_CHECK_EQUAL(list->selected(), 1);
    BOOST_CHECK(fixture.keys->press("arrow_up"));
    BOOST_CHECK_EQUAL(list->selected(), 0);
    BOOST_CHECK_EQUAL(fixture.sent.size(), 3U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::chose");

    BOOST_CHECK(fixture.keys->press("end"));
    BOOST_CHECK_EQUAL(list->selected(), 2);
    BOOST_CHECK(fixture.keys->press("home"));
    BOOST_CHECK_EQUAL(list->selected(), 0);
}

/**
 * A list does not wrap, so holding an arrow stops at the last row. The key that moved nothing
 * is not taken, so it goes on to the app.
 **/
BOOST_AUTO_TEST_CASE(a_list_does_not_wrap_at_either_end) {
    const Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::SelectList> list =
        boost::make_shared<v3d::ui::component::SelectList>();
    list->items({"red", "green"});
    fixture.container->add(list);
    fixture.ui->focus(list);

    list->selected(1);
    BOOST_CHECK(!fixture.keys->press("arrow_down"));
    BOOST_CHECK_EQUAL(list->selected(), 1);

    list->selected(0);
    BOOST_CHECK(!fixture.keys->press("arrow_up"));
    BOOST_CHECK_EQUAL(list->selected(), 0);
}

/**
 * The arrows change which tab page is up. A bar carries no command, so nothing is sent, as
 * with a click on a tab.
 **/
BOOST_AUTO_TEST_CASE(the_arrows_turn_the_pages_of_a_tab_bar) {
    const Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::TabBar> bar =
        boost::make_shared<v3d::ui::component::TabBar>();
    bar->add(boost::make_shared<v3d::ui::component::TabPage>());
    bar->add(boost::make_shared<v3d::ui::component::TabPage>());
    fixture.container->add(bar);
    fixture.ui->focus(bar);

    BOOST_CHECK_EQUAL(bar->selected(), 0);
    BOOST_CHECK(fixture.keys->press("arrow_right"));
    BOOST_CHECK_EQUAL(bar->selected(), 1);
    BOOST_CHECK(fixture.keys->press("arrow_left"));
    BOOST_CHECK_EQUAL(bar->selected(), 0);

    // a bar has no command, so a return has nothing to send and is left for the page
    BOOST_CHECK(!fixture.keys->press("return"));
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * A scrollbar is driven from the keyboard like everything else: the arrows move it by a
 * line, the page keys by what the page shows, and home and end run to the ends.
 **/
BOOST_AUTO_TEST_CASE(the_keys_move_a_scrollbar_by_a_line_and_by_a_page) {
    const Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Scrollbar> bar =
        boost::make_shared<v3d::ui::component::Scrollbar>();
    bar->range(1000.0F, 200.0F);
    fixture.container->add(bar);
    fixture.ui->focus(bar);

    BOOST_CHECK(fixture.keys->press("arrow_down"));
    BOOST_CHECK_CLOSE(bar->offset(), v3d::ui::component::Scrollbar::lineStep, 0.001F);
    BOOST_CHECK(fixture.keys->press("arrow_up"));
    BOOST_CHECK_CLOSE(bar->offset(), 0.0F, 0.001F);

    BOOST_CHECK(fixture.keys->press("pagedown"));
    BOOST_CHECK_CLOSE(bar->offset(), 200.0F, 0.001F);
    BOOST_CHECK(fixture.keys->press("pageup"));
    BOOST_CHECK_CLOSE(bar->offset(), 0.0F, 0.001F);

    BOOST_CHECK(fixture.keys->press("end"));
    BOOST_CHECK_CLOSE(bar->offset(), bar->maximum(), 0.001F);
    BOOST_CHECK(fixture.keys->press("home"));
    BOOST_CHECK_CLOSE(bar->offset(), 0.0F, 0.001F);

    // a bar carries no command, so a return and a space are left for whatever it scrolls
    BOOST_CHECK(!fixture.keys->press("return"));
    BOOST_CHECK(!fixture.keys->press("space"));
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * A horizontal bar reads the other pair of arrows as "along", the way a tab bar does.
 **/
BOOST_AUTO_TEST_CASE(a_horizontal_scrollbar_takes_the_sideways_arrows) {
    const Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Scrollbar> bar =
        boost::make_shared<v3d::ui::component::Scrollbar>();
    bar->direction(v3d::ui::component::Scrollbar::Direction::Horizontal);
    bar->range(500.0F, 100.0F);
    fixture.container->add(bar);
    fixture.ui->focus(bar);

    BOOST_CHECK(fixture.keys->press("arrow_right"));
    BOOST_CHECK_CLOSE(bar->offset(), v3d::ui::component::Scrollbar::lineStep, 0.001F);
    BOOST_CHECK(fixture.keys->press("arrow_left"));
    BOOST_CHECK_CLOSE(bar->offset(), 0.0F, 0.001F);

    // and the pair it does not read as along is not its, so it reaches the app
    BOOST_CHECK(!fixture.keys->press("arrow_down"));
    BOOST_CHECK_CLOSE(bar->offset(), 0.0F, 0.001F);
}

/**
 * A bar bound to a list moves it by a row rather than by the stand-in line, because a list
 * says how tall a row is drawn and a range of pixels cannot.
 **/
BOOST_AUTO_TEST_CASE(a_bound_bar_steps_by_a_row_of_the_list_it_scrolls) {
    const Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::SelectList> list =
        boost::make_shared<v3d::ui::component::SelectList>();
    list->items({"one", "two", "three", "four", "five", "six"});
    list->rowHeight(20.0F);
    list->size(glm::vec2(100.0F, 40.0F));
    const boost::shared_ptr<v3d::ui::component::Scrollbar> bar =
        boost::make_shared<v3d::ui::component::Scrollbar>();
    bar->scrolls(list);
    fixture.container->add(bar);
    fixture.ui->focus(bar);

    BOOST_CHECK(fixture.keys->press("arrow_down"));
    BOOST_CHECK_CLOSE(list->offset(), 20.0F, 0.001F);
    BOOST_CHECK(fixture.keys->press("end"));
    BOOST_CHECK_CLOSE(list->offset(), list->content() - list->size().y, 0.001F);
}

/**
 * A bar showing all of its content takes no key, so the key goes on to the app's bindings
 * while the bar holds the focus.
 **/
BOOST_AUTO_TEST_CASE(a_bar_with_nothing_to_scroll_takes_no_key) {
    const Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Scrollbar> bar =
        boost::make_shared<v3d::ui::component::Scrollbar>();
    bar->range(100.0F, 100.0F);
    fixture.container->add(bar);
    fixture.ui->focus(bar);

    BOOST_CHECK(!bar->scrollable());
    BOOST_CHECK(!fixture.keys->press("arrow_down"));
    BOOST_CHECK(!fixture.keys->press("pagedown"));
    BOOST_CHECK(!fixture.keys->press("end"));
}

/**
 * An open menu bar takes the keys that walk it before the focused component, so return sends
 * the menu's item rather than the focused button's command. A closed bar leaves them alone.
 **/
BOOST_AUTO_TEST_CASE(an_open_menu_bar_takes_the_keys_first) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> focused = button(&fixture, "focused");
    fixture.container->add(focused);
    const boost::shared_ptr<v3d::ui::component::menu::Menu> menu = boost::make_shared<v3d::ui::component::menu::Menu>(fixture.dispatcher);
    const boost::shared_ptr<v3d::ui::component::menu::Item> open =
        boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Action, "Open");
    open->event(v3d::event::Event("open", fixture.context));
    menu->addItem(open);
    const boost::shared_ptr<v3d::ui::component::menu::Bar> bar = boost::make_shared<v3d::ui::component::menu::Bar>();
    bar->add("File", menu);
    fixture.container->add(bar);
    fixture.ui->focus(focused);

    bar->open(0);
    BOOST_CHECK(fixture.keys->press("arrow_down"));
    BOOST_CHECK(fixture.keys->press("return"));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::open");
    BOOST_CHECK(!bar->active());

    BOOST_CHECK(fixture.keys->press("return"));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 2U);
    BOOST_CHECK_EQUAL(fixture.sent[1], "test::focused");
}

/**
 * An input item chosen from an open bar captures what is typed, before the focused text box,
 * and the ui says it takes typed text while it does. Return sends the item's command with the
 * text, and the focused box is left as it was.
 **/
BOOST_AUTO_TEST_CASE(an_open_bar_capture_takes_what_is_typed) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::TextBox> box = boost::make_shared<v3d::ui::component::TextBox>();
    fixture.container->add(box);
    const boost::shared_ptr<v3d::ui::component::menu::Menu> menu = boost::make_shared<v3d::ui::component::menu::Menu>(fixture.dispatcher);
    const boost::shared_ptr<v3d::ui::component::menu::Item> rename =
        boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Input, "Rename");
    rename->event(v3d::event::Event("rename", fixture.context));
    menu->addItem(rename);
    const boost::shared_ptr<v3d::ui::component::menu::Bar> bar = boost::make_shared<v3d::ui::component::menu::Bar>();
    bar->add("File", menu);
    fixture.container->add(bar);

    bar->open(0);
    BOOST_CHECK(!fixture.keys->typing());
    BOOST_CHECK(fixture.keys->press("arrow_down"));
    BOOST_CHECK(fixture.keys->press("return"));
    BOOST_CHECK(fixture.sent.empty());
    BOOST_CHECK(fixture.keys->typing());
    fixture.ui->focus(box);
    BOOST_CHECK(fixture.keys->text("hi"));
    BOOST_CHECK(fixture.keys->press("return"));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::rename");
    BOOST_CHECK_EQUAL(rename->shown(), "hi");
    BOOST_CHECK(box->text().empty());
}

/**
 * A menu bar hidden or disabled while it is open takes no key, as the cursor takes it no
 * press. A return then reaches the focused button, not the item the bar had chosen.
 **/
BOOST_AUTO_TEST_CASE(a_hidden_or_disabled_open_bar_takes_no_key) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> focused = button(&fixture, "focused");
    fixture.container->add(focused);
    const boost::shared_ptr<v3d::ui::component::menu::Menu> menu = boost::make_shared<v3d::ui::component::menu::Menu>(fixture.dispatcher);
    const boost::shared_ptr<v3d::ui::component::menu::Item> open =
        boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Action, "Open");
    open->event(v3d::event::Event("open", fixture.context));
    menu->addItem(open);
    const boost::shared_ptr<v3d::ui::component::menu::Bar> bar = boost::make_shared<v3d::ui::component::menu::Bar>();
    bar->add("File", menu);
    fixture.container->add(bar);
    fixture.ui->focus(focused);

    bar->open(0);
    menu->active(0);
    bar->visible(false);
    BOOST_CHECK(fixture.keys->press("return"));
    bar->visible(true);
    bar->enabled(false);
    BOOST_CHECK(fixture.keys->press("return"));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 2U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::focused");
    BOOST_CHECK_EQUAL(fixture.sent[1], "test::focused");
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
