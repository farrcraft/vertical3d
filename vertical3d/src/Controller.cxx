/*
 * Vertical3D
 * Copyright(c) 2026 Joshua Farr(josh@farrcraft.com)
 */

#include "Controller.h"

#include <api/asset/Json.h>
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
#include <api/ui/component/menu/Menu.h>
#include <api/ui/component/menu/Type.h>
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
#include <vertical3d/src/store/Project.h>
#include <vertical3d/src/tool/CameraControl.h>
#include <vertical3d/src/tool/CameraLock.h>
#include <vertical3d/src/tool/Router.h>
#include <vertical3d/src/tool/Select.h>
#include <vertical3d/src/tool/Transform.h>
#include <vertical3d/src/view/AreaLayout.h>
#include <vertical3d/src/view/AreaViews.h>
#include <vertical3d/src/view/AxisEnd.h>
#include <vertical3d/src/view/Shading.h>
#include <vertical3d/src/view/Through.h>
#include <vertical3d/src/view/RenderedViews.h>
#include <vertical3d/src/view/ViewOverlay.h>
#include <vertical3d/src/view/ViewPort.h>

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
shell_(this, shellOptions()),
table_(&commands(), [this]() { commandRan(); }),
scripting_(&table_),
edits_(context_),
toolCommands_(context_),
viewCommands_(context_),
areaCommands_(context_),
workspaces_(&context_),
files_(context_, &workspaces_),
playbackCommands_(context_),
renderCommands_(context_) {
    context_.path = path;
    context_.areasChanged = [this]() { areasChanged(); };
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
        context_.prompt->open("Vertical|3D " + std::string(v3d::version::text()), { { "Close", {} } }, {});
    });
    table_.press("search::run", [this]() { runSearch(); });
    table_.hold("view::drag", [this](const v3d::event::Event& event) {
        // the press goes to the pointer over the window the cursor is in
        const v3d::input::MouseState* held = mouse();
        const std::uint32_t in = held != nullptr ? held->window() : 0;
        const auto opened = std::ranges::find_if(opened_, [in](const Opened& each) { return each.window->id() == in; });
        const boost::shared_ptr<control::chrome::Pointer> pointer = opened != opened_.end() ? opened->pointer : context_.pointer;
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
    context_.logger = logger();
    context_.settings = settings();
    context_.keptWindows = [this]() { return keptWindows(); };
    context_.keyed = [this]() { return keyed(); };
    context_.reopen = [this](const boost::json::array& windows) { reopenWindows(windows); };
    if (std::expected<void, v3d::type::Failure> built = buildDocument(); !built) {
        return built;
    }
    if (std::expected<void, v3d::type::Failure> started = workspaces_.start(document(view::AreaLayout::DOCUMENT)); !started) {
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
    renderer_->pointer(context_.pointer);
    reportCommands();

    layoutViews(window()->width(), window()->height());
    // the windows the first workspace keeps open once there is a ui to give them
    const boost::json::array pending = std::exchange(pendingWindows_, boost::json::array());
    reopenWindows(pending);
    syncUi();
    syncCaption();
    logger()->get()->info("{} with {} areas", context_.layout->name(), context_.layout->areas().size());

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
    context_.document = boost::make_shared<document::Document>(logger(),
        boost::filesystem::path(documents.empty() ? context_.path : documents) / "project");
    context_.playback = boost::make_shared<control::Playback>(context_.document);
    context_.profiles = boost::make_shared<v3d::engine::CameraProfiles>(logger());
    const boost::json::object* cameras = document(v3d::engine::CameraProfiles::DOCUMENT);
    if (cameras == nullptr) {
        return v3d::type::fail("the editor has no camera config, so its views would have no cameras");
    }
    return context_.profiles->load(*cameras);
}

/**
 **/
std::expected<void, v3d::type::Failure> Controller::buildViews() {
    context_.views = boost::make_shared<view::AreaViews>(context_.layout, [this](const view::AreaLayout::Editor& editor) { return makeView(editor); });
    return context_.views->sync();
}

/**
 **/
view::AreaViews::Made Controller::makeView(const view::AreaLayout::Editor& editor) const {
    const std::optional<std::string> camera = v3d::asset::readString(editor.state, "camera");
    // a view that follows the scene's camera starts as a free perspective view
    const bool follows = camera == view::SCENE_CAMERA;
    const std::string profile = follows ? std::string(view::ViewPort::FREE_VIEW) : camera.value_or(std::string());
    if (!context_.profiles->has(profile)) {
        return v3d::type::fail(profile.empty() ? "it names no camera profile" : "it names the camera profile " + profile + ", which does not exist");
    }
    // the name is the view's pass name, so the editor's id keeps two views of a profile apart
    boost::shared_ptr<view::ViewPort> made = boost::make_shared<view::ViewPort>(profile + " " + std::to_string(editor.id), context_.profiles->get(profile));
    made->through({ .camera = v3d::asset::readInt(editor.state, "through").value_or(0), .scene = follows,
        .locked = v3d::asset::readBool(editor.state, "locked").value_or(false) });
    // the view starts in the shading its state names, as the Shading workspace's view names smooth
    made->display().shading = view::shading(v3d::asset::readString(editor.state, "shading").value_or("")).value_or(view::Shading::Flat);
    made->display().pixelSize = static_cast<unsigned int>(std::clamp(v3d::asset::readInt(editor.state, "pixelSize").value_or(1), 1, MOST_PIXELS));
    return made;
}

/**
 **/
void Controller::buildTools() {
    const boost::shared_ptr<scene::Scene>& scene = context_.document->scene();
    context_.cameraTool = boost::make_shared<tool::CameraControl>();
    cameraLock_ = boost::make_shared<tool::CameraLock>(context_.document->history());
    context_.cameraTool->watch([this](view::ViewPort& view, tool::CameraControl::Navigated what) { navigated(view, what); });
    context_.selectTool = boost::make_shared<tool::Select>(scene, logger());
    context_.transformTool = boost::make_shared<tool::Transform>(scene, logger());
    context_.transformTool->commands(context_.document->history());
    tools_ = boost::make_shared<tool::Router>();
    tools_->add(context_.cameraTool);
    tools_->add(context_.transformTool);
    tools_->add(context_.selectTool);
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
    outliner_.icons([this](const std::string& source) { return renderer_->image(source); });
    outliner_.eye([this](const boost::shared_ptr<scene::item::Item>& item) {
        std::ignore = context_.report(item->shown().views ? context_.document->hide({ item }) : context_.document->show({ item }));
    });
    renderer_->views(context_.views);
    renderer_->scene(context_.document->scene());
    renderer_->transformTool(context_.transformTool);
    renderer_->selectTool(context_.selectTool);
    context_.notices = boost::make_shared<control::chrome::Notices>();
    context_.journal = table_.journal();
    renderer_->notices(context_.notices);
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
    properties_ = boost::make_shared<control::PropertiesEditor>(context_.document->history());
    context_.timeline = boost::make_shared<control::TimelineEditor>(context_.document, context_.playback,
        [this](const document::Outcome& outcome) { std::ignore = context_.report(outcome); });
    context_.timeline->icons([this](const std::string& source) { return renderer_->image(source); });
    context_.timeline->shortcuts([this](const std::string& command) { return shell_.screen()->shortcut(v3d::event::Event(command)); });
    console_ = boost::make_shared<control::ConsoleEditor>(table_.journal(), [this](const std::string& line) { scripting_.line(line); });
    graph_ = boost::make_shared<control::GraphEditor>(context_.document, [this](const document::Outcome& outcome) { std::ignore = context_.report(outcome); });
    renderSettings_ = boost::make_shared<control::RenderSettingsEditor>(context_.document,
        [this](const document::Outcome& outcome) { std::ignore = context_.report(outcome); });
    renderer_->panels([this](v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas) { drawPanels(layer, canvas); });
    renderer_->opened([this](v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas, std::uint32_t window) {
        drawOpened(layer, canvas, window);
    });
    context_.window = [this](std::string_view kind) { return openWindow(kind); };
    context_.chooser = boost::make_shared<v3d::ui::shell::FileChooser>(vgui);
    context_.prompt = boost::make_shared<v3d::ui::shell::Prompt>(vgui);
    search_ = boost::make_shared<control::CommandSearch>(vgui);
    topBar_ = boost::make_shared<control::chrome::TopBar>(vgui, firstDialog, renderer_->type(),
        [this](const boost::shared_ptr<v3d::ui::Component>& component) { renderer_->resolve(component); });
    // moya.exe is built beside the editor
    context_.renderView = boost::make_shared<control::RenderView>(boost::make_shared<render::MoyaDelegate>(logger()),
        boost::make_shared<render::Batch>(logger(), boost::filesystem::path(context_.path) / MOYA),
        [this](const std::string& slot, const boost::shared_ptr<v3d::image::Image>& image) { return renderer_->picture(slot, image); });
    rendered_ = boost::make_shared<view::RenderedViews>([this] { return boost::make_shared<render::MoyaDelegate>(logger()); },
        [this](const std::string& view, const boost::shared_ptr<v3d::image::Image>& image) { renderer_->picture(view, image); });
    return findBars(vgui);
}

/**
 **/
void Controller::buildPointer(const boost::shared_ptr<v3d::ui::Interface>& vgui) {
    // the ui hit-tests the cursor before the app, in the order its own strips are drawn.
    // The text measure is the renderer's, so a press inside a text box places the caret
    // on the character drawn under the pointer
    const boost::shared_ptr<v3d::ui::input::Cursor> cursor =
        boost::make_shared<v3d::ui::input::Cursor>(vgui, dispatcher(), renderer_->type());
    context_.pointer = boost::make_shared<control::chrome::Pointer>(cursor, context_.views, tools_, [this](const boost::shared_ptr<view::ViewPort>&) {
        // the show flags a check item draws are the active view's
        syncUi();
    });
    context_.pointer->tabs([this](const glm::vec2& point) { return chrome_ ? chrome_->tabAt(point) : std::nullopt; });
    // a press on a ball of a view's gizmo turns its camera to look down that axis
    context_.pointer->controls([this](const glm::vec2& point) {
        const boost::shared_ptr<view::ViewPort> view = context_.views->of(context_.layout->areaAt(point.x, point.y));
        const std::optional<view::AxisEnd> end = view ? gizmoAt(*view, renderer_->overlay(), point) : std::nullopt;
        if (!end) {
            return false;
        }
        turn(*view, *end);
        syncUi();
        return true;
    });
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
                        const std::size_t editor = layout->areas()[area].editor().id;
                        layout->set(editor, "camera", boost::json::string(view::ViewPort::FREE_VIEW));
                        layout->set(editor, "through", 0);
                        layout->set(editor, "locked", false);
                    }
                }
            };
            free(context_.layout, context_.views);
            for (const Opened& opened : opened_) {
                free(opened.layout, opened.views);
            }
            break;
        }
        case tool::CameraControl::Navigated::Moved:
            cameraLock_->moved(context_.document->scene(), view);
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
    const control::chrome::Area::Cameras cameras = control::chrome::Area::of(*context_.document->scene());
    if (chrome_) {
        chrome_->cameras(cameras);
    }
    for (const Opened& opened : opened_) {
        opened.chrome->cameras(cameras);
    }
    const boost::shared_ptr<v3d::ui::component::menu::Item> front = menu_ ? menu_->find("view::camera::front") : nullptr;
    const boost::shared_ptr<v3d::ui::component::menu::Menu> owner = front ? front->menu().lock() : nullptr;
    if (!owner) {
        return;
    }
    if (viewCameras_ != cameras) {
        if (!cameraItems_) {
            cameraItems_ = owner->count();
        }
        owner->removeFrom(*cameraItems_);
        if (!cameras.empty()) {
            owner->addItem(boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Separator, std::string()));
        }
        // an item with no area acts on the active view
        for (const control::chrome::Area::SceneCamera& camera : cameras) {
            const boost::shared_ptr<v3d::ui::component::menu::Item> item =
                boost::make_shared<v3d::ui::component::menu::Item>(v3d::ui::component::menu::ItemType::Radio, camera.name);
            item->menu(owner);
            v3d::event::Event event("camera::scene", front->event().context());
            event.data(std::to_string(camera.id));
            item->event(event);
            owner->addItem(item);
        }
        viewCameras_ = cameras;
    }
    const boost::shared_ptr<view::ViewPort> active = context_.activeView();
    control::chrome::Area::checkCamera(owner.get(), active ? active->looking() : 0);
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

    // the View menu marks the active view's state, as each header marks its own view's
    if (const boost::shared_ptr<view::ViewPort> activeView = context_.activeView()) {
        for (const auto& [command, on] : control::chrome::Area::marks(*activeView)) {
            mark(command, on);
        }
    }

    for (const auto& [command, on] : control::chrome::Area::marks(context_.selectTool->mask())) {
        mark(command, on);
    }
    const tool::CameraControl::CameraMode latched = context_.cameraTool->latched();
    mark("camera::truck", latched == tool::CameraControl::CAMERA_MODE_TRUCK);
    mark("camera::dolly", latched == tool::CameraControl::CAMERA_MODE_DOLLY);
    mark("camera::zoom", latched == tool::CameraControl::CAMERA_MODE_ZOOM);
    mark("camera::pan", latched == tool::CameraControl::CAMERA_MODE_PAN);
    mark("camera::pitch", latched == tool::CameraControl::CAMERA_MODE_PITCH);

    mark("timeline::auto_key", context_.document->scene()->timeline().autoKey);

    const tool::Transform::Mode mode = context_.transformTool->mode();
    mark("transform::select", mode == tool::Transform::Mode::None);
    mark("transform::translate", mode == tool::Transform::Mode::Translate);
    mark("transform::rotate", mode == tool::Transform::Mode::Rotate);
    mark("transform::scale", mode == tool::Transform::Mode::Scale);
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
    const boost::shared_ptr<document::Document>& document = context_.document;
    if (!document) {
        return;
    }
    std::string caption = "Vertical|3D - " + document->project()->directory().filename().string() +
        (document->dirty() ? " *" : "") + " - frame " + std::to_string(document->scene()->timeline().frame);
    const render::Batch::Status batch = context_.renderView ? context_.renderView->batchStatus() : render::Batch::Status();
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
    if (context_.pointer) {
        shapePointer(window().get(), *context_.pointer);
    }
    for (const Opened& opened : opened_) {
        shapePointer(opened.window.get(), *opened.pointer);
    }
}

