/*
 * Vertical3D
 * Copyright(c) 2023 Joshua Farr(josh@farrcraft.com)
 */

#pragma once

#include <api/asset/Manager.h>
#include <api/asset/Manifest.h>
#include <api/ecs/Previous.h>
#include <api/event/Bindings.h>
#include <api/event/Commands.h>
#include <api/event/Router.h>
#include <api/input/Devices.h>
#include <api/log/Logger.h>
#include <api/type/Failure.h>
#include <api/window/Window.h>

#include <algorithm>
#include <expected>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "Accumulator.h"
#include "Feature.h"
#include "Identity.h"
#include "Launch.h"
#include "Settings.h"
#include "Statistics.h"

#include <boost/json.hpp>
#include <entt/entt.hpp>

namespace v3d::image {
class Image;
};  // namespace v3d::image

/**
 * The game engine: the app lifecycle, the main loop, config, input and settings, and the readers
 * for the window and camera documents. It opens the window.
 **/
namespace v3d::engine {

/**
 * This is the game engine.
 * It is responsible for the main game loop
 **/
class Engine {
 public:
    /**
     * Constructor.
     *
     * @param appPath The fully qualified base path name from which all relative
     *                paths will be derived.
     **/
    explicit Engine(const std::string& appPath);

    /**
     * Destroys the window and quits SDL if shutdown() has not. That happens in a test, or in a
     * run that threw before shutdown(). It does not call the app's release(): when a base
     * class destructor runs, the app's own members are already destroyed.
     **/
    virtual ~Engine();

    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    /**
     * Start the engine: the features() the app asked for, then the app's own start().
     *
     * Not virtual: the engine controls the startup order, and an app adds its own work in
     * start().
     *
     * @return why startup stopped: a feature the app asked for could not be set up, or the
     *         app's start() returned a failure
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> initialize();

    /**
     * The game loop: poll events, tick, simulate each fixed step that is due, and render,
     * until quit() is called.
     *
     * While the window is minimized the loop sleeps until the next event, and neither ticks,
     * simulates nor renders. A minimized window shows nothing, so a game pauses there and
     * resumes where it stopped. The time spent minimized is not counted as a frame.
     *
     * @return why the loop stopped early: tick() or simulate() returned false, or render() or
     *         the capture the command line asked for returned a failure
     **/
    [[nodiscard]] std::expected<void, v3d::type::Failure> eventLoop();

    /**
     * Offered every SDL event before the input devices see it.
     *
     * An app feeds a third-party ui toolkit from here. Such a toolkit needs the raw events,
     * not the commands the bindings make from them. Polling the keyboard does not replace
     * this, because a press and a release inside one frame poll as no change.
     *
     * Returning true consumes the event, and it is never mapped to a command.
     * One click then cannot both press a button and issue an order. ui::Cursor::press()
     * applies the same rule inside api/ui. The engine handles quit, resize and focus events
     * whatever this returns.
     *
     * @return whether the app took the event
     **/
    virtual bool onEvent(const SDL_Event& event);

    /**
     * Called once per frame, before the frame's simulate() steps. Simulation goes in
     * simulate(), not here.
     *
     * @param delta milliseconds elapsed since the previous tick
     * @return bool
     **/
    virtual bool tick(unsigned int delta);

    /**
     * Advance the simulation by one fixed step.
     *
     * Called once for each whole fixed step in the real time since the last frame, so zero
     * or more times per frame. Simulation belongs here and not in tick(): a fixed step gives
     * the same result at any frame rate, and tick() does not.
     *
     * @param step seconds of simulated time, always Accumulator::seconds
     * @return bool
     **/
    virtual bool simulate(float step);

    /**
     * The fraction of a simulation step elapsed but not yet simulated, in [0, 1).
     * A renderer that interpolates between the last two simulation states blends by this.
     **/
    float alpha() const noexcept;

    /**
     * What the loop measured about its own pacing, per frame.
     **/
    const Statistics& statistics() const noexcept;

