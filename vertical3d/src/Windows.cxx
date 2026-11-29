/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Windows.h"

#include <api/asset/Json.h>
#include <api/engine/Engine.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/ui/Component.h>
#include <api/ui/Interface.h>
#include <api/ui/input/Cursor.h>
#include <api/ui/shell/Keyboard.h>
#include <api/ui/shell/Screen.h>
#include <api/window/Window.h>
#include <vertical3d/src/app/Context.h>
#include <vertical3d/src/control/chrome/Area.h>
#include <vertical3d/src/control/chrome/Pointer.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>
#include <vertical3d/src/view/ViewPort.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Renderer.h"

#include <boost/json.hpp>
#include <boost/make_shared.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor {

/**
 **/
void Windows::start(const Parts& parts) {
    parts_ = parts;
    reopen(std::exchange(pending_, boost::json::array()));
}

/**
 **/
std::expected<void, v3d::type::Failure> Windows::show(std::string_view kind) {
    for (const Opened& opened : opened_) {
        const std::vector<view::AreaLayout::Area>& areas = opened.layout->areas();
        for (std::size_t area = 0; area < areas.size(); area++) {
            const auto found = std::ranges::find(areas[area].editors, kind, &view::AreaLayout::Editor::kind);
            if (found != areas[area].editors.end()) {
                opened.layout->choose(area, static_cast<std::size_t>(found - areas[area].editors.begin()));
                return {};
            }
        }
    }
    const boost::json::object layout{ { "root", boost::json::object{ { "editors", boost::json::array{ boost::json::object{ { "kind", kind } } } } } } };
    return open(layout, glm::ivec2(WIDTH, HEIGHT));
}

/**
 **/
std::expected<void, v3d::type::Failure> Windows::open(const boost::json::object& layout, const glm::ivec2& size) {
    if (!parts_) {
        return v3d::type::fail("a window cannot be opened before the editor has a ui");
    }
    const Parts& parts = *parts_;
    v3d::engine::Engine* engine = parts.engine;
    Opened opened;
    opened.layout = boost::make_shared<view::AreaLayout>(next_);
    if (const std::expected<void, v3d::type::Failure> read = opened.layout->load(layout); !read) {
        return v3d::type::fail("a window's layout cannot be read: " + read.error().reason);
    }
    std::expected<boost::shared_ptr<v3d::window::Window>, v3d::type::Failure> added = engine->addWindow(size);
    if (!added) {
        return std::unexpected(added.error());
    }
    opened.window = std::move(*added);
    next_ += IDS;
    opened.layout->metrics(parts.main->metrics());
    opened.views = boost::make_shared<view::AreaViews>(opened.layout, parts.make);
    if (std::expected<void, v3d::type::Failure> made = opened.views->sync(); !made) {
        engine->removeWindow(opened.window);
        return made;
    }
    const boost::shared_ptr<Renderer> renderer = parts.renderer;
    opened.ui = boost::make_shared<v3d::ui::Interface>(engine->events(), engine->dispatcher(), engine->logger());
    opened.ui->shareThemes(*parts.themes);
    opened.chrome = boost::make_shared<control::chrome::Area>(opened.ui, std::string(),
        [renderer](const boost::shared_ptr<v3d::ui::Component>& component) { renderer->resolve(component); });
    const boost::shared_ptr<v3d::ui::input::Cursor> cursor = boost::make_shared<v3d::ui::input::Cursor>(opened.ui, engine->dispatcher(), renderer->type());
    // the show flags a check item draws are the active view's, in whichever window it is
    const std::function<void()> changed = parts.changed;
    opened.pointer = boost::make_shared<control::chrome::Pointer>(cursor, opened.views, parts.tools, [changed](const boost::shared_ptr<view::ViewPort>&) {
        if (changed) {
            changed();
        }
    });
    const boost::shared_ptr<control::chrome::Area> chrome = opened.chrome;
    opened.pointer->tabs([chrome](const glm::vec2& point) { return chrome->tabAt(point); });
    const boost::shared_ptr<view::AreaViews> views = opened.views;
    const std::function<bool(const view::AreaViews&, const glm::vec2&)> gizmo = parts.gizmo;
    opened.pointer->controls([views, gizmo](const glm::vec2& point) { return gizmo && gizmo(*views, point); });
    if (std::expected<void, v3d::type::Failure> shown = renderer->open(opened.window, { .ui = opened.ui, .views = opened.views, .pointer = opened.pointer });
        !shown) {
        engine->removeWindow(opened.window);
        return std::unexpected(shown.error());
    }
    opened.window->caption("Vertical|3D");
    opened.keys = boost::make_shared<v3d::ui::shell::Keyboard>(opened.ui, engine->dispatcher(), opened.window);
    if (v3d::ui::shell::Screen* screen = renderer->screen(opened.window)) {
        opened.keys->immediate(screen->immediate());
    }
    opened.pointer->resize(glm::vec4(0.0F, 0.0F, static_cast<float>(size.x), static_cast<float>(size.y)));
    if (parts.areas != nullptr) {
        parts.areas->push_back({ .layout = opened.layout, .views = opened.views });
    }
    opened_.push_back(opened);
    return {};
}

