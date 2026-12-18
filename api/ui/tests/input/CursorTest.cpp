/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Context.h>
#include <api/event/Router.h>
#include <api/event/Event.h>
#include <api/event/Type.h>
#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/type/Failure.h>
#include <api/type/geometry/Bound2D.h>
#include <api/ui/Container.h>
#include <api/ui/Interface.h>
#include <api/ui/Length.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/CheckBox.h>
#include <api/ui/component/Panel.h>
#include <api/ui/component/Scrollbar.h>
#include <api/ui/component/SelectList.h>
#include <api/ui/component/TabBar.h>
#include <api/ui/component/TabPage.h>
#include <api/ui/component/TextBox.h>
#include <api/ui/component/Toolbar.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>
#include <api/ui/input/Cursor.h>
#include <api/ui/paint/ComponentRenderer.h>
#include <api/ui/tests/support/Typeset.h>

#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <entt/entt.hpp>

namespace {

/**
 * A ui::Interface holding one container, built by hand rather than loaded, plus the renderer
 * that places what it holds and the router that answers a cursor over it.
 *
 * Nothing is picked until something has been drawn, so every case here draws
 * before it clicks.
 **/
struct Fixture final {
    Fixture() :
        dispatcher(boost::make_shared<entt::dispatcher>()),
        context(boost::make_shared<v3d::event::Context>("test")),
        renderer(v3d::ui::typeset::body()) {
        dispatcher->sink<v3d::event::Event>().connect<&Fixture::receive>(*this);
        canvas.resize(glm::uvec2(800, 600));

        ui = boost::make_shared<v3d::ui::Interface>(
            boost::make_shared<v3d::event::Router>(dispatcher), dispatcher,
            boost::make_shared<v3d::log::Logger>());
        BOOST_REQUIRE(ui->load(boost::json::parse(R"({ "themes": [], "containers": [ { "name": "hud", "visible": true, "components": [] } ] })").as_object()));
        container = ui->container("hud");
        BOOST_REQUIRE(container);
        cursor = boost::make_shared<v3d::ui::input::Cursor>(ui, dispatcher);
    }

    void receive(const v3d::event::Event& event) {
        sent.push_back(event.str());
    }

    /**
     * Place a component at a box and draw the container, which leaves it pickable.
     **/
    void place(const boost::shared_ptr<v3d::ui::Component>& component, const glm::vec2& corner,
        const glm::vec2& size) {
        component->pickable(true);
        component->layout().x = v3d::ui::Length(corner.x, v3d::ui::Length::Unit::Pixels);
        component->layout().y = v3d::ui::Length(corner.y, v3d::ui::Length::Unit::Pixels);
        component->layout().width = v3d::ui::Length(size.x, v3d::ui::Length::Unit::Pixels);
        component->layout().height = v3d::ui::Length(size.y, v3d::ui::Length::Unit::Pixels);
        container->add(component);
    }

    void draw() {
        canvas.clear();
        renderer.draw(&canvas, *container);
    }

    boost::shared_ptr<entt::dispatcher> dispatcher;
    boost::shared_ptr<v3d::event::Context> context;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<std::string> sent;
    v3d::ui::paint::ComponentRenderer renderer;
    boost::shared_ptr<v3d::ui::Interface> ui;
    boost::shared_ptr<v3d::ui::Container> container;
    boost::shared_ptr<v3d::ui::input::Cursor> cursor;
};

/** Records each move of the focus it is told of. **/
struct Moves final {
    void moved(const boost::shared_ptr<v3d::ui::Component>& focused) {
        landed.push_back(focused);
    }

    std::vector<boost::shared_ptr<v3d::ui::Component>> landed;
};

BOOST_AUTO_TEST_SUITE(cursor_test)

/**
 * A button in a container sends its command when it is clicked, as one on a strip does.
 **/
BOOST_AUTO_TEST_CASE(a_button_in_a_container_sends_its_command) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> button =
        boost::make_shared<v3d::ui::component::Button>();
    button->label("Start");
    button->event(v3d::event::Event("start", fixture.context));
    fixture.place(button, glm::vec2(100.0F, 50.0F), glm::vec2(120.0F, 30.0F));
    fixture.draw();

    BOOST_CHECK(fixture.cursor->press(glm::vec2(160.0F, 65.0F)));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::start");
}

/**
 * A press that lands on nothing pickable is not taken. pickable() is false by default, so a
 * hud of labels over a scene leaves the scene clickable.
 **/
