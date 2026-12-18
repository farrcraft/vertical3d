/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Context.h>
#include <api/event/Router.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/ui/Component.h>
#include <api/ui/Container.h>
#include <api/ui/Interface.h>
#include <api/ui/component/Taken.h>
#include <api/ui/component/Toolbar.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/input/Command.h>
#include <api/ui/paint/ComponentRenderer.h>
#include <api/ui/paint/Dressing.h>
#include <api/ui/tests/support/Typeset.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json/parse.hpp>
#include <boost/test/unit_test.hpp>

#include <entt/entt.hpp>

#include <boost/make_shared.hpp>

namespace {

/**
 * A fixed width per character, so a label's width is predictable.
 **/
const float characterWidth = 10.0F;

/**
 * The dispatcher, the events sent to it, and the strips they came from, all of which have
 * to outlive each other in that order.
 **/
struct Fixture final {
    Fixture() :
        dispatcher(boost::make_shared<entt::dispatcher>()),
        context(boost::make_shared<v3d::event::Context>("test")),
        renderer(v3d::ui::typeset::body()) {
        dispatcher->sink<v3d::event::Event>().connect<&Fixture::receive>(*this);
        canvas.resize(glm::uvec2(800, 600));
    }

    void receive(const v3d::event::Event& event) {
        sent.push_back(event.str());
    }

    /**
     * A button labelled and bound to "test::<name>", or to nothing when the name is empty.
     **/
    /** What a button shows, the name of the command it is bound to, and whether it toggles. **/
    struct Labelled {
        std::string label;
        std::string name;
        bool toggle = false;
    };

    boost::shared_ptr<v3d::ui::component::Button> button(const Labelled& spec) {
        boost::shared_ptr<v3d::ui::component::Button> made =
            boost::make_shared<v3d::ui::component::Button>();
        made->label(spec.label);
        made->toggle(spec.toggle);
        if (!spec.name.empty()) {
            made->event(v3d::event::Event(spec.name, context));
        }
        return made;
    }

    /**
     * A strip of three buttons: two toggles and one plain, the last of them unbound.
     **/
    boost::shared_ptr<v3d::ui::component::Toolbar> bar(v3d::ui::component::Toolbar::Edge edge) {
        boost::shared_ptr<v3d::ui::component::Toolbar> made =
            boost::make_shared<v3d::ui::component::Toolbar>(edge);
        made->add(button({.label = "Object", .name = "object", .toggle = true}));
        made->add(button({.label = "Translate", .name = "translate", .toggle = true}));
        made->add(button({.label = "Go", .name = "", .toggle = false}));
        return made;
    }

    /**
     * Press a strip as input::Cursor does. The strip chooses a button, and the button's
     * command is sent by the rule every component's is.
     *
     * @return whether the strip took the press
     **/
    bool press(const boost::shared_ptr<v3d::ui::component::Toolbar>& strip, const glm::vec2& point) const {
        const v3d::ui::component::Taken taken = strip->press(point);
        v3d::ui::input::send(dispatcher.get(), v3d::ui::input::command(taken.chosen));
        return taken.taken;
    }

    /**
     * The middle of a component. A test clicks a component there.
     **/
    static glm::vec2 centre(const v3d::ui::Component& component) {
        return component.position() + component.size() * 0.5F;
    }

    boost::shared_ptr<entt::dispatcher> dispatcher;
    boost::shared_ptr<v3d::event::Context> context;
    v3d::render::realtime::canvas::Canvas canvas;
    std::vector<std::string> sent;
    v3d::ui::paint::ComponentRenderer renderer;
};

/**
 * A top toolbar is a row: it spans the canvas, and its buttons run left to right, each as
 * wide as its label plus the padding.
 **/
BOOST_AUTO_TEST_CASE(toolbar_row_layout) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);
    const v3d::ui::paint::Dressing& style = fixture.renderer.dressing();

    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 30.0F));

    const v3d::ui::Component& strip = *bar;
    BOOST_TEST(strip.position().y == 30.0F);
    BOOST_TEST(strip.size().x == static_cast<float>(fixture.canvas.width()));
    BOOST_TEST(strip.size().y == style.barHeight);

    float pen = 0.0F;
    for (std::size_t index = 0; index < bar->count(); index++) {
        const boost::shared_ptr<v3d::ui::component::Button> button = bar->button(index);
        BOOST_TEST(button->position().x == pen);
        BOOST_TEST(button->position().y == 30.0F);
        BOOST_TEST(button->size().y == style.barHeight);
        pen += (static_cast<float>(button->label().size()) * characterWidth) + style.padding;
    }
}

