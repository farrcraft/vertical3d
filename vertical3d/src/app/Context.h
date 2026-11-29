/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/CameraProfiles.h>
#include <api/engine/Settings.h>
#include <api/event/Event.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/type/camera/Profile.h>
#include <api/ui/shell/FileChooser.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/control/chrome/Notices.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/control/chrome/Pointer.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/control/TimelineEditor.h>
#include <vertical3d/src/control/Workspaces.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/script/Arguments.h>
#include <vertical3d/src/script/Journal.h>
#include <vertical3d/src/selection/SelectMask.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>
#include <vertical3d/src/view/ViewPort.h>

#include <cstddef>
#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/json.hpp>
#include <boost/shared_ptr.hpp>

namespace v3d::editor::app {

/**
 * What the editor's commands act on: the document, the areas and their views, the tools and
 * the controllers. The controller fills it in at start. A command reads what it needs from it
 * when it runs, so the commands can be registered before any of it exists.
 **/
struct Context final {
    /**
     * Log what an operation said, show it as a notice, and list it in the journal.
     * @return nothing, or why it refused, for a command to return
     **/
    Ran report(const document::Outcome& outcome) const;

    /**
     * Log something the user asked for that could not be done, and show it as a notice.
     * @return the refusal, for a command to return
     **/
    Ran refuse(const std::string& message) const;

    /**
     * @return the view the pointer last chose, or nothing before there is one
     **/
    boost::shared_ptr<view::ViewPort> activeView() const;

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
     * @return the area a command acts on, in whichever window's layout holds the area whose id
     *         it carries. One that carries none, as a key's does, acts on the active area of the
     *         window the keyboard is in
     **/
    Placed placeOf(const v3d::event::Event& event) const;

    /**
     * @return the area and layout an editor is in, by its id, or nothing when no layout holds it
     **/
    std::optional<Placed> editorOf(std::size_t editor) const;

    /**
     * Show an editor of a kind: the first one an area holds. When no area holds one, it is shown
     * in a window of its own when windowed asks for one and a window can be opened, and as a new
     * tab of the active area otherwise. A window that cannot be opened is logged with the reason.
     **/
    void show(std::string_view kind, bool windowed = false) const;

    /**
     * Run something that needs a view's camera, with the active view's. Without an active
     * view it says why nothing happened.
     * @param what what needs it, for the log
     * @return what it returned, or the refusal when there is no active view
     **/
    Ran atView(const std::string& what, const std::function<Ran(const v3d::type::camera::Profile&)>& run) const;

    /**
     * Choose what a click selects, for the select tool and the transform tool together.
     **/
    void selectMask(selection::SelectMask mask) const;

    /**
     * Run an operation on the parts a command's "parts" names. They must all be of the kind the
     * mask selects. The mask is chosen and they are selected first, as script::select() does.
     * When it names none, the operation runs on the selected parts if the select mask selects
     * the kind it works on, and they fill the parameter. Under any other mask it says so and
     * does nothing.
     * @param mask a mask that selects a kind of part
     * @return nothing, or why it refused
     **/
    Ran masked(script::Arguments* arguments, selection::SelectMask mask, const std::string& name,
        const std::function<document::Outcome()>& operation) const;

    /**
     * The items a command's parameter names, or the selected items when it names none, which
     * then fill it. A name no item has is refused.
     * @param what what the command does, which begins the refusal
     * @return the items, or why one was refused, which it has not reported
     **/
    [[nodiscard]] std::expected<scene::Items, v3d::type::Failure> items(script::Arguments* arguments, std::string_view parameter,
        const std::string& what) const;

    /**
     * The camera a render sees through, as view::shot() chooses it from the active view.
     **/
    v3d::type::camera::Profile shot() const;

    /**
     * @return the current project's directory, as its record in the settings is keyed
     **/
    std::string projectKey() const;

    // the directory relative asset paths are resolved against, which moya.exe is built in
    std::string path;
    boost::shared_ptr<v3d::log::Logger> logger;
    // the player's settings, which keep the workspaces. Nothing without the config feature
    boost::shared_ptr<v3d::engine::Settings> settings;
    boost::shared_ptr<document::Document> document;
    boost::shared_ptr<v3d::engine::CameraProfiles> profiles;
    // the workspaces kept, and the layout of the one shown
    boost::shared_ptr<control::Workspaces> workspaces;
    boost::shared_ptr<view::AreaLayout> layout;
    // the areas of the windows the editor opened beside its own
    std::vector<Areas> others;
    boost::shared_ptr<view::AreaViews> views;
    // what commands said, shown at the foot of the active area
    boost::shared_ptr<control::chrome::Notices> notices;
    // what was run and what was said, which the console lists
    boost::shared_ptr<script::Journal> journal;
    boost::shared_ptr<tool::CameraControl> cameraTool;
    boost::shared_ptr<tool::Select> selectTool;
    boost::shared_ptr<tool::Transform> transformTool;
    boost::shared_ptr<control::chrome::Pointer> pointer;
    boost::shared_ptr<control::Playback> playback;
    // every timeline editor, which share the chosen keys
    boost::shared_ptr<control::TimelineEditor> timeline;
    boost::shared_ptr<control::RenderView> renderView;
    boost::shared_ptr<v3d::ui::shell::FileChooser> chooser;
    boost::shared_ptr<v3d::ui::shell::Prompt> prompt;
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