BOOST_AUTO_TEST_CASE(a_press_on_nothing_pickable_falls_through) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Panel> plate =
        boost::make_shared<v3d::ui::component::Panel>();
    fixture.place(plate, glm::vec2(0.0F, 0.0F), glm::vec2(200.0F, 100.0F));
    plate->pickable(false);
    fixture.draw();

    BOOST_CHECK(!fixture.cursor->press(glm::vec2(50.0F, 50.0F)));
    BOOST_CHECK(fixture.sent.empty());

    // and one that is pickable takes the press even though it sends nothing
    plate->pickable(true);
    BOOST_CHECK(fixture.cursor->press(glm::vec2(50.0F, 50.0F)));
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * Nothing is picked until it has been drawn, so a router asked before the first
 * frame answers nothing rather than guessing.
 **/
BOOST_AUTO_TEST_CASE(nothing_is_picked_before_anything_is_drawn) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> button =
        boost::make_shared<v3d::ui::component::Button>();
    button->event(v3d::event::Event("start", fixture.context));
    fixture.place(button, glm::vec2(100.0F, 50.0F), glm::vec2(120.0F, 30.0F));

    BOOST_CHECK(!fixture.cursor->press(glm::vec2(160.0F, 65.0F)));
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * A check box sends its command and marks nothing: whatever handles the command sets
 * checked(), so the mark cannot disagree with what the item reports.
 **/
BOOST_AUTO_TEST_CASE(a_check_box_sends_its_command_and_marks_nothing) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::CheckBox> box =
        boost::make_shared<v3d::ui::component::CheckBox>();
    box->label("Grid");
    box->event(v3d::event::Event("grid", fixture.context));
    fixture.place(box, glm::vec2(10.0F, 10.0F), glm::vec2(140.0F, 24.0F));
    fixture.draw();

    BOOST_CHECK(fixture.cursor->press(glm::vec2(20.0F, 20.0F)));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::grid");
    BOOST_CHECK(!box->checked());
}

/**
 * A list moves its selection to the row that was clicked and then sends its command, so an
 * app that wants the row reads selected() when the command arrives.
 **/
BOOST_AUTO_TEST_CASE(a_list_chooses_the_row_under_the_cursor) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::SelectList> list =
        boost::make_shared<v3d::ui::component::SelectList>();
    list->items({ "alpha", "beta", "gamma" });
    list->event(v3d::event::Event("load", fixture.context));
    fixture.place(list, glm::vec2(20.0F, 20.0F), glm::vec2(200.0F, 200.0F));
    fixture.draw();

    const float row = list->rowHeight();
    BOOST_REQUIRE_GT(row, 0.0F);
    // the middle of the second row
    BOOST_CHECK(fixture.cursor->press(glm::vec2(60.0F, 20.0F + (row * 1.5F))));
    BOOST_CHECK_EQUAL(list->selected(), 1);
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::load");
}

/**
 * A tab bar holds which page is chosen and carries no command, so a click on a tab changes
 * the page and sends nothing.
 **/
BOOST_AUTO_TEST_CASE(a_tab_bar_changes_its_page_and_sends_nothing) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::TabBar> bar =
        boost::make_shared<v3d::ui::component::TabBar>();
    const boost::shared_ptr<v3d::ui::component::TabPage> first =
        boost::make_shared<v3d::ui::component::TabPage>();
    first->label("Scene");
    const boost::shared_ptr<v3d::ui::component::TabPage> second =
        boost::make_shared<v3d::ui::component::TabPage>();
    second->label("Render");
    bar->add(first);
    bar->add(second);
    fixture.place(bar, glm::vec2(0.0F, 0.0F), glm::vec2(400.0F, 300.0F));
    fixture.draw();

    BOOST_REQUIRE_EQUAL(bar->tabs().size(), 2U);
    const v3d::type::geometry::Bound2D& tab = bar->tabs()[1];
    BOOST_CHECK(fixture.cursor->press(tab.position() + tab.size() * 0.5F));
    BOOST_CHECK_EQUAL(bar->selected(), 1);
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * A scrollbar is the one widget whose input is a drag: the press jumps the thumb to what was
 * clicked, and the cursor goes on being followed until it comes up - even off the bar.
 **/
