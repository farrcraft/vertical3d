/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <vertical3d/src/control/chrome/Pointer.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>
#include <vertical3d/src/view/ViewPort.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * The editor's windows and the areas in them: the layout of its own window and of each window
 * it opened, the views their areas show, and the pointer that chooses the active area. A
 * command finds the area it acts on here.
 *
 * Each of these is optional. An editor with no window has no layout, views or pointer, and then
 * no command finds an area or a view here. A command that needs one refuses.
 **/
struct Places final {
    /**
     * One window's areas: its layout and the views its areas show.
     **/
    struct Areas final {
        boost::shared_ptr<view::AreaLayout> layout;
        boost::shared_ptr<view::AreaViews> views;
    };

    /**
     * An area, the layout it is in, and the views of that layout's areas.
     **/
    struct Placed final {
        boost::shared_ptr<view::AreaLayout> layout;
        boost::shared_ptr<view::AreaViews> views;
        std::size_t area = 0;   /**< an index into the layout's areas, or their count when there is none **/
    };

    /**
     * @return the view the pointer last chose, or nothing before there is one or with no pointer
     **/
    boost::shared_ptr<view::ViewPort> activeView() const;

    /**
     * @return the area a command acts on, in whichever window's layout holds the area whose id
     *         it carries. One that carries none, as a key's does, acts on the active area of the
     *         window the keyboard is in. Nothing when the editor's own window has no layout
     **/
    std::optional<Placed> placeOf(const v3d::event::Event& event) const;

    /**
     * @return the area and layout an editor is in, by its id, or nothing when no layout holds it
     *         or there is no layout
     **/
    std::optional<Placed> editorOf(std::size_t editor) const;

    /**
     * Show an editor of a kind: the first one an area holds. When no area holds one, it is shown
     * in a window of its own when windowed asks for one and a window can be opened, and as a new
     * tab of the active area otherwise. A window that cannot be opened is logged with the reason.
     * @return false when the editor's own window has no layout, which shows nothing
     **/
    [[nodiscard]] bool show(std::string_view kind, bool windowed = false) const;

    boost::shared_ptr<v3d::log::Logger> logger;
    // the layout of the editor's own window, and the views its areas show. Both are null with
    // no window
    boost::shared_ptr<view::AreaLayout> layout;
    boost::shared_ptr<view::AreaViews> views;
    // the areas of the windows the editor opened beside its own
    std::vector<Areas> others;
    boost::shared_ptr<control::chrome::Pointer> pointer;
    // run after the areas change, so the views take their regions again
    std::function<void()> areasChanged;
    // shows an editor of a kind in a window of its own, the one already open or a new one, or
    // says why it could not
    std::function<std::expected<void, v3d::type::Failure>(std::string_view kind)> window;
    // the windows the editor opened, as a workspace keeps them: each one's size and layout
    std::function<boost::json::array()> keptWindows;
    // closes the windows the editor opened, and opens those a workspace kept
    std::function<void(const boost::json::array& windows)> reopen;
    // the active area of the window the editor opened that the keyboard is in, or nothing while
    // it is in the editor's own window
    std::function<std::optional<Placed>()> keyed;
};

};  // namespace v3d::editor::app
