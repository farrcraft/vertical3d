/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Router.h>
#include <api/log/Logger.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/type/geometry/Bound2D.h>
#include <api/ui/Container.h>
#include <api/ui/Interface.h>
#include <api/ui/Length.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/Label.h>
#include <api/ui/component/Panel.h>
#include <api/ui/component/TabBar.h>
#include <api/ui/component/TabPage.h>
#include <api/ui/paint/ComponentRenderer.h>
#include <api/ui/paint/Text.h>
#include <api/ui/tests/support/Typeset.h>

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include <boost/test/unit_test.hpp>

#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>

namespace {

const float characterWidth = 10.0F;

/**
 * A line the ui drew.
 **/
using Written = v3d::ui::typeset::Written;

v3d::ui::paint::ComponentRenderer build(std::vector<Written>* written) {
    return v3d::ui::paint::ComponentRenderer(v3d::ui::typeset::body(written));
}

/**
 * Whether anything on a canvas was drawn in a colour.
 **/
bool drawnIn(const v3d::render::realtime::canvas::Canvas& canvas, const glm::vec4& colour) {
    const auto& vertices = canvas.vertices();
    return std::any_of(vertices.begin(), vertices.end(), [&colour](const auto& vertex) { return vertex.colour == colour; });
}

/**
 * A page with one label in it, so that a test can tell whether the page was laid out.
 **/
boost::shared_ptr<v3d::ui::component::TabPage> page(const std::string& label, const std::string& holds) {
    boost::shared_ptr<v3d::ui::component::TabPage> component =
        boost::make_shared<v3d::ui::component::TabPage>();
    component->name(label);
    component->label(label);

    const boost::shared_ptr<v3d::ui::component::Label> text = boost::make_shared<v3d::ui::component::Label>();
    text->name(holds);
    text->text(holds);
    component->add(text);
    return component;
}

/**
 * A bar of two pages in a box, laid out by a draw.
 **/
boost::shared_ptr<v3d::ui::component::TabBar> bar() {
    boost::shared_ptr<v3d::ui::component::TabBar> component =
        boost::make_shared<v3d::ui::component::TabBar>();
    component->name("panels");
    component->layout().width = v3d::ui::Length(200.0F, v3d::ui::Length::Unit::Pixels);
    component->layout().height = v3d::ui::Length(150.0F, v3d::ui::Length::Unit::Pixels);
    component->add(page("Turn", "turn 3"));
    component->add(page("Entities", "42 entities"));
    return component;
}

BOOST_AUTO_TEST_SUITE(tab_bar_test)

/**
 * Only the chosen page is drawn, so what the other holds is neither written nor laid out and
 * nothing in it can be picked.
 **/
BOOST_AUTO_TEST_CASE(only_the_chosen_page_is_drawn) {
    std::vector<Written> written;
    const v3d::ui::paint::ComponentRenderer renderer = build(&written);
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(400, 300));

    const boost::shared_ptr<v3d::ui::component::TabBar> panels = bar();
    v3d::ui::Container container("hud", true);
    container.add(panels);
    renderer.draw(&canvas, container);

    // both tabs, and the contents of the first page alone
    BOOST_REQUIRE_EQUAL(written.size(), 3U);
    BOOST_CHECK_EQUAL(written[0].text, "Turn");
    BOOST_CHECK_EQUAL(written[1].text, "Entities");
    BOOST_CHECK_EQUAL(written[2].text, "turn 3");

    written.clear();
    panels->selected(1);
    renderer.draw(&canvas, container);

    BOOST_REQUIRE_EQUAL(written.size(), 3U);
    BOOST_CHECK_EQUAL(written[2].text, "42 entities");
}

/**
 * The page is laid out in what the strip left, so what it holds starts under the tabs rather
 * than behind them.
 **/
BOOST_AUTO_TEST_CASE(the_page_is_laid_out_under_the_strip) {
    v3d::ui::paint::ComponentRenderer renderer = build(nullptr);
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(400, 300));

    const boost::shared_ptr<v3d::ui::component::TabBar> panels = bar();
    panels->layout().x = v3d::ui::Length(30.0F, v3d::ui::Length::Unit::Pixels);
    panels->layout().y = v3d::ui::Length(40.0F, v3d::ui::Length::Unit::Pixels);
    v3d::ui::Container container("hud", true);
    container.add(panels);
    renderer.draw(&canvas, container);

    const boost::shared_ptr<v3d::ui::component::TabPage> up = panels->page();
    BOOST_REQUIRE(up);
    BOOST_CHECK(up->position().y > panels->position().y + renderer.dressing().barHeight);
    BOOST_CHECK_CLOSE(up->position().x, panels->position().x, 0.001F);
    BOOST_CHECK_CLOSE(up->size().x, 200.0F, 0.001F);

    // and the page that is not up was never placed
    const std::vector<boost::shared_ptr<v3d::ui::component::TabPage>> pages = panels->pages();
    BOOST_REQUIRE_EQUAL(pages.size(), 2U);
    BOOST_CHECK_CLOSE(pages[1]->size().x, 0.0F, 0.001F);
}

