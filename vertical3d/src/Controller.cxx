/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Controller.h"

#include <api/asset/Json.h>
#include <api/asset/media/Loaders.h>
#include <api/engine/Application.h>
#include <api/engine/CameraProfiles.h>
#include <api/engine/Engine.h>
#include <api/event/Event.h>
#include <api/event/State.h>
#include <api/event/kind/MouseButton.h>
#include <api/event/kind/MouseMotion.h>
#include <api/event/kind/WindowClose.h>
#include <api/event/kind/WindowResize.h>
#include <api/image/Image.h>
#include <api/input/MouseState.h>
#include <api/render/realtime/canvas/Canvas.h>
#include <api/shell/Shell.h>
#include <api/type/Failure.h>
#include <api/type/camera/Camera.h>
#include <api/type/geometry/Bound2D.h>
#include <api/ui/Component.h>
#include <api/ui/Container.h>
#include <api/ui/Interface.h>
#include <api/ui/component/Button.h>
#include <api/ui/component/Toolbar.h>
#include <api/ui/component/menu/Item.h>
#include <api/ui/input/Cursor.h>
#include <api/ui/shell/FileChooser.h>
#include <api/ui/shell/Keyboard.h>
#include <api/ui/shell/Prompt.h>
#include <api/version/Version.h>
#include <api/window/Window.h>
#include <vertical3d/src/control/chrome/Area.h>
#include <vertical3d/src/control/CommandSearch.h>
#include <vertical3d/src/control/ConsoleEditor.h>
#include <vertical3d/src/control/IconSheet.h>
#include <vertical3d/src/control/chrome/Notices.h>
#include <vertical3d/src/control/Outliner.h>
#include <vertical3d/src/control/GraphEditor.h>
#include <vertical3d/src/control/Playback.h>
#include <vertical3d/src/control/chrome/Pointer.h>
#include <vertical3d/src/control/PropertiesEditor.h>
#include <vertical3d/src/control/TimelineEditor.h>
#include <vertical3d/src/control/RenderSettingsEditor.h>
#include <vertical3d/src/control/RenderView.h>
#include <vertical3d/src/control/chrome/Status.h>
#include <vertical3d/src/control/chrome/StatusBar.h>
#include <vertical3d/src/control/chrome/TopBar.h>
#include <vertical3d/src/control/Workspaces.h>
#include <vertical3d/src/document/Document.h>
#include <vertical3d/src/document/Outcome.h>
#include <vertical3d/src/render/Batch.h>
#include <vertical3d/src/render/MoyaDelegate.h>
#include <vertical3d/src/scene/item/Item.h>
#include <vertical3d/src/scene/Scene.h>
#include <vertical3d/src/scene/Timeline.h>
#include <vertical3d/src/selection/ChosenCurveKey.h>
#include <vertical3d/src/selection/ChosenKeys.h>
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/CameraLock.h>
#include <vertical3d/src/tool/Router.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>
#include <vertical3d/src/view/AxisEnd.h>
#include <vertical3d/src/view/Through.h>
#include <vertical3d/src/view/RenderedViews.h>
#include <vertical3d/src/view/ViewOverlay.h>
#include <vertical3d/src/view/ViewPort.h>
#include <vertical3d/src/Windows.h>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_keycode.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <tuple>
#include <string_view>
#include <utility>
#include <vector>

#include "Renderer.h"

#include <boost/filesystem/path.hpp>
#include <boost/make_shared.hpp>
#include <glm/vec2.hpp>
#include <glm/vec4.hpp>