/**
 **/
void Controller::areasChanged() {
    if (context_.pointer) {
        context_.pointer->place();
    }
    for (const Opened& opened : opened_) {
        std::ignore = opened.views->sync();  // checked: the window's views were made when it opened
        opened.pointer->place();
    }
    syncPointerShape();
}

/**
 **/
void Controller::drawPanels(v3d::ui::Immediate* layer, v3d::render::realtime::canvas::Canvas* canvas) {
    drawAreas(layer, canvas, *context_.layout, context_.pointer.get(), window() ? window()->id() : 0);
    // an outliner keeps its folds while any window shows it
    std::vector<std::size_t> outliners;
    const auto held = [&outliners](const view::AreaLayout& layout) {
        for (const view::AreaLayout::Area& area : layout.areas()) {
            for (const view::AreaLayout::Editor& editor : area.editors) {
                if (editor.kind == control::Outliner::KIND) {
                    outliners.push_back(editor.id);
                }
            }
        }
    };
    held(*context_.layout);
    for (const Opened& opened : opened_) {
        held(*opened.layout);
    }
    outliner_.keep(outliners);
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
    const control::GraphEditor::Navigate navigate = graphNavigation();
    control::RenderView::Asked asked = control::RenderView::Asked::Nothing;
    for (const view::AreaLayout::Area& area : layout.areas()) {
        const float top = control::chrome::Area::headed(area) ? header : 0.0F;
        const glm::vec4 region(area.content.x, area.content.y + top, area.content.z, area.content.w - top);
        const view::AreaLayout::Editor& editor = area.editor();
        if (region.z <= 0.0F || region.w <= 0.0F) {
            continue;
        }
        if (editor.kind == control::Outliner::KIND) {
            outliner_.draw(layer, context_.document->scene().get(), editor.id, region, context_.selectTool->adding());
        } else if (editor.kind == control::PropertiesEditor::KIND) {
            properties_->draw(layer, context_.document->scene(), editor.id, region);
        } else if (editor.kind == control::TimelineEditor::KIND && context_.timeline) {
            context_.timeline->draw(layer, editor.id, region);
        } else if (editor.kind == control::GraphEditor::KIND && graph_) {
            graph_->draw(layer, editor.id, region, navigate);
        } else if (editor.kind == control::ConsoleEditor::KIND && console_) {
            console_->draw(layer, editor.id, region);
        } else if (editor.kind == control::RenderView::KIND && context_.renderView) {
            asked = std::max(asked, drawRenderView(layer, layout, editor, region));
        } else if (editor.kind == control::RenderSettingsEditor::KIND && renderSettings_) {
            renderSettings_->draw(layer, editor.id, region);
        }
    }
    layer->end();
    asked_ = std::max(asked_, asked);
    if (pointer != nullptr) {
        pointer->settle();
    }
}

