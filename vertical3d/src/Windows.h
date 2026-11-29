/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/Engine.h>
#include <api/type/Failure.h>
#include <api/ui/Interface.h>
#include <api/ui/shell/Keyboard.h>
#include <api/window/Window.h>
#include <vertical3d/src/app/Context.h>
#include <vertical3d/src/control/chrome/Area.h>
#include <vertical3d/src/control/chrome/Pointer.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/Router.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>
#include <glm/vec2.hpp>

namespace v3d::editor {

class Renderer;

/**
 * The windows the editor opens beside its own, each showing editors in areas of its own.
 *
 * Each window has its own ui, its own layout and views, its own headers and the pointer over
 * them, and its own keyboard. Its layout gives out ids a million past the last window's, so an id
 * names one area or editor across every window. The context lists each window's areas, so a
 * command carrying an id finds the layout that holds it.
 *
 * Windows a workspace kept are held until start(), when there is a renderer and a ui to open
 * them with.
 **/
class Windows final {
 public:
    /**
     * A window the editor opened: its ui, its areas and their headers, and the pointer over them.
     **/
    struct Opened final {
        boost::shared_ptr<v3d::window::Window> window;
        boost::shared_ptr<v3d::ui::Interface> ui;
        boost::shared_ptr<view::AreaLayout> layout;
        boost::shared_ptr<view::AreaViews> views;
        boost::shared_ptr<control::chrome::Area> chrome;
        boost::shared_ptr<control::chrome::Pointer> pointer;
        // what the keyboard edits while it is in the window
        boost::shared_ptr<v3d::ui::shell::Keyboard> keys;
    };

    /**
     * What a window is opened with.
     **/
    struct Parts final {
        // adds and removes the platform's windows, and gives each ui its events and log
        v3d::engine::Engine* engine = nullptr;
        boost::shared_ptr<Renderer> renderer;
        // the editor's own ui, whose themes each window's ui shares
        boost::shared_ptr<v3d::ui::Interface> themes;
        boost::shared_ptr<tool::Router> tools;
        // the layout of the editor's own window, whose metrics each window's layout takes
        boost::shared_ptr<view::AreaLayout> main;
        // makes the view a viewport editor shows
        view::AreaViews::Make make;
        // a press at a point of a window's views: whether a view's gizmo took it
        std::function<bool(const view::AreaViews& views, const glm::vec2& point)> gizmo;
        // run when the active view changes, so what the menus check follows it
        std::function<void()> changed;
        // where each window's areas are listed for the commands
        std::vector<app::Context::Areas>* areas = nullptr;
    };

    /**
     * Open the windows held since construction, now that there are parts to open them with.
     **/
    void start(const Parts& parts);

    /**
     * Show an editor of a kind in a window of its own: the first an opened window holds, or a
     * new window holding it in one area.
     * @return nothing, or why no window could be opened
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> show(std::string_view kind);

    /**
     * Open a window, its areas laid out as a layout says.
     * @return nothing, or why it did not open: the layout cannot be read, or the platform or the
     *         device refused the window
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> open(const boost::json::object& layout, const glm::ivec2& size);

    /**
     * @return each window opened, as a workspace keeps it: its width, its height and its layout
     **/
    boost::json::array kept() const;

    /**
     * Close every window opened, and open those a workspace kept. Before start(), they are held
     * and opened then.
     **/
    void reopen(const boost::json::array& windows);

    /**
     * Close a window opened here. Any other window is left alone.
     **/
    void close(std::uint32_t window);

    /**
     * Let go of each window's screen, before the renderer releases the screens.
     **/
    void release();

    /**
     * @return every window opened, in the order they were opened
     **/
    const std::vector<Opened>& opened() const noexcept;

    /**
     * @return the window opened here that a window id names, or nothing for any other window
     **/
    const Opened* find(std::uint32_t window) const;

    /**
     * Note the window a key or text event went to.
     * @return the keyboard of that window, or nothing when it is not one opened here
     **/
    v3d::ui::shell::Keyboard* typed(std::uint32_t window);

    /**
     * @return the active area of the window the keyboard is in, or nothing while it is in the
     *         editor's own window
     **/
    std::optional<app::Context::Placed> keyed() const;

    /**
     * Lay out each window's areas in it, and build their headers again where they changed.
     * @param restoreKey what the key that maximises and restores an area is called
     * @param mask the select mask in force
     **/
    void sync(const std::string& restoreKey, selection::SelectMask mask);

 private:
    /**
     * How far apart each window's layout starts its ids, past every one the editor's own
     * layout gives out.
     **/
    static constexpr std::size_t IDS = 1000000;

    /**
     * The size a window starts at.
     **/
    static constexpr int WIDTH = 800;
    static constexpr int HEIGHT = 600;

    /**
     * The sides a kept window is opened again at, outside which it opens at its first size.
     **/
    static constexpr int LEAST = 64;
    static constexpr int MOST = 16384;

    std::optional<Parts> parts_;
    std::vector<Opened> opened_;
    // the windows a workspace kept, held until start()
    boost::json::array pending_;
    // the window the last key or text event went to, as Window::id() names it
    std::uint32_t keyWindow_ = 0;
    // where the next window's layout starts giving out ids
    std::size_t next_ = IDS;
};

};  // namespace v3d::editor
