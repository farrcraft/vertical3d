# Game menu, statistics overlay, file chooser and prompt

Five ready-made pieces of ui in `ui::shell` that games and the editor share.

## GameMenu, StatisticsOverlay, FileChooser, FileDialog and Prompt

These classes in `v3d::ui::shell` are the parts of a game's shell that every game would
otherwise write the same way. An app that writes its own version of one has diverged from
the api rather than customised it.

### GameMenu

`GameMenu` is the pause menu a game puts up over itself. An app on the game engine has its
`shell::Shell` build it with `Options::menu`, as [engine/Shell.md](../engine/Shell.md) shows. The
shell calls `declare()` in its constructor and builds the menu in `start()`:

```cpp
// in a constructor
v3d::ui::shell::GameMenu::declare(commands, menu_);

// once the ui is loaded. The shell's callback pauses the engine, then calls the app's own
menu_ = boost::make_shared<v3d::ui::shell::GameMenu>(ui, [this](bool suspended) {
    engine_->pause(suspended);
});
```

- It shows and hides a container, `game-menu` by default, and drives the `Menu` inside it,
  `main-menu` by default. Both names can be passed to the constructor.
- The container dims the game behind it with the theme's `backdrop`, whatever its document
  says. The menu is drawn as a centred menu, in the safe area under its title, with the chosen
  item's three cues ([Components.md](Components.md#notes-on-individual-components)).
- `GameMenu::declare(commands, menu)` registers its commands in the `ui` context:
  `showGameMenu` toggles it, `menuPrevious`, `menuNext` and `selectMenu` navigate it
  while it is up, and `menuLess` and `menuMore` step the chosen slider. An app calls it from
  its constructor, before the menu exists, and passes the member it will hold the menu in.
  Each command does nothing while that member is empty. An app binds these in its mappings,
  for example `escape` to `showGameMenu`. These command names cannot be changed. Each runs
  while the game is paused, since the menu is up while it is.
- `toggle()` opens the menu, or steps back out of a submenu. Closing the top level resumes
  the game.
- The `Suspend` callback runs with `true` as the menu opens and `false` as it closes. Do
  only small things in it, such as setting a flag. Tearing something down inside it can
  break the toggle that called it.
- `item(command)` finds the item that sends a command, in any submenu. An app gives a
  setting's item the value the game holds, so the row shows it before the player changes it.
- `capturing()` is true while an input item is waiting for a value. The app sends the next
  key to `capture(value)` instead of acting on it. This is how a rebinding screen works.
- If the document names no such container, every call does nothing and the game runs without
  a menu.

### StatisticsOverlay

`StatisticsOverlay` draws the loop's frame timings in the corner of the frame. `Screen`
builds one unless told not to.

- It starts hidden. `toggle()` and `visible(bool)` show it.
- It draws from a `Sample` the app hands it each frame: the mean and last frame time in
  nanoseconds, the simulation steps the last frame ran, and a list of named timing spans.
  The app copies these out of `engine::Statistics`.
