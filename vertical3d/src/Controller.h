/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/engine/CameraProfiles.h>
#include <api/engine/Engine.h>
#include <api/event/kind/MouseButton.h>
#include <api/event/kind/MouseMotion.h>
#include <api/event/kind/WindowClose.h>
#include <api/event/kind/WindowResize.h>
#include <api/shell/Shell.h>
#include <api/type/Failure.h>
#include <api/ui/component/Toolbar.h>
#include <api/ui/component/menu/Bar.h>
#include <api/ui/shell/FileDialog.h>
#include <api/ui/shell/Keyboard.h>
#include <api/ui/shell/Prompt.h>
#include <vertical3d/src/app/CommandSet.h>
#include <vertical3d/src/app/CommandTable.h>
#include <vertical3d/src/HeadlessRun.h>
#include <vertical3d/src/app/Places.h>
#include <vertical3d/src/app/Reporter.h>
#include <vertical3d/src/app/Scripting.h>
#include <vertical3d/src/app/Tools.h>
#include <vertical3d/src/control/chrome/Area.h>
#include <vertical3d/src/control/chrome/CameraMenu.h>
#include <vertical3d/src/control/CommandSearch.h>
#include <vertical3d/src/control/ConsoleEditor.h>
#include <vertical3d/src/control/GraphEditor.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/control/Panels.h>
#include <vertical3d/src/control/PropertiesEditor.h>
#include <vertical3d/src/control/RenderSettingsEditor.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/control/chrome/StatusBar.h>
#include <vertical3d/src/control/chrome/TopBar.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/CameraLock.h>
#include <vertical3d/src/tool/Router.h>
#include <vertical3d/src/view/RenderedViews.h>
#include <vertical3d/src/view/ViewOverlay.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/Windows.h>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <boost/shared_ptr.hpp>
#include <entt/entt.hpp>

namespace v3d::editor {

class Renderer;

/**
 * The editor application.
 *
 * It builds the document, the views, the tools and the ui at start, and joins them. Each part
 * of the editor registers its own commands: the document's edits, the tools, the views and the
 * areas, the workspaces, the project's files, playback and the Render menu. They act on the
 * context this fills in at start. What is left here is building the parts, the ui that shows
 * them, the routing of input, and the command search.
 **/
class Controller final : public v3d::engine::Engine {
 public:
    /**
     * How the editor runs.
     *
     * In a window, it builds the views, the areas, the ui and the renderer, and runs a script
     * the command line names once it is open. Headless, it asks the engine for its config alone,
     * with no window and no input, and builds none of those. It opens the project the command
     * line names, runs the script the command line names, waits for any batch the script
     * started, and quits. Every command a script can run acts or refuses with no window.
     **/
    enum class Run : std::uint8_t { Window, Headless };

    /**
     * @param path the directory relative asset paths are resolved against
     * @param run in a window or headless
     **/
    explicit Controller(const std::string& path, Run run = Run::Window);

    /**
     **/
    std::expected<void, v3d::type::Failure> render() override;

    /**
     * Offer every event to the ui keyboard before the bindings map it. While the command
     * search is up, the up and down arrows move its choice and Escape takes it down, first.
     *
     * Only the keyboard goes this way. The ui's share of the mouse is decided by the pointer,
     * from the mapped view::drag command.
     **/
    bool onEvent(const SDL_Event& event) override;

    /**
     * Autosave the document, render the render window again when the scene has changed, and
     * show a batch's progress in the caption.
     **/
    bool tick(unsigned int delta) override;

    /**
     * Play the timeline.
     **/
    bool simulate(float step) override;

    /**
     * The cursor moved. The pointer routes it to the ui or the tools, and chooses the active
     * view. Ctrl snaps a held divider to tenths.
     **/
    void handleMotion(const v3d::event::kind::MouseMotion& event);

    /**
     * A mouse button changed. A right press puts a held divider back, and a left press's clicks
     * are kept for the drag command that follows it.
     **/
    void handleButton(const v3d::event::kind::MouseButton& event);

    /**
     * The window changed size, so the layout divides a different area between the views.
     **/
    void handleResize(const v3d::event::kind::WindowResize& event);

    /**
     * Close a window the editor opened, when the user asks to.
     **/
    void handleClose(const v3d::event::kind::WindowClose& event);

    /**
     * @return the declarations of the commands a script can run, as the editor ships them
     **/
    std::string declarations() const;

 protected:
    /**
     * Every feature in a window. Headless, the config alone.
     **/
    v3d::engine::Features features() const override;

    /**
     * Build the document, the views, the tools, the renderer and the ui from the config the
     * engine read. Headless, build the document and the tools, and run the script.
     * @return why the editor cannot run, when it cannot. A headless run returns why its
     *         script or its batch failed
     **/
    std::expected<void, v3d::type::Failure> start() override;