/**
 * A tab is as wide as its label, and which one a point is on is found against where the
 * draw put them. A bar that has never been drawn returns no tab.
 **/
BOOST_AUTO_TEST_CASE(a_point_names_the_tab_under_it) {
    v3d::ui::paint::ComponentRenderer renderer = build(nullptr);
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(400, 300));

    const boost::shared_ptr<v3d::ui::component::TabBar> panels = bar();
    BOOST_CHECK_EQUAL(panels->at(glm::vec2(10.0F, 10.0F)), v3d::ui::component::TabBar::none);

    v3d::ui::Container container("hud", true);
    container.add(panels);
    renderer.draw(&canvas, container);

    BOOST_REQUIRE_EQUAL(panels->tabs().size(), 2U);
    const v3d::type::geometry::Bound2D& first = panels->tabs()[0];
    const v3d::type::geometry::Bound2D& second = panels->tabs()[1];
    BOOST_CHECK_CLOSE(first.size().x, (4.0F * characterWidth) + renderer.dressing().padding, 0.001F);
    BOOST_CHECK(second.position().x > first.position().x + first.size().x - 1.0F);

    BOOST_CHECK_EQUAL(panels->at(first.position() + first.size() * 0.5F), 0);
    BOOST_CHECK_EQUAL(panels->at(second.position() + second.size() * 0.5F), 1);
    // past the last tab, on the empty part of the strip
    BOOST_CHECK_EQUAL(panels->at(glm::vec2(panels->position().x + 190.0F, panels->position().y + 2.0F)),
        v3d::ui::component::TabBar::none);
}

/**
 * Choosing a tab that is not there chooses none, and a bar holding no pages draws its strip
 * and nothing under it.
 **/
BOOST_AUTO_TEST_CASE(a_bar_with_no_pages_shows_nothing) {
    const v3d::ui::paint::ComponentRenderer renderer = build(nullptr);
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(400, 300));

    const boost::shared_ptr<v3d::ui::component::TabBar> panels =
        boost::make_shared<v3d::ui::component::TabBar>();
    panels->layout().width = v3d::ui::Length(200.0F, v3d::ui::Length::Unit::Pixels);
    panels->layout().height = v3d::ui::Length(150.0F, v3d::ui::Length::Unit::Pixels);
    panels->selected(0);

    BOOST_CHECK_EQUAL(panels->selected(), v3d::ui::component::TabBar::none);
    BOOST_CHECK(!panels->page());

    v3d::ui::Container container("hud", true);
    container.add(panels);
    renderer.draw(&canvas, container);
    // the rule under an empty strip, and nothing else
    BOOST_CHECK(!canvas.empty());
    BOOST_CHECK(panels->tabs().empty());

    const boost::shared_ptr<v3d::ui::component::TabBar> two = bar();
    two->selected(7);
    BOOST_CHECK_EQUAL(two->selected(), v3d::ui::component::TabBar::none);
}

/**
 * The loader builds the strip out of the pages the children array named, and reads which of
 * them is up after they are there.
 **/
BOOST_AUTO_TEST_CASE(the_loader_reads_a_strip_of_pages) {
    const std::string document = R"({
  "themes": [ { "name": "default" } ],
  "containers": [
    {
      "name": "hud",
      "visible": true,
      "components": [
        {
          "name": "panels", "type": "tabs", "selected": 1,
          "children": [
            { "name": "turn", "type": "tab", "label": "Turn",
              "children": [ { "name": "count", "type": "label", "label": "turn 3" } ] },
            { "name": "entities", "type": "tab", "label": "Entities" }
          ]
        }
      ]
    }
  ]
})";

    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    const boost::shared_ptr<v3d::ui::Interface> ui = boost::make_shared<v3d::ui::Interface>(
        boost::make_shared<v3d::event::Router>(dispatcher), dispatcher,
        boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(ui->load(boost::json::parse(document).as_object()));

    const boost::shared_ptr<v3d::ui::component::TabBar> panels =
        boost::dynamic_pointer_cast<v3d::ui::component::TabBar>(ui->container("hud")->get("panels"));
    BOOST_REQUIRE(panels);
    BOOST_REQUIRE_EQUAL(panels->pages().size(), 2U);
    BOOST_CHECK_EQUAL(panels->selected(), 1);
    BOOST_CHECK_EQUAL(std::string(panels->page()->label()), "Entities");
    // and a page keeps what it holds, whether or not it is the one that is up
    BOOST_CHECK(ui->container("hud")->get("count"));
}

/**
 * A strip marks its chosen tab as the place shown: a line in the mark's colour under it and
 * its label semibold. It is not filled with the highlight a checked toggle is.
 **/