- `size` defaults to 16 pixels, smaller than the ui's own text.
- It is drawn in the theme's `hud` style named `statistics`, or its first `hud` style: a plate
  of the panel's colour as opaque as `plate-opacity`, with the text over it
  ([Themes.md](Themes.md#text-over-the-scene)). `Screen` hands it the style each frame.
- `device(name)` sets a top line naming the GPU. `Screen` sets it from
  `Device::description()` when it builds the overlay.
- `lines(sample)` returns the frame's lines without drawing them, and `content(sample)` returns
  every line `draw()` would draw.

### FileChooser

`FileChooser` lets a player choose a file to open or a name to save under, drawn in the
game's own ui. It works over a fullscreen game and follows the theme.

It adds no component type. It drives components the document names (defaults in
`FileChooser::Names`):

| Name | Component | Holds |
|---|---|---|
| `chooser` | a container | shown and hidden |
| `files` | a `list` | the directory listing |
| `name` | a `textbox` | the name typed or picked |
| `folder` | a `label` | where the list is, or the question being asked |

```cpp
chooser_->open(FileChooser::Mode::Save, directory, { ".json" }, [this](const boost::filesystem::path& chosen) {
    save(chosen);
});
```

- The app routes the list's command to `pick()`, and its buttons' commands to `accept()` and
  `close()`.
- The listing is `..` (except at the root), then the directories, then the files that have one
  of the extensions, each sorted by name. With no extensions, every file is listed.
- `pick()` on a directory steps into it, on `..` steps up, and on a file puts its name in the
  field. A new listing has no row chosen, so a `pick()` with no row named does nothing until one
  is chosen in it.
- `accept()` refuses a name that is empty, `.` or `..`, or that contains a separator or a
  colon. A colon is refused on every platform: on Windows it makes a drive relative path or an
  alternate data stream. A name must also be its own file name, so no other form leaves the
  directory. In `Open` mode `accept()` refuses a file that does not exist.
- In `Save` mode a name with none of the extensions is given the first. Saving over an
  existing file asks first: `accept()` returns false and `confirming()` is true. Listing another
  directory clears the question. Accepting the same name again in the same directory replaces
  the file.

### FileDialog

`FileDialog` opens the platform's own dialog for a file to open or a name to save under. Use it in a
windowed tool, where a person expects the platform's places and previews. Use `FileChooser` in a
game, since a platform dialog is not drawn over a full screen game and does not follow the theme.

```cpp
dialog_ = boost::make_shared<v3d::ui::shell::FileDialog>(window());

const auto opened = dialog_->open({ .mode = FileDialog::Mode::Open, .location = directory,
    .filters = { { .name = "Images", .extensions = { ".png", ".exr" } } } }, [this](const FileDialog::Answer& answer) {
    if (answer && *answer) {
        read(**answer);
    }
});

dialog_->update();      // once a frame
```

- `open()` is called on the main thread and returns at once. The app keeps running while the dialog
  is up.
- The platform may answer on another thread. The answer waits until `update()`, which calls the
  handler on the thread that calls it and returns true. An app that does not call `update()` gets no
  answer.
- The answer is a path, no path when the person cancelled, or a `Failure` with the platform's
  reason.
- One dialog is up at a time. `open()` fails while `waiting()` is true. A handler can open the next.
- **A headless app gets no dialog.** `open()` fails when the app has no window, or its window is not
  created. Give a command that opens a dialog a path parameter too, so that a script can pass one.
- A `Filter` with no extensions lists every file, and so does a request with no filters.
- `location` is a directory that exists, or a file to start from. A path that is not a directory is
  read as a file in the directory above it, so an app that may name a missing directory looks for
  the nearest one above it that exists. It can be relative, with either separator.
- In `Save` mode the platform asks before it answers with a file that exists. The name is as it was
  typed, so it may have none of the extensions. An app that adds one then checks
  whether that file exists and asks before it replaces it, since the platform did not ask about it.
- `openSeveral()` opens a dialog that chooses any number of files to open. Its answer is a list of
  at least one path, no list when the person cancelled, or a `Failure`. The paths are in the order
  the platform gives them, which cannot be relied on: it need not be the order they were chosen in
  or the order of their names. Sort them when the order matters.
- An answer that comes after the `FileDialog` has gone is dropped.

### Prompt

`Prompt` asks one question with up to three answers, such as "Save changes?" with Save,
Discard and Cancel. Like the chooser, it adds no component type and drives components the
document names (defaults in `Prompt::Names`):

| Name | Component | Holds |
|---|---|---|
| `prompt` | a container | shown and hidden |
| `question` | a `label` | the question |
| `answer0`, `answer1`, `answer2` | `button`s | one answer each, in order |

```cpp
prompt_->open("Save changes?", {
    { "Save", [this]() { save(); } },
    { "Discard", [this]() { discard(); } },
    { "Cancel", {} }
}, {});
```

- The app routes each button's command to `answer(place)`, and anything that dismisses the
  prompt to `cancel()`.
- Each button is labelled with its answer. A button with no answer is hidden. Answers past
  `Prompt::most` are not offered.
- The prompt closes before a handler runs, so a handler can open another prompt.
- `cancel()` runs the handler given to `open()` for a dismissal. Opening a prompt while one is
  up cancels the first.
- An answer or a cancel on a prompt that is not up does nothing.