BOOST_AUTO_TEST_CASE(a_scrollbar_follows_the_cursor_until_the_press_comes_up) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Scrollbar> bar =
        boost::make_shared<v3d::ui::component::Scrollbar>();
    bar->range(1000.0F, 200.0F);
    fixture.place(bar, glm::vec2(300.0F, 0.0F), glm::vec2(12.0F, 200.0F));
    fixture.draw();

    BOOST_CHECK(fixture.cursor->press(glm::vec2(306.0F, 20.0F)));
    BOOST_CHECK_EQUAL(fixture.cursor->held(), bar);
    const float near = bar->offset();

    // dragged down, and well off the bar sideways - the press is still its
    BOOST_CHECK(fixture.cursor->motion(glm::vec2(500.0F, 180.0F)));
    BOOST_CHECK_GT(bar->offset(), near);

    BOOST_CHECK(fixture.cursor->release(glm::vec2(500.0F, 180.0F)));
    BOOST_CHECK(!fixture.cursor->held());
    // and a move afterwards is nothing of the bar's
    const float settled = bar->offset();
    fixture.cursor->motion(glm::vec2(500.0F, 20.0F));
    BOOST_CHECK_CLOSE(bar->offset(), settled, 0.001F);
}

/**
 * The topmost thing under the point takes the press, and nothing under it hears about it.
 **/
BOOST_AUTO_TEST_CASE(only_the_topmost_component_takes_a_press) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> under =
        boost::make_shared<v3d::ui::component::Button>();
    under->event(v3d::event::Event("under", fixture.context));
    fixture.place(under, glm::vec2(0.0F, 0.0F), glm::vec2(200.0F, 200.0F));

    const boost::shared_ptr<v3d::ui::component::Button> over =
        boost::make_shared<v3d::ui::component::Button>();
    over->event(v3d::event::Event("over", fixture.context));
    fixture.place(over, glm::vec2(50.0F, 50.0F), glm::vec2(100.0F, 100.0F));
    fixture.draw();

    BOOST_CHECK(fixture.cursor->press(glm::vec2(100.0F, 100.0F)));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::over");
}

/**
 * A closed menu bar takes a press only on its labels. A press beside them reaches a container
 * listed after the bar's, as a button an app sets on the bar's strip, and so does the cursor
 * resting there.
 **/
BOOST_AUTO_TEST_CASE(a_closed_menu_bar_lets_a_press_beside_its_labels_through) {
    Fixture fixture;
    BOOST_REQUIRE(fixture.ui->add(boost::json::parse(R"({ "containers": [ { "name": "strip", "visible": true, "components": [)"
        R"({ "type": "menubar", "name": "bar", "position": [0, 0], "size": [800, 28],)"
        R"(  "menus": [ { "label": "File", "items": [ { "label": "Quit", "type": "action", "context": "test", "command": "quit" } ] } ] } ] } ] })").as_object(),
        "hud"));
    const boost::shared_ptr<v3d::ui::component::Button> beside = boost::make_shared<v3d::ui::component::Button>();
    beside->event(v3d::event::Event("beside", fixture.context));
    fixture.place(beside, glm::vec2(400.0F, 2.0F), glm::vec2(100.0F, 24.0F));
    fixture.canvas.clear();
    fixture.renderer.draw(&fixture.canvas, *fixture.ui->container("strip"));
    fixture.renderer.draw(&fixture.canvas, *fixture.container);

    BOOST_CHECK(fixture.cursor->motion(glm::vec2(450.0F, 14.0F)));
    BOOST_CHECK_EQUAL(fixture.cursor->hovered(), beside);
    BOOST_CHECK(fixture.cursor->press(glm::vec2(450.0F, 14.0F)));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::beside");

    // and nothing under the bar's empty strip takes a press there
    fixture.sent.clear();
    BOOST_CHECK(!fixture.cursor->press(glm::vec2(700.0F, 14.0F)));
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * A button lights up under the cursor wherever it sits, so one in a tree is highlighted the
 * way one on a strip is.
 **/
BOOST_AUTO_TEST_CASE(a_button_in_a_tree_is_hovered_under_the_cursor) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> button =
        boost::make_shared<v3d::ui::component::Button>();
    button->label("Start");
    fixture.place(button, glm::vec2(100.0F, 50.0F), glm::vec2(120.0F, 30.0F));
    fixture.draw();

    BOOST_CHECK(fixture.cursor->motion(glm::vec2(160.0F, 65.0F)));
    BOOST_CHECK_EQUAL(fixture.cursor->hovered(), button);
    BOOST_CHECK(button->state() == v3d::ui::component::Button::STATE_HOVER);

    // and it goes back to normal the moment the cursor leaves it
    BOOST_CHECK(!fixture.cursor->motion(glm::vec2(400.0F, 400.0F)));
    BOOST_CHECK(!fixture.cursor->hovered());
    BOOST_CHECK(button->state() == v3d::ui::component::Button::STATE_NORMAL);
}

