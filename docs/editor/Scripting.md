# Scripting

How a script names the commands it runs and what they act on, how the editor lists what was
run, and what runs a script. Read
[CommandsAndUndo.md](CommandsAndUndo.md) first for how a command is registered and reached from
a menu or a key.

## Commands a script can run

A script runs the same commands a menu or a key does, by the same name. Its path is the
command's name with each `::` a dot, so `create::poly::cube` is `create.poly.cube()`.

**Each command declares what it takes.** A command a script can run is registered through
`CommandTable::script()`, with a `script::Parameter` for each argument it takes, by name and
type. A menu or a key runs it with nothing given. A script passes an object of arguments, and
may leave any of them out. The handler fills each one left out from the editor's state through
the `script::Arguments` it is given, so one handler serves both. A value filled is kept as if it
had been given.

| Type | A script writes | Filled from, typically |
|---|---|---|
| `Boolean` | `true` or `false` | the opposite of a toggle's state |
| `Number` | any finite number | |
| `Integer` | a whole number an `int` holds, without a point. A frame is one | the current frame |
| `Vector` | an array of three numbers, x, y and z | the active view's camera |
| `Text` | a string | |
| `Item` | an item's name | |
| `Items` | an array of item names | the selected items |
| `Parts` | an array of parts, in the form below | the selected parts |
| `Keys` | an array of keys, in the form below | the keys chosen in the timeline |

`CommandTable::run()` runs a command as a script does. It refuses, and runs nothing, when no
command a script can run has the name, when an argument names no parameter, or when a value is
not of its parameter's type. A command that runs and then cannot do what it was asked says so
as a notice, as it does from a menu, and returns the refusal, which `run()` returns in turn. A
script is told what the command returned, whatever the journal lists.

The commands a script can run are those of `EditCommands`, `MaterialCommands`, `PlaybackCommands`
and `RenderCommands`, the select masks, the transform modes, `project::save`,
`project::import_scene`, `project::export_scene` and `workspace::open`. A command that
takes the whole event, such as a held camera move or an area's command, is not one, nor is a
dialog's button.

