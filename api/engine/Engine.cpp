/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#include "Engine.h"

#include <api/asset/File.h>
#include <api/asset/Manager.h>
#include <api/asset/Manifest.h>
#include <api/asset/kind/Json.h>
#include <api/event/Bindings.h>
#include <api/event/Chord.h>
#include <api/event/Modifiers.h>
#include <api/event/Router.h>
#include <api/event/Event.h>
#include <api/event/kind/DisplayScale.h>
#include <api/event/kind/WindowClose.h>
#include <api/event/kind/WindowFocus.h>
#include <api/event/kind/WindowResize.h>
#include <api/image/Icon.h>
#include <api/image/Image.h>
#include <api/input/DeviceType.h>
#include <api/input/Devices.h>
#include <api/input/KeyState.h>
#include <api/input/Keyboard.h>
#include <api/input/Mouse.h>
#include <api/input/MouseState.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Application.h"
#include "Feature.h"
#include "Identity.h"
#include "Launch.h"
#include "Settings.h"
#include "Statistics.h"
#include "WindowSize.h"

#include <boost/filesystem.hpp>
#include <boost/json.hpp>
#include <boost/make_shared.hpp>

namespace v3d::engine {

boost::json::array Engine::saveBindings(const std::vector<v3d::event::Bindings::Override>& overrides) {
    boost::json::array saved;
    for (const v3d::event::Bindings::Override& made : overrides) {
        saved.push_back(boost::json::object{ { "command", made.command }, { "source", made.source }, { "name", made.name } });
    }
    return saved;
}

std::vector<v3d::event::Bindings::Override> Engine::readBindings(const boost::json::value& saved) {
    std::vector<v3d::event::Bindings::Override> overrides;
    if (!saved.is_array()) {
        return overrides;
    }
    for (const boost::json::value& entry : saved.as_array()) {
        const boost::json::object* fields = entry.if_object();
        if (fields == nullptr) {
            continue;
        }
        const boost::json::value* command = fields->if_contains("command");
        const boost::json::value* source = fields->if_contains("source");
        const boost::json::value* name = fields->if_contains("name");
        if (command == nullptr || !command->is_string() || source == nullptr || !source->is_string() ||
            name == nullptr || !name->is_string()) {
            continue;
        }
        overrides.push_back({ .command = std::string(command->as_string()), .source = std::string(source->as_string()),
            .name = std::string(name->as_string()) });
    }
    return overrides;
}

/**
 **/
Engine::Engine(const std::string& appPath) :
    appPath_(appPath),
    needShutdown_(false),
    quitting_(false) {
    // the two commands every app shares, which run while the game is paused. A menu's quit item
    // and a quit key both send "ui::quit", which ends the loop as a closed window does
    commands_.addPress("ui::quit", [this]() { requestQuit(); }, v3d::event::Commands::Paused::Runs);
    commands_.addPress("ui::fullscreen", [this]() {
        if (window_) {
            if (const std::expected<void, v3d::type::Failure> changed = window_->fullscreen(!window_->fullscreen()); !changed) {
                logger_->get()->warn("{}", changed.error().describe());
            }
        }
    }, v3d::event::Commands::Paused::Runs);
}

/**
 **/
void Engine::quit() noexcept {
    quitting_ = true;
}

/**
 **/
void Engine::pause(bool paused) noexcept {
    commands_.pause(paused);
}

/**
 **/
bool Engine::paused() const noexcept {
    return commands_.paused();
}

/**
 **/
bool Engine::quitRequested() {
    return true;
}

/**
 **/
void Engine::requestQuit() {
    if (quitRequested()) {
        quit();
    }
}

/**
 **/
bool Engine::quitting() const noexcept {
    return quitting_;
}

/**
 **/
void Engine::identity(const Identity& identity) {
    identity_ = identity;
}

/**
 **/
const Identity& Engine::identity() const noexcept {
    return identity_;
}

/**
 **/
void Engine::launch(const Launch& launch) {
    launch_ = launch;
}

/**
 **/
const Launch& Engine::launch() const noexcept {
    return launch_;
}

/**
 **/
void Engine::capturer(const Capturer& capturer) {
    capturer_ = capturer;
}

/**
 **/
std::expected<void, v3d::type::Failure> Engine::requestCapture() {
    if (!capturer_) {
        return v3d::type::fail(std::format("Frame {} cannot be captured: nothing that draws took the capture", frames_));
    }
    if (std::expected<void, v3d::type::Failure> requested = capturer_(launch_.capture); !requested) {
        return v3d::type::fail(std::format("Frame {} cannot be captured to {}: {}", frames_, launch_.capture, requested.error().describe()));
    }
    logger_->get()->info("Capturing frame {} to {}", frames_, launch_.capture);
    return {};
}

/**
 **/
const boost::shared_ptr<Settings>& Engine::settings() const noexcept {
    return settings_;
}

/**
 **/
void Engine::loadSettings() {
    if (!identity_.named()) {
        return;
    }
    settings_ = boost::make_shared<Settings>(identity_.organization, identity_.application, logger_);
    // a missing document is a player who changed nothing, and every setting takes its default,
    // as it does when the document cannot be read
    if (const std::expected<bool, v3d::type::Failure> loaded = settings_->load(); !loaded) {
        logger_->get()->warn("{}, so every setting takes its default", loaded.error().describe());
    }
    if (!bindings_) {
        return;
    }
    const boost::json::value* saved = settings_->value(BINDINGS);
    if (saved != nullptr) {
        bindings_->restore(readBindings(*saved));
    }
    // each change is saved as it is made. No exit path is certain to run, and a crash should
    // not lose a rebinding
    bindings_->changed([this]() {
        settings_->set(BINDINGS, boost::json::value(saveBindings(bindings_->overrides())));
        if (const std::expected<void, v3d::type::Failure> saved = settings_->save(); !saved) {
            logger_->get()->warn("{}, so the bindings last only until the app quits", saved.error().describe());
        }
    });
}

/**
 **/
bool Engine::rebind(const std::string& command, const std::string& key) {
    return bindings_ && bindings_->rebind(command, key);
}

boost::shared_ptr<v3d::event::Bindings> Engine::bindings() const noexcept {
    return bindings_;
}

/**
 **/
std::expected<void, v3d::type::Failure> Engine::initialize() {
    logger_ = boost::make_shared<v3d::log::Logger>();
    features_ = features();

    logger_->get()->info("Initializing engine...");

    assetManager_ = boost::make_shared<v3d::asset::Manager>(dataRoots(appPath_, launch_), logger_);

    dispatcher_ = boost::make_shared<entt::dispatcher>();
    router_ = boost::make_shared<v3d::event::Router>(dispatcher_);
    commandListener_ = dispatcher_->sink<v3d::event::Event>().connect<&Engine::command>(*this);

    if (features_.has(Feature::Config)) {
        if (std::expected<void, v3d::type::Failure> loaded = loadConfig(); !loaded) {
            return loaded;
        }
    }
    loadSettings();
    startInput();
    if (features_.has(Feature::Window)) {
        if (std::expected<void, v3d::type::Failure> opened = openWindow(); !opened) {
            return opened;
        }
    }
    if (std::expected<void, v3d::type::Failure> started = start(); !started) {
        return started;
    }
    // a key bound to a command nothing handles does nothing when pressed. Each such binding
    // is reported here, at startup, rather than only when the key is first pressed
    for (const std::string& command : unhandled()) {
        logger_->get()->error("{} is bound to a key, but nothing handles it", command);
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Engine::loadConfig() {
    manifest_ = boost::make_shared<v3d::asset::Manifest>();
    if (const std::expected<void, v3d::type::Failure> listed = manifest_->load(*assetManager_, "config.json"); !listed) {
        return v3d::type::fail("the app's documents are not loaded: " + listed.error().describe());
    }
    // a binding config is optional: an app with none sends no commands from a key
    const boost::shared_ptr<v3d::asset::kind::Json> mappings = manifest_->get(v3d::event::Bindings::DOCUMENT);
    if (mappings) {
        bindings_ = boost::make_shared<v3d::event::Bindings>(router_, logger_,
            [](const v3d::event::Event& source) {
                const std::string_view device = source.context() ? source.context()->name() : std::string_view();
                if (device == "keyboard") {
                    return v3d::input::isKeyName(source.name());
                }
                if (device == "mouse") {
                    return v3d::input::isButtonName(source.name());
                }
                return true;
            });
        if (std::expected<void, v3d::type::Failure> loaded = bindings_->load(mappings->document()); !loaded) {
            return loaded;
        }
    }
    return {};
}

/**
 **/
void Engine::startInput() {
    v3d::input::DeviceTypes devices;
    if (features_.has(Feature::KeyboardInput)) {
        devices |= v3d::input::DeviceType::Keyboard;
    }
    if (features_.has(Feature::MouseInput)) {
        devices |= v3d::input::DeviceType::Mouse;
    }
    if (!devices.empty()) {
        devices_ = boost::make_shared<v3d::input::Devices>(router_, dispatcher_, devices);
    }
}

/**
 **/
std::expected<void, v3d::type::Failure> Engine::openWindow() {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return v3d::type::fail(std::string("SDL's video did not start: ") + SDL_GetError());
    }
    // from here on, shutdown() or ~Engine has to destroy the window and quit SDL
    needShutdown_ = true;

    window_ = boost::make_shared<v3d::window::Window>(logger_);

    // a size of -1 leaves the window at its own default, so an app with no window
    // config, or none carrying dimensions, still gets a window
    int width = -1;
    int height = -1;
    std::optional<std::string> icon;
    if (features_.has(Feature::Config)) {
        const boost::shared_ptr<v3d::asset::kind::Json> windowConfig = manifest_->get(WINDOW_DOCUMENT);
        if (windowConfig) {
            // as with the bindings, a window document that cannot be read stops startup with
            // the reason rather than a throw
            const boost::json::object& doc = windowConfig->document();
            const std::optional<glm::ivec2> size = windowSize(doc);
            if (!size) {
                return v3d::type::fail("the window config needs a window with a whole width and height an int can hold");
            }
            width = size->x;
            height = size->y;
            icon = windowIcon(doc);
        }
    }
    if (std::expected<void, v3d::type::Failure> made = window_->create(glm::ivec2(width, height), presents_); !made) {
        return made;
    }
    if (icon) {
        loadIcon(*icon);
        showIcon(window_.get());
    }
    return {};
}

/**
 **/
void Engine::loadIcon(const std::string& name) {
    const std::optional<std::string> text = v3d::asset::readFile(assetManager_->path(name));
    if (!text) {
        logger_->get()->warn("The window's icon {} could not be read", name);
        return;
    }
    auto drawn = v3d::image::drawIcon(*text);
    if (!drawn) {
        logger_->get()->warn("The window's icon {} cannot be drawn: {}", name, drawn.error().reason);
        return;
    }
    icon_ = std::move(*drawn);
}

/**
 **/
void Engine::showIcon(v3d::window::Window* window) const {
    if (icon_.empty()) {
        return;
    }
    std::vector<v3d::window::Window::Picture> pictures;
    for (const boost::shared_ptr<v3d::image::Image>& image : icon_) {
        const std::size_t bytes = static_cast<std::size_t>(image->width()) * image->height() * 4;
        pictures.push_back({ .side = image->width(), .rgba = std::span<const unsigned char>(image->data(), bytes) });
    }
    window->icon(pictures);
}

/**
 **/
Engine::~Engine() {
    if (needShutdown_) {
        for (const boost::shared_ptr<v3d::window::Window>& added : windows_) {
            added->destroy();
        }
        window_->destroy();
        SDL_Quit();
    }
}

/**
 **/
Features Engine::features() const {
    return Feature::Window | Feature::Config | Feature::KeyboardInput | Feature::MouseInput;
}

/**
 **/
const boost::json::object* Engine::document(std::string_view kind) const {
    if (!manifest_) {
        return nullptr;
    }
    const boost::shared_ptr<v3d::asset::kind::Json> held = manifest_->get(kind);
    return held ? &held->document() : nullptr;
}

/**
 **/
Statistics::Scope Engine::measure(std::string_view name) {
    return statistics_.scope(name);
}

/**
 **/
std::expected<void, v3d::type::Failure> Engine::start() {
    return {};
}

/**
 **/
bool Engine::release() {
    return true;
}

/**
 **/
bool Engine::shutdown() {
    // the app's release() runs once, before the window is destroyed: whatever presents to
    // the window has to wait for the device to go idle while the window still exists
    bool released = true;
    if (!released_) {
        released_ = true;
        // when release() throws, ~Engine destroys the window and quits SDL. ~Engine runs
        // after the app's own members are destroyed, so a renderer still goes before the window
        released = release();
    }
    if (!needShutdown_) {
        return released;
    }
    logger_->get()->info("Shutting down engine...");
    for (const boost::shared_ptr<v3d::window::Window>& added : windows_) {
        added->destroy();
    }
    windows_.clear();
    window_->destroy();
    SDL_Quit();
    needShutdown_ = false;
    return released;
}

/**
 **/
void Engine::command(const v3d::event::Event& event) {
    if (!commands_.invoke(event)) {
        logger_->get()->warn("nothing handles {}", event.str());
    }
}

/**
 **/
v3d::event::Commands& Engine::commands() noexcept {
    return commands_;
}

/**
 **/
const v3d::event::Commands& Engine::commands() const noexcept {
    return commands_;
}

/**
 **/
std::vector<std::string> Engine::unhandled() const {
    if (!bindings_) {
        return std::vector<std::string>();
    }
    return commands_.unhandled(bindings_->commands());
}

/**
 **/
std::vector<std::string> Engine::unhandled(const boost::json::object& document) const {
    // the bindings install what they read into an event router. They get a private one here,
    // not the one the loop routes through
    const boost::shared_ptr<entt::dispatcher> dispatcher = boost::make_shared<entt::dispatcher>();
    v3d::event::Bindings bindings(boost::make_shared<v3d::event::Router>(dispatcher), boost::make_shared<v3d::log::Logger>());
    if (!bindings.load(document).has_value()) {
        return std::vector<std::string>{ "mappings" };
    }
    return commands_.unhandled(bindings.commands());
}

/**
 **/
std::expected<void, v3d::type::Failure> Engine::render() {
    return {};
}

/**
 **/
void Engine::route(const SDL_Event& event) {
    // the app sees the event first, because its ui draws over the scene and the cursor
    // points at the ui first. An event the app consumes never reaches the bindings, but for
    // the release of a key or button the devices hold, which would otherwise stay held
    const bool consumed = onEvent(event);
    if (devices_ && (consumed ? devices_->release(event) : devices_->filterEvent(event))) {
        return;
    }
    // quit, resize and focus are window events rather than input, so the engine handles
    // them even when the app consumed the event
    handleEvent(event);
}

/**
 **/
bool Engine::onEvent(const SDL_Event& event) {
    (void)event;
    return false;
}

/**
 **/
void Engine::handleEvent(const SDL_Event& event) {
    // a window the app added reports its own close and size, and nothing else of its own
    const bool windowEvent = event.type >= SDL_EVENT_WINDOW_FIRST && event.type <= SDL_EVENT_WINDOW_LAST;
    if (windowEvent) {
        const auto added = std::ranges::find_if(windows_, [&event](const boost::shared_ptr<v3d::window::Window>& each) {
            return each->id() == event.window.windowID;
        });
        if (added != windows_.end()) {
            handleAdded(**added, event);
            return;
        }
    }
    switch (event.type) {
    case SDL_EVENT_QUIT:
    // SDL turns the last window closing into a quit only once that window is destroyed,
    // and nothing here destroys it, so the request is what to act on
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        requestQuit();
        break;
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        if (window_) {
            window_->resize(glm::ivec2(event.window.data1, event.window.data2));
        }
        dispatcher_->trigger(v3d::event::kind::WindowResize(glm::ivec2(event.window.data1, event.window.data2), event.window.windowID));
        break;
    // a key released while the window is unfocused never arrives. WindowFocus lets an app
    // drop held input when focus goes
    case SDL_EVENT_WINDOW_FOCUS_GAINED:
        dispatcher_->trigger(v3d::event::kind::WindowFocus(true));
        break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        dispatcher_->trigger(v3d::event::kind::WindowFocus(false));
        break;
    // the monitor's scale changed, or the window moved to a monitor with another
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        if (window_) {
            dispatcher_->trigger(v3d::event::kind::DisplayScale(window_->displayScale()));
        }
        break;
    case SDL_EVENT_WINDOW_MINIMIZED:
        minimized_ = true;
        break;
    // a window minimized from maximized comes back maximized, which SDL reports instead of a
    // restore
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_MAXIMIZED:
        minimized_ = false;
        break;
    default:
        break;
    }
}

/**
 **/
void Engine::handleAdded(v3d::window::Window& window, const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        dispatcher_->trigger(v3d::event::kind::WindowClose(window.id()));
        break;
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        window.resize(glm::ivec2(event.window.data1, event.window.data2));
        dispatcher_->trigger(v3d::event::kind::WindowResize(glm::ivec2(event.window.data1, event.window.data2), window.id()));
        break;
    default:
        break;
    }
}

/**
 **/
std::expected<boost::shared_ptr<v3d::window::Window>, v3d::type::Failure> Engine::addWindow(const glm::ivec2& size) {
    if (!window_ || !window_->created()) {
        return v3d::type::fail("no window can be added before the app's own window is open");
    }
    boost::shared_ptr<v3d::window::Window> made = boost::make_shared<v3d::window::Window>(logger_);
    if (std::expected<void, v3d::type::Failure> created = made->create(size, presents_); !created) {
        return std::unexpected(std::move(created.error()));
    }
    showIcon(made.get());
    windows_.push_back(made);
    return made;
}

/**
 **/
void Engine::presentWith(SDL_WindowFlags presents) noexcept {
    presents_ = presents;
}

/**
 **/
void Engine::removeWindow(const boost::shared_ptr<v3d::window::Window>& window) {
    const auto found = std::ranges::find(windows_, window);
    if (found == windows_.end()) {
        return;
    }
    window->destroy();
    windows_.erase(found);
}

/**
 **/
std::expected<void, v3d::type::Failure> Engine::eventLoop() {
    SDL_Event event;
    // nanoseconds, not SDL_GetTicks(): a whole millisecond cannot express 60 Hz, and a frame
    // faster than 1 ms measures as no elapsed time at all
    uint64_t lastTick = SDL_GetTicksNS();
    // a window can be created minimized, and then sends no event saying so
    if (window_ && window_->created()) {
        minimized_ = (SDL_GetWindowFlags(window_->sdl()) & SDL_WINDOW_MINIMIZED) != 0;
    }
    while (!quitting_) {
        while (SDL_PollEvent(&event) && !quitting_) {
            route(event);
        }
        // an event handler may have asked to stop, and its window may be gone, so nothing
        // after this point runs on the frame that quit
        if (quitting_) {
            break;
        }
        // a minimized window shows nothing, so the loop sleeps until an event arrives instead
        // of presenting frames. The wait is not a frame, and the clock restarts after it
        if (minimized_) {
            if (SDL_WaitEvent(&event)) {
                route(event);
            }
            lastTick = SDL_GetTicksNS();
            continue;
        }
        // tick the game, telling it how long the last frame took
        const uint64_t now = SDL_GetTicksNS();
        const uint64_t elapsed = now - lastTick;
        lastTick = now;
        if (!tick(static_cast<unsigned int>(elapsed / SDL_NS_PER_MS))) {
            return v3d::type::fail("The app's tick() stopped the loop");
        }
        // advance the simulation by each whole fixed step now due. The accumulator clamps
        // the frame and carries the remainder forward. A paused game takes no time, so it
        // resumes where it stopped rather than catching up
        const unsigned int due = paused() ? 0U : accumulator_.accumulate(elapsed);
        statistics_.frame(std::chrono::nanoseconds(elapsed), due);
        while (!paused() && accumulator_.drain()) {
            if (!step(Accumulator::seconds)) {
                return v3d::type::fail("The app's simulate() stopped the loop");
            }
        }
        if (std::expected<void, v3d::type::Failure> presented = presentFrame(); !presented) {
            return presented;
        }
    }
    return {};
}

/**
 **/
std::expected<void, v3d::type::Failure> Engine::presentFrame() {
    // the frame the command line names is written as it is presented, and the loop ends after
    // it without asking the app
    const bool capturing = launch_.due(++frames_);
    if (capturing) {
        if (std::expected<void, v3d::type::Failure> requested = requestCapture(); !requested) {
            return requested;
        }
    }
    if (std::expected<void, v3d::type::Failure> rendered = render(); !rendered) {
        return rendered;
    }
    // the edges belong to this frame, and everything that reads them has now run. The loop
    // clears them so that an app does not have to
    if (devices_) {
        devices_->flush();
    }
    if (capturing) {
        quit();
    }
    return {};
}

/**
 **/
const v3d::input::KeyState* Engine::keys() const {
    return devices_ ? devices_->keys() : nullptr;
}

/**
 **/
const v3d::input::MouseState* Engine::mouse() const {
    return devices_ ? devices_->mouse() : nullptr;
}

/**
 **/
bool Engine::held(std::string_view command) const {
    const v3d::input::KeyState* state = keys();
    if (!bindings_ || state == nullptr) {
        return false;
    }
    // a paused game reads no command it drops as held, so a key held behind the menu moves
    // nothing until the menu closes
    if (commands_.paused() && !commands_.runs(std::string(command))) {
        return false;
    }
    // a chord is held while its key and every modifier it names are down, on either side
    const auto down = [state](const v3d::event::Event& source) {
        const v3d::event::Chord split = v3d::event::chord(source.name());
        const v3d::event::Modifiers& needed = split.modifiers;
        return state->held(split.key) &&
            (!needed.ctrl || state->held("left_control") || state->held("right_control")) &&
            (!needed.shift || state->held("left_shift") || state->held("right_shift")) &&
            (!needed.alt || state->held("left_alt") || state->held("right_alt"));
    };
    return std::ranges::any_of(bindings_->sources(command), down);
}

/**
 **/
bool Engine::tick(unsigned int /* delta */) {
    return true;
}

/**
 **/
bool Engine::step(float seconds) {
    for (const Snapshot snapshot : snapshots_) {
        snapshot(registry_);
    }
    return simulate(seconds);
}

/**
 **/
bool Engine::simulate(float /* step */) {
    return true;
}

float Engine::alpha() const noexcept {
    return accumulator_.alpha();
}

const Statistics& Engine::statistics() const noexcept {
    return statistics_;
}

boost::shared_ptr<v3d::window::Window> Engine::window() const {
    return window_;
}

const boost::shared_ptr<v3d::log::Logger>& Engine::logger() const noexcept {
    return logger_;
}

const boost::shared_ptr<v3d::asset::Manifest>& Engine::manifest() const noexcept {
    return manifest_;
}

const boost::shared_ptr<v3d::asset::Manager>& Engine::assets() const noexcept {
    return assetManager_;
}

const boost::shared_ptr<entt::dispatcher>& Engine::dispatcher() const noexcept {
    return dispatcher_;
}

entt::registry& Engine::registry() noexcept {
    return registry_;
}

const entt::registry& Engine::registry() const noexcept {
    return registry_;
}

const boost::shared_ptr<v3d::event::Router>& Engine::events() const noexcept {
    return router_;
}

};  // namespace v3d::engine
