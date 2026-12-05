# The window

`v3d::window::Window`, in [api/window/Window.h](../../../api/window/Window.h), is the OS window
and the platform calls that act on it. It is a library of its own, `window`, which links SDL3
and no graphics API. `engine`, `render` and `ui` each use it.

## Who makes it

**The engine opens the window when an app asks for `Feature::Window`.** The size comes from the
`window` config document, and `window()` returns it from `start()` until `release()` has run.
An app with no `Feature::Window` has no window, and builds and runs without the Vulkan SDK.

**The renderer names the flags a window is made with.** The window names no graphics API, and a
window made with no flags is one nothing presents to through one. A Vulkan surface can be made
only for a window made with `SDL_WINDOW_VULKAN`, and SDL loads the Vulkan loader as it makes
one. `render::realtime::WindowRenderer::WINDOW_FLAGS` holds the flags it needs.
`Engine::presentWith(flags)` names them for every window the engine opens, the app's own and
each `addWindow()` opens, and is called before the engine initializes. `shell::Shell` calls it
as it is built, so a game that builds its shell in its constructor needs nothing more. An app that
draws through a `WindowRenderer` without the shell calls it in its own constructor. A window
made without the flags fails when the renderer makes its surface.

**An app can add more windows.** `Engine::addWindow(size)` opens another window beside the app's
own, once that one is open, and `removeWindow(window)` destroys it. It returns a
`std::expected` of the window, whose failure says the app's own window is not open yet or gives
SDL's reason. The app releases whatever
presents to an added window before removing it. Any still open when the engine shuts down are
destroyed before its own window.

- Closing an added window publishes `event::kind::WindowClose` with the window's id, and quits
  nothing. The app decides what it means, and removes the window if it goes.
- The engine keeps an added window's size as it is resized, and publishes `WindowResize` with its
  id.
- An added window's focus, scale and being minimised are not reported. Only the app's own window
  pauses the loop when it is minimised.

A program that does not run the engine can make a window itself. It starts SDL's video
subsystem, constructs a `Window` with a logger, and calls `create(size, flags)`. The flags are
those of the renderer that will present to it, or 0. `create()` returns a
`std::expected<void, type::Failure>`, whose failure gives SDL's reason when the window cannot be
made. A window made for Vulkan on a machine with no Vulkan driver fails here.

## What it does

| Call | What it does |
|---|---|
| `width()`, `height()` | The size the window was last given. The engine records each resize SDL reports |
| `request(size)` | Asks for a size. The recorded size changes only when SDL reports the resize |
| `caption(text)` | Sets the title |
| `icon(sizes)` | Sets the icon the title bar and the taskbar show, from square RGBA pictures at several sizes. The platform picks the nearest to what it draws. The engine calls it with the icon the window config names |
| `focused()` | Whether the window has keyboard focus |
| `fullscreen(on)` | Fills the display the window is on, or goes back to a window. Its failure gives SDL's reason, or says the window has not been created |
| `textInput(on)` | Starts or stops the platform composing text. `ui::shell::Keyboard` calls it as focus moves |
| `relativeMouse(on)` | Hides the cursor and holds it in the window, for mouselook |
| `cursor(on)`, `warpCursor(x, y)` | Shows or hides the cursor, and moves it |
| `pointer(shape)` | Shows the pointer as an arrow, or as a cursor for resizing columns or rows. The shape lasts until another is asked for |
| `sdl()` | The `SDL_Window`, for a renderer to present to |
| `id()` | The number the platform knows the window by, which window and mouse events carry. 0 before `create()` |

## Presenting to it

**A renderer makes the surface it presents to from `sdl()`.** `WindowRenderer::initialize(window)`
does this, and `WindowRenderer::open(window)` presents to another window with the same device.
Every surface is made against one Vulkan instance for the process, which
`render::realtime::sharedInstance()` returns. It is made on first use and destroyed when the
last thing holding it lets go, so two windows share it, and a renderer that is released and
made again gets a new one.

**A renderer is released before its window is destroyed.** The renderer's device holds the
surface, and a surface has to go before the window it presents to. The engine destroys the
window after the app's `release()`, so an app releases its renderer there.
[Lifecycle.md](Lifecycle.md) has the order.

Background: [ADR-0116](../../adr/engine/0116-platform-the-window-is-a-library-below-the-renderer.md)