/**
 * A press on a button draws it in the pressed colour until the press comes up. Let go on the
 * button, it is hovered again. Let go off it, it is not, and moving back onto it lights it.
 **/
BOOST_AUTO_TEST_CASE(a_held_button_is_drawn_pressed) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> button =
        boost::make_shared<v3d::ui::component::Button>();
    button->label("Start");
    fixture.place(button, glm::vec2(100.0F, 50.0F), glm::vec2(120.0F, 30.0F));
    fixture.draw();

    const glm::vec2 on(160.0F, 65.0F);
    fixture.cursor->motion(on);
    BOOST_CHECK(fixture.cursor->press(on));
    BOOST_CHECK(button->state() == v3d::ui::component::Button::STATE_PRESS);
    fixture.draw();
    BOOST_REQUIRE(!fixture.canvas.vertices().empty());
    BOOST_CHECK(fixture.canvas.vertices().front().colour == fixture.renderer.dressing().pressed);

    BOOST_CHECK(fixture.cursor->release(on));
    BOOST_CHECK(button->state() == v3d::ui::component::Button::STATE_HOVER);

    BOOST_CHECK(fixture.cursor->press(on));
    BOOST_CHECK(fixture.cursor->release(glm::vec2(400.0F, 400.0F)));
    BOOST_CHECK(button->state() == v3d::ui::component::Button::STATE_NORMAL);
    BOOST_CHECK(!fixture.cursor->hovered());

    fixture.cursor->motion(on);
    BOOST_CHECK(button->state() == v3d::ui::component::Button::STATE_HOVER);
}

/**
 * Only one thing is hovered at a time, and it is the one a press would land on - so moving
 * between two overlapping buttons takes the highlight off the one underneath.
 **/
BOOST_AUTO_TEST_CASE(the_hover_follows_the_component_a_press_would_land_on) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> under =
        boost::make_shared<v3d::ui::component::Button>();
    fixture.place(under, glm::vec2(0.0F, 0.0F), glm::vec2(200.0F, 200.0F));
    const boost::shared_ptr<v3d::ui::component::Button> over =
        boost::make_shared<v3d::ui::component::Button>();
    fixture.place(over, glm::vec2(50.0F, 50.0F), glm::vec2(100.0F, 100.0F));
    fixture.draw();

    fixture.cursor->motion(glm::vec2(20.0F, 20.0F));
    BOOST_CHECK(under->state() == v3d::ui::component::Button::STATE_HOVER);

    fixture.cursor->motion(glm::vec2(100.0F, 100.0F));
    BOOST_CHECK(over->state() == v3d::ui::component::Button::STATE_HOVER);
    BOOST_CHECK(under->state() == v3d::ui::component::Button::STATE_NORMAL);
}

/**
 * A component that takes no press takes no hover either, so a label laid over a scene does
 * not flicker as the cursor crosses it: pickable() decides both.
 **/
BOOST_AUTO_TEST_CASE(a_component_that_is_not_pickable_is_not_hovered) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> button =
        boost::make_shared<v3d::ui::component::Button>();
    fixture.place(button, glm::vec2(0.0F, 0.0F), glm::vec2(200.0F, 200.0F));
    button->pickable(false);
    fixture.draw();

    BOOST_CHECK(!fixture.cursor->motion(glm::vec2(100.0F, 100.0F)));
    BOOST_CHECK(!fixture.cursor->hovered());
    BOOST_CHECK(button->state() == v3d::ui::component::Button::STATE_NORMAL);
}

/**
 * A page the player has left keeps the box it held while it was up. Offering a point to
 * every page of a bar would let a hidden component take a press meant for the visible one.
 * Only the chosen page is offered the point, as only the chosen page is laid out.
 **/
