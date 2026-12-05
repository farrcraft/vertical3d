# Events and input

How SDL events reach an app, how keys become commands, and how to read the keyboard and mouse
directly.

## Events and input

Input reaches an app in four ways. Use whichever fits:

- **Raw SDL events**, through `onEvent()`. Use this to host a ui toolkit you did not write.
- **Source events**, on the dispatcher's `sink<event::Source>`. Use this to capture a key.
- **Commands**, made from source events by the binding document and run through the handlers
  the app registers. Use this when the action should be named in config rather than in code.
  See [Commands](#commands).
- **Polling**, through `keys()`, `mouse()` and `held()`. Read `held()` from `simulate()`, and
  the edges from `tick()` or `render()`.

### Event routing

Each polled SDL event is offered to three places, in this order:

1. **The app's `onEvent(const SDL_Event&)`.** Returning true consumes the event, and the input
   devices never see it. A release of a key or button the devices hold is the exception. It
   reaches them, and the command bound to it, so that a key pressed before the ui took the
   input does not stay held.
2. **The input devices**, which update the key and mouse state and publish source events. A
   key or mouse event they handle stops here.
3. **The engine's own handling** of quit, window close, resize, focus and the monitor's scale.
   This runs whatever `onEvent()` returned.

On a resize the engine updates the window's size and publishes
`event::kind::WindowResize`, whose `window()` is the id of the window that changed. An app with
windows of its own added acts only on its own window's resizes, and an added window's close
arrives as `event::kind::WindowClose`, as [Window.md](Window.md#who-makes-it) describes. On a
focus change it publishes `event::kind::WindowFocus`. A key released while the window is
unfocused never arrives, so an app that tracks held keys itself should drop them when focus is
lost. When the monitor's scale changes, or the window moves to a
monitor with another, it publishes `event::kind::DisplayScale` with `Window::displayScale()`,
which the shell passes to its screen. `Window::refreshRate()` gives the rate in hertz of the
monitor the window is on, or 0 when it cannot be read.

Rules for `onEvent()`:

- **Returning true hides the event from the bindings.** An app that returns true for every
  event disables its own binding document, and nothing reports it. Return true only for events
  the app's own ui actually used. A click on a button the app drew should not also fire the
  command bound to that click.
- **Keep it short.** It runs inside the poll loop, so a slow handler shows up as input latency.
- The default returns false. An app that does not host a ui toolkit does not override it.

Background: [ADR-0043](../../adr/engine/0043-input-apps-see-raw-events-before-bindings.md)

### Keys and commands

A key or mouse button going down or up is a **source event**, `v3d::event::Source`. A named
action that a binding makes from it is a **command**, `v3d::event::Event`. They are published on
two separate sinks of the dispatcher:

| Sink | Carries | Who listens |
|---|---|---|
| `sink<event::Source>` | every key and button edge | an app that captures a key, or reacts to a raw key |
| `sink<event::Event>` | commands only | the engine, which runs the [registered handler](#commands) |

A device also publishes typed events on the dispatcher for every input:
`event::kind::KeyDown`, `KeyUp`, `MouseButton`, `MouseMotion`, `MouseWheel` and `TextInput`. An
app can listen to these directly and use no binding document at all. voxel and the editor do
this for mouse motion and resize.

- `MouseButton::clicks()` is how many presses in quick succession an edge belongs to, as the
  platform counts them: 1 for a single click, and 2 for the second press of a double click.
- `MouseMotion::modifiers()` is the Ctrl, Shift and Alt held as the cursor moved, so a drag can
  change while one is held.
- `MouseButton`, `MouseMotion` and `MouseWheel` each have a `window()`: the id of the window the
  cursor was in, whose coordinates the position is in. `MouseState::window()` is the window of
  the last mouse event.

`event::publish()` sends a source event in two stages:

1. Every listener on `sink<event::Source>` hears it.
2. Unless one of them called `consume()` on it, the event router sends the commands it is bound
   to on `sink<event::Event>`.

Every listener therefore hears the key before any listener hears its command, whatever order
they connected in. A key capture, such as a "press a key to rebind" menu item, listens on
`sink<event::Source>` and calls `consume()` on the key it takes. That key then makes no command.
pong's `handleSource` is an example.

**Send a source event only through `event::publish()`.** A source triggered directly on the
dispatcher reaches its listeners but is never mapped to a command.

A command's identity is `context::name`, for example `pong::leftPaddleUp`. Its `state()` is
`Pressed` or `Released`, copied from the source that triggered it, so one binding can serve both
edges. Its `data()` is the binding's `param`, if it has one.

A held key repeats at the platform's repeat rate. Each repeat is another `Pressed`, with
`repeat()` true on the source and on the command made from it. A command that acts for as long
as its key is held, such as moving a tetris piece, takes repeats. A command that toggles
something, such as a menu or an overlay, ignores a command whose `repeat()` is true. Otherwise
holding its key flicks it on and off.

Background: [ADR-0081](../../adr/engine/0081-input-key-events-and-commands-are-separate.md)

### Bindings

The binding document is the config document of type `binding`, conventionally
`data/mappings.json`. It is a list of mappings from a source to a destination command:

```json
{
  "mappings": [
    {
      "source": { "context": "keyboard", "name": "w", "state": "pressed" },
      "destination": { "context": "pong", "name": "leftPaddleUp", "param": 1 }
    }
  ]
}
```

- `source.context` is `keyboard` or `mouse`. `source.name` is a key name from the table in
  [api/input/Keyboard.cpp](../../../api/input/Keyboard.cpp), such as `w`, `escape` or
  `arrow_up`, or a mouse button: `left`, `middle`, `right`, `x1` or `x2`. It may be a
  [chord](#chords), such as `ctrl+z`.
- `source.state` is optional. `pressed` or `down` binds the press only, `released` or `up` the
  release only, and anything else, including no state, binds both.
- `destination.context` and `destination.name` name the command. `destination.param` is
  optional and becomes the command's data. It may be a whole number an `int` can hold, a
  boolean or a string.
- A name no device can send is logged and bound anyway. It never fires.
- Every `name`, `context` and `state` is a string. A malformed document, including one that
  gives any of them another type, is logged, and startup fails.
- `Bindings::load(document)` returns a `std::expected<void, type::Failure>`. Its failure names
  the mapping that is wrong by its place in the list, as in "mapping 2 of the bindings has no
  destination", and the bindings already loaded stay in place.

### Chords

A source name may put modifier words before its key, joined by `+`: `ctrl+z`, `ctrl+shift+z`,
`alt+left`. The words are `ctrl`, `shift` and `alt`, in any order, and each matches that
modifier on either side of the keyboard. The key's own name, such as `left_control`, still binds
that one physical key.

**The most specific binding wins a key.** A press or a click fires the bindings on its key whose
modifiers are all held, and of those only the ones that name the most modifiers.

- Ctrl+Z fires what `ctrl+z` is bound to, and not what `z` is.
- Ctrl+Shift+Z fires `ctrl+shift+z` where it is bound, and `ctrl+z` where it is not.
- A plain binding fires under any modifier that no chord on its key names. A left drag with
  Ctrl held fires `left` when nothing binds `ctrl+left`, so a held modifier can change what a
  drag does.
- A modifier key's own press and release always fire its own bindings, including when it
  starts a chord.
- A key's repeats and its release go to the bindings its press fired, whichever key is let go
  first.
- A word before the last `+` that is not a modifier makes the whole name a key, which no device
  sends. It is logged at load like any other unknown key.
- `held(command)` is true for a chord while its key and every modifier it names are down.
- A chord keeps its whole name wherever a source is named: in `sources()`, `bound()`, a rebind
  and a saved override.

Background: [ADR-0133](../../adr/engine/0133-input-the-most-specific-chord-wins-a-key.md)

`Engine::rebind(command, key)` points a command at a different key while the app runs, for a
rebinding screen. The command keeps the context and the edge the document gave it. The engine
saves the rebinding, and the next run starts with it.

`Engine::bindings()` returns the `event::Bindings` the keys go through, or null without a binding
config. A controls screen reads and changes them there:

| Call | Does |
|---|---|
| `sources(command)` | the sources a command is bound to now, with the rebindings applied |
| `bound(key)` | the commands a key fires now, in name order. Ask it before a rebind to find a conflict |
| `rebind(command, key)` | binds every source of the command to the key, so a command bound to two keys is bound to one |
| `rebind(command, source, key)` | binds one source, named as the document names it, and leaves the command's others |
| `reset(command)`, `reset()` | puts one command, or every command, back as the document binds it |
| `overrides()` | every rebinding, as `{command, source, name}`, in the order they apply. A `source` that is empty means every source |
| `restore(overrides)` | replaces every rebinding with a saved list, and rebuilds once |

- A source keeps the edge the document gave it, whichever key it is rebound to.
- Rebindings apply in the order they were made, so a later one wins where two name the same
  source. A rebind of every source replaces the command's earlier rebindings.
- A rebind leaves one mapping where it would leave two that a press matches both of, so the
  command fires once. A mapping on either edge covers one on a single edge, and is the one kept.
- `restore()` drops a rebinding that names a command or a source the document no longer binds.
  A list saved by an older build therefore cannot keep a dead entry.
- **The engine saves every rebinding** for an app with an identity. It restores the saved
  `overrides()` from [Settings](Files.md#settings-and-the-players-files) after the binding config
  loads. It saves them after each rebind, reset or restore, made through `Engine::rebind()` or
  through these bindings. `changed(callback)` is how it hears of one.

### Commands

**Every command an app handles is registered by name.** `Engine::commands()` returns the app's
`event::Commands`, which maps each `context::name` to a handler. The engine listens on
`sink<event::Event>` and runs the handler a command names. An app does not listen there itself.

- `addPress(name, handler)` registers a handler that runs on the press only. A release and a
  held key's repeat are handled and do nothing, so a toggle needs no repeat check of its own.
- `add(name, handler)` registers a handler that receives the whole event. Use it for a command
  that acts on a release or on each repeat, or that reads the event's data, as a menu item's
  value does.
- `addHeld(name)` registers a command that the app reads with `held()` rather than handling.
  Its event is handled and does nothing.
- Each takes a last argument that says what the command does while the game is paused.
  `Commands::Paused::Drops`, the default, drops it but for a release, and `held()` reads it as
  not held. `Commands::Paused::Runs` runs it, as a menu's commands do.
  [Loop.md](Loop.md#a-paused-game) has the rule.

**Register in the constructor.** A test can then build the app without a window and check the
bindings it ships with `Engine::unhandled(document)`. Every game's suite does this for its
`data/mappings.json`. A handler runs only once the loop has started, so it may use what
`start()` builds.

- After `start()`, the engine logs each binding whose command nothing registered.
  `Engine::unhandled()` returns the same list.
- A command that arrives with no handler is logged as a warning. A menu item that names a
  command nothing handles shows up this way.
- A name registered twice is refused, and the first handler stays.
- The engine registers `ui::quit`, which ends the loop once the app agrees (see
  [Lifecycle.md](Lifecycle.md#rules)), and `ui::fullscreen`, which switches
  the window between full screen and a window. An app binds them and writes no handler. Both
  run while the game is paused.
- An app's `shell::Shell` registers the pause menu's commands and the statistics command as it
  is built, in the app's constructor. See [Shell.md](Shell.md).

```cpp
AppEngine::AppEngine(const std::string& path) :
    v3d::engine::Engine(path),
    shell_(this, { .menu = true, .statistics = "app::toggleStatistics" }) {
    commands().addHeld("app::moveLeft");                  // read with held() in simulate()
    commands().addPress("app::jump", [this]() {
        scene_->jump();                                   // built in start()
    });
}
```

Background: [ADR-0090](../../adr/engine/0090-input-commands-are-handled-through-one-registry.md)

### Polling the keyboard and mouse

`Engine::keys()` returns an `input::KeyState` and `Engine::mouse()` an `input::MouseState`.
Either is null if the app did not ask for that device's feature.

| Call | Answers |
|---|---|
| `held(name)` | Is it down now? |
| `pressed(name)` | Did it go down during this frame's events? |
| `released(name)` | Did it come up during this frame's events? |
| `mouse()->position()` | Where the cursor is, in window pixels. |
| `mouse()->wheel()` | How many notches the wheel turned this frame. Positive is away from the user. Several notches in one frame add up. |

Keys and buttons are named, using the same names as the binding document.

The loop clears the edges after `render()`, so `tick()` and `render()` see the current frame's
edges. Read edges there and not in `simulate()`. A frame runs as many simulation steps as time
has passed for, which can be none or several, so an edge read in `simulate()` can be missed or
seen twice. A key pressed and released within one frame answers both `pressed()` and
`released()`, and is never `held()`. Polling SDL directly cannot tell you that.

`Engine::held("context::name")` is true while any key bound to that command is down. Use it for
movement or a camera pan read on the fixed step. It reads the keyboard state rather than
counting command edges, so it works for a binding that fires on press only, and it follows a
`rebind()`. Two limits:

- Only keys count. A mouse button bound to a command never makes it held.
- A command is its name and context, without its param. Directions that must be held
  independently need separate commands, not one command with different params.

### Driving an isometric camera

`engine::IsometricController` moves a `type::camera::Isometric` the app owns, from commands:

```cpp
// in the app's constructor, with the controller a member declared after the orbit
AppEngine::AppEngine(const std::string& path) :
    v3d::engine::Engine(path),
    controller_(&orbit_, *this) {
}

// in tick(), from what the mouse did this frame. The wheel is not a command, so the pause is
// checked here
if (!paused()) {
    controller_.wheel(mouse()->wheel());
}
controller_.cursor(mouse()->position(), viewport, ui->capturing());

// in simulate(step)
controller_.simulate(step);
```

- **Bind the keys in the binding document**, to `camera::rotate_left`, `camera::rotate_right`,
  `camera::pan_up`, `camera::pan_down`, `camera::pan_left`, `camera::pan_right`,
  `camera::zoom_in` and `camera::zoom_out`. Other names can be given in
  `IsometricController::Commands`.
- **A rotate command turns one step per press.** A repeat of a held key is ignored, so holding
  the key does not spin the camera. Left turns clockwise seen from above, and right
  counterclockwise.
- **Pan and zoom move while their command is held**, read with `held()` from `simulate()`. The
  speeds are in `IsometricController::Speeds`: world units a second for a pan, and orthographic
  half height a second for a zoom. A pan follows the view's own axes, so up stays up on screen
  after a rotate.
- **It registers its commands in the app's registry as it is built**, the rotates with handlers
  and the pans and zooms as held. It is built in the app's constructor, so the engine finds them
  handled when it reads the bindings. A command something registered first is left as it is.
  A paused game therefore neither turns, pans nor zooms its camera. A key the app consumes in
  `onEvent()` or with `consume()` makes no command, and so does not turn the camera either.
- **The wheel zooms a step a notch.** `wheel(notches)` zooms by `Speeds::notch` of half height a
  notch, inside the orbit's clamps. A notch away from the player zooms in. A negative
  `Speeds::notch` turns the wheel round, for a player who prefers it the other way. A notch is not
  held, so it zooms when `wheel()` is called rather than over a step. Pass what the mouse turned
  since the last call. `MouseState::wheel()` gives that amount.
- **Edge pan is off until `edgePan(margin)` turns it on.** With a margin in pixels, a cursor within
  it of an edge pans the view toward that edge at `Speeds::pan`, from `simulate()`. The top edge is
  forward. `cursor(at, viewport, overUi)` tells the controller where the cursor is. A cursor outside
  the window, or over the ui, pans nothing. A key held toward the same edge pans at one speed, not
  two. `edgePan(0)` turns it off again, for a player who has turned it off.
- Destroying the controller removes the commands it registered.

### Mouse look

Call `window()->relativeMouse(true)`. The pointer is hidden and held inside the window, and
`event::kind::MouseMotion::motion()` reports how far the mouse moved, even at the edge of the
screen. The platform releases the mouse while the window is unfocused and takes it back when
focus returns. Turn the mode off only for the app's own reasons, such as a menu that needs a
pointer. voxel does this while its menu is open.