/**
 * A left toolbar is a column: it is as wide as its widest label plus the padding, whatever
 * that label belongs to, and its buttons stack a row height apart.
 **/
BOOST_AUTO_TEST_CASE(toolbar_column_layout) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Left);
    const v3d::ui::paint::Dressing& style = fixture.renderer.dressing();

    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 30.0F));

    const v3d::ui::Component& strip = *bar;
    // "Translate" is the widest of the three
    const float width = (9.0F * characterWidth) + style.padding;
    BOOST_TEST(strip.size().x == width);
    BOOST_TEST(strip.size().y == static_cast<float>(fixture.canvas.height()) - 30.0F);

    for (std::size_t index = 0; index < bar->count(); index++) {
        const boost::shared_ptr<v3d::ui::component::Button> button = bar->button(index);
        BOOST_TEST(button->size().x == width);
        BOOST_TEST(button->size().y == style.lineHeight);
        BOOST_TEST(button->position().y == 30.0F + (style.lineHeight * static_cast<float>(index)));
    }
}

/**
 * A column of icons is a column of squares: the strip is as wide as an icon plus the padding,
 * and each button as tall as it is wide.
 **/
BOOST_AUTO_TEST_CASE(toolbar_column_of_icons_is_square) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        boost::make_shared<v3d::ui::component::Toolbar>(v3d::ui::component::Toolbar::Edge::Left);
    for (const char* name : { "move", "rotate" }) {
        const boost::shared_ptr<v3d::ui::component::Button> button = fixture.button({.label = name, .name = name, .toggle = true});
        button->icon(std::string("icon:") + name);
        bar->add(button);
    }
    const v3d::ui::paint::Dressing& style = fixture.renderer.dressing();
    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 30.0F));

    const float side = style.iconSize + style.padding;
    BOOST_TEST(bar->size().x == side);
    for (std::size_t index = 0; index < bar->count(); index++) {
        const boost::shared_ptr<v3d::ui::component::Button> button = bar->button(index);
        BOOST_TEST(button->size().x == side);
        BOOST_TEST(button->size().y == side);
        BOOST_TEST(button->position().y == 30.0F + (side * static_cast<float>(index)));
    }
}

/**
 * A press on a button sends that button's command. One on the strip that misses every button
 * is still taken, so a click on the gap does not reach the scene under it, and one off the
 * strip is not taken at all.
 **/
BOOST_AUTO_TEST_CASE(toolbar_press_sends_its_command) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);
    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 0.0F));

    BOOST_TEST(fixture.press(bar, Fixture::centre(*bar->button(1))));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_TEST(fixture.sent.front() == "test::translate");

    // past the last button, which is the strip's own empty run
    const v3d::ui::Component& last = *bar->button(2);
    BOOST_TEST(fixture.press(bar, glm::vec2(last.position().x + last.size().x + 4.0F, last.position().y + 2.0F)));
    BOOST_TEST(fixture.sent.size() == 1U);

    BOOST_TEST(!fixture.press(bar, glm::vec2(10.0F, 400.0F)));
    BOOST_TEST(fixture.sent.size() == 1U);
}

/**
 * An unbound button takes its press and sends nothing, rather than sending an event whose
 * context is null.
 **/
BOOST_AUTO_TEST_CASE(toolbar_unbound_button_sends_nothing) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);
    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 0.0F));

    BOOST_TEST(fixture.press(bar, Fixture::centre(*bar->button(2))));
    BOOST_TEST(fixture.sent.empty());
}

/**
 * The cursor leaves the button it is on in its hover state and every other one back to normal.
 **/
BOOST_AUTO_TEST_CASE(toolbar_hover_follows_the_cursor) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);
    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 0.0F));

    BOOST_TEST(bar->motion(Fixture::centre(*bar->button(0))));
    BOOST_TEST((bar->button(0)->state() == v3d::ui::component::Button::STATE_HOVER));
    BOOST_TEST((bar->button(1)->state() == v3d::ui::component::Button::STATE_NORMAL));

    BOOST_TEST(bar->motion(Fixture::centre(*bar->button(1))));
    BOOST_TEST((bar->button(0)->state() == v3d::ui::component::Button::STATE_NORMAL));
    BOOST_TEST((bar->button(1)->state() == v3d::ui::component::Button::STATE_HOVER));

    // off the strip entirely, which leaves nothing hovered
    BOOST_TEST(!bar->motion(glm::vec2(10.0F, 400.0F)));
    BOOST_TEST((bar->button(1)->state() == v3d::ui::component::Button::STATE_NORMAL));
}

