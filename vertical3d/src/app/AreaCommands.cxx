/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "AreaCommands.h"

#include <api/event/Commands.h>
#include <api/event/Event.h>
#include <api/event/State.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/control/Panels.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <boost/optional/optional.hpp>

namespace v3d::editor::app {

namespace {

/**
 * @return the area a command acts on, or nothing when the editor has no areas or the command
 *         names no area its layout holds
 **/
std::optional<Places::Placed> held(const Places& places, const v3d::event::Event& event) {
    std::optional<Places::Placed> at = places.placeOf(event);
    if (at && at->area >= at->layout->areas().size()) {
        return std::nullopt;
    }
    return at;
}

};  // namespace

/**
 **/
AreaCommands::AreaCommands(const Places& places) :
    places_(places) {
}

/**
 **/
void AreaCommands::registerCommands(CommandTable* table) const {
    registerEdges(table);
    registerTabs(table);
    change(table, "area::maximise", [this](const v3d::event::Event& event) {
        if (event.state() != v3d::event::State::Released) {
            if (const std::optional<Places::Placed> at = places_.placeOf(event)) {
                at->layout->maximise(at->area);
            }
        }
    });
}

/**
 **/
void AreaCommands::change(CommandTable* table, const std::string& name, const v3d::event::Commands::Handler& handler) const {
    table->add(name, [this, handler](const v3d::event::Event& event) {
        handler(event);
        places_.areasChanged();
    });
}

/**
 **/
void AreaCommands::registerEdges(CommandTable* table) const {
    const std::pair<const char*, view::AreaLayout::Edge> edges[] = {
        { "left", view::AreaLayout::Edge::Left }, { "right", view::AreaLayout::Edge::Right },
        { "top", view::AreaLayout::Edge::Top }, { "bottom", view::AreaLayout::Edge::Bottom },
    };
    for (const auto& [word, edge] : edges) {
        change(table, std::string("area::split::") + word, [this, edge](const v3d::event::Event& event) {
            const std::optional<Places::Placed> at = places_.placeOf(event);
            if (!at) {
                return;
            }
            at->layout->split(at->area, edge);
        });
        change(table, std::string("area::join::") + word, [this, edge](const v3d::event::Event& event) {
            const std::optional<Places::Placed> at = places_.placeOf(event);
            if (!at) {
                return;
            }
            at->layout->join(at->area, at->layout->neighbour(at->area, edge));
        });
        change(table, std::string("area::swap::") + word, [this, edge](const v3d::event::Event& event) {
            const std::optional<Places::Placed> at = places_.placeOf(event);
            if (!at) {
                return;
            }
            at->layout->swap(at->area, at->layout->neighbour(at->area, edge));
        });
    }
}

/**
 **/
void AreaCommands::registerTabs(CommandTable* table) const {
    const Places& places = places_;
    change(table, "area::tab::new", [&places](const v3d::event::Event& event) {
        const std::optional<Places::Placed> at = held(places, event);
        if (!at) {
            return;
        }
        // a new tab shows the camera the area shows, or the perspective view
        const std::string camera = view::AreaViews::State::of(at->layout->areas()[at->area].editor().state).camera;
        at->layout->add(at->area, view::AreaViews::State::made(camera.empty() ? view::ViewPort::FREE_VIEW : camera));
    });
    for (const control::Panels::Kind& kind : control::Panels::kinds()) {
        const std::string named = kind.kind;
        // the + on a tabbed area's strip adds a tab of each kind. A viewport starts from the
        // perspective view
        change(table, "area::tab::add::" + named, [&places, named](const v3d::event::Event& event) {
            const std::optional<Places::Placed> at = held(places, event);
            if (!at) {
                return;
            }
            at->layout->add(at->area, named == view::AreaViews::KIND ? view::AreaViews::State::made() : boost::json::object{ { "kind", named } });
        });
        change(table, "area::editor::" + named, [&places, named](const v3d::event::Event& event) {
            const std::optional<Places::Placed> at = held(places, event);
            if (!at || at->layout->areas()[at->area].editor().kind == named) {
                return;
            }
            // a viewport made this way starts from the perspective view
            at->layout->replace(at->area, named == view::AreaViews::KIND ? view::AreaViews::State::made() : boost::json::object{ { "kind", named } });
        });
    }
    change(table, "area::tab::close", [&places](const v3d::event::Event& event) {
        if (const std::optional<Places::Placed> at = held(places, event)) {
            at->layout->close(at->area, at->layout->areas()[at->area].chosen);
        }
    });
    change(table, "area::tab::choose", [&places](const v3d::event::Event& event) {
        const boost::optional<v3d::event::EventData> data = event.data();
        if (!data || !std::holds_alternative<int>(*data)) {
            return;
        }
        const std::size_t editor = static_cast<std::size_t>(std::get<int>(*data));
        const std::optional<Places::Placed> at = places.editorOf(editor);
        if (!at) {
            return;
        }
        const std::vector<view::AreaLayout::Editor>& editors = at->layout->areas()[at->area].editors;
        const auto found = std::ranges::find(editors, editor, &view::AreaLayout::Editor::id);
        at->layout->choose(at->area, static_cast<std::size_t>(found - editors.begin()));
    });
}

};  // namespace v3d::editor::app
