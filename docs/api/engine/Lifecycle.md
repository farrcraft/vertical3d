# The app lifecycle

How an app is started, how it starts up and shuts down, and how it quits.

## The app lifecycle

An app is a subclass of `v3d::engine::Engine` and a `main` of one line.
[examples/starter/src/](../../../examples/starter/src) is a complete working app.

```cpp
#include <api/engine/Application.h>
#include <api/engine/Engine.h>

class AppEngine : public v3d::engine::Engine {
 public:
    explicit AppEngine(const std::string& appPath) : Engine(appPath) {}
    bool tick(unsigned int delta) override;    // per-frame work, milliseconds
    bool simulate(float step) override;        // simulation, seconds
    std::expected<void, v3d::type::Failure> render() override;   // why a frame failed

 protected:
    std::expected<void, v3d::type::Failure> start() override;  // build the renderer and the scene
    bool release() override;                                   // release the renderer
};

// main.cxx
#include <api/engine/Main.h>

int main(int argc, char* argv[]) {
    return v3d::engine::run<AppEngine>(argc, argv, { .organization = "Vertical3D", .application = "MyApp" });
}
```

**The file that defines `main` includes `api/engine/Main.h`, and no other file does.** It brings
in `run<T>` and SDL's entry point. A windowed executable is entered through `WinMain`, which
`SDL3/SDL_main.h` defines. `WinMain` calls `main`. That definition must be in exactly one
translation unit. An app does not include `SDL_main.h` itself.

### The run function

`v3d::engine::run<T>(argc, argv, identity, args...)` in
[api/engine/Application.h](../../../api/engine/Application.h) is the whole of `main`. It does this,
in order:

1. Reads the command line into an `engine::Launch`, as [The command line](#the-command-line)
   describes. `Launch::parse()` returns a `std::expected`, and a command line it refuses is
   logged with the reason, and the app does not start.
2. Works out the app path, the directory the executable is in, from `argv[0]`, and opens the
   log, as [Logging](README.md#logging) describes.
3. Constructs `T` with the app path, followed by any extra `args` you passed. Use those for
   options parsed from the command line before the engine exists.
4. Gives the engine the `Launch`, and the app's `engine::Identity`: the organization and the
   application the player's files are kept under.
   [Files.md](Files.md#settings-and-the-players-files) says how to choose them.
5. Calls `initialize()` and then `eventLoop()` inside a `try` block. Each returns a
   `std::expected`. A startup that stops is written to the log as
   `"<application> cannot start: <reason>"`, and a loop that stops early as
   `"<application> stopped: <reason>"`. An exception is written to the log as
   `"<application> failed: <message>"`. A windowed app has no console, so the log is the only
   place an error is readable.
6. Calls `shutdown()` after the `try` block, so it runs whether the loop ended normally or by
   throwing. A throw from `release()`, such as a lost device, is caught and logged the same
   way. The window and SDL are then left to the engine's destructor, which runs after the app's
   own members are destroyed, so whatever presents to the window is still released first.
   Either catch also takes an exception that is not a `std::exception`.

It returns `EXIT_FAILURE` if startup, the loop or shutdown failed, and `EXIT_SUCCESS`
otherwise.

`run<T>(argv[0], identity, args...)` does the same and reads no command line. An app that reads
none may call it.

### The command line

`run<T>` reads three options of its own, which every app built on the engine takes:

| Option | Effect |
|---|---|
| `--version` | Print the app's name and version, and exit without starting |
| `--capture <file>` | Write one presented frame of the app's window to a png file, then quit |
| `--capture-after <frames>` | The frame to write, counted from 1 at the first frame rendered. Default 60 |

- **The frame is written as it is presented, and the loop ends after it.** The quit does not go
  through `quitRequested()`, so an app that would ask about unsaved work does not ask.
- **Whatever presents to the window takes the capture.** `shell::Shell::present()` hands the
  engine its renderer through `Engine::capturer()`, and `Shell::release()` takes it back. An app
  that presents without the shell names a capturer itself.
- **A capture that cannot be taken or written fails the loop**, and the app exits with
  `EXIT_FAILURE`. A capturer returns `std::expected`, with why it cannot take the capture, and a
  write that fails comes back from the frame's `render()`. The log names the frame and the
  reason. A
  command line that names no file after `--capture`, or a `--capture-after` that is not a whole
  number from 1 up, stops the app before it starts.
- **`--version` writes to standard output.** A windowed app on Windows has none of its own, so
  started from a console with its output not redirected, it writes to that console.
- **Every other argument is the app's.** `Engine::launch().rest` holds them in order, and
  `Launch::option(name)` gives the value after one. The editor reads `--script` there.
- The frame is a count, not a time, so a scene that moves shows the state its frame rate
  reached by then.

Background: [ADR-0163](../../adr/engine/0163-apps-a-picture-is-taken-by-the-app-from-its-command-line.md)

### Startup

`initialize()` is not virtual. It builds these, in this order, and then calls the app's
`start()`:

1. The logger.
2. The asset manager, rooted at `<app path>/data/`, with the picture and model loaders
   registered on it.
3. The event dispatcher (`entt::dispatcher`) and the event router.
4. With `Feature::Config`: the config, read from `data/config.json`, and the bindings, if the
   config lists a binding document.
5. With `Feature::KeyboardInput` or `Feature::MouseInput`: the input devices.
6. With `Feature::Window`: SDL video and the window. The window takes its size from the window
   document if there is one, and its own default size otherwise.

A part that cannot be built stops startup, and `initialize()` returns why. The config or the
bindings it lists may not load, SDL's video may not start, the window document may give no size
an `int` can hold, or the window may not be made. An app's `start()` that returns a failure
stops it too, and `initialize()` returns that failure.

`features()` says which of the four features the engine builds. The default is all four, so an
app overrides it only to ask for fewer:

```cpp
v3d::engine::Features features() const override {
    return v3d::engine::Feature::Window | v3d::engine::Feature::Config;
}
```

`start()` runs once everything above exists. It is where an app builds its renderer, its ui
and its scene. It returns a `std::expected<void, type::Failure>`. A failure stops startup, and
`run<T>` logs its reason and reports a failed run. An app passes on the failure of a load it
cannot run without, as odyssey does when its world document is refused.

### Shutdown

`shutdown()` is private to the engine, and only `run<T>` calls it. It does this:

1. Calls the app's `release()`, once.
2. Destroys the window and shuts SDL down.

`release()` is where an app releases its renderer and anything else that presents to the
window. The renderer's context owns the Vulkan device, and the device keeps the window's
surface alive. `Window::destroy()` unloads the Vulkan library that a window made for Vulkan
loaded. A surface still held after that is never destroyed, and the Vulkan instance reports it as
leaked.

The engine's destructor destroys the window and SDL if `shutdown()` never ran, for example in a
test or after a failed start. It cannot call the app's `release()`, because the app's members
are already destroyed when a base class destructor runs.

### Rules

- **Startup work goes in `start()` and teardown goes in `release()`.** Do not override
  `initialize()` or call `shutdown()`; neither is possible.
- **Release everything that presents to the window in `release()`.** That includes a second
  renderer built after startup.
- **A quit command calls `quit()`.** `quit()` sets a flag. The loop stops polling events, and
  leaves as soon as the handler returns, without ticking or rendering that frame. The window
  stays open until the engine releases the app. An app cannot reach `shutdown()`, so it cannot
  tear the window down from a handler.
- The engine already answers the `ui::quit` command, a window close request and an SDL quit
  event. A menu's quit item and a quit key can both send `ui::quit`. It answers
  `ui::fullscreen` too, by switching the window between full screen and a window.
- **Each of those three asks the app first**, through `quitRequested()`. The default returns
  true, and the engine calls `quit()`. An app with work it could lose overrides it to return
  false and ask the user. It calls `quit()` itself once the user has answered. A request that
  arrives while the app is still asking reaches `quitRequested()` again, so the override decides
  what a second request does.

Background: [ADR-0080](../../adr/engine/0080-apps-the-engine-owns-startup-and-shutdown-order.md)