    /**
     * Render the current frame. Called once per frame, after tick() and the frame's
     * simulate() steps.
     *
     * @return why the frame could not be drawn, such as a lost device or a capture that could
     *         not be written. The loop stops, and run<T> reports it
     **/
    [[nodiscard]] virtual std::expected<void, v3d::type::Failure> render();

    /**
     * Stop the game loop, without asking the app. The ui::quit command and a closed window go
     * through quitRequested() first, and an app that held a quit there calls this once it may
     * end.
     *
     * Called from an event handler, it stops the loop before that frame's tick() and
     * render(), and the remaining events are not routed. Called from tick(), simulate() or
     * render(), it stops the loop when the frame ends. eventLoop() then returns, and run()
     * shuts down once, outside the loop. An app cannot call shutdown().
     **/
    void quit() noexcept;

    /**
     * @return whether quit() has been called
     **/
    bool quitting() const noexcept;

    /**
     * Pause the game, or resume it. The shell's menu pauses the game as it opens and resumes it
     * as it closes.
     *
     * While the game is paused, the loop still calls tick() and render() but not simulate(), and
     * the paused time is not simulated later. The command registry drops every command not
     * registered with Commands::Paused::Runs, except a key's release, and held() reads such a
     * command as not held. A game keeps only what is its own: handing back the pointer, pausing
     * its sound, and checking paused() for input it reads in tick() rather than through a
     * command, such as the mouse wheel.
     **/
    void pause(bool paused) noexcept;

    /**
     * @return whether the game is paused
     **/
    bool paused() const noexcept;

    /**
     * Name the app, before initialize(). run<T> does this. An engine with an identity reads
     * the player's settings as it starts, and saves the player's key bindings in them.
     **/
    void identity(const Identity& identity);
    const Identity& identity() const noexcept;

    /**
     * What the command line asked of the engine, before initialize(). run<T> does this when it
     * is given the command line. The app reads its own options from Launch::rest.
     **/
    void launch(const Launch& launch);
    const Launch& launch() const noexcept;

    /**
     * Asks for the frame being rendered to be written to a png file, or returns why it cannot
     * be. The capture is written when the frame is presented, and a write that fails is
     * returned from render().
     **/
    using Capturer = std::function<std::expected<void, v3d::type::Failure>(const std::string& file)>;

    /**
     * Name what writes a frame when the command line asks for a capture. The shell's present()
     * names the app's renderer, and its release() clears it.
     *
     * @param capturer what writes the frame, or an empty function for nothing
     **/
    void capturer(const Capturer& capturer);

    /**
     * @return Window
     **/
    boost::shared_ptr<v3d::window::Window> window() const;

    /**
     * Open another window beside the app's own, for an app that draws to more than one.
     *
     * The engine keeps its size as it is resized, and reports the resize as a WindowResize
     * carrying its id. Closing it is reported as a WindowClose, and quits nothing. Its focus, its
     * scale and its being minimised are not reported. The app removes it with removeWindow(),
     * after releasing whatever presents to it. Any still open are destroyed with the engine's
     * own window.
     *
     * @return the window, which is never null, or why there is none: the engine's own window is
     *         not open yet, or SDL could not create this one
     **/
    [[nodiscard]] std::expected<boost::shared_ptr<v3d::window::Window>, v3d::type::Failure> addWindow(const glm::ivec2& size);

    /**
     * Destroy a window addWindow() opened. Anything presenting to it has to be released first.
     **/
    void removeWindow(const boost::shared_ptr<v3d::window::Window>& window);

    /**
     * Name the flags every window the engine opens is made with, the app's own and each
     * addWindow() opens, for the renderer that presents to them. The engine names no graphics
     * API, and opens windows with none of these flags until this is called.
     *
     * Call it before the engine initializes: in the app's constructor, or in the constructor
     * of something the app builds there, as shell::Shell does.
     *
     * @param presents the renderer's flags, as render::realtime::WindowRenderer::WINDOW_FLAGS
     **/
    void presentWith(SDL_WindowFlags presents) noexcept;