BOOST_AUTO_TEST_CASE(a_page_that_is_not_up_is_not_picked) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::TabBar> bar =
        boost::make_shared<v3d::ui::component::TabBar>();
    const boost::shared_ptr<v3d::ui::component::TabPage> first =
        boost::make_shared<v3d::ui::component::TabPage>();
    first->label("One");
    const boost::shared_ptr<v3d::ui::component::TabPage> second =
        boost::make_shared<v3d::ui::component::TabPage>();
    second->label("Two");

    // one button on each page, in the same place, as on a settings screen with two
    // pages of controls looks like
    const boost::shared_ptr<v3d::ui::component::Button> onFirst =
        boost::make_shared<v3d::ui::component::Button>();
    onFirst->event(v3d::event::Event("first", fixture.context));
    onFirst->pickable(true);
    onFirst->layout().x = v3d::ui::Length(20.0F, v3d::ui::Length::Unit::Pixels);
    onFirst->layout().y = v3d::ui::Length(20.0F, v3d::ui::Length::Unit::Pixels);
    onFirst->layout().width = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);
    onFirst->layout().height = v3d::ui::Length(30.0F, v3d::ui::Length::Unit::Pixels);
    first->add(onFirst);

    const boost::shared_ptr<v3d::ui::component::Button> onSecond =
        boost::make_shared<v3d::ui::component::Button>();
    onSecond->event(v3d::event::Event("second", fixture.context));
    onSecond->pickable(true);
    onSecond->layout() = onFirst->layout();
    second->add(onSecond);

    bar->add(first);
    bar->add(second);
    fixture.place(bar, glm::vec2(0.0F, 0.0F), glm::vec2(400.0F, 300.0F));

    // the second page is up long enough to be laid out, and then the first is chosen again
    bar->selected(1);
    fixture.draw();
    bar->selected(0);
    fixture.draw();

    const glm::vec2 point = onFirst->position() + onFirst->size() * 0.5F;
    BOOST_CHECK(fixture.cursor->press(point));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::first");

    // the hover half answers the same way once the press has come up. A press that is still
    // down is a drag. A drag follows what it took hold of and does not pick
    fixture.cursor->release(point);
    fixture.sent.clear();
    BOOST_CHECK(fixture.cursor->motion(point));
    BOOST_CHECK_EQUAL(fixture.cursor->hovered(), onFirst);
}

/**
 * Every component that carries a command sends it as a destination event.
 *
 * A listener that drops every event that is not a destination never sees an unmarked
 * command. A control that did not mark its event would work in a test that reads the event
 * and do nothing in an app that routes it.
 **/
BOOST_AUTO_TEST_CASE(a_command_is_sent_as_a_destination) {
    const Fixture fixture;

    const boost::shared_ptr<v3d::ui::component::Button> button =
        boost::make_shared<v3d::ui::component::Button>();
    button->event(v3d::event::Event("start", fixture.context));
    BOOST_CHECK(button->event().type() == v3d::event::Type::Destination);

    const boost::shared_ptr<v3d::ui::component::CheckBox> box =
        boost::make_shared<v3d::ui::component::CheckBox>();
    box->event(v3d::event::Event("toggle", fixture.context));
    BOOST_CHECK(box->event().type() == v3d::event::Type::Destination);

    const boost::shared_ptr<v3d::ui::component::SelectList> list =
        boost::make_shared<v3d::ui::component::SelectList>();
    list->event(v3d::event::Event("choose", fixture.context));
    BOOST_CHECK(list->event().type() == v3d::event::Type::Destination);

    const boost::shared_ptr<v3d::ui::component::TextBox> text =
        boost::make_shared<v3d::ui::component::TextBox>();
    text->event(v3d::event::Event("accept", fixture.context));
    BOOST_CHECK(text->event().type() == v3d::event::Type::Destination);
}

/**
 * A disabled component is never offered the point, so it sends nothing. The hover the
 * cursor would have written on it is not written either, so a cursor passing over it
 * cannot undo its disabled look.
 **/
BOOST_AUTO_TEST_CASE(a_disabled_button_is_neither_picked_nor_lit) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> button =
        boost::make_shared<v3d::ui::component::Button>();
    button->label("Continue");
    button->event(v3d::event::Event("continue", fixture.context));
    fixture.place(button, glm::vec2(100.0F, 50.0F), glm::vec2(120.0F, 30.0F));
    button->enabled(false);
    fixture.draw();

    BOOST_CHECK(!fixture.cursor->motion(glm::vec2(160.0F, 65.0F)));
    BOOST_CHECK(!fixture.cursor->hovered());
    BOOST_CHECK(button->state() == v3d::ui::component::Button::STATE_NORMAL);

    BOOST_CHECK(!fixture.cursor->press(glm::vec2(160.0F, 65.0F)));
    BOOST_CHECK(fixture.sent.empty());

    // it answers again the moment it is enabled, with nothing else having been set
    button->enabled(true);
    BOOST_CHECK(fixture.cursor->press(glm::vec2(160.0F, 65.0F)));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::continue");
}