/**
 **/
control::RenderView::Asked Controller::drawRenderView(v3d::ui::Immediate* layer, view::AreaLayout& layout, const view::AreaLayout::Editor& editor,
    const glm::vec4& region) {
    // the channel is kept in the editor's state, so a saved workspace keeps it
    const control::RenderView::Channel was = control::RenderView::channelOf(editor.state);
    control::RenderView::Channel channel = was;
    const control::RenderView::Asked asked = context_.renderView->draw(layer, editor.id, region, &channel);
    if (channel != was) {
        layout.set(editor.id, control::RenderView::CHANNEL, boost::json::string(control::RenderView::name(channel)));
    }
    return asked;
}

/**
 **/
control::GraphEditor::Navigate Controller::graphNavigation() const {
    // a graph moves its view by the camera move in force, as an orthographic view does
    switch (context_.cameraTool->mode()) {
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
        .project = context_.document->project()->directory().filename().string(), .dirty = context_.document->dirty() };
    for (const boost::json::object& workspace : context_.workspaces->all()) {
        state.workspaces.emplace_back(v3d::asset::readString(workspace, "name").value_or(std::string()));
    }
    return state;
}

/**
 **/
void Controller::openSearch() {
    std::vector<boost::shared_ptr<v3d::ui::component::menu::Bar>> bars{ menu_ };
    // an area's commands are on its header, and run from the search they act on the active area
    const std::size_t active = context_.areaOf(v3d::event::Event());
    if (active < context_.layout->areas().size()) {
        const boost::shared_ptr<v3d::ui::Container> area = shell_.ui()->container(control::chrome::Area::name(context_.layout->areas()[active].id));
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
        std::ignore = context_.refuse("nothing runs " + command->str());
    }
}