/**
 **/
boost::json::array Windows::kept() const {
    boost::json::array kept;
    for (const Opened& opened : opened_) {
        kept.emplace_back(boost::json::object{ { "width", opened.window->width() }, { "height", opened.window->height() },
            { "layout", opened.layout->save() } });
    }
    return kept;
}

/**
 **/
void Windows::reopen(const boost::json::array& windows) {
    if (!parts_) {
        pending_ = windows;
        return;
    }
    pending_.clear();
    const boost::shared_ptr<v3d::log::Logger> logger = parts_->engine->logger();
    while (!opened_.empty()) {
        close(opened_.back().window->id());
    }
    for (const boost::json::value& entry : windows) {
        const boost::json::object* window = entry.if_object();
        const boost::json::object* layout = window != nullptr ? v3d::asset::readObject(*window, "layout") : nullptr;
        const std::optional<int> width = window != nullptr ? v3d::asset::readInt(*window, "width") : std::nullopt;
        const std::optional<int> height = window != nullptr ? v3d::asset::readInt(*window, "height") : std::nullopt;
        // a window too small to hold an area, or larger than any display, opens at its first size
        const auto side = [](const std::optional<int>& kept, int first) {
            return kept && *kept >= LEAST && *kept <= MOST ? *kept : first;
        };
        if (layout == nullptr) {
            logger->get()->warn("A workspace's window has no layout, so it is not opened again");
            continue;
        }
        // the workspace is shown without the window, so nothing waits on the reason but the log
        if (const std::expected<void, v3d::type::Failure> opened = open(*layout, glm::ivec2(side(width, WIDTH), side(height, HEIGHT))); !opened) {
            logger->get()->warn("A workspace's window could not be opened again: {}", opened.error().describe());
        }
    }
}

/**
 **/
void Windows::close(std::uint32_t window) {
    const auto found = std::ranges::find_if(opened_, [window](const Opened& each) { return each.window->id() == window; });
    if (found == opened_.end() || !parts_) {
        return;
    }
    // the keyboard lets go of the screen's layer before the screen goes
    found->keys.reset();
    const Opened closed = std::move(*found);
    opened_.erase(found);
    if (parts_->areas != nullptr) {
        std::erase_if(*parts_->areas, [&closed](const app::Context::Areas& each) { return each.layout == closed.layout; });
    }
    parts_->renderer->close(closed.window);
    parts_->engine->removeWindow(closed.window);
}

/**
 **/
void Windows::release() {
    for (Opened& opened : opened_) {
        opened.keys.reset();
    }
}

/**
 **/
const std::vector<Windows::Opened>& Windows::opened() const noexcept {
    return opened_;
}

/**
 **/
const Windows::Opened* Windows::find(std::uint32_t window) const {
    const auto found = std::ranges::find_if(opened_, [window](const Opened& each) { return each.window->id() == window; });
    return found != opened_.end() ? &*found : nullptr;
}

/**
 **/
v3d::ui::shell::Keyboard* Windows::typed(std::uint32_t window) {
    keyWindow_ = window;
    const Opened* opened = find(window);
    return opened != nullptr ? opened->keys.get() : nullptr;
}

/**
 **/
std::optional<app::Context::Placed> Windows::keyed() const {
    const Opened* opened = find(keyWindow_);
    if (opened == nullptr) {
        return std::nullopt;
    }
    return app::Context::Placed{ .layout = opened->layout, .views = opened->views, .area = opened->pointer->activeArea() };
}

/**
 **/
void Windows::sync(const std::string& restoreKey, selection::SelectMask mask) {
    if (!parts_) {
        return;
    }
    for (const Opened& opened : opened_) {
        const glm::vec4 region(0.0F, 0.0F, static_cast<float>(opened.window->width()), static_cast<float>(opened.window->height()));
        if (opened.layout->region() != region) {
            opened.pointer->resize(region);
        }
        opened.chrome->restoreKey(restoreKey);
        opened.chrome->sync(*opened.views, mask, parts_->renderer->barHeight(), opened.pointer->activeArea(), parts_->renderer->frameLine());
    }
}

};  // namespace v3d::editor