/**
 * Disabling a box disables what it holds, so a screen greys out a group of controls with
 * the box around them rather than with a call per control.
 **/
BOOST_AUTO_TEST_CASE(a_disabled_box_takes_what_it_holds_with_it) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Panel> group =
        boost::make_shared<v3d::ui::component::Panel>();
    fixture.place(group, glm::vec2(0.0F, 0.0F), glm::vec2(200.0F, 200.0F));

    const boost::shared_ptr<v3d::ui::component::Button> button =
        boost::make_shared<v3d::ui::component::Button>();
    button->event(v3d::event::Event("inside", fixture.context));
    button->layout().width = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);
    button->layout().height = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);
    group->add(button);
    fixture.draw();

    BOOST_CHECK(fixture.cursor->press(glm::vec2(50.0F, 50.0F)));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent.front(), "test::inside");

    group->enabled(false);
    fixture.draw();
    BOOST_CHECK(!fixture.cursor->press(glm::vec2(50.0F, 50.0F)));
    BOOST_CHECK_EQUAL(fixture.sent.size(), 1U);
}

/**
 * A strip is offered a press before the tree, and takes one anywhere on it, its empty run
 * included. A button the tree holds under a strip is out of reach while the strip is
 * pickable.
 **/
BOOST_AUTO_TEST_CASE(a_strip_takes_a_press_before_the_tree) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> under =
        boost::make_shared<v3d::ui::component::Button>();
    under->event(v3d::event::Event("under", fixture.context));
    fixture.place(under, glm::vec2(0.0F, 0.0F), glm::vec2(800.0F, 100.0F));

    const boost::shared_ptr<v3d::ui::component::Toolbar> strip =
        boost::make_shared<v3d::ui::component::Toolbar>(v3d::ui::component::Toolbar::Edge::Top);
    const boost::shared_ptr<v3d::ui::component::Button> go = boost::make_shared<v3d::ui::component::Button>();
    go->label("Go");
    go->event(v3d::event::Event("go", fixture.context));
    strip->add(go);
    fixture.container->add(strip);
    fixture.draw();

    BOOST_CHECK(strip->pickable());
    BOOST_CHECK(fixture.cursor->press(glm::vec2(700.0F, 4.0F)));
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * An open menu bar takes a press before any container, so a panel it drops over a container
 * listed before its own still gets the press that lands on it.
 **/
BOOST_AUTO_TEST_CASE(an_open_menu_takes_a_press_before_any_container) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::menu::Menu> file = boost::make_shared<v3d::ui::component::menu::Menu>(fixture.dispatcher);
    const boost::shared_ptr<v3d::ui::component::menu::Item> open =
        boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Action, "Open");
    open->event(v3d::event::Event("open", fixture.context));
    file->addItem(open);
    const boost::shared_ptr<v3d::ui::component::menu::Bar> bar = boost::make_shared<v3d::ui::component::menu::Bar>();
    bar->add("File", file);
    fixture.container->add(bar);

    // a container listed first, whose button covers everything under the bar
    BOOST_REQUIRE(fixture.ui->add(boost::json::parse(R"({ "containers": [ { "name": "under", "visible": true, "components": [] } ] })").as_object(), "hud"));
    BOOST_REQUIRE_EQUAL(fixture.ui->containers().front()->name(), "under");
    const boost::shared_ptr<v3d::ui::Container> under = fixture.ui->containers().front();
    const boost::shared_ptr<v3d::ui::component::Button> cover = boost::make_shared<v3d::ui::component::Button>();
    cover->event(v3d::event::Event("cover", fixture.context));
    const float below = fixture.renderer.dressing().barHeight + 1.0F;
    cover->layout().y = v3d::ui::Length(below, v3d::ui::Length::Unit::Pixels);
    cover->layout().width = v3d::ui::Length(800.0F, v3d::ui::Length::Unit::Pixels);
    cover->layout().height = v3d::ui::Length(600.0F - below, v3d::ui::Length::Unit::Pixels);
    under->add(cover);

    bar->open(0);
    fixture.canvas.clear();
    fixture.renderer.draw(&fixture.canvas, *under);
    fixture.draw();
    BOOST_REQUIRE(open->position().y >= below);

    BOOST_CHECK(fixture.cursor->press(open->position() + (open->size() * 0.5F)));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::open");
}