/**
 **/
control::chrome::Status Controller::status() const {
    control::chrome::Status made;
    const boost::shared_ptr<view::ViewPort> view = context_.activeView();
    const bool perspective = view && view->camera() && !view->camera()->orthographic();
    made.buttons = control::chrome::StatusBar::buttons(*context_.cameraTool, *context_.transformTool, *context_.selectTool, perspective);
    made.selection = control::chrome::StatusBar::selection(*context_.document->scene(), context_.selectTool->mask());
    made.frame = control::chrome::StatusBar::frame(context_.document->scene()->timeline());
    made.rate = control::chrome::StatusBar::rate(statistics().mean());
    made.health = control::chrome::StatusBar::health({ .mean = statistics().mean(), .refresh = window()->refreshRate() });
    return made;
}

/**
 **/
bool Controller::quitRequested() {
    // Escape while a divider is held puts the divider back rather than quitting
    if (context_.pointer && context_.pointer->cancel()) {
        syncPointerShape();
        return false;
    }
    if (!context_.document || !context_.document->dirty()) {
        return true;
    }
    // a second close while the question is up would replace it, and lose what the first one
    // was asking for
    if (context_.prompt && context_.prompt->visible()) {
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
    keyWindow_ = typed;
    const auto opened = std::ranges::find_if(opened_, [typed](const Opened& each) { return each.window->id() == typed; });
    if (opened != opened_.end()) {
        return opened->keys && opened->keys->event(event);
    }
    return uiKeys_ && uiKeys_->event(event);
}

/**
 **/
void Controller::layoutViews(int width, int height) {
    if (!context_.pointer) {
        return;
    }
    // the menu bar and the toolbars cover strips along the top and the left, the status bar
    // one along the foot, and the views divide what is left
    const glm::vec2 inset = renderer_ ? renderer_->insets() : glm::vec2(0.0F, 0.0F);
    const float foot = renderer_ ? renderer_->barHeight() : 0.0F;
    context_.pointer->resize(glm::vec4(inset.x, inset.y,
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
        context_.layout->metrics({ .gap = std::max(1.0F, std::round(view::AreaLayout::Metrics::GAP * scale)),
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
        chrome_->sync(*context_.views, context_.selectTool->mask(), renderer_->barHeight(), context_.pointer ? context_.pointer->activeArea() : 0,
            renderer_->frameLine());
    }
    syncOpened();
    renderer_->status(status());
    return renderer_->draw();
}

/**
 **/
bool Controller::release() {
    workspaces_.record();
    if (context_.document) {
        context_.document->close();
    }
    // each window's keyboard, the editor's own and each opened one's, lets go of its screen's
    // layer before the renderer releases the screen
    for (Opened& opened : opened_) {
        opened.keys.reset();
    }
    uiKeys_.reset();
    // a render's thread and a batch's are waited for, before anything they report to goes
    if (context_.renderView) {
        context_.renderView->release();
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
    if (context_.document) {
        context_.document->tick(delta);
    }
    // a render view's buttons send what the Render menu does, after the frame that drew them
    const control::RenderView::Asked asked = std::exchange(asked_, control::RenderView::Asked::Nothing);
    if (asked != control::RenderView::Asked::Nothing) {
        commands().invoke(v3d::event::Event(asked == control::RenderView::Asked::Render ? "render::view" : "render::stop"));
    }
    if (context_.renderView && context_.activeView() && context_.activeView()->camera()) {
        context_.renderView->tick(*context_.document->scene(), context_.shot(), renderChannels(), std::chrono::milliseconds(delta));
    }
    if (context_.renderView) {
        syncCaption();
    }
    if (rendered_ && context_.document) {
        std::vector<boost::shared_ptr<view::ViewPort>> shown = context_.views->shown();
        for (const Opened& opened : opened_) {
            shown.insert(shown.end(), opened.views->shown().begin(), opened.views->shown().end());
        }
        rendered_->tick(*context_.document->scene(), shown);
    }
    return Engine::tick(delta);
}

/**
 **/
bool Controller::simulate(float step) {
    if (context_.playback) {
        const bool playing = context_.playback->playing();
        context_.playback->simulate(step);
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
    const auto opened = std::ranges::find_if(opened_, [&event](const Opened& each) { return each.window->id() == event.window(); });
    if (opened != opened_.end()) {
        opened->pointer->motion(event.position(), event.modifiers().ctrl);
        syncPointerShape();
        return;
    }
    if (context_.pointer && ownWindow(event.window())) {
        context_.pointer->motion(event.position(), event.modifiers().ctrl);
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
    } else if (event.button() == "right" && event.pressed() && context_.pointer && context_.pointer->cancel()) {
        syncPointerShape();
    }
}

};  // namespace v3d::editor
