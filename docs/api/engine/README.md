# The game engine

These pages are for someone writing an app against the api. They cover
`v3d::engine::Engine` in [api/engine/Engine.h](../../../api/engine/Engine.h), the class every
app subclasses. Terms are defined in the [glossary](../README.md#glossary).

The renderer, `v3d::render::realtime::WindowRenderer`, is a separate object that an app creates
and holds; [rendering/](../rendering/README.md) covers it. Menus and other ui are in
[ui/](../ui/README.md).

| Page | Read it to |
|---|---|
| This page | See what the engine hands an app, which parts of an app the api provides, and how to log |
| [Lifecycle.md](Lifecycle.md) | Write `main`, start up, shut down, and quit |
| [Loop.md](Loop.md) | Put work in `tick()` or `simulate()`, and read the loop's statistics |
| [Input.md](Input.md) | Receive events, bind keys to commands, and poll the keyboard and mouse |
| [Config.md](Config.md) | Read the config documents an app ships with |
| [Files.md](Files.md) | Save the player's settings, and write files safely |
| [Audio.md](Audio.md) | Load and play sounds |
| [Window.md](Window.md) | Size the window, go full screen, take text input, and present to it |
| [Shell.md](Shell.md) | Build the ui, the screen, the game menu and the statistics overlay with one object |

## What the engine gives an app

These are available from `start()` onwards. Each is null if the feature that builds it was not
asked for.

| Member | What it is |
|---|---|
| `logger()` | The process log. See [Logging](#logging). |
| `assets()` | The asset manager for `<app path>/data/`. See [Assets.md](../Assets.md). |
| `manifest()` | The documents `config.json` lists. Needs `Feature::Config`. See [Config.md](Config.md). |
| `document(kind)` | One config document as a `boost::json::object`, or null. Protected. |
| `dispatcher()` | The `entt::dispatcher` events are published on. |
| `events()` | The event router, which maps source events to commands. |
| `window()` | The `window::Window`. Needs `Feature::Window`. See [Window.md](Window.md). |
| `keys()`, `mouse()` | Polled input state. Need the input features. |
| `held(command)` | Whether a key bound to a command is down. |
| `rebind(command, key)` | Points a command at a different key. Protected. |
| `bindings()` | The bindings the keys go through, for a controls screen to read, rebind and reset. Protected. |
| `settings()` | The player's settings, kept under the app's identity. Null without one. Protected. See [Files.md](Files.md#settings). |
| `alpha()` | How far between two simulation steps the frame is. |
| `statistics()` | What the loop measured about its pacing. |
| `measure(name)` | Times a scope into the statistics. Protected. |
| `registry()` | The `entt::registry` the app's entities live in, writable. Protected. See [ECS.md](../ECS.md). |

## The shell an app gets

The parts of an app that are the same in every game live in the api. An app keeps only what
makes it that game. Do not write your own version of these:

- **`main`** — `v3d::engine::run<T>`, described in [Lifecycle.md](Lifecycle.md#the-run-function).
- **The app path** — `v3d::engine::appPath()`, and the data directories under it,
  `v3d::engine::dataRoots()`.
- **The shell** — `v3d::shell::Shell` builds the ui, the screen, the pause menu and the statistics
  overlay below, and declares their commands. An app holds one. See [Shell.md](Shell.md).
- **Text** — `v3d::ui::paint::TextRenderer` owns the font, the glyph store and text drawing.
- **The pause menu** — `v3d::ui::shell::GameMenu` is the menu the escape key opens over a game.
  It pauses the engine while it is up and handles its own navigation commands.
- **Frame statistics** — `v3d::ui::shell::StatisticsOverlay` draws the loop's measurements. It
  starts hidden.
- **The screen** — `v3d::ui::shell::Screen` builds the text renderer, the component renderer
  and the statistics overlay over an `WindowRenderer`, and owns the canvas they draw into. Its
  `begin(ui)` starts each frame and returns false while the window is minimised. In that case the
  app draws nothing that frame.

[ui/](../ui/README.md) describes how to use each of these.

Background: [ADR-0028](../../adr/engine/0028-apps-the-shared-app-shell-lives-in-the-api.md)

## The version

The tree has one version, which every app shows and every release carries.

- **The root's `project()` holds the number**, as `major.minor.patch`. It is the release the
  tree is building toward. While the major number is 0, a minor release may break the api and a
  patch release never does.
- **`v3d::version::number()` gives the three numbers, and `v3d::version::text()` the text a
  user sees.** Both are in `v3dlib_version`, which names no package.
- **A release build shows the bare number.** The release workflow configures with
  `V3D_RELEASE=ON`. Any other build shows `<number>-dev+<git describe>`, such as
  `0.1.0-dev+v0.1.0-4-g1a2b3c4d-dirty`, so a bug report names the commit. A tree that is not a
  git checkout shows `<number>-dev`.
- **The text is written at build time**, by `cmake/v3dVersion.cmake`, so a commit made since the
  configure is still named. The file is rewritten only when the text changes.
- **Every app answers `--version`**, as [Lifecycle.md](Lifecycle.md#the-command-line) says.
  moya and imagetool, which do not run on the engine, take it too. The editor shows the version
  under Help > About.
- **`run<T>` names the app to SDL** with `SDL_SetAppMetadata`: the identity's application,
  and the version. The renderer reads both back to name the app to Vulkan.

Background: [ADR-0175](../../adr/project/0175-releases-semantic-versions-from-0-1-0.md)

## Logging

There is one log per process, written by spdlog. `run<T>` opens it before anything logs, at
`engine::logPath()`: `v3d.log` in the app's user directory, which
[Files.md](Files.md#settings-and-the-players-files) describes. An installed app's own directory
may not be writable. An app with no identity, or on a platform with no user directory, writes
`v3d.log` beside the executable. A test or a tool that never calls `log::Logger::open()` writes
`v3d.log` in its working directory.

Each line is written to the file as it is logged, at every level, so a process that is ended
rather than quit loses none. Each line is added to the end of the file in one write, which the
system makes an append. Several processes may share one log, as a batch of moya renders does, and
none overwrites another's line.

`Logger::open(path)` returns whether the log is written to `path`. A path that cannot be opened,
such as one in a directory the process cannot write to, does not throw: the log goes to stderr
and its first line says why. A handle taken before `open()` keeps writing where it was taken.

**A format string is checked when it compiles.** `logger_->get()` is spdlog's logger, which takes
fmt's checked format string, so a call whose arguments do not match its `{}` fields does not
build.

A `v3d::log::Logger` is a handle on that one log. Passing a logger to a class says where it
logs; it does not give the class a separate log. Log through `get()`, with spdlog's `{}`
placeholders:

```cpp
logger()->get()->info("Loaded {} sprites from {}", count, name);
logger()->get()->error("Could not open {}", path);
```

**A failure is returned, and the log only describes it.** A call that can fail on good use,
such as a missing file, a malformed document or a device that refuses, returns a
`std::expected` whose error is a `type::Failure`, which says what failed and why. A broken
precondition, which only a bug in the caller can cause, throws. An app that cannot go on
without what failed logs the reason and stops, and one that can logs it and goes on, as a game
with no audio device plays on silent. `run<T>` logs the reason `initialize()` returns, so a
startup that stops says why in the log. [Conventions.md](../../contributing/Conventions.md#failures)
states the rule in full. The Vulkan validation layer, when installed, also writes to the log.