BOOST_AUTO_TEST_CASE(a_strip_marks_its_chosen_tab_with_a_line) {
    std::vector<Written> written;
    const v3d::ui::paint::ComponentRenderer renderer = build(&written);
    v3d::render::realtime::canvas::Canvas canvas;
    canvas.resize(glm::uvec2(400, 300));

    v3d::ui::Container container("hud", true);
    container.add(bar());
    renderer.draw(&canvas, container);

    BOOST_REQUIRE_GE(written.size(), 2U);
    BOOST_CHECK(written[0].weight == v3d::ui::paint::Weight::SemiBold);
    BOOST_CHECK(written[1].weight == v3d::ui::paint::Weight::Regular);
    BOOST_CHECK(drawnIn(canvas, renderer.dressing().mark));
    BOOST_CHECK(!drawnIn(canvas, renderer.dressing().highlight));
}

/**
 * A toggle given a tab's look is drawn as one when checked: a strip's with the line under it,
 * a choice raised to the chosen colour, either semibold. Neither is filled with the highlight
 * a plain checked toggle is.
 **/
BOOST_AUTO_TEST_CASE(a_toggle_drawn_as_a_tab_is_marked_and_not_filled) {
    using Tab = v3d::ui::component::Button::Tab;
    for (const Tab look : {Tab::Strip, Tab::Choice}) {
        std::vector<Written> written;
        const v3d::ui::paint::ComponentRenderer renderer = build(&written);
        v3d::render::realtime::canvas::Canvas canvas;
        canvas.resize(glm::uvec2(400, 300));

        const boost::shared_ptr<v3d::ui::component::Button> button = boost::make_shared<v3d::ui::component::Button>();
        button->name("modelling");
        button->label("Modelling");
        button->toggle(true);
        button->tab(look);
        button->checked(true);
        v3d::ui::Container container("hud", true);
        container.add(button);
        renderer.draw(&canvas, container);

        BOOST_REQUIRE_EQUAL(written.size(), 1U);
        BOOST_CHECK(written[0].weight == v3d::ui::paint::Weight::SemiBold);
        BOOST_CHECK(!drawnIn(canvas, renderer.dressing().highlight));
        BOOST_CHECK(drawnIn(canvas, look == Tab::Strip ? renderer.dressing().mark : renderer.dressing().chosen));
    }
}

/**
 * A button reads its tab look by name. One that names none, or names a word outside the set,
 * is a plain toggle.
 **/
BOOST_AUTO_TEST_CASE(the_loader_reads_a_buttons_tab_look) {
    const std::string document = R"({
  "themes": [ { "name": "default" } ],
  "containers": [
    {
      "name": "hud",
      "visible": true,
      "components": [
        { "name": "strip", "type": "button", "label": "Timeline", "toggle": true, "tab": "strip" },
        { "name": "choice", "type": "button", "label": "Modelling", "toggle": true, "tab": "choice" },
        { "name": "plain", "type": "button", "label": "Snap", "toggle": true },
        { "name": "odd", "type": "button", "label": "Odd", "toggle": true, "tab": "sideways" }
      ]
    }
  ]
})";

    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    const boost::shared_ptr<v3d::ui::Interface> ui = boost::make_shared<v3d::ui::Interface>(
        boost::make_shared<v3d::event::Router>(dispatcher), dispatcher,
        boost::make_shared<v3d::log::Logger>());
    BOOST_REQUIRE(ui->load(boost::json::parse(document).as_object()));

    using Tab = v3d::ui::component::Button::Tab;
    const auto look = [&ui](const char* name) {
        const boost::shared_ptr<v3d::ui::component::Button> button =
            boost::dynamic_pointer_cast<v3d::ui::component::Button>(ui->container("hud")->get(name));
        BOOST_REQUIRE(button);
        return button->tab();
    };
    BOOST_CHECK(look("strip") == Tab::Strip);
    BOOST_CHECK(look("choice") == Tab::Choice);
    BOOST_CHECK(look("plain") == Tab::None);
    BOOST_CHECK(look("odd") == Tab::None);
}

/**
 * A panel that is a recess is filled with the tab colour and draws no outline, so the tabs
 * raised out of it read as one set. A plain panel keeps its outline.
 **/
BOOST_AUTO_TEST_CASE(a_recess_is_filled_with_the_tab_colour_and_has_no_outline) {
    for (const bool recess : {true, false}) {
        std::vector<Written> written;
        const v3d::ui::paint::ComponentRenderer renderer = build(&written);
        v3d::render::realtime::canvas::Canvas canvas;
        canvas.resize(glm::uvec2(400, 300));

        const boost::shared_ptr<v3d::ui::component::Panel> panel = boost::make_shared<v3d::ui::component::Panel>();
        panel->name("plate");
        panel->recess(recess);
        panel->layout().width = v3d::ui::Length(120.0F, v3d::ui::Length::Unit::Pixels);
        panel->layout().height = v3d::ui::Length(24.0F, v3d::ui::Length::Unit::Pixels);
        v3d::ui::Container container("hud", true);
        container.add(panel);
        renderer.draw(&canvas, container);

        BOOST_CHECK_EQUAL(drawnIn(canvas, renderer.dressing().tab), recess);
        BOOST_CHECK_EQUAL(drawnIn(canvas, renderer.dressing().border), !recess);
    }
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