    /**
     * What the engine built, for an app to build on. Each is null until initialize() runs.
     * manifest() stays null unless the app asks for Feature::Config.
     **/
    const boost::shared_ptr<v3d::log::Logger>& logger() const noexcept;
    const boost::shared_ptr<v3d::asset::Manifest>& manifest() const noexcept;
    const boost::shared_ptr<v3d::asset::Manager>& assets() const noexcept;
    const boost::shared_ptr<entt::dispatcher>& dispatcher() const noexcept;
    const boost::shared_ptr<v3d::event::Router>& events() const noexcept;

    /**
     * The keys held now, and the edges: the keys pressed or released during this frame's
     * events. The loop clears the edges after render(), so tick() sees only the edges of its
     * own frame.
     *
     * Read the edges in tick() or render(), which run once a frame. A frame runs one
     * simulate() step for each step of elapsed time, which can be none or several. An edge
     * read in simulate() can therefore be missed or seen twice. Read held() there instead.
     *
     * @return nullptr when the app did not ask for Feature::KeyboardInput
     **/
    const v3d::input::KeyState* keys() const;

    /**
     * The same for the mouse, plus where the cursor is.
     *
     * @return nullptr when the app did not ask for Feature::MouseInput
     **/
    const v3d::input::MouseState* mouse() const;

    /**
     * Whether a command is held: whether any key bound to it is down now. While the game is
     * paused, a command that does not run while paused is not held.
     *
     * Reads the keyboard's current state, not the edges the command was sent on. The result
     * is the same for a binding that fires only on press. It follows a rebind, and it ends
     * when the key is released. Only keys count: a mouse button bound to a command never
     * holds it.
     *
     * A command is its name and context. A binding's param is not part of it. Two commands
     * that have to be held separately are bound under different names.
     *
     * @param command the destination as "context::name", as rebind() takes it
     * @return false when nothing is bound to it, or without Feature::KeyboardInput
     **/
    bool held(std::string_view command) const;

    /**
     * The bindings the binding config installed, for an app's controls screen: what a command
     * is bound to now, what a key already fires, a rebind of one key of several, a reset, and
     * the overrides. A change made through them is saved as rebind() saves one. The shell reads
     * them for the shortcuts its menus show.
     *
     * @return null when the app has no binding config
     **/
    boost::shared_ptr<v3d::event::Bindings> bindings() const noexcept;

    /**
     * Every command the app handles, by "context::name". The engine handles a command event
     * only by running the handler registered here under its name.
     *
     * An app registers its commands in its constructor, including the ones it reads with
     * held(), so that a test can build the app without a window and check its bindings. A
     * handler runs only once the loop has started, so it may use what start() builds. The
     * engine registers "ui::quit" and "ui::fullscreen" itself, and both run while the game is
     * paused.
     **/
    v3d::event::Commands& commands() noexcept;
    const v3d::event::Commands& commands() const noexcept;

    /**
     * The commands a binding sends that nothing has registered, in name order. initialize()
     * logs each one as an error once start() has run.
     *
     * @return none before the bindings are loaded, or without Feature::Config
     **/
    std::vector<std::string> unhandled() const;

    /**
     * The commands a binding document sends that nothing has registered, in name order. It
     * needs no window and no initialize(), so a test can build an app and check the bindings
     * it ships with.
     *
     * @param document a binding document, as data/mappings.json holds
     * @return the single entry "mappings" when the document cannot be read, and the failure is
     *         logged. A caller that expects an empty list then sees a failure.
     **/
    std::vector<std::string> unhandled(const boost::json::object& document) const;

 protected:
    /**
     * What the engine sets up before start(). Every feature by default. An app that needs
     * fewer overrides this.
     **/
    virtual Features features() const;