namespace v3d::editor {

/**
 **/
Controller::Controller(const std::string& path) :
v3d::engine::Engine(path),
path_(path),
keys_(boost::make_shared<selection::ChosenKeys>()),
curveKey_(boost::make_shared<selection::ChosenCurveKey>()),
shell_(this, shellOptions()),
table_(&commands(), [this]() { commandRan(); }),
scripting_(&table_),
edits_({ .reporter = reporter_, .places = places_, .tools = toolset_, .document = document_, .keys = keys_, .curveKey = curveKey_, .settings = settings() }),
toolCommands_({ .tools = toolset_, .pointer = places_.pointer }),
viewCommands_({ .reporter = reporter_, .places = places_, .profiles = profiles_ }),
areaCommands_(places_),
workspaces_({ .reporter = reporter_, .places = places_, .document = document_, .chooser = chooser_ }),
files_({ .reporter = reporter_, .places = places_, .document = document_, .transform = toolset_.transform, .chooser = chooser_, .prompt = prompt_ },
    &workspaces_),
playbackCommands_({ .reporter = reporter_, .document = document_, .playback = playback_ }),
renderCommands_({ .reporter = reporter_, .places = places_, .document = document_, .view = renderView_ }) {
    places_.areasChanged = [this]() { areasChanged(); };
    registerCommands();
}

/**
 **/
std::string Controller::declarations() const {
    return scripting_.declarations();
}

/**
 **/
v3d::shell::Shell::Options Controller::shellOptions() {
    v3d::shell::Shell::Options options;
    options.menu = false;
    options.statistics = "view::show::statistics";
    // the editor keeps a theme of its own, not the games'
    options.theme.clear();
    return options;
}

/**
 **/
void Controller::registerCommands() {
    edits_.registerCommands(&table_);
    toolCommands_.registerCommands(&table_);
    viewCommands_.registerCommands(&table_);
    areaCommands_.registerCommands(&table_);
    workspaces_.registerCommands(&table_);
    files_.registerCommands(&table_);
    playbackCommands_.registerCommands(&table_);
    renderCommands_.registerCommands(&table_);

    scripting_.bind();
    table_.press("search::open", [this]() { openSearch(); });
    // the version names the build a bug report is about
    table_.press("help::about", [this]() {
        prompt_->open("Vertical|3D " + std::string(v3d::version::text()), { { "Close", {} } }, {});
    });
    table_.press("search::run", [this]() { runSearch(); });
    table_.hold("view::drag", [this](const v3d::event::Event& event) {
        // the press goes to the pointer over the window the cursor is in
        const v3d::input::MouseState* held = mouse();
        const std::uint32_t in = held != nullptr ? held->window() : 0;
        const Windows::Opened* opened = windows_.find(in);
        const boost::shared_ptr<control::chrome::Pointer> pointer = opened != nullptr ? opened->pointer : places_.pointer;
        if (pointer) {
            pointer->button(event.state() == v3d::event::State::Pressed, clicks_);
            syncPointerShape();
        }
    });
}

/**
 **/
std::expected<void, v3d::type::Failure> Controller::start() {
    if (!manifest()) {
        return v3d::type::fail("the editor needs its config to know what to draw");
    }
    v3d::asset::media::registerLoaders(*assets(), logger());
    reporter_.logger = logger();
    places_.logger = logger();
    places_.keptWindows = [this]() { return windows_.kept(); };
    places_.keyed = [this]() { return windows_.keyed(); };
    places_.reopen = [this](const boost::json::array& windows) { windows_.reopen(windows); };
    if (std::expected<void, v3d::type::Failure> built = buildDocument(); !built) {
        return built;
    }
    edits_.restore();
    if (std::expected<void, v3d::type::Failure> started = workspaces_.start(document(view::AreaLayout::DOCUMENT), settings()); !started) {
        return started;
    }
    if (std::expected<void, v3d::type::Failure> built = buildViews(); !built) {
        return built;
    }
    buildTools();
    motion_ = dispatcher()->sink<v3d::event::kind::MouseMotion>().connect<&Controller::handleMotion>(*this);
    button_ = dispatcher()->sink<v3d::event::kind::MouseButton>().connect<&Controller::handleButton>(*this);
    resize_ = dispatcher()->sink<v3d::event::kind::WindowResize>().connect<&Controller::handleResize>(*this);
    close_ = dispatcher()->sink<v3d::event::kind::WindowClose>().connect<&Controller::handleClose>(*this);
    if (std::expected<void, v3d::type::Failure> built = buildRenderer(); !built) {
        return built;
    }
    if (std::expected<void, v3d::type::Failure> built = buildUi(); !built) {
        return built;
    }
    renderer_->ui(shell_.ui());
    renderer_->pointer(places_.pointer);
    reportCommands();

    layoutViews(window()->width(), window()->height());
    // the windows the first workspace keeps open once there is a ui to give them
    windows_.start({ .engine = this, .renderer = renderer_, .themes = shell_.ui(), .tools = tools_, .main = places_.layout,
        .make = [this](const view::AreaLayout::Editor& editor) { return makeView(editor); },
        .gizmo = [this](const view::AreaViews& views, const glm::vec2& point) { return gizmo(views, point); },
        .changed = [this]() { syncUi(); }, .areas = &places_.others });
    syncUi();
    syncCaption();
    logger()->get()->info("{} with {} areas", places_.layout->name(), places_.layout->areas().size());

    // the editor starts on the default project without reading it, so an autosave a crash left
    // there is the one way back to that session's work. A startup script waits for the answer
    // and works on the scene it leaves, so a Recover cannot replace what the script did. Once the
    // editor is open, a script that stops on a problem quits it rather than leaving it open on
    // a scene the script did not finish.
    const bool asked = files_.offerRecovery([this]() {
        // the answer comes once the editor is open, so there is no caller to return the
        // script's failure to
        if (const std::expected<void, v3d::type::Failure> ran = scripting_.startup(launch(), *logger()); !ran) {
            logger()->get()->error("The editor quits: {}", ran.error().describe());
            quit();
        }
    });
    if (!asked) {
        return scripting_.startup(launch(), *logger());
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Controller::buildDocument() {
    // the user's documents hold the default project. An editor with no identity, as in a test,
    // has none, and keeps it beside the executable
    const std::string documents = v3d::engine::documentsPath(identity());
    document_ = boost::make_shared<document::Document>(logger(),
        boost::filesystem::path(documents.empty() ? path_ : documents) / "project");
    playback_ = boost::make_shared<control::Playback>(document_);
    profiles_ = boost::make_shared<v3d::engine::CameraProfiles>(logger());
    const boost::json::object* cameras = document(v3d::engine::CameraProfiles::DOCUMENT);
    if (cameras == nullptr) {
        return v3d::type::fail("the editor has no camera config, so its views would have no cameras");
    }
    return profiles_->load(*cameras);
}

/**
 **/
std::expected<void, v3d::type::Failure> Controller::buildViews() {
    places_.views = boost::make_shared<view::AreaViews>(places_.layout, [this](const view::AreaLayout::Editor& editor) { return makeView(editor); });
    return places_.views->sync();
}

/**
 **/
view::AreaViews::Made Controller::makeView(const view::AreaLayout::Editor& editor) const {
    const view::AreaViews::State state = view::AreaViews::State::of(editor.state);
    // a view that follows the scene's camera starts as a free perspective view
    const bool follows = state.camera == view::SCENE_CAMERA;
    const std::string profile = follows ? std::string(view::ViewPort::FREE_VIEW) : state.camera;
    if (!profiles_->has(profile)) {
        return v3d::type::fail(profile.empty() ? "it names no camera profile" : "it names the camera profile " + profile + ", which does not exist");
    }
    // the name is the view's pass name, so the editor's id keeps two views of a profile apart
    boost::shared_ptr<view::ViewPort> made = boost::make_shared<view::ViewPort>(profile + " " + std::to_string(editor.id), profiles_->get(profile));
    made->through({ .camera = state.through, .scene = follows, .locked = state.locked });
    // the view starts in the shading its state names, as the Shading workspace's view names smooth
    made->display().shading = state.shading;
    made->display().pixelSize = state.pixelSize;
    return made;
}

/**
 **/
void Controller::buildTools() {
    const boost::shared_ptr<scene::Scene>& scene = document_->scene();
    toolset_.camera = boost::make_shared<tool::CameraControl>();
    cameraLock_ = boost::make_shared<tool::CameraLock>(document_->history());
    toolset_.camera->watch([this](view::ViewPort& view, tool::CameraControl::Navigated what) { navigated(view, what); });
    toolset_.select = boost::make_shared<tool::Select>(scene, logger());
    toolset_.transform = boost::make_shared<tool::Transform>(scene, logger());
    toolset_.transform->commands(document_->history());
    tools_ = boost::make_shared<tool::Router>();
    tools_->add(toolset_.camera);
    tools_->add(toolset_.transform);
    tools_->add(toolset_.select);
}

/**
 **/
std::expected<void, v3d::type::Failure> Controller::buildRenderer() {
    renderer_ = boost::make_shared<Renderer>(logger(), assets(), &shell_);
    if (std::expected<void, v3d::type::Failure> started = renderer_->start(window()); !started) {
        return started;
    }
    control::IconSheet icons;
    const boost::json::object* sheet = document(control::IconSheet::DOCUMENT);
    if (sheet == nullptr || !icons.load(*sheet)) {
        logger()->get()->error("The editor has no icon sheet it can read, so its toolbar shows labels");
    }
    renderer_->icons(icons);
    renderer_->views(places_.views);
    renderer_->scene(document_->scene());
    renderer_->transformTool(toolset_.transform);
    renderer_->selectTool(toolset_.select);
    reporter_.notices = boost::make_shared<control::chrome::Notices>();
    reporter_.journal = table_.journal();
    renderer_->notices(reporter_.notices);
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Controller::buildUi() {
    const boost::json::object* config = document(v3d::ui::Interface::DOCUMENT);
    if (config == nullptr) {
        return v3d::type::fail("the editor has no ui config, so it would have no menus");
    }
    if (std::expected<void, v3d::type::Failure> started = shell_.start(); !started) {
        return started;
    }
    const boost::shared_ptr<v3d::ui::Interface>& vgui = shell_.ui();
    buildPointer(vgui);
    // the areas' headers go under the editor's own container, so its menus drop over them
    chrome_ = boost::make_shared<control::chrome::Area>(vgui, uiContainer,
        [this](const boost::shared_ptr<v3d::ui::Component>& component) { renderer_->resolve(component); });
    uiKeys_ = boost::make_shared<v3d::ui::shell::Keyboard>(vgui, dispatcher(), window());
    uiKeys_->immediate(renderer_->immediate());
    renderer_->panels([this](v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas) { drawPanels(layer, canvas); });
    renderer_->opened([this](v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas, std::uint32_t window) {
        drawOpened(layer, canvas, window);
    });
    places_.window = [this](std::string_view kind) { return windows_.show(kind); };
    chooser_ = boost::make_shared<v3d::ui::shell::FileChooser>(vgui);
    prompt_ = boost::make_shared<v3d::ui::shell::Prompt>(vgui);
    search_ = boost::make_shared<control::CommandSearch>(vgui);
    topBar_ = boost::make_shared<control::chrome::TopBar>(vgui, firstDialog, renderer_->type(),
        [this](const boost::shared_ptr<v3d::ui::Component>& component) { renderer_->resolve(component); });
    // moya.exe is built beside the editor
    renderView_ = boost::make_shared<control::RenderView>(boost::make_shared<render::MoyaDelegate>(logger()),
        boost::make_shared<render::Batch>(logger(), boost::filesystem::path(path_) / MOYA),
        [this](const std::string& slot, const boost::shared_ptr<v3d::image::Image>& image) { return renderer_->picture(slot, image); });
    rendered_ = boost::make_shared<view::RenderedViews>([this] { return boost::make_shared<render::MoyaDelegate>(logger()); },
        [this](const std::string& view, const boost::shared_ptr<v3d::image::Image>& image) { renderer_->picture(view, image); });
    buildPanels();
    return findBars(vgui);
}

/**
 **/
void Controller::buildPanels() {
    const control::GraphEditor::Report report = [this](const document::Outcome& outcome) { std::ignore = reporter_.report(outcome); };
    const auto icons = [this](const std::string& source) { return renderer_->image(source); };
    const boost::shared_ptr<control::Outliner> outliner = boost::make_shared<control::Outliner>();
    outliner->icons(icons);
    outliner->eye([this](const boost::shared_ptr<scene::item::Item>& item) {
        std::ignore = reporter_.report(item->shown().views ? document_->hide({ item }) : document_->show({ item }));
    });
    outliner->source(document_->scene(), [this]() { return toolset_.select->adding(); });
    const boost::shared_ptr<control::PropertiesEditor> properties = boost::make_shared<control::PropertiesEditor>(document_, report);
    const boost::shared_ptr<control::TimelineEditor> timeline = boost::make_shared<control::TimelineEditor>(document_, playback_, keys_, report);
    timeline->icons(icons);
    timeline->shortcuts([this](const std::string& command) { return shell_.screen()->shortcut(v3d::event::Event(command)); });
    const boost::shared_ptr<control::GraphEditor> graph = boost::make_shared<control::GraphEditor>(document_, curveKey_, report);
    graph->navigation([this]() { return graphNavigation(); });
    console_ = boost::make_shared<control::ConsoleEditor>(table_.journal(), [this](const std::string& line) { scripting_.line(line); });
    panels_.add(control::Outliner::KIND, outliner);
    panels_.add(control::PropertiesEditor::KIND, properties);
    panels_.add(control::TimelineEditor::KIND, timeline);
    panels_.add(control::GraphEditor::KIND, graph);
    panels_.add(control::ConsoleEditor::KIND, console_);
    panels_.add(control::RenderView::KIND, renderView_);
    panels_.add(control::RenderSettingsEditor::KIND, boost::make_shared<control::RenderSettingsEditor>(document_, report));
    for (const std::string& kind : panels_.missing()) {
        logger()->get()->error("No panel draws an editor of the kind {}, so an area showing one is empty", kind);
    }
}

/**
 **/
void Controller::buildPointer(const boost::shared_ptr<v3d::ui::Interface>& vgui) {
    // the ui hit-tests the cursor before the app, in the order its own strips are drawn.
    // The text measure is the renderer's, so a press inside a text box places the caret
    // on the character drawn under the pointer
    const boost::shared_ptr<v3d::ui::input::Cursor> cursor =
        boost::make_shared<v3d::ui::input::Cursor>(vgui, dispatcher(), renderer_->type());
    places_.pointer = boost::make_shared<control::chrome::Pointer>(cursor, places_.views, tools_, [this](const boost::shared_ptr<view::ViewPort>&) {
        // the show flags a check item draws are the active view's
        syncUi();
    });
    places_.pointer->tabs([this](const glm::vec2& point) { return chrome_ ? chrome_->tabAt(point) : std::nullopt; });
    places_.pointer->controls([this](const glm::vec2& point) { return gizmo(*places_.views, point); });
}

/**
 **/
bool Controller::gizmo(const view::AreaViews& views, const glm::vec2& point) {
    const boost::shared_ptr<view::ViewPort> view = views.of(views.layout()->areaAt(point.x, point.y));
    const std::optional<view::AxisEnd> end = view ? gizmoAt(*view, renderer_->overlay(), point) : std::nullopt;
    if (!end) {
        return false;
    }
    turn(*view, *end);
    syncUi();
    return true;
}

/**
 **/
void Controller::turn(view::ViewPort& view, const view::AxisEnd& end) {
    // a turn is navigation, which frees a view through a scene camera or moves a locked one
    if (!view.free() && !view.through().locked) {
        view.letGo();
        navigated(view, tool::CameraControl::Navigated::Freed);
    }
    lookAlong(view.camera().get(), end);
    if (!view.free()) {
        navigated(view, tool::CameraControl::Navigated::Moved);
        navigated(view, tool::CameraControl::Navigated::Ended);
    }
}

/**
 **/
void Controller::navigated(view::ViewPort& view, tool::CameraControl::Navigated what) {
    switch (what) {
        case tool::CameraControl::Navigated::Freed: {
            // the editor's state follows the view, so its tab and a saved layout show it free
            const auto free = [&view](const boost::shared_ptr<view::AreaLayout>& layout, const boost::shared_ptr<view::AreaViews>& views) {
                for (std::size_t area = 0; layout && views && area < layout->areas().size(); area++) {
                    if (views->of(area).get() == &view) {
                        const view::AreaLayout::Editor& editor = layout->areas()[area].editor();
                        view::AreaViews::State state = view::AreaViews::State::of(editor.state);
                        state.show(view::ViewPort::FREE_VIEW);
                        state.write(layout.get(), editor.id);
                    }
                }
            };
            free(places_.layout, places_.views);
            for (const Windows::Opened& opened : windows_.opened()) {
                free(opened.layout, opened.views);
            }
            break;
        }
        case tool::CameraControl::Navigated::Moved:
            cameraLock_->moved(document_->scene(), view);
            break;
        case tool::CameraControl::Navigated::Ended:
            cameraLock_->ended();
            break;
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> Controller::findBars(const boost::shared_ptr<v3d::ui::Interface>& vgui) {
    const boost::shared_ptr<v3d::ui::Container> container = vgui->container(uiContainer);
    if (!container) {
        return v3d::type::fail(std::string("the ui config has no ") + uiContainer + " container");
    }
    menu_ = boost::dynamic_pointer_cast<v3d::ui::component::menu::Bar>(container->get(menuBar));
    if (!menu_) {
        return v3d::type::fail(std::string("the ") + uiContainer + " container has no " + menuBar + " in it");
    }
    cameraMenu_.emplace(menu_);
    toolbars_.clear();
    for (const boost::shared_ptr<v3d::ui::Component>& component : container->components()) {
        const boost::shared_ptr<v3d::ui::component::Toolbar> bar =
            boost::dynamic_pointer_cast<v3d::ui::component::Toolbar>(component);
        if (bar) {
            toolbars_.push_back(bar);
        }
    }
    return {};
}

/**
 **/
void Controller::reportCommands() const {
    // the log does not exist while the constructor registers, so a name refused then is
    // reported here
    for (const std::string& name : table_.refused()) {
        logger()->get()->error("{} is registered twice", name);
    }
    std::size_t named = 0;
    for (const std::string& name : commands().names()) {
        if (menu_ && menu_->find(name)) {
            named++;
        }
    }
    logger()->get()->info("{} commands registered, {} of them on a menu", commands().size(), named);
}

/**
 **/
void Controller::syncCameras() {
    const control::chrome::Area::Cameras cameras = control::chrome::Area::of(*document_->scene());
    if (chrome_) {
        chrome_->cameras(cameras);
    }
    for (const Windows::Opened& opened : windows_.opened()) {
        opened.chrome->cameras(cameras);
    }
    if (cameraMenu_) {
        const boost::shared_ptr<view::ViewPort> active = places_.activeView();
        cameraMenu_->sync(cameras, active ? active->looking() : 0);
    }
}

/**
 **/
void Controller::syncUi() {
    if (!menu_) {
        return;
    }
    auto mark = [this](const std::string& command, bool on) {
        const boost::shared_ptr<v3d::ui::component::menu::Item> item = menu_->find(command);
        if (item) {
            item->checked(on);
        }
        // a command may be on a menu, on a toolbar or on both, and both show the editor's
        // flag rather than keeping one each
        for (const boost::shared_ptr<v3d::ui::component::Toolbar>& bar : toolbars_) {
            const boost::shared_ptr<v3d::ui::component::Button> button = bar->find(command);
            if (button) {
                button->checked(on);
            }
        }
    };

    for (const auto& [command, on] : table_.checked()) {
        mark(command, on);
    }
}

/**
 **/
void Controller::commandRan() {
    syncUi();
    syncCaption();
}

/**
 **/
void Controller::syncCaption() {
    const boost::shared_ptr<document::Document>& document = document_;
    if (!document) {
        return;
    }
    std::string caption = "Vertical|3D - " + document->project()->directory().filename().string() +
        (document->dirty() ? " *" : "") + " - frame " + std::to_string(document->scene()->timeline().frame);
    const render::Batch::Status batch = renderView_ ? renderView_->batchStatus() : render::Batch::Status();
    if (batch.running) {
        caption += " - rendering " + std::to_string(batch.done + 1) + " of " + std::to_string(batch.total);
    }
    if (caption == caption_) {
        return;
    }
    caption_ = caption;
    window()->caption(caption_);
}

/**
 **/
void Controller::syncPointerShape() {
    if (places_.pointer) {
        shapePointer(window().get(), *places_.pointer);
    }
    for (const Windows::Opened& opened : windows_.opened()) {
        shapePointer(opened.window.get(), *opened.pointer);
    }
}

/**
 **/
void Controller::areasChanged() {
    if (places_.pointer) {
        places_.pointer->place();
    }
    for (const Windows::Opened& opened : windows_.opened()) {
        std::ignore = opened.views->sync();  // checked: the window's views were made when it opened
        opened.pointer->place();
    }
    syncPointerShape();
}

/**
 **/
void Controller::drawPanels(v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas) {
    drawAreas(layer, canvas, *places_.layout, places_.pointer.get(), window() ? window()->id() : 0);
    // a panel keeps what it holds of an editor while any window's layout holds the editor
    std::vector<std::size_t> editors;
    const auto held = [&editors](const view::AreaLayout& layout) {
        for (const view::AreaLayout::Area& area : layout.areas()) {
            for (const view::AreaLayout::Editor& editor : area.editors) {
                editors.push_back(editor.id);
            }
        }
    };
    held(*places_.layout);
    for (const Windows::Opened& opened : windows_.opened()) {
        held(*opened.layout);
    }
    panels_.hold(editors);
}

/**
 **/
void Controller::drawAreas(v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas, view::AreaLayout& layout,
    control::chrome::Pointer* pointer, std::uint32_t window) {
    v3d::ui::Immediate::Input input;
    const v3d::input::MouseState* held = mouse();
    const bool here = held != nullptr && (held->window() == window || (held->window() == 0 && ownWindow(window)));
    if (here && pointer != nullptr && pointer->panels()) {
        input.cursor = pointer->cursor();
        input.down = held->held("left");
        input.pressed = held->pressed("left");
        input.released = held->released("left");
        input.wheel = held->wheel();
    }
    layer->begin(canvas, input);
    // a panel starts under its area's header, which a tabbed area showing a panel has none of
    const float header = renderer_->barHeight();
    for (const view::AreaLayout::Area& area : layout.areas()) {
        const float top = control::chrome::Area::headed(area) ? header : 0.0F;
        const glm::vec4 region(area.content.x, area.content.y + top, area.content.z, area.content.w - top);
        const view::AreaLayout::Editor& editor = area.editor();
        if (region.z <= 0.0F || region.w <= 0.0F) {
            continue;
        }
        panels_.draw({ .ui = layer, .layout = &layout, .editor = &editor, .region = region });
    }
    layer->end();
    if (pointer != nullptr) {
        pointer->settle();
    }
}

/**
 **/
control::GraphEditor::Navigate Controller::graphNavigation() const {
    // a graph moves its view by the camera move in force, as an orthographic view does
    switch (toolset_.camera->mode()) {
        case tool::CameraControl::CAMERA_MODE_TRUCK:
            return control::GraphEditor::Navigate::Pan;
        case tool::CameraControl::CAMERA_MODE_ZOOM:
        case tool::CameraControl::CAMERA_MODE_DOLLY:
            return control::GraphEditor::Navigate::Zoom;
        // turning the camera has no meaning in a graph, so a drag there moves a key
        case tool::CameraControl::CAMERA_MODE_PAN:
        case tool::CameraControl::CAMERA_MODE_PITCH:
        case tool::CameraControl::CAMERA_MODE_NONE:
            break;
    }
    return control::GraphEditor::Navigate::None;
}

/**
 **/
control::chrome::TopBar::State Controller::topState() const {
    control::chrome::TopBar::State state{ .workspaces = {}, .shown = workspaces_.shown(),
        .project = document_->project()->directory().filename().string(), .dirty = document_->dirty() };
    for (const boost::json::object& workspace : workspaces_.workspaces()->all()) {
        state.workspaces.emplace_back(v3d::asset::readString(workspace, "name").value_or(std::string()));
    }
    return state;
}

/**
 **/
void Controller::openSearch() {
    std::vector<boost::shared_ptr<v3d::ui::component::menu::Bar>> bars{ menu_ };
    // an area's commands are on its header, and run from the search they act on the area a key
    // acts on: the active area of the window the keyboard is in
    const app::Places::Placed at = places_.placeOf(v3d::event::Event());
    const auto opened = std::ranges::find(windows_.opened(), at.layout, &Windows::Opened::layout);
    const boost::shared_ptr<v3d::ui::Interface> ui = opened != windows_.opened().end() ? opened->ui : shell_.ui();
    if (at.area < at.layout->areas().size()) {
        const boost::shared_ptr<v3d::ui::Container> area = ui->container(control::chrome::Area::name(at.layout->areas()[at.area].id));
        // a tabbed area's own menu is on its strip, and its header holds only its view's
        for (const char* holding : { "strip-menu", "header" }) {
            const boost::shared_ptr<v3d::ui::component::menu::Bar> bar =
                area ? boost::dynamic_pointer_cast<v3d::ui::component::menu::Bar>(area->get(holding)) : nullptr;
            if (bar) {
                bars.push_back(bar);
            }
        }
    }
    std::vector<control::CommandSearch::Entry> entries = control::CommandSearch::catalogue(bars);
    for (control::CommandSearch::Entry& entry : entries) {
        entry.shortcut = shell_.screen()->shortcut(entry.command);
    }
    search_->open(entries);
}

/**
 **/
void Controller::runSearch() {
    const std::optional<v3d::event::Event> command = search_->chosen();
    search_->close();
    if (command && !commands().invoke(*command)) {
        std::ignore = reporter_.refuse("nothing runs " + command->str());
    }
}

/**
 **/
control::chrome::Status Controller::status() const {
    control::chrome::Status made;
    const boost::shared_ptr<view::ViewPort> view = places_.activeView();
    const bool perspective = view && view->camera() && !view->camera()->orthographic();
    made.buttons = control::chrome::StatusBar::buttons(*toolset_.camera, *toolset_.transform, *toolset_.select, perspective);
    made.selection = control::chrome::StatusBar::selection(*document_->scene(), toolset_.select->mask());
    made.frame = control::chrome::StatusBar::frame(document_->scene()->timeline());
    made.rate = control::chrome::StatusBar::rate(statistics().mean());
    made.health = control::chrome::StatusBar::health({ .mean = statistics().mean(), .refresh = window()->refreshRate() });
    return made;
}

/**
 **/
bool Controller::quitRequested() {
    // Escape while a divider is held puts the divider back rather than quitting
    if (places_.pointer && places_.pointer->cancel()) {
        syncPointerShape();
        return false;
    }
    if (!document_ || !document_->dirty()) {
        return true;
    }
    // a second close while the question is up would replace it, and lose what the first one
    // was asking for
    if (prompt_ && prompt_->visible()) {
        return false;
    }
    files_.askBeforeDiscarding([this]() { quit(); });
    return false;
}

/**
 **/
bool Controller::onEvent(const SDL_Event& event) {
    // the search takes its keys before the ui and the bindings, so Escape closes it rather than
    // quitting, while closing the window still quits
    if (search_ && search_->visible() && event.type == SDL_EVENT_KEY_DOWN) {
        if (event.key.key == SDLK_UP || event.key.key == SDLK_DOWN) {
            search_->step(event.key.key == SDLK_UP ? -1 : 1);
            return true;
        }
        if (event.key.key == SDLK_ESCAPE) {
            search_->close();
            return true;
        }
    }
    // while a console's line holds the keyboard, the up and down arrows step through the lines
    // run before
    if (console_ && console_->typing() && event.type == SDL_EVENT_KEY_DOWN && (event.key.key == SDLK_UP || event.key.key == SDLK_DOWN)) {
        console_->recall(event.key.key == SDLK_UP ? -1 : 1);
        return true;
    }
    // a key or text goes to the ui of the window it was typed in
    std::uint32_t typed = 0;
    switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            typed = event.key.windowID;
            break;
        case SDL_EVENT_TEXT_INPUT:
            typed = event.text.windowID;
            break;
        case SDL_EVENT_TEXT_EDITING:
            typed = event.edit.windowID;
            break;
        default:
            return uiKeys_ && uiKeys_->event(event);
    }
    if (v3d::ui::shell::Keyboard* keys = windows_.typed(typed)) {
        return keys->event(event);
    }
    return uiKeys_ && uiKeys_->event(event);
}

/**
 **/
void Controller::layoutViews(int width, int height) {
    if (!places_.pointer) {
        return;
    }
    // the menu bar and the toolbars cover strips along the top and the left, the status bar
    // one along the foot, and the views divide what is left
    const glm::vec2 inset = renderer_ ? renderer_->insets() : glm::vec2(0.0F, 0.0F);
    const float foot = renderer_ ? renderer_->barHeight() : 0.0F;
    places_.pointer->resize(glm::vec4(inset.x, inset.y,
        std::max(0.0F, static_cast<float>(width) - inset.x),
        std::max(0.0F, static_cast<float>(height) - inset.y - foot)));
}

/**
 **/
std::expected<void, v3d::type::Failure> Controller::render() {
    // the gaps and the reach follow the ui's scale, so a change of scale divides the window again
    const float scale = renderer_->scale();
    if (scale != metricsScale_) {
        metricsScale_ = scale;
        places_.layout->metrics({ .gap = std::max(1.0F, std::round(view::AreaLayout::Metrics::GAP * scale)),
            .reach = view::AreaLayout::Metrics::REACH * scale, .least = view::AreaLayout::Metrics::LEAST * scale,
            .strip = renderer_->barHeight() });
        layoutViews(window()->width(), window()->height());
    }
    if (search_) {
        search_->sync();
    }
    // the menus' labels are drawn again where the last frame laid them
    if (topBar_ && menu_ && menu_->count() > 0) {
        const v3d::type::geometry::Bound2D last = menu_->bound(menu_->count() - 1);
        const float end = last.position().x + last.size().x;
        control::chrome::TopBar::State top = topState();
        top.searchKey = shell_.screen()->shortcut(v3d::event::Event("search::open"));
        topBar_->sync(top, glm::vec4(end, menu_->position().y, static_cast<float>(window()->width()) - end, renderer_->barHeight()));
    }
    syncCameras();
    // between frames, so a header is never built again while a press on it is being handled
    if (chrome_) {
        chrome_->restoreKey(shell_.screen()->shortcut(v3d::event::Event("area::maximise")));
        chrome_->sync(*places_.views, toolset_.select->mask(), renderer_->barHeight(), places_.pointer ? places_.pointer->activeArea() : 0,
            renderer_->frameLine());
    }
    windows_.sync(shell_.screen()->shortcut(v3d::event::Event("area::maximise")), toolset_.select->mask());
    renderer_->status(status());
    return renderer_->draw();
}

/**
 **/
bool Controller::release() {
    workspaces_.record();
    if (document_) {
        document_->close();
    }
    // each window's keyboard, the editor's own and each opened one's, lets go of its screen's
    // layer before the renderer releases the screen
    windows_.release();
    uiKeys_.reset();
    // a render's thread and a batch's are waited for, before anything they report to goes
    if (renderView_) {
        renderView_->release();
    }
    if (rendered_) {
        rendered_->release();
    }
    // the screen draws through the renderer, so it goes first
    shell_.release();
    if (renderer_) {
        // the device has to be idle before the window it presents to is destroyed
        renderer_->shutdown();
    }
    return true;
}

/**
 **/
bool Controller::tick(unsigned int delta) {
    if (document_) {
        document_->tick(delta);
    }
    // a render view's buttons send what the Render menu does, after the frame that drew them
    const control::RenderView::Asked asked = renderView_ ? renderView_->asked() : control::RenderView::Asked::Nothing;
    if (asked != control::RenderView::Asked::Nothing) {
        commands().invoke(v3d::event::Event(asked == control::RenderView::Asked::Render ? "render::view" : "render::stop"));
    }
    if (renderView_ && places_.activeView() && places_.activeView()->camera()) {
        renderView_->tick(*document_->scene(), view::shot(*document_->scene(), *places_.activeView()), renderChannels(), std::chrono::milliseconds(delta));
    }
    if (renderView_) {
        syncCaption();
    }
    if (rendered_ && document_) {
        std::vector<boost::shared_ptr<view::ViewPort>> shown = places_.views->shown();
        for (const Windows::Opened& opened : windows_.opened()) {
            shown.insert(shown.end(), opened.views->shown().begin(), opened.views->shown().end());
        }
        rendered_->tick(*document_->scene(), shown);
    }
    return Engine::tick(delta);
}

/**
 **/
bool Controller::simulate(float step) {
    if (playback_) {
        const bool playing = playback_->playing();
        playback_->simulate(step);
        if (playing) {
            syncCaption();
        }
    }
    return Engine::simulate(step);
}

/**
 **/
void Controller::handleResize(const v3d::event::kind::WindowResize& event) {
    // an opened window reads its size each frame it is drawn
    if (!ownWindow(event.window())) {
        return;
    }
    layoutViews(event.width(), event.height());
}

/**
 **/
void Controller::handleMotion(const v3d::event::kind::MouseMotion& event) {
    if (const Windows::Opened* opened = windows_.find(event.window())) {
        opened->pointer->motion(event.position(), event.modifiers().ctrl);
        syncPointerShape();
        return;
    }
    if (places_.pointer && ownWindow(event.window())) {
        places_.pointer->motion(event.position(), event.modifiers().ctrl);
        syncPointerShape();
    }
}

/**
 **/
void Controller::handleButton(const v3d::event::kind::MouseButton& event) {
    if (!ownWindow(event.window())) {
        return;
    }
    if (event.button() == "left") {
        clicks_ = event.clicks();
    } else if (event.button() == "right" && event.pressed() && places_.pointer && places_.pointer->cancel()) {
        syncPointerShape();
    }
}

/**
 **/
std::vector<control::RenderView::Channel> Controller::renderChannels() const {
    std::vector<control::RenderView::Channel> channels;
    const auto held = [&channels](const view::AreaLayout& layout) {
        for (const view::AreaLayout::Area& area : layout.areas()) {
            if (area.editor().kind == control::RenderView::KIND) {
                channels.push_back(control::RenderView::channelOf(area.editor().state));
            }
        }
    };
    held(*places_.layout);
    for (const Windows::Opened& each : windows_.opened()) {
        held(*each.layout);
    }
    return channels;
}

/**
 **/
void Controller::drawOpened(v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas, std::uint32_t window) {
    if (const Windows::Opened* opened = windows_.find(window)) {
        drawAreas(layer, canvas, *opened->layout, opened->pointer.get(), window);
    }
}

/**
 **/
void Controller::shapePointer(v3d::window::Window* window, const control::chrome::Pointer& pointer) {
    const std::optional<view::AreaLayout::Divider> lit = pointer.lit();
    if (!lit) {
        window->pointer(v3d::window::Window::Pointer::Arrow);
        return;
    }
    // a divider between stacked areas moves up and down
    window->pointer(lit->across ? v3d::window::Window::Pointer::Rows : v3d::window::Window::Pointer::Columns);
}

/**
 **/
bool Controller::ownWindow(std::uint32_t window) const {
    return window == 0 || !this->window() || window == this->window()->id();
}

/**
 **/
void Controller::handleClose(const v3d::event::kind::WindowClose& event) {
    windows_.close(event.window());
}

};  // namespace v3d::editor