/**
 * A strip set not pickable is offered nothing: a press on its empty run and on its button
 * both reach the tree under it, and the cursor moving over it lights nothing of the strip's.
 **/
BOOST_AUTO_TEST_CASE(a_strip_that_is_not_pickable_lets_a_press_through) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> under =
        boost::make_shared<v3d::ui::component::Button>();
    under->event(v3d::event::Event("under", fixture.context));
    fixture.place(under, glm::vec2(0.0F, 0.0F), glm::vec2(800.0F, 100.0F));

    const boost::shared_ptr<v3d::ui::component::Toolbar> strip =
        boost::make_shared<v3d::ui::component::Toolbar>(v3d::ui::component::Toolbar::Edge::Top);
    const boost::shared_ptr<v3d::ui::component::Button> go = boost::make_shared<v3d::ui::component::Button>();
    go->label("Go");
    go->event(v3d::event::Event("go", fixture.context));
    strip->add(go);
    strip->pickable(false);
    fixture.container->add(strip);
    fixture.draw();

    const glm::vec2 onButton = go->position() + go->size() * 0.5F;
    BOOST_CHECK(fixture.cursor->motion(onButton));
    BOOST_CHECK(go->state() == v3d::ui::component::Button::STATE_NORMAL);

    BOOST_CHECK(fixture.cursor->press(glm::vec2(700.0F, 4.0F)));
    BOOST_CHECK(fixture.cursor->press(onButton));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 2U);
    BOOST_CHECK_EQUAL(fixture.sent[0], "test::under");
    BOOST_CHECK_EQUAL(fixture.sent[1], "test::under");
}

/**
 * What the cursor rests on is written on the ui for a tooltip: a component in the tree, or a
 * toolbar's button. A press clears it until the cursor moves again.
 **/
BOOST_AUTO_TEST_CASE(the_cursor_says_what_it_rests_on) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Button> under = boost::make_shared<v3d::ui::component::Button>();
    fixture.place(under, glm::vec2(0.0F, 200.0F), glm::vec2(100.0F, 100.0F));
    const boost::shared_ptr<v3d::ui::component::Toolbar> strip =
        boost::make_shared<v3d::ui::component::Toolbar>(v3d::ui::component::Toolbar::Edge::Top);
    const boost::shared_ptr<v3d::ui::component::Button> go = boost::make_shared<v3d::ui::component::Button>();
    go->label("Go");
    strip->add(go);
    fixture.container->add(strip);
    fixture.draw();

    fixture.cursor->motion(glm::vec2(50.0F, 250.0F));
    BOOST_CHECK(fixture.ui->hovered() == under);
    fixture.cursor->motion(go->position() + go->size() * 0.5F);
    BOOST_CHECK(fixture.ui->hovered() == go);
    fixture.cursor->press(go->position() + go->size() * 0.5F);
    BOOST_CHECK(!fixture.ui->hovered());
    fixture.cursor->motion(glm::vec2(700.0F, 500.0F));
    BOOST_CHECK(!fixture.ui->hovered());
}

/**
 * A disabled strip is skipped the way a disabled subtree is, so a press on it takes nothing
 * when nothing is under it.
 **/
BOOST_AUTO_TEST_CASE(a_disabled_strip_takes_nothing) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> strip =
        boost::make_shared<v3d::ui::component::Toolbar>(v3d::ui::component::Toolbar::Edge::Top);
    const boost::shared_ptr<v3d::ui::component::Button> go = boost::make_shared<v3d::ui::component::Button>();
    go->label("Go");
    go->event(v3d::event::Event("go", fixture.context));
    strip->add(go);
    strip->enabled(false);
    fixture.container->add(strip);
    fixture.draw();

    const glm::vec2 onButton = go->position() + go->size() * 0.5F;
    BOOST_CHECK(!fixture.cursor->motion(onButton));
    BOOST_CHECK(!fixture.cursor->press(onButton));
    BOOST_CHECK(fixture.sent.empty());
}

/**
 * A document sets a strip not pickable the way it does for any other component, a menu bar
 * included, though a menu bar's box is placed by the renderer and is not read.
 **/