    /**
     * The app's own startup. It runs after every feature is set up: the window is open, the
     * config is read and the bindings are built.
     *
     * @return why startup stops, which initialize() returns and run() logs as the reason the
     *         app cannot start
     **/
    virtual std::expected<void, v3d::type::Failure> start();

    /**
     * The app's own teardown. It runs before the engine destroys the window. Anything that
     * presents to the window, a renderer above all, is released here, while the window still
     * exists to wait for the device to go idle. Only the engine calls this.
     *
     * @return false when something failed to release, which run() reports
     **/
    virtual bool release();

    /**
     * The user asked to quit, with the ui::quit command or by closing the window. Only the
     * engine calls this.
     *
     * An app with work it could lose overrides it to ask first. It returns false to hold the
     * quit, and calls quit() itself once the user has answered.
     *
     * @return true to quit now, which the default always does
     **/
    virtual bool quitRequested();

    /**
     * One of the documents config.json names, or null when there is no config or it names
     * none of that kind. The library that reads a kind declares its name, as
     * ui::Interface::DOCUMENT, and an app names its own. An app treats every such document as
     * optional.
     **/
    const boost::json::object* document(std::string_view kind) const;

    /**
     * Time the rest of the scope as a named span in the loop's statistics. This is how an
     * app adds its own timings.
     **/
    Statistics::Scope measure(std::string_view name);

    /**
     * The registry that holds all of an app's entities. Writable, so every system the app
     * runs can reach it.
     **/
    entt::registry& registry() noexcept;
    const entt::registry& registry() const noexcept;

    /**
     * Bind a command to a different key than the config gave it, keeping the context and
     * the edge from the config.
     *
     * The change is saved in the player's settings when the app has an identity, and the
     * next run starts with it.
     *
     * @param command the destination the binding drives, as "context::name"
     * @param key the source event name to bind it to, which for a keyboard binding is a
     *        key name from api/input/Keyboard.cpp's table
     * @return whether the bindings were rebuilt, which is false with no binding config
     **/
    bool rebind(const std::string& command, const std::string& key);

    /**
     * What the player changed, in the document kept under the app's identity. The engine
     * keeps the player's key bindings here, under "bindings". An app keeps its own settings
     * beside them, and saves after each change.
     *
     * @return null when the app has no identity, as in a test that builds an engine itself
     **/
    const boost::shared_ptr<Settings>& settings() const noexcept;

    /**
     * Snapshot every entity's T into its ecs::Previous<T> before each simulation step, so a
     * renderer can draw between the last two steps. An app registers each type it draws that
     * way once, in its constructor or start(). Registering a type again does nothing.
     **/
    template <typename T>
    void interpolate() {
        const Snapshot snapshot = &v3d::ecs::snapshot<T>;
        if (std::find(snapshots_.begin(), snapshots_.end(), snapshot) == snapshots_.end()) {
            snapshots_.push_back(snapshot);
        }
    }

    /**
     * One fixed simulation step: snapshot each type interpolate() registered, then simulate().
     * eventLoop() calls it once for each step due. It is separate so that a test can run a
     * step.
     **/
    bool step(float seconds);

    /**
     * Offer one polled event to the app, the input devices and the engine, in that order.
     *
     * eventLoop() renders, and cannot run in a test. This is a separate function so that a
     * test can check the order.
     **/
    void route(const SDL_Event& event);

 private:
     /**
      * Ask the capturer to write the frame about to be rendered to the file the command line
      * names.
      *
      * @return why not, when nothing is named to capture or it cannot capture
      **/
     [[nodiscard]] std::expected<void, v3d::type::Failure> requestCapture();

     /**
      * Render one frame, capturing it first when it is the frame the command line names, and
      * clear the input edges it read.
      *
      * @return why the capture or render() failed
      **/
     [[nodiscard]] std::expected<void, v3d::type::Failure> presentFrame();

     /** The settings key the player's key bindings are kept under. **/
     static constexpr const char* BINDINGS = "bindings";