| Command | Takes | Described in |
|---|---|---|
| `timeline::set` | `items`, `frame` | [Animation.md](Animation.md#the-timeline) |
| `timeline::delete_keys` | `keys` | [Animation.md](Animation.md#the-timeline-editor) |
| `timeline::auto_key` | `on` | [Animation.md](Animation.md#auto-key) |
| `timeline::interpolation` | `interpolation`, `items`, `path`, `frame` | [Animation.md](Animation.md#a-keys-interpolation) |
| `timeline::new_key_interpolation` | `interpolation` | [Animation.md](Animation.md#a-keys-interpolation) |
| `timeline::range` | `start`, `end`, `rate` | [Setting values by name](#setting-values-by-name) |
| `timeline::playback::next_key`, `previous_key`, `first_key`, `last_key` | `items` | [Animation.md](Animation.md#the-timeline) |
| `timeline::playback::toggle` | `on` | [Animation.md](Animation.md#the-timeline) |
| `edit::hide`, `edit::isolate` | `items` | [Scene.md](Scene.md#the-scene) |
| `edit::make_unique` | `items` | [Scene.md](Scene.md#shared-geometry) |
| `edit::rotation_order` | `items`, `order`, `keep_pose` | [Scene.md](Scene.md#the-scene) |
| `edit::rename` | `item`, `name` | [Setting values by name](#setting-values-by-name) |
| `edit::set` | `items`, `path`, `value` | [Setting values by name](#setting-values-by-name) |
| `material::create` | `name` | [Scene.md](Scene.md#materials) |
| `material::set` | `material`, `input`, `value`, `color`, `vector`, `space`, `node`, `terminal` | below |
| `material::add_node` | `material`, `definition`, `name` | below |
| `material::link` | `material`, `from`, `output`, `input`, `node`, `terminal` | below |
| `material::assign` | `items`, `material` | [Scene.md](Scene.md#materials) |
| `workspace::open` | `name` | below |
| `create::group` | `items` | [Scene.md](Scene.md#hierarchy) |
| `create::light::point`, `distant`, `spot` | `translation`, `rotation` | below |
| `create::perspective::camera`, `create::ortho::camera` | `translation`, `rotation`, `fov`, `extent`, `near`, `far` | below |
| `render::batch` | `translation`, `rotation`, `fov`, `extent`, `near`, `far`, `orthographic` | [Rendering.md](Rendering.md#batch-render) |
| `render::batch_processes` | `count` | [Rendering.md](Rendering.md#batch-render) |
| `project::import_scene` | `file` | below |
| `project::export_scene` | `file` | below |
| `transform::place` | `items`, `translation`, `rotation`, `scale`, `space` | [Placing an item by value](#placing-an-item-by-value) |
| `transform::poly::split_edge`, `split_face`, `extrude_face`, `inset_face`, `merge_vertices` | `parts` | [Scene.md](Scene.md#modelling-operations) |
| `transform::poly::move` | `parts`, `offset` | [Setting values by name](#setting-values-by-name) |
| `transform::poly::shade_smooth`, `shade_flat`, `mark_sharp`, `clear_sharp`, `clear_crease` | `parts` | [Scene.md](Scene.md#setting-attributes) |
| `transform::poly::crease` | `parts`, `sharpness` | [Scene.md](Scene.md#setting-attributes) |
| `transform::poly::color` | `parts`, `color` | [Scene.md](Scene.md#setting-attributes) |

Every other command a script can run takes nothing.

**A material** is named by its name. `material::create` gives a new one the lowest free number after
a name that is taken, and calls one with no `name` `Material`. `material::set` sets one input of its
surface, by its OpenPBR name: a number from `value`, or a colour from `color`, which is linear with
the primaries of an sRGB display. `space` names another space for it, and an empty one is the
working space. It refuses an input of another type, and a value outside the input's range.
`material::assign` gives the material to every face of the mesh items.

**A material's patterns** are built by name too. `material::add_node` adds a node of a MaterialX
`definition`, such as `ND_noise3d_color3`, called `name` or else after its category, or a
displacement when the definition is of one. `material::link` feeds an `input` from the node `from`,
whose `output` is named only when it has several. The input is the surface's, or one of the pattern
node `node` names, or of the `terminal` it names, which is `surface`, `displacement` or `volume`.
`material::set` takes both the same way, and sets a whole number from `value` and a vector of three
from `vector`.

**A workspace** is named by its name. `workspace::open` shows it as its tab does, and refuses a name
no workspace has.

**What a command sees of a view.** A light is made where a view is, facing the way it looks. A
camera takes the view's lens as well, and a batch the view's projection too. Each takes the view
as the parameters above, which `app::viewpoint()` reads. Its `translation` is where the view is.
Its `rotation` is three angles in degrees, turned in `XYZ`, the order a new item takes, as the
properties editor shows an item's. `fov`
is in degrees, `extent` is half the height an orthographic view sees, and `near` and `far` are
the clipping distances. Each parameter left out is filled from the active view's camera, so the
line makes the same camera again without a view. With no active view, a parameter left out is
refused, and nothing is made.

A batch renders from each scene camera, and needs a view only when the scene has none. It fills
the parameters only then. Render View takes nothing. The render view renders the shot again
whenever the shot or the scene changes, so its line starts the same live render from whatever
view is active, as [Rendering.md](Rendering.md#what-is-rendered) says.

**With no views.** Every command a script can run acts or refuses with a notice when the editor
has no window. It then has no areas, views or pointer, and no render view, file dialog or
prompt. A command that needs one of them refuses:

- **Render View** needs an active view and the render view.
- **The render settings** need an area to show their editor in.
- **A batch of a scene with no camera** needs an active view for any parameter a script leaves
  out, since it has nothing else to render from.
- **A camera or a light** needs an active view for any parameter a script leaves out.
- **`workspace::open`** needs a window to show a workspace in.

A batch of a scene with a camera needs no view. The editor holds the batch beside the document,
so it runs with no window, and Render Stop stops it then. Every other command a script can run
acts on the document, the tools or the playback, and needs no view.
`app::CommandSet` holds every class of commands the editor registers. The editor's suite runs
each command a script can run through one made with no window, so a command added to any of
those classes is held to the rule.

**A modelling operation and its parts.** From a menu or a key, a modelling operation needs the
select mask that selects the parts it works on, as
[Scene.md](Scene.md#modelling-operations) says, and runs on the selected parts. From a script it
selects the parts it names first, whatever the mask was. The parts must all be of the kind the
operation works on. The operation's mask is chosen, and then the parts and the items that hold
them are selected, and nothing else of any item. A refused list changes neither the mask nor the
selection. Selection is not history, so undo leaves it as the script left it. The attribute
commands of [Scene.md](Scene.md#setting-attributes) take their parts the same way. A crease
works on edges or vertices, and a colour on vertices or faces: the first part a script names
chooses the kind, and with none named the mask in force does. Neither has a value to fill, so
a `sharpness` or a `color` left out is refused before anything is selected. A `color` is its
linear red, green and blue, and is painted opaque.

**Importing by name.** `project::import_scene` imports the glTF file or USD stage its `file`
names, as File > Import does a file chosen, and as one change. A relative path is read from the
project's directory, wherever the editor was started, so a script and the files it imports move
with the project. With no file named it is refused, since there is nothing to fill it from. It
is on no menu. File > Import > glTF and USD choose a file instead, and are not commands a script
can run.

**Exporting by name.** `project::export_scene` writes the scene to the file its `file` names,
as glTF, USD or RIB by its extension, as File > Export does a file chosen. A relative path is
written in the project's directory. With no file named, or an extension of none of the three,
it is refused and writes nothing. A RIB file with no active view is seen from a scene camera,
and a scene with none is refused, as [Files.md](Files.md#rib-export) describes. One command
takes every format because `export` is a reserved word, so `project.export.gltf()` could not
be declared. It is on no menu.

Background: [ADR-0152](../adr/editor/0152-editor-scripts-call-named-commands-with-typed-arguments.md)

## Placing an item by value

`transform::place` sets the placements of the items it is given, the selection by default, as
one change. `translation`, `rotation` and `scale` are each three numbers, and each is optional.
A value left out keeps what the current frame shows of each item, and is not filled. The
rotation is three angles in degrees, turned in each item's own order. With no value given, the
command is refused.

**The space.** `space` is `"parent"` by default, or `"scene"`.

- **In the parent's space** the values are the item's own placement. They are the numbers the
  properties editor shows and a key holds.
- **In the scene's space** the values say where the item stands, how it is turned and how large
  it is in the scene. The command sets the placement in the parent's space that puts it there. A
  value left out keeps the item's own. An item is placed after the items above it that are
  given too, so each ends where the values say.
- **What the scene's space cannot hold.** A rotation or a scale in the scene's space is refused
  under parents that do not scale the item evenly. A scale is even when it is the same positive
  amount on every axis, with no shear. Under parents that scale the item by nothing on some axis,
  any value in the scene's space is refused. A translation alone is set under any other parent.

**What it changes.** When one item cannot take the values, the command is refused, and no item
is placed. When every item already stands where the values put it, it changes nothing and says
so, which is not a refusal. Otherwise each item takes its new placement, and auto key keys what
was set, as [Animation.md](Animation.md#auto-key) describes. Undo puts back each item's
placement and the keys together.

Background: [ADR-0219](../adr/editor/0219-editor-a-placement-is-set-in-the-parents-space-or-the-scenes.md)

## Setting values by name

A script sets by value what a person sets with the properties editor, the timeline editor or a
manipulator. None of these four commands is on a menu, and none has a value to fill, so a value
left out is refused before anything changes.

- **`edit::rename`** gives one item its `name`, as one change named `rename`. The item is the
  one `item` names, or the one selected item, which then fills the parameter, so a line straight
  after a create command names what it made. With no item named and not exactly one selected, it
  is refused. A name another item has is made unique by `Scene::available()`, as the properties
  editor makes one, so `Body` becomes `Body.001`. An empty name is refused, and the name the
  item has already changes nothing.
- **`edit::set`** sets one number a curve can drive on the items it is given, the selection by
  default, named by its `path` as [Animation.md](Animation.md#what-is-keyed) lists them. Each
  item starts from what the current frame shows, as `transform::place` does, and takes the value.
  An angle is one of the three the item turns through in its own order, and the other two keep
  theirs. A path an item does not declare, and a value that leaves a lens or an emission invalid,
  are refused, and no item changes. It is one `command::Edit` over every item, named
  `set <path>`, and auto key keys it with the edit, as an edit in the properties editor is keyed.
  Items that hold the value already change nothing.
- **`timeline::range`** gives the timeline its `start`, `end` and `rate` through
  `Document::timing()`, as the timeline editor's fields do. A value left out is the timeline's,
  which fills it, and with none given it is refused.
- **`transform::poly::move`** moves the parts it is given by its `offset`, three numbers in each
  item's own space, the space its geometry is in, before its placement. Its parts are vertices,
  edges, faces or a curve's handles, taken as the attribute commands take theirs: the first part
  named chooses the kind. An edge brings its two vertices and a face its loop's, each once, as
  `manipulator::Target` gathers them for a drag, and the faces around a moved vertex take their
  new normals. It is one `command::Vertex` named `move`, as a drag is one, and undo puts back
  the points and normals it stored. An offset of nothing changes nothing. A modelling operation
  leaves parts where they were, as an extrude does, and this is how a script moves them.

## Text forms

`script/Text.h` reads and writes what a script names.

- **An item** is named by its name, which is unique in its scene, as
  [Scene.md](Scene.md#the-scene) says. A name no item has is refused, saying which.
- **Parts** of one item, in a run of indices, are written as the item's name, a dot and a
  letter for the kind of part. The index, or the first and last of the run, follows in
  brackets: `Cube.f[2]`, `Cube.v[0:3]`. The letters are `v` for a vertex or a curve's control
  point, `e` for a half edge, `f` for a face and `h` for a curve's handle. The form is read from
  the end, so a name may hold dots and brackets, as `Cube.001.v[0:3]` does. Selected parts are
  written in rising runs, each kind of each item apart.
- **A frame** is a whole number.
- **A key** is every key one item has on one frame, written as the item's name, an `@` and the
  frame: `Cube@12`, `Cube@2.5`. The form is read from the end, so a name may hold an `@`. A text
  not in the form is refused, as is an item the scene does not hold, or a frame it has no key on.
- **A vector** is three numbers. One filled from the editor's state is listed as the shortest
  decimal that reads back as the same value, so a line shows `0.1` rather than the digits of the
  float nearest it.

Parts that cannot be selected are refused, and the selection is left as it was. A text not in
the form is refused, and so is a part of another kind than the one asked for. An item that does
not exist is refused, as is a kind of part the item lacks or an index past its parts.

## The journal

`script::Journal` lists what the editor ran and what it said, in the order it happened. The
console shows it. `CommandTable::journal()` holds the editor's one journal, and the
`app::Reporter` points at it.

- **A command** a script can run is listed as the line that runs it again, whichever of a menu,
  a key or a script ran it, as `timeline.set({ items: ["Cube"], frame: 24 })`. The arguments
  are written in the order of the parameters, filled ones included, so running the line again
  acts on the same items at the same frame. A toggle is listed with the state it set, as
  `timeline.auto_key({ on: true })`, so the line sets it rather than flipping it.
- **A notice** follows the command that posted it, as done or refused. `Reporter::report()` and
  `Reporter::refuse()` list it.
- **A console line** is listed as typed before what it ran. What a script printed or a line
  came to is listed as said, and the problem a script stopped on as failed.
- The line goes in before the command runs, and is written again with its filled arguments
  once it has, so what the command said follows it.
- A command that cannot be run as a script is not listed.
- The journal keeps the last 1000 entries, and `revision()` moves with every change to it.

## The console

An area can hold a console, the `console` editor, which `control::ConsoleEditor` draws in the
immediate layer. Shift+F4 shows one in the area under the cursor.

- **The list** is the journal, newest at the foot, above the line. A typed line is set after a
  `>` in the active text, a command in the secondary text, a refusal and a problem in red, and
  the rest in the ordinary text. An entry over lines takes a row for each. The wheel scrolls
  back through it, and an entry added brings it to the foot again.
- **The line** takes TypeScript. Return runs it through `app::Scripting`, empties it, and keeps
  the keyboard for the next line. A line of nothing but spaces runs nothing.
- **The arrows.** While a console's line holds the keyboard, the controller gives it the up and
  down arrows before the ui and the bindings. Up steps back through the lines run before, and
  down steps forward, past the newest to the line being written. Every console shares the lines
  run, and each keeps its own line being written and its own scroll.

## Running a script

A script is TypeScript, run by `v3dlib_script` as [api/Scripting.md](../api/Scripting.md)
describes: its types are stripped, and the JavaScript left runs on QuickJS-ng.

`app::Scripting` holds the editor's runtime. The controller builds it over the command table,
and binds it once every command is registered.

- **Each command is a function by its path.** `timeline.set({ items: ["Cube"], frame: 24 })`
  runs `timeline::set` as `CommandTable::run()` does. A command takes one object of arguments,
  or none. Anything else, or a refusal from `run()`, is an `Error` in the script with the
  refusal's text, so a script stops where a menu would show a notice, unless it catches it. A
  command's call comes to `undefined`.
- **`console.log`** lists what it is given in the journal, a string as it is and anything else
  as JSON, joined by spaces.
- **A console line** is listed in the journal as typed. Then come the commands it ran and what
  they said, then the value it came to, or the problem it stopped on as `line:column` and the
  message. Every line runs in the scope the lines before it left.
- **A startup script** is the file the command line names after `--script`.
  `Scripting::startup()` runs it once, in the scope the console's lines share. It runs at the
  end of the controller's `start()`, unless recovery is offered then. In that case it runs once
  the offer is answered or dismissed, on the scene the answer leaves, so a Recover cannot replace
  what the script did. `startup()` returns why the script did not run to its end: a missing
  file name, a file that cannot be read, or a script that stops on a problem. A script run from
  `start()` makes `start()` return that reason. One run after the answer has no caller, so the
  editor logs the reason and quits. Either way the editor does not stay open on a scene the
  script did not finish. The command line is read as
  [api/engine/Lifecycle.md](../api/engine/Lifecycle.md#the-command-line) describes, and the
  editor reads `--script` from what the engine leaves.

**The declarations.** `data/scripts/editor.d.ts` declares every command a script can run, for
`tsc` or an author's editor to check a script against. `script::declarations()` writes it
from the command table: each command is a function in the namespace of its path, and takes an
optional object of its arguments, each optional. A boolean is `boolean`, a number or an
integer is `number`, a vector is `[number, number, number]`, text and an item are `string`, and
items, parts and keys are `string[]`. The
editor suite checks the shipped file against the commands, so a command added or changed means
writing the file again.

**The examples.** `data/scripts/examples/` holds scripts that show how one is written: keying
items, making primitives and taking one back, and catching a refusal. `pillars.ts` finishes a
scene. It imports `pillars.glb`, the file beside it, which places one mesh on two nodes. It then
places the two items, gives one a rotation order and linear keys, makes a camera and a light,
saves, and starts a batch. `robot.ts` models a hovering robot from primitives, shaping each by
moving its faces and with extrudes, insets and a split. It gives the body hard, creased edges and
the antenna's tip a colour. It groups the head and the whole, and keys them and the camera's
field of view over two seconds. It then saves, and exports `robot.glb` and `robot.usda`. The
examples ship with the editor. CI checks each against `editor.d.ts`. The editor suite runs each
headless, in its own process. The project it runs on holds a cube, a timeline of three frames
and renders of 32 by 24 pixels at one sample, and every file beside the examples is copied into
it. An example fails there when the run fails or runs no command, so an example that no longer
works does not ship. The suite also reads back the
project `pillars.ts` saved, and checks that its batch wrote every frame, and the project
`robot.ts` saved, with its parts, attributes, keys and both exports.

Background: [ADR-0153](../adr/editor/0153-editor-scripts-are-typescript-run-on-quickjs.md)

## The headless run

`vertical3d-headless` is the editor as a console program. It runs a script against a project
with no window, and a shell, a build or a farm waits for it and reads its exit status. It is
built beside `vertical3d.exe` from `src/headless.cxx`, and reads the editor's config from its own
data directory. It runs as the same user as the editor, so it writes the same log and reads the
same settings.

```
vertical3d-headless --script <file> [--project <directory>] [--processes <count>]
```

**What it builds.** The controller is made with `Controller::Run::Headless`, and its
`features()` asks the engine for the config alone, with no window and no input. `start()` builds
the document, the playback, the batch, the camera profiles and the tools. It builds no views,
areas, pointer, ui, renderer, render view, file dialog or prompt. Every command a script can
run acts or refuses as [With no views](#commands-a-script-can-run) says.

**What it runs.** `start()` does the whole run through `editor::HeadlessRun`, in this order:

1. **The project.** `--project` names a directory. One that holds a project's manifest is
   opened. Any other is a new project, which a save writes there. With no `--project`, the run
   works on the editor's default project. No recovery is offered.
2. **The count of processes.** `--processes` gives how many frames the run's batch renders at
   once, a whole number above 0. It replaces the user's setting for this run, and leaves the
   setting as it is. [Rendering.md](Rendering.md) says how a batch shares the machine.
3. **The script.** `--script` is required, and runs as a startup script does, in the scope a
   console's lines share.
4. **The batch.** A batch the script started renders every frame before the run ends.

It then quits, and the loop runs no frame.

**The exit status** is 0 when every step does what it was asked. It is a failure when there is no
`--script`, or when the project cannot be opened. It is a failure too when `--processes` is not a
whole number above 0, when the script stops on a problem, or when any frame fails. A command that
refuses is an `Error` in the script, so a refusal the script does not catch fails the run. A run
that fails ends at once, and a batch still rendering is stopped.

**The output.** The log goes where the editor's goes. The journal is printed on the standard
output as it grows, after each command and at the end of the run, through `script::printed()`:

- A command and a typed line are printed as they are, as the line that runs it again.
- Anything else is a comment, `// `, for each line of its text. A refusal begins `refused: `, and
  the problem the run stopped on begins `failed: `. A notice that something was done and what a
  script printed begin with nothing more.

What a run prints is therefore a script that runs the same commands again, with what they said
as comments. A run that fails prints why as its last line.

Background: [ADR-0220](../adr/editor/0220-editor-a-headless-run-is-a-console-program-of-its-own.md)