/**
 * A pressed button is drawn pressed until the press comes up. It then shows its hover when the
 * cursor is still on it, and goes back to normal when the cursor has left.
 **/
BOOST_AUTO_TEST_CASE(toolbar_press_holds_until_release) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);
    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 0.0F));

    const glm::vec2 on = Fixture::centre(*bar->button(2));
    BOOST_TEST(fixture.press(bar, on));
    BOOST_TEST((bar->button(2)->state() == v3d::ui::component::Button::STATE_PRESS));
    bar->release(on);
    BOOST_TEST((bar->button(2)->state() == v3d::ui::component::Button::STATE_HOVER));

    BOOST_TEST(fixture.press(bar, on));
    bar->release(glm::vec2(10.0F, 400.0F));
    BOOST_TEST((bar->button(2)->state() == v3d::ui::component::Button::STATE_NORMAL));
}

/**
 * A button is found by the command it sends. Whatever handles a command marks the button
 * that names it this way. A button that is not a toggle never shows a mark.
 **/
BOOST_AUTO_TEST_CASE(toolbar_marks_by_command) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);

    boost::shared_ptr<v3d::ui::component::Button> found = bar->find("test::object");
    BOOST_REQUIRE(found);
    BOOST_TEST(found == bar->button(0));
    BOOST_TEST(!found->checked());
    found->checked(true);
    BOOST_TEST(found->checked());

    BOOST_TEST(!bar->find("test::missing"));

    const boost::shared_ptr<v3d::ui::component::Button> plain = bar->button(2);
    plain->checked(true);
    BOOST_TEST(!plain->checked());
}

/**
 * The strips of a container stack, and what they take off the two edges is what insets()
 * reports before anything has been drawn.
 **/
BOOST_AUTO_TEST_CASE(toolbar_insets_match_what_is_drawn) {
    Fixture fixture;
    const v3d::ui::paint::Dressing& style = fixture.renderer.dressing();

    const boost::shared_ptr<v3d::ui::component::menu::Bar> menu =
        boost::make_shared<v3d::ui::component::menu::Bar>();
    const boost::shared_ptr<v3d::ui::component::Toolbar> top =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);
    const boost::shared_ptr<v3d::ui::component::Toolbar> left =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Left);

    v3d::ui::Container container("editor", true);
    container.add(menu);
    container.add(top);
    container.add(left);

    const glm::vec2 insets = fixture.renderer.insets(container);
    const float band = style.barHeight + 1.0F;
    BOOST_TEST(insets.y == band * 2.0F);
    BOOST_TEST(insets.x == (9.0F * characterWidth) + style.padding + 1.0F);

    fixture.renderer.draw(&fixture.canvas, container);

    // the top toolbar is under the menu bar, and the column starts below both of them
    const v3d::ui::Component& row = *top;
    BOOST_TEST(row.position().y == band);
    const v3d::ui::Component& column = *left;
    BOOST_TEST(column.position().x == 0.0F);
    BOOST_TEST(column.position().y == band * 2.0F);
    BOOST_TEST(column.size().x + 1.0F == insets.x);
}

/**
 * Two left strips stand side by side rather than on top of each other, on the first frame as
 * well as the ones after it.
 *
 * The draw and insets() both advance past a column by what the strip will be drawn at, not
 * by the box it was last drawn in, which is nothing before the first draw. Both use one
 * implementation, so the two agree.
 **/
BOOST_AUTO_TEST_CASE(toolbar_two_columns_stand_side_by_side_on_the_first_frame) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> first =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Left);
    const boost::shared_ptr<v3d::ui::component::Toolbar> second =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Left);

    v3d::ui::Container container("editor", true);
    container.add(first);
    container.add(second);

    // what an app is told is left to it, before anything has been drawn
    const float reserved = fixture.renderer.insets(container).x;

    fixture.renderer.draw(&fixture.canvas, container);

    const v3d::ui::Component& left = *first;
    const v3d::ui::Component& right = *second;
    BOOST_TEST(left.position().x == 0.0F);
    BOOST_TEST(right.position().x == left.size().x + 1.0F);
    // and the two together take exactly what the app was told they would
    BOOST_TEST(right.position().x + right.size().x + 1.0F == reserved);
}

/**
 * A strip holds its buttons outside children(), and they inherit from the strip: a disabled
 * one disables every button on it, which then takes no press and sends nothing.
 **/
BOOST_AUTO_TEST_CASE(a_disabled_strip_disables_its_buttons) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);
    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 0.0F));

    BOOST_TEST(v3d::ui::usable(*bar->button(1)));
    bar->enabled(false);
    BOOST_TEST(!v3d::ui::usable(*bar->button(1)));

    fixture.press(bar, Fixture::centre(*bar->button(1)));
    BOOST_TEST(fixture.sent.empty());
}