     /**
      * The player's key bindings as the settings keep them: a list of overrides, each the command,
      * the source it replaces, and the name it binds instead.
      **/
     static boost::json::array saveBindings(const std::vector<v3d::event::Bindings::Override>& overrides);

     /**
      * The overrides a settings document holds. An entry of another shape, from a hand edit, is
      * left out.
      **/
     static std::vector<v3d::event::Bindings::Override> readBindings(const boost::json::value& saved);

     /**
      * Handle one event the input devices did not take: a quit, a resize, a focus change or
      * a window minimized or restored.
      **/
     void handleEvent(const SDL_Event& event);

     /**
      * Handle a window event for a window addWindow() opened: a close request or a resize.
      **/
     void handleAdded(v3d::window::Window& window, const SDL_Event& event);

     /**
      * Quit, if the app does not hold the quit. Every request from the user comes here.
      **/
     void requestQuit();

     /**
      * Run the handler a command event names. An event nothing handles is logged.
      **/
     void command(const v3d::event::Event& event);

     /**
      * The three parts of initialize() that a feature turns on: the config and the bindings
      * it names, the input devices, and the window the window config sizes. loadConfig() and
      * openWindow() return the reason startup cannot continue.
      **/
     std::expected<void, v3d::type::Failure> loadConfig();
     void startInput();
     std::expected<void, v3d::type::Failure> openWindow();

     /**
      * Draw the icon the window config names, at each size a window's icon is given. An icon
      * that cannot be read is logged, and the window keeps the platform's.
      **/
     void loadIcon(const std::string& name);

     /**
      * Give a window the icon loadIcon() drew, if it drew one.
      **/
     void showIcon(v3d::window::Window* window) const;

     entt::registry registry_;

     // what interpolate() registered, run in order before each simulate()
     typedef void (*Snapshot)(entt::registry& registry);
     std::vector<Snapshot> snapshots_;

     // the bindings from the binding config, read by held() and rebuilt by rebind()
     boost::shared_ptr<v3d::event::Bindings> bindings_;

     /**
      * The app's release(), then the window and SDL. Private and called only by run(), so
      * no event handler can destroy the window while a frame still needs it.
      **/
     bool shutdown();

     /**
      * Read the player's settings, apply the bindings they saved, and save the bindings after
      * each change to them from then on.
      **/
     void loadSettings();

     template <typename T, typename... Args>
     friend int runLaunched(const Launch& launch, const Identity& identity, Args&&... args);

     boost::shared_ptr<v3d::log::Logger> logger_;
     boost::shared_ptr<v3d::asset::Manifest> manifest_;
     boost::shared_ptr<v3d::window::Window> window_;
     // the windows addWindow() opened, destroyed before the engine's own
     std::vector<boost::shared_ptr<v3d::window::Window>> windows_;
     // the app's icon at each size, which every window it opens shows
     std::vector<boost::shared_ptr<v3d::image::Image>> icon_;
     boost::shared_ptr<v3d::asset::Manager> assetManager_;
     boost::shared_ptr<entt::dispatcher> dispatcher_;
     boost::shared_ptr<v3d::event::Router> router_;
     Accumulator accumulator_;
     Statistics statistics_;

     std::string appPath_;
     Identity identity_;
     boost::shared_ptr<Settings> settings_;
     Features features_;
     bool needShutdown_;
     bool released_ = false;
     // declared after dispatcher_, so it disconnects before the dispatcher is destroyed
     entt::scoped_connection commandListener_;
     v3d::event::Commands commands_;
     bool quitting_;
     bool minimized_ = false;
     // the flags presentWith() named, which every window is made with
     SDL_WindowFlags presents_ = 0;
     boost::shared_ptr<v3d::input::Devices> devices_;
     Launch launch_{};
     Capturer capturer_{};
     /**< the frames rendered so far, counted for the capture the command line asks for **/
     unsigned int frames_ = 0;
};

};  // namespace v3d::engine