    /**
     **/
    bool release() override;

    /**
     * A quit with unsaved changes asks first, and quits once the user has saved or discarded
     * them. A request that arrives while the editor is already asking is held, and changes
     * nothing.
     * @return whether to quit now
     **/
    bool quitRequested() override;

 private:
    /**
     * What the ui config calls the container the editor's own components are in, and the
     * menu bar within it. Every other component of that container is a toolbar.
     **/
    static constexpr const char* uiContainer = "editor";
    static constexpr const char* menuBar = "menu-bar";

    /**
     * The first container the ui config lists after the editor's own. The top bar goes before it,
     * so it is drawn over the menu bar and under every dialog.
     **/
    static constexpr const char* firstDialog = "prompt";

#ifdef _WIN32
    static constexpr const char* MOYA = "moya.exe";
#else
    static constexpr const char* MOYA = "moya";
#endif

    /**
     * The editor's shell. It has no game menu, because the editor's menu is its menu bar.
     **/
    static v3d::shell::Shell::Options shellOptions();

    /**
     * Register every part's commands, and the controller's own: the command search and the
     * drag of the primary button. A menu item naming a command that is not registered logs a
     * warning when it is invoked.
     **/
    void registerCommands();

    /**
     * Make the document and the playback of its timeline, and read the camera profiles.
     * @return whether there are cameras for the views
     **/
    std::expected<void, v3d::type::Failure> buildDocument();

    /**
     * Give each viewport editor of the layout a viewport, from the camera profile it names.
     * @return nothing, or why a view could not be built
     **/
    std::expected<void, v3d::type::Failure> buildViews();

    /**
     * Make the camera, select and transform tools, and the router one button drives them
     * through. With a camera move held or latched, the drag drives a camera. Otherwise a
     * handle of the selection under the cursor takes the press, and a press no handle took
     * picks.
     **/
    void buildTools();

    /**
     * Make the renderer, and give it the icons, the views, the scene, the tools and the notices
     * it draws.
     *
     * @return why the renderer could not be built
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> buildRenderer();

    /**
     * Read the ui tree, make the controllers that drive its parts, and find the menu bar and
     * the toolbars in it.
     * @return why there is no ui to draw
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> buildUi();

    /**
     * Make the panel of each kind of editor an area can show but a viewport, and give it to
     * the table of panels.
     **/
    void buildPanels();

    /**
     * Make the pointer, which routes the mouse to the ui, the tabs, a view's gizmo or the tools.
     **/
    void buildPointer(const boost::shared_ptr<v3d::ui::Interface>& vgui);

    /**
     * Find the menu bar and the toolbars in the editor's own container.
     * @return why not, which is that the container or its menu bar is not there
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> findBars(const boost::shared_ptr<v3d::ui::Interface>& vgui);

    /**
     * Log any command registered twice, and how many commands there are.
     **/
    void reportCommands() const;

    /**
     * Mark the menu items and toolbar buttons whose commands describe a state the editor
     * holds. A check item and a toggle button then show what the editor holds, rather than
     * a state the ui remembers.
     **/
    void syncUi();

    /**
     * Read the editor's state back into the ui and the caption after a command runs.
     **/
    void commandRan();

    /**
     * Name the project in the window caption, and mark it when it has changes that are not
     * saved. The caption is only written when that changes.
     **/
    void syncCaption();

    /**
     * Show the pointer as a resize cursor over a divider that is lit, and as an arrow elsewhere.
     **/
    void syncPointerShape();

    /**
     * Give the views their regions again after a change to the areas.
     **/
    void areasChanged();

    /**
     * Draw the panel of each area that shows an editor other than a view, under the header,
     * through the immediate layer. The layer has the mouse only while the pointer gives the
     * panels the cursor.
     **/
    void drawPanels(v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas);

    /**
     * @return the channel of each render view an area or an opened window shows
     **/
    std::vector<control::RenderView::Channel> renderChannels() const;

    /**
     * @return the view a viewport editor shows, from the camera profile its state names, or why
     *         there is none: it names no profile that exists
     **/
    view::AreaViews::Made makeView(const view::AreaLayout::Editor& editor) const;

    /**
     * Draw the panels of an opened window's areas, through its screen's layer.
     **/
    void drawOpened(v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas, std::uint32_t window);

    /**
     * Draw the panel of each area of a layout that shows an editor other than a view, under its
     * header. The layer has the mouse while the pointer gives the panels the cursor in the
     * window it is in.
     **/
    void drawAreas(v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas, view::AreaLayout& layout,
        control::chrome::Pointer* pointer, std::uint32_t window);

    /**
     * Hand the scene's cameras to the areas' camera menus, and list them at the end of the View
     * menu's Camera submenu for the active view, with the one it looks through checked.
     **/
    void syncCameras();