/**
 * A hidden button takes no room in its strip, is not drawn and takes no press. The buttons
 * after it close up, so a press where it would have been lands on the next one.
 **/
BOOST_AUTO_TEST_CASE(a_hidden_button_takes_no_room_and_no_press) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);
    bar->button(0)->visible(false);
    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 0.0F));

    BOOST_TEST(bar->button(1)->position().x == 0.0F);

    BOOST_TEST(fixture.press(bar, glm::vec2(5.0F, 5.0F)));
    BOOST_REQUIRE_EQUAL(fixture.sent.size(), 1U);
    BOOST_TEST(fixture.sent.front() == "test::translate");
}

/**
 * A left strip starts below every top strip, whichever of the two a document lists first, so
 * the two never overlap.
 **/
BOOST_AUTO_TEST_CASE(a_left_strip_listed_first_still_starts_below_a_top_one) {
    Fixture fixture;
    const boost::shared_ptr<v3d::ui::component::Toolbar> left =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Left);
    const boost::shared_ptr<v3d::ui::component::Toolbar> top =
        fixture.bar(v3d::ui::component::Toolbar::Edge::Top);

    v3d::ui::Container container("editor", true);
    container.add(left);
    container.add(top);
    fixture.renderer.draw(&fixture.canvas, container);

    const v3d::ui::Component& column = *left;
    const v3d::ui::Component& row = *top;
    BOOST_TEST(row.position().y == 0.0F);
    BOOST_TEST(column.position().y == row.size().y + 1.0F);
}

/**
 * A document names a toolbar button. A name that is not a string is ignored rather than
 * failing the load, and the button has no name.
 **/
BOOST_AUTO_TEST_CASE(a_toolbar_button_name_that_is_not_a_string_is_ignored) {
    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    const boost::shared_ptr<v3d::ui::Interface> ui = boost::make_shared<v3d::ui::Interface>(
        boost::make_shared<v3d::event::Router>(dispatcher), dispatcher, boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(ui->load(boost::json::parse(R"({ "themes": [], "containers": [ { "name": "editor", "visible": true,
        "components": [ { "type": "toolbar", "name": "tools", "edge": "top", "buttons": [
            { "label": "Select", "name": "select" }, { "label": "Move", "name": 7 }
        ] } ] } ] })").as_object()));
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        boost::dynamic_pointer_cast<v3d::ui::component::Toolbar>(ui->container("editor")->get("tools"));
    BOOST_REQUIRE(bar);
    BOOST_TEST(bar->button(0)->name() == "select");
    BOOST_TEST(bar->button(1)->name().empty());
}

/**
 * A separator in a document's buttons is a rule before the next button, not a button. In a
 * column the button after it starts half a line further down, and a faint rule is drawn in the
 * gap. A separator at the head of the strip takes no room.
 **/
BOOST_AUTO_TEST_CASE(a_separator_sets_apart_the_buttons_after_it) {
    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    const boost::shared_ptr<v3d::ui::Interface> ui = boost::make_shared<v3d::ui::Interface>(
        boost::make_shared<v3d::event::Router>(dispatcher), dispatcher, boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(ui->load(boost::json::parse(R"({ "themes": [], "containers": [ { "name": "editor", "visible": true,
        "components": [ { "type": "toolbar", "name": "tools", "edge": "left", "buttons": [
            { "type": "separator" }, { "label": "Move" }, { "type": "separator" }, { "label": "Cut" }
        ] } ] } ] })").as_object()));
    const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
        boost::dynamic_pointer_cast<v3d::ui::component::Toolbar>(ui->container("editor")->get("tools"));
    BOOST_REQUIRE(bar);
    BOOST_REQUIRE_EQUAL(bar->count(), 2U);
    BOOST_TEST(bar->separated(0));
    BOOST_TEST(bar->separated(1));

    Fixture fixture;
    const v3d::ui::paint::Dressing& style = fixture.renderer.dressing();
    fixture.renderer.draw(&fixture.canvas, bar, glm::vec2(0.0F, 30.0F));
    BOOST_TEST(bar->button(0)->position().y == 30.0F);
    BOOST_TEST(bar->button(1)->position().y == 30.0F + (style.lineHeight * 1.5F));
    const auto& vertices = fixture.canvas.vertices();
    BOOST_TEST(std::any_of(vertices.begin(), vertices.end(), [&style](const auto& vertex) { return vertex.colour == style.hairline; }));
}

};  // namespace
