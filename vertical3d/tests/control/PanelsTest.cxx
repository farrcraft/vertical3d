/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <vertical3d/src/control/Panel.h>
#include <vertical3d/src/control/Panels.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::control::Panel;
using v3d::editor::control::Panels;

/**
 * A panel that keeps the id of each editor it draws and each it is told to forget.
 **/
class Kept final : public Panel {
 public:
    void draw(const Drawn& drawn) override {
        drawn_.push_back(drawn.editor->id);
    }

    void forget(std::size_t editor) override {
        forgotten_.push_back(editor);
    }

    std::vector<std::size_t> drawn_;
    std::vector<std::size_t> forgotten_;
};

/**
 * Lay out one area holding an editor of each kind named, in tabs.
 **/
void layOut(v3d::editor::view::AreaLayout* layout, const std::vector<std::string>& kinds) {
    boost::json::array editors;
    for (const std::string& kind : kinds) {
        editors.emplace_back(boost::json::object{ { "kind", kind } });
    }
    BOOST_REQUIRE(layout->load(boost::json::object{ { "root", boost::json::object{ { "editors", std::move(editors) } } } }));
}

BOOST_AUTO_TEST_SUITE(panels_test)

/**
 * The kinds start with a viewport, and name each kind once.
 **/
BOOST_AUTO_TEST_CASE(each_kind_is_listed_once) {
    const std::vector<Panels::Kind>& kinds = Panels::kinds();
    BOOST_REQUIRE(!kinds.empty());
    BOOST_CHECK_EQUAL(kinds.front().kind, std::string(v3d::editor::view::AreaViews::KIND));
    for (const Panels::Kind& kind : kinds) {
        BOOST_CHECK_EQUAL(std::ranges::count(kinds, kind.kind, &Panels::Kind::kind), 1);
        BOOST_CHECK(!kind.label.empty());
    }
}

/**
 * A listed kind takes one panel. A kind the table does not list, a viewport, a second panel and
 * no panel at all are refused, and each kind but a viewport is missing until it has one.
 **/
BOOST_AUTO_TEST_CASE(a_kind_takes_one_panel) {
    Panels panels;
    BOOST_CHECK_EQUAL(panels.missing().size(), Panels::kinds().size() - 1);
    const boost::shared_ptr<Kept> kept = boost::make_shared<Kept>();
    BOOST_CHECK(panels.add("outliner", kept));
    BOOST_CHECK(!panels.add("outliner", boost::make_shared<Kept>()));
    BOOST_CHECK(!panels.add("unknown", boost::make_shared<Kept>()));
    BOOST_CHECK(!panels.add(v3d::editor::view::AreaViews::KIND, boost::make_shared<Kept>()));
    BOOST_CHECK(!panels.add("console", nullptr));
    const std::vector<std::string> missing = panels.missing();
    BOOST_CHECK_EQUAL(missing.size(), Panels::kinds().size() - 2);
    BOOST_CHECK(std::ranges::find(missing, "outliner") == missing.end());
    BOOST_CHECK(std::ranges::find(missing, "console") != missing.end());
}

/**
 * An editor is drawn by its kind's panel, and an editor of a kind with none draws nothing.
 **/
BOOST_AUTO_TEST_CASE(an_editor_is_drawn_by_its_kinds_panel) {
    Panels panels;
    const boost::shared_ptr<Kept> outliner = boost::make_shared<Kept>();
    const boost::shared_ptr<Kept> console = boost::make_shared<Kept>();
    BOOST_REQUIRE(panels.add("outliner", outliner));
    BOOST_REQUIRE(panels.add("console", console));
    v3d::editor::view::AreaLayout layout;
    layOut(&layout, { "outliner", "console", "graph" });
    for (const v3d::editor::view::AreaLayout::Editor& editor : layout.areas()[0].editors) {
        panels.draw({ .ui = nullptr, .layout = &layout, .editor = &editor, .region = {} });
    }
    const std::vector<v3d::editor::view::AreaLayout::Editor>& editors = layout.areas()[0].editors;
    BOOST_CHECK(outliner->drawn_ == std::vector<std::size_t>{ editors[0].id });
    BOOST_CHECK(console->drawn_ == std::vector<std::size_t>{ editors[1].id });
}

/**
 * Every panel forgets an editor once the layouts stop holding it, and only then. An editor in a
 * tab that is not chosen is still held.
 **/
BOOST_AUTO_TEST_CASE(a_closed_editor_is_forgotten_once) {
    Panels panels;
    const boost::shared_ptr<Kept> outliner = boost::make_shared<Kept>();
    const boost::shared_ptr<Kept> console = boost::make_shared<Kept>();
    BOOST_REQUIRE(panels.add("outliner", outliner));
    BOOST_REQUIRE(panels.add("console", console));

    panels.hold({ 1, 2, 3 });
    BOOST_CHECK(outliner->forgotten_.empty());
    panels.hold({ 1, 3 });
    BOOST_CHECK(outliner->forgotten_ == std::vector<std::size_t>{ 2 });
    BOOST_CHECK(console->forgotten_ == std::vector<std::size_t>{ 2 });
    panels.hold({ 1, 3 });
    BOOST_CHECK_EQUAL(outliner->forgotten_.size(), 1U);
    panels.hold({});
    BOOST_CHECK(outliner->forgotten_ == (std::vector<std::size_t>{ 2, 1, 3 }));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
