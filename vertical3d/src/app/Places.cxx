/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Places.h"

#include <api/event/Event.h>
#include <api/type/Failure.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cstddef>
#include <expected>
#include <optional>
#include <string_view>
#include <variant>
#include <vector>

#include <boost/json.hpp>
#include <boost/optional/optional.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 **/
boost::shared_ptr<view::ViewPort> Places::activeView() const {
    return pointer ? pointer->activeView() : nullptr;
}

/**
 **/
std::optional<Places::Placed> Places::placeOf(const v3d::event::Event& event) const {
    if (!layout) {
        return std::nullopt;
    }
    const boost::optional<v3d::event::EventData> data = event.data();
    if (data && std::holds_alternative<int>(*data)) {
        const std::size_t id = static_cast<std::size_t>(std::get<int>(*data));
        for (const Areas& other : others) {
            const std::size_t found = other.layout->find(id);
            if (found < other.layout->areas().size()) {
                return Placed{ .layout = other.layout, .views = other.views, .area = found };
            }
        }
        return Placed{ .layout = layout, .views = views, .area = layout->find(id) };
    }
    if (keyed) {
        if (const std::optional<Placed> there = keyed()) {
            return *there;
        }
    }
    return Placed{ .layout = layout, .views = views, .area = pointer ? pointer->activeArea() : layout->areas().size() };
}

/**
 **/
std::optional<Places::Placed> Places::editorOf(std::size_t editor) const {
    if (!layout) {
        return std::nullopt;
    }
    const auto in = [editor](const Areas& held) -> std::optional<Placed> {
        for (std::size_t area = 0; area < held.layout->areas().size(); area++) {
            const std::vector<view::AreaLayout::Editor>& editors = held.layout->areas()[area].editors;
            if (std::ranges::find(editors, editor, &view::AreaLayout::Editor::id) != editors.end()) {
                return Placed{ .layout = held.layout, .views = held.views, .area = area };
            }
        }
        return std::nullopt;
    };
    if (const std::optional<Placed> found = in({ .layout = layout, .views = views })) {
        return found;
    }
    for (const Areas& other : others) {
        if (const std::optional<Placed> found = in(other)) {
            return found;
        }
    }
    return std::nullopt;
}

/**
 **/
bool Places::show(std::string_view kind, bool windowed) const {
    if (!layout) {
        return false;
    }
    const std::vector<view::AreaLayout::Area>& areas = layout->areas();
    for (std::size_t area = 0; area < areas.size(); area++) {
        const std::vector<view::AreaLayout::Editor>& editors = areas[area].editors;
        const auto found = std::ranges::find(editors, kind, &view::AreaLayout::Editor::kind);
        if (found != editors.end()) {
            layout->choose(area, static_cast<std::size_t>(found - editors.begin()));
            areasChanged();
            return true;
        }
    }
    if (windowed && window) {
        const std::expected<void, v3d::type::Failure> opened = window(kind);
        if (opened) {
            return true;
        }
        logger->get()->warn("The {} opens as a tab, since no window could be opened for it: {}", kind, opened.error().describe());
    }
    const std::size_t active = pointer ? pointer->activeArea() : 0;
    if (layout->add(active, boost::json::object{ { "kind", kind } })) {
        areasChanged();
    }
    return true;
}

};  // namespace v3d::editor::app