    /**
     * Turn the view under a point to look down an axis, when the point is on a ball of its gizmo.
     * @return whether the point was on one
     **/
    bool gizmo(const view::AreaViews& views, const glm::vec2& point);

    /**
     * Turn a view to look down an axis, as a press on its gizmo asks. A view through a scene
     * camera is freed first, or moves the camera when it is locked to it.
     **/
    void turn(view::ViewPort& view, const view::AxisEnd& end);

    /**
     * Act on what navigation did to a view through a scene camera: keep a freed view's editor
     * state, or move and record the camera a locked view is navigated with.
     **/
    void navigated(view::ViewPort& view, tool::CameraControl::Navigated what);

    /**
     * Show a divider as the pointer over one window says it is lit.
     **/
    static void shapePointer(v3d::window::Window* window, const control::chrome::Pointer& pointer);

    /**
     * @return whether a mouse event in a window belongs to the editor's own window
     **/
    bool ownWindow(std::uint32_t window) const;

    /**
     * @return what the top bar shows: the workspaces, the one shown, and the project's name and
     *         whether it has unsaved changes
     **/
    control::chrome::TopBar::State topState() const;

    /**
     * Put the command search up over every command on the editor's menu bar and an area's
     * header, each with its shortcut.
     **/
    void openSearch();

    /**
     * Take the command search down and run the command chosen in it.
     **/
    void runSearch();

    /**
     * @return what the status bar says this frame
     **/
    control::chrome::Status status() const;

    /**
     * Divide the window, less the ui's strips, between the views.
     **/
    void layoutViews(int width, int height);

    // the directory relative asset paths are resolved against, which moya.exe is built in
    std::string path_;
    // in a window or headless
    Run run_;
    // what the commands act on, which start() fills in. Each kind of command takes the parts it
    // reads, and reads them when it runs
    app::Reporter reporter_;
    app::Places places_;
    app::Tools toolset_;
    boost::shared_ptr<document::Document> document_;
    // what renders a batch of frames, made with the document, so a batch runs with no window
    boost::shared_ptr<render::Batch> batch_;
    boost::shared_ptr<control::Playback> playback_;
    // the keys chosen in every timeline editor
    boost::shared_ptr<selection::ChosenKeys> keys_;
    // the key chosen in every graph editor
    boost::shared_ptr<selection::ChosenCurveKey> curveKey_;
    boost::shared_ptr<v3d::engine::CameraProfiles> profiles_;
    boost::shared_ptr<control::RenderView> renderView_;
    // the platform's file dialog, null until there is a window
    boost::shared_ptr<v3d::ui::shell::FileDialog> dialog_;
    boost::shared_ptr<v3d::ui::shell::Prompt> prompt_;
    // the ui, the screen and the statistics overlay. The editor's menu is its own menu bar
    v3d::shell::Shell shell_;
    app::CommandTable table_;
    // runs scripts and console lines against the commands in the table
    app::Scripting scripting_;
    // the run with no window, which prints the journal as it grows
    HeadlessRun headless_;
    // every class of commands, registered from the constructor
    app::CommandSet commandSet_;

    boost::shared_ptr<v3d::ui::shell::Keyboard> uiKeys_;
    boost::shared_ptr<v3d::ui::component::menu::Bar> menu_;
    boost::shared_ptr<tool::CameraLock> cameraLock_;
    // the scene's cameras on the View menu, once the menu bar is found
    std::optional<control::chrome::CameraMenu> cameraMenu_;
    std::vector<boost::shared_ptr<v3d::ui::component::Toolbar>> toolbars_;
    // what the caption was last set to
    std::string caption_;
    // each area's header and tabs
    boost::shared_ptr<control::chrome::Area> chrome_;
    boost::shared_ptr<control::CommandSearch> search_;
    // the panel that draws each kind of editor but a viewport
    control::Panels panels_;
    // every console, whose line takes the up and down arrows while it holds the keyboard
    boost::shared_ptr<control::ConsoleEditor> console_;
    // the render session of each view in rendered shading
    boost::shared_ptr<view::RenderedViews> rendered_;

    // the windows the editor opened beside its own
    Windows windows_;
    // the workspaces, the project and the search, beside the menus
    boost::shared_ptr<control::chrome::TopBar> topBar_;
    boost::shared_ptr<tool::Router> tools_;
    boost::shared_ptr<Renderer> renderer_;

    // the dispatcher holds delegates to this object. These disconnect them when it is destroyed
    entt::scoped_connection motion_;
    entt::scoped_connection button_;
    entt::scoped_connection resize_;
    entt::scoped_connection close_;
    // how many clicks in succession the last left press was, which view::drag hands the pointer
    unsigned int clicks_ = 1;
    // the ui scale the layout's metrics were last set for
    float metricsScale_ = 0.0F;
};

};  // namespace v3d::editor
