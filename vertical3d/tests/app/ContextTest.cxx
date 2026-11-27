/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/app/Context.h>
#include <vertical3d/src/view/AreaLayout.h>

#include <cstddef>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json/parse.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <boost/test/unit_test.hpp>

namespace {

using v3d::editor::view::AreaLayout;

/**
 * A context over two areas side by side: a viewport, and an area holding an outliner and a
 * properties editor as tabs, the outliner shown. It counts the changes to the areas, and opens a
 * window only when one is allowed, keeping each kind it was asked to show.
 **/
struct Shown {
    Shown() :
        layout(boost::make_shared<AreaLayout>(boost::make_shared<v3d::log::Logger>())) {
        BOOST_REQUIRE(layout->load(boost::json::parse(R"({"root": {"split": "horizontal", "children": [)"
            R"({"editors": [{"kind": "viewport", "camera": "Front"}]},)"
            R"({"editors": [{"kind": "outliner"}, {"kind": "properties"}]}]}})").as_object()));
        context.layout = layout;
        context.areasChanged = [this]() { changes++; };
        context.logger = boost::make_shared<v3d::log::Logger>();
        context.window = [this](std::string_view kind) -> std::expected<void, v3d::type::Failure> {
            asked.emplace_back(kind);
            if (!windows) {
                return v3d::type::fail("no window can be opened");
            }
            return {};
        };
    }

    /**
     * @return the kinds of an area's editors, in its tabs' order
     **/
    std::vector<std::string> kinds(std::size_t area) const {
        std::vector<std::string> made;
        for (const AreaLayout::Editor& editor : layout->areas()[area].editors) {
            made.push_back(editor.kind);
        }
        return made;
    }

    boost::shared_ptr<AreaLayout> layout;
    v3d::editor::app::Context context;
    // what the context's callbacks record, which a case reads from a fixture it never changes
    mutable std::vector<std::string> asked;
    bool windows = true;
    mutable int changes = 0;
};

/**
 * @return an area command carrying an area's id, as a header's items do
 **/
v3d::event::Event carrying(int area) {
    v3d::event::Event made("area::maximise");
    made.data(area);
    return made;
}

BOOST_AUTO_TEST_SUITE(context_test)

/**
 * An editor an area holds is chosen there, and no window is opened for it.
 **/
BOOST_AUTO_TEST_CASE(an_editor_an_area_holds_is_chosen) {
    const Shown shown;
    shown.context.show("properties", true);
    BOOST_CHECK_EQUAL(shown.layout->areas()[1].chosen, 1U);
    BOOST_CHECK(shown.asked.empty());
    BOOST_CHECK_EQUAL(shown.changes, 1);
}

/**
 * An editor no area holds, asked for in a window, is shown in one, and no area changes.
 **/
BOOST_AUTO_TEST_CASE(an_editor_no_area_holds_opens_a_window) {
    const Shown shown;
    shown.context.show("render-view", true);
    BOOST_CHECK(shown.asked == std::vector<std::string>({ "render-view" }));
    BOOST_CHECK(shown.kinds(0) == std::vector<std::string>({ "viewport" }));
    BOOST_CHECK_EQUAL(shown.changes, 0);
}

/**
 * When no window can be opened, the editor is added as a tab of the active area instead.
 **/
BOOST_AUTO_TEST_CASE(an_editor_with_no_window_becomes_a_tab) {
    Shown shown;
    shown.windows = false;
    shown.context.show("render-view", true);
    BOOST_CHECK(shown.kinds(0) == std::vector<std::string>({ "viewport", "render-view" }));
    BOOST_CHECK_EQUAL(shown.changes, 1);
}

/**
 * An editor not asked for in a window is added as a tab, and no window is asked for.
 **/
BOOST_AUTO_TEST_CASE(an_editor_not_windowed_becomes_a_tab) {
    const Shown shown;
    shown.context.show("render-settings");
    BOOST_CHECK(shown.asked.empty());
    BOOST_CHECK(shown.kinds(0) == std::vector<std::string>({ "viewport", "render-settings" }));
}

/**
 * A command carrying an area's id acts on the layout that holds it, which may be another
 * window's, and one carrying none acts on the editor's own window.
 **/
BOOST_AUTO_TEST_CASE(a_command_finds_its_areas_window) {
    Shown shown;
    const boost::shared_ptr<AreaLayout> other = boost::make_shared<AreaLayout>(boost::make_shared<v3d::log::Logger>(), 5000);
    BOOST_REQUIRE(other->load(boost::json::parse(R"({"root": {"editors": [{"kind": "render-view"}]}})").as_object()));
    shown.context.others.push_back({ .layout = other, .views = nullptr });

    const v3d::editor::app::Context::Placed there = shown.context.placeOf(carrying(5000));
    BOOST_CHECK(there.layout == other);
    BOOST_CHECK_EQUAL(there.area, 0U);

    const std::size_t first = shown.layout->areas()[1].id;
    const v3d::editor::app::Context::Placed here = shown.context.placeOf(carrying(static_cast<int>(first)));
    BOOST_CHECK(here.layout == shown.layout);
    BOOST_CHECK_EQUAL(here.area, 1U);

    BOOST_CHECK(shown.context.placeOf(v3d::event::Event("area::maximise")).layout == shown.layout);
}

/**
 * A command carrying no area, as a key's does, acts on the active area of the window the
 * keyboard is in, and on the editor's own window while the keyboard is there.
 **/
BOOST_AUTO_TEST_CASE(a_key_acts_in_the_window_it_was_typed_in) {
    Shown shown;
    const boost::shared_ptr<AreaLayout> other = boost::make_shared<AreaLayout>(boost::make_shared<v3d::log::Logger>(), 5000);
    BOOST_REQUIRE(other->load(boost::json::parse(R"({"root": {"editors": [{"kind": "render-view"}]}})").as_object()));
    bool there = true;
    shown.context.keyed = [&]() -> std::optional<v3d::editor::app::Context::Placed> {
        if (!there) {
            return std::nullopt;
        }
        return v3d::editor::app::Context::Placed{ .layout = other, .views = nullptr, .area = 0 };
    };
    BOOST_CHECK(shown.context.placeOf(v3d::event::Event("area::maximise")).layout == other);
    there = false;
    BOOST_CHECK(shown.context.placeOf(v3d::event::Event("area::maximise")).layout == shown.layout);
}

/**
 * An editor is found by its id in whichever window's layout holds it.
 **/
BOOST_AUTO_TEST_CASE(an_editor_is_found_in_its_window) {
    Shown shown;
    const boost::shared_ptr<AreaLayout> other = boost::make_shared<AreaLayout>(boost::make_shared<v3d::log::Logger>(), 5000);
    BOOST_REQUIRE(other->load(boost::json::parse(R"({"root": {"editors": [{"kind": "render-view"}]}})").as_object()));
    shown.context.others.push_back({ .layout = other, .views = nullptr });

    const std::optional<v3d::editor::app::Context::Placed> found = shown.context.editorOf(5000);
    BOOST_CHECK(found && found->layout == other);
    BOOST_CHECK(!shown.context.editorOf(4999));
}

BOOST_AUTO_TEST_SUITE_END()

};  // namespace