BOOST_AUTO_TEST_CASE(a_document_marks_a_strip_as_scenery) {
    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    const boost::shared_ptr<v3d::ui::Interface> ui = boost::make_shared<v3d::ui::Interface>(
        boost::make_shared<v3d::event::Router>(dispatcher), dispatcher,
        boost::make_shared<v3d::log::Logger>());
    const std::expected<void, v3d::type::Failure> loaded = ui->load(boost::json::parse(R"({ "themes": [], "containers": [ { "name": "hud", "visible": true, "components": [
            { "type": "menubar", "name": "menus", "pickable": false, "menus": [] },
            { "type": "toolbar", "name": "hotbar", "pickable": false, "buttons": [] },
            { "type": "toolbar", "name": "tools", "buttons": [] }
        ] } ] })").as_object());
    BOOST_REQUIRE(loaded);
    const boost::shared_ptr<v3d::ui::Container> hud = ui->container("hud");
    BOOST_REQUIRE(hud);
    BOOST_REQUIRE(hud->get("menus"));
    BOOST_CHECK(!hud->get("menus")->pickable());
    BOOST_REQUIRE(hud->get("hotbar"));
    BOOST_CHECK(!hud->get("hotbar")->pickable());
    BOOST_REQUIRE(hud->get("tools"));
    BOOST_CHECK(hud->get("tools")->pickable());
}

/**
 * Strips are offered a press in the reverse of the order they are drawn, so the strip drawn on
 * top takes it. Of two menu bars laid out over each other, the one with the greater depth is
 * drawn last and opens, whatever order the two were added in.
 **/
BOOST_AUTO_TEST_CASE(the_strip_drawn_on_top_takes_the_press) {
    Fixture fixture;
    const auto bar = [&fixture](unsigned int depth) {
        const boost::shared_ptr<v3d::ui::component::menu::Menu> file =
            boost::make_shared<v3d::ui::component::menu::Menu>(fixture.dispatcher);
        file->addItem(boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Action, "Open"));
        const boost::shared_ptr<v3d::ui::component::menu::Bar> made = boost::make_shared<v3d::ui::component::menu::Bar>();
        made->add("File", file);
        made->docked(false);
        made->layout().x = v3d::ui::Length(100.0F, v3d::ui::Length::Unit::Pixels);
        made->layout().y = v3d::ui::Length(200.0F, v3d::ui::Length::Unit::Pixels);
        made->layout().width = v3d::ui::Length(300.0F, v3d::ui::Length::Unit::Pixels);
        made->layout().height = v3d::ui::Length(28.0F, v3d::ui::Length::Unit::Pixels);
        made->depth(depth);
        fixture.container->add(made);
        return made;
    };
    const boost::shared_ptr<v3d::ui::component::menu::Bar> over = bar(1);
    const boost::shared_ptr<v3d::ui::component::menu::Bar> under = bar(0);
    fixture.draw();
    BOOST_REQUIRE(over->bound(0).position() == under->bound(0).position());

    BOOST_CHECK(fixture.cursor->press(over->bound(0).position() + (over->bound(0).size() * 0.5F)));
    BOOST_CHECK(over->active());
    BOOST_CHECK(!under->active());
}

/**
 * A press from one text box to another moves the focus once, straight to the second. Nothing
 * is focused in between, so text input is never turned off, and an input method's composition
 * carries over to the box pressed.
 **/
BOOST_AUTO_TEST_CASE(a_press_moves_the_focus_once) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::TextBox> first = boost::make_shared<v3d::ui::component::TextBox>();
    fixture.place(first, glm::vec2(0.0F, 0.0F), glm::vec2(200.0F, 30.0F));
    const boost::shared_ptr<v3d::ui::component::TextBox> second = boost::make_shared<v3d::ui::component::TextBox>();
    fixture.place(second, glm::vec2(0.0F, 100.0F), glm::vec2(200.0F, 30.0F));
    fixture.draw();
    BOOST_REQUIRE(fixture.cursor->press(glm::vec2(100.0F, 15.0F)));
    BOOST_REQUIRE_EQUAL(fixture.ui->focused(), first);
    fixture.cursor->release(glm::vec2(100.0F, 15.0F));

    Moves moves;
    const entt::scoped_connection listening = fixture.ui->onFocus().connect<&Moves::moved>(moves);
    BOOST_REQUIRE(fixture.cursor->press(glm::vec2(100.0F, 115.0F)));

    BOOST_REQUIRE_EQUAL(moves.landed.size(), 1U);
    BOOST_CHECK_EQUAL(moves.landed.front(), second);
    BOOST_CHECK_EQUAL(fixture.ui->focused(), second);
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
