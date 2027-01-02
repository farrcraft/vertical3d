# Commands and undo

How a menu item, toolbar button or key reaches the code that handles it, how a change is
made and recorded so it can be undone, and how the mouse reaches the tools.

## The document and its operations

`v3d::editor::document::Document` is what the editor edits: the scene, its `command::Stack`, and the
`Project` it is kept in, with the saved position, the autosave and the recovery that go with
them. It is in `src/document/`.

**Every change a user can ask for is an operation on the document.** An operation applies
itself, records itself in the history, and returns an `Outcome`. That is a `std::expected` of
`Done`, which holds the message to show and whether undo takes the change back, or of the
`type::Failure` whose reason says why it refused. An operation that cannot run changes nothing
and records nothing.
A message counts things through `document::counted()`, which writes the word singular for
one: `1 item`, `3 keys`. The status bar counts the same way.

- **What an operation acts on is in its arguments or its name.** `group(items)` and
  `key(items, frame)` take the items. `createCamera(at, projection)` takes the view's camera
  profile. The modelling operations act on the scene's selected parts, as `splitEdges()` says.
  None of them reads the select tool, the active view or the pane under the cursor.
- **The command table supplies the arguments.** Each handler reads the selection, the frame or
  the active view from the parts of the editor its class was given, and passes them in. The
  select mask is a rule of the ui, not of the document, so the handler checks it before a
  modelling operation runs.
- **A gesture is not an operation.** A tool changes the document while the cursor moves, and
  records the gesture in `Document::history()` when it ends.
- **A frame is not a change.** `Document::goTo()` moves the current frame, which drops every
  pending edit to a keyed property, and records nothing.

Opening, saving, the autosave and recovery are on the document too. What asks the user first,
the file dialog and the save prompt, is in `project::Files` and
`project::FileChoice` in `src/app/project/`.

## Undo

`v3d::editor::command::Command` is a record of a change that has **already been made**. It has
`undo()`, `redo()` and `name()`, and no `execute()`. `command::Stack::push` stores a command and
never applies it.

**One gesture is one command.** A manipulator drag changes the meshes on every motion event so
the user sees them move. `tool::Transform` records one `command::Transform` when the drag ends,
holding each moved item's `Placement` (translation, rotation and scale) from the start and the
end of the gesture. Undo puts every whole starting placement back, so one undo restores a whole
set.

A gesture on components records one `command::Vertex` instead. It holds each moved vertex's
position, and each recomputed face normal, from the start and the end of the gesture. Undo and
redo write the stored values back rather than applying an inverse motion, so they restore the
mesh exactly. A gesture that moved no vertex records nothing.

An edit in the properties editor records one `command::Edit` when it ends: a drag of a number
is let go, a field gives up the keyboard, or a choice is made. It holds the item's name,
placement, lens, emission and style, and a joint's rest and axis, from the start and the end of
the edit. Undo and redo write either end back whole. An edit that changed nothing records
nothing. A drag of a value of a figure's slot, attachment or image records the
`command::figure::Change` that a script's command makes, and one of a joint's length a
`command::figure::bone::Length`.

A change to a material records one `command::Material`. It holds the whole material from before the
change and from after it, and undo and redo put either in the scene. Its functions `create()`,
`duplicate()`, `rename()`, `remove()` and `set()` each make one and leave the scene as it is, and
`redo()` makes the change.

- **`set()` sets or clears one input**, named by a `command::Material::Address`: a terminal's shader
  or a pattern node, and the input's name there. Clearing an input lets it take its definition's
  default.
- **A change that cannot be made is a `type::Failure`** that says why. The scene may have no such
  material, or the material no such shader or node. An input is refused when it would give the
  material a fault that `material::check()` finds or, once it has pattern nodes, one that
  `materialx::check()` finds against MaterialX's definitions.
  A fault the material has already does not stop another input being set.
- **A change that changes nothing is a command whose `empty()` is true**, such as a rename to the
  name the material has.
- **Undoing a deletion gives the material back to the slots that had it.**
- **A drag in the material editor is one change.** Each step of it is written into the scene, and
  one command holds the material from the drag's start and its end.

`command::Pattern` makes the changes to a material's pattern nodes, each a `command::Material` made
and refused the same way:

- **`add()`** adds a node of a MaterialX definition, or a displacement to a material with none. A
  node with no name given is called after its definition's category. A name is made of letters,
  digits and underscores, and takes a number when another node has it.
- **`remove()`** deletes nodes, the displacement or the volume, and clears each input that read
  them. The surface cannot be deleted.
- **`rename()`** renames a node, and what reads it reads it by the new name.
- **`link()`** clears inputs and feeds one from a node's output, as one change.
- **`move()`** sets where a graph shows nodes. It changes nothing a render reads.

A change to which materials meshes wear records one `command::Look`. Its functions `assign()`,
`assignFaces()`, `renameSlot()` and `removeSlot()` each make one and leave the scene as it is.
They refuse and report no change as those of `command::Material` do. The command holds each
changed geometry's slots and attributes, and each changed item's materials, from before the change
and from after it. No part is renumbered, so the component selection is kept.
[Scene.md](Scene.md#materials) says what an assignment does.

A texture set read into a material records one `command::TextureSet`. It holds the
`command::Material` that sets the inputs, and the `command::Look` that gives the material to the
items that are to wear it. Undo takes back the look and then the material.

A change to a mesh's deformers records one `command::Deform`. Its functions `add()`, `remove()`,
`rename()`, `enable()` and `reorder()` each make one and leave the scene as it is. They refuse and
report no change as those of `command::Material` do. The command holds the item's whole stack from
before the change and from after it. A removal takes the curves of the deformer's numbers with it,
and undo puts them back. `Document::deform()` does the change and records it. A number is set
through `Document::set()`, as a `command::Edit`. `bind()` makes one too, and binds a mesh to the
surface of another. `Document::addDeformer()` adds a deformer to each of several meshes, as one
`command::Together`. [Scene.md](Scene.md#deformers) says what a deformer is, and
[what a wrap is](Scene.md#wraps).

A change to what a skin follows records one `command::skin::Change`. Its functions `bind()`,
`unbind()`, `map()` and `blend()` each make one, and refuse and report no change in the same way.
The command holds the item's whole stack too, and the `command::weight::Change` that binding made,
if any. [Scene.md](Scene.md#binding-a-skin) says what each does. `command/skin/Held.h` has what the
commands share that change the skins of other items along with something else: a deleted joint, and
a weight group that is renamed or taken out.

A change to a mesh's blend shapes or their targets records one `command::blend::Change`. Its
functions `hold()`, `release()`, `add()`, `from()`, `use()`, `rename()` and `remove()` each make
one, and refuse and report no change in the same way. The command holds the geometry's parts and
attributes from before the change and from after it, and the whole stack of each item it changes. A
removal keeps the curves of the blend shapes that go, and undo puts them back.
[Scene.md](Scene.md#blend-shapes) says what each does.

A change to the scene's constraints records one `command::constraint::Change`. Its functions
`add()`, `remove()`, `rename()`, `enable()`, `reorder()`, `order()` and `set()` each make one, and
refuse and report no change in the same way. `command::constraint::make()` works out the constraints
that leave items where they stand, or take them to their target, and gives the change that adds
them. The command holds the whole list from before the change and from after it, and the curves of
every constraint's numbers, which undo puts back. `Document::constrain()` does the change and
records it. A number alone is set as any other is, by its path on the first item the constraint
poses. [Scene.md](Scene.md#constraints) says what a constraint is.

The functions of `command::lattice`, `fit()`, `use()`, `resize()` and `interpolate()`, each make a
change to a lattice or to what bends by one, and refuse and report no change in the same way. Two
commands serve them. `command::lattice::Bend` holds the whole stack of each mesh item it changes,
and `command::lattice::Reshape` the points of one lattice, from before the change and from after it.
A fit is the creation of its lattice and a `Bend`, as one command. [Scene.md](Scene.md#lattices)
says what each does.

A change to a mesh's weight groups or weights records one `command::weight::Change`. The functions
of `command/weight/Groups.h`, `Points.h` and `Paint.h`, and `automatic()` of
`command/skin/Automatic.h`, each make one and leave the scene as it is. They refuse and report no
change as those of `command::Material` do. The command holds the geometry's groups and attributes
from before the change and from after it. One to a figure's mesh holds a `command::figure::Change`
instead, which puts the figure's whole setup back. `Document::weigh()` does either and records it.
[Scene.md](Scene.md#changing-weights-in-the-editor) says what a change does.

A change to a figure's slots, attachments or skins records one `command::figure::Change`. The
functions of `command/figure/Slots.h`, `Regions.h`, `Meshes.h`, `Outlines.h`, `Skins.h` and
`order/Order.h` each make one and leave the scene as it is. They refuse and report no change as
those of `command::Material` do. The command holds the figure's whole setup from before the change
and from after it, with each image file it added or read again. `Document::figure()` does the change
and records it. An undo takes out the image files the change added. The command names each file by
its whole path, and the scene names it from the project's directory, so an undo after Save As still
names the right file. [Scene.md](Scene.md#figures) says what a figure holds.

A change to the record of an [image file](Scene.md#figures) records one `command::image::Change`.
The functions of `command/image/Files.h` name the record, move it to another file and set its pixels
to a unit. Those of `Parts.h` set its parts, or add, rename, place or remove one. `Change::remove()`
takes the record out of the scene. Each leaves the scene as it is, and refuses and reports no change
as those of `command::Material` do. Whatever would take away a part that a figure shows is refused.
Reading a painted file again records one `command::image::Reread`, which holds the record and the
setup of each figure that changed, before and after. Matching one of its layers by hand records one
too, and can take a part out of the record.
The command holds the whole record from before the change and from after it, with the layers of its
parts, and names the file by its whole path. An undo gives a part back under the same id.
`Document::image()` does the change and records it. `Document::moveImage()` reads the file a record
is moved to for its size. It does not read one for a record with layers, whose size stays.

The functions of `src/command/chain/` change joints and what follows them. Each makes its change as
it runs, since a later part is measured from an earlier one, and returns a `command::chain::Made`
with the one command that holds it all. `Document::link()` records that command. A function that
refuses part way takes back what it did. A `command::chain::Stay` is the part that moves joints by
their rests and gives a new bind to what follows them. [Scene.md](Scene.md#chains-of-joints) says
what each does.

While auto key is on, a `command::Transform` or a `command::Edit` is recorded inside a
`command::Keyed` with the key it set, as [Animation.md](Animation.md#auto-key) describes.
Undo takes back the key and then the edit, and redo makes the edit and then the key.

The rules:

- **The first do goes through `redo()`** where the change is not interactive.
  `Document::create()` builds a `command::Create`, calls `redo()` to add the item, and then pushes
  it. Creating and redoing use the same code. A `command::Create` takes an item of any kind. Every
  operation but a modelling one does the change and records it through `Document::commit()`. A
  modelling operation has changed the mesh by the time it hands back its command, and
  `Document::record()` only pushes it.
- **A command puts back what a removal takes.** Removing an item takes its links and its curves
  with it. A `command::Import` therefore holds the imported items' parents and curves, and sets
  them again each time it is redone. Undoing it removes the items at the top of the import,
  and everything beneath them goes too. It holds the imported materials as well. A redo adds them
  before the items that wear them, and an undo removes them after the items. It holds the setup of
  each imported figure and the records of the images they show. A redo gives both back once the
  items are in the scene, and an undo takes them back before the items go. A `command::Insert`
  does the same for a new figure and for copies. A `command::Remove` holds the place of each item
  in the scene's order too, and the setup of each figure that lost slots with a joint, and its undo
  puts all of it back. A `command::Parent` that takes a joint to another figure holds the setups of
  both.
- **Every path out of a drag records it.** `tool::Transform::commit()` runs on release and on a
  mode change. It pushes only if the placement actually changed, so a handle grabbed and
  released without moving records nothing.
- **A command holds the mesh, not its id.** A mesh removed by an undo stays alive inside the
  command and returns with the same id. Later commands in the history still refer to it.
- **Selection is not history.** Undo does not restore what was selected. `command::Create::undo`
  clears the selection of the item it removes, its components with it, and leaves any other
  selected item selected. A topology command's undo and redo clear the component selection of
  every item that shows the mesh they restore.
  `command::Create::redo` selects the new item and nothing else.
- **The stack has a capacity**, 64 by default. When it is full, the oldest command is dropped.
  An item held by a dropped command is freed then.
- **A new push discards the redo side.**
- **Opening a project clears the history**, so an open cannot be undone. It also cancels any
  drag under way without recording it.

**A topology change is undone from snapshots.** An operation that changes which parts a mesh
holds records a `command::Topology`. It holds the mesh's arrays from before the operation and
from after it, and undo and redo put one back whole, so the numbering comes back exactly. A
`command::Transform` or `command::Vertex` deeper in the history therefore still names the
right parts when it is undone. Undo and redo of a topology change clear that mesh's component
selection, because after a renumbering an old flag could name another part. The object stays
selected.

Background: [ADR-0098](../adr/editor/0098-editor-topology-changes-undone-from-snapshots.md)

Background: [ADR-0016](../adr/editor/0016-editor-undo-records-completed-changes.md)

### The saved position

`command::Stack` also records the position the history was at when the project was last saved.
The project is dirty at any other position, and `command::Stack::dirty()` says so.

- **Save and Save As call `markSaved()`** when the write succeeds. A failed write leaves the
  project dirty.
- **Opening a project clears the history**, and the empty history counts as saved.
- **An undo or a redo can reach the saved position again**, and the project is then clean.
- **A saved position can be lost.** A push after an undo past it discards the commands it lay
  among, and the oldest command dropped from a full stack can take it with it. A lost position is
  never reached again, so the project stays dirty until the next save.
- **The caption follows the flag.** It is refreshed after every command, from the same place
  `syncUi()` runs.

## Commands

A command is anything the user can ask the editor to do: create a cube, change the select mask,
undo, quit. It is identified by a context and a name written together as `"context::name"`, for
example `create::poly::cube` or `transform::rotate`. This is the string `event::Event::str()`
returns.

**The registry.** The engine's `event::Commands` maps each command string to a handler, and
runs the handler each command names. The engine requires every command to be registered in the
app's constructor, before `start()` builds what the handlers act on. Each part of the editor
has a class in `src/app/` that registers that part's commands from the constructor, through a
`CommandTable`.

**Each class takes the parts it reads.** Its constructor takes a `Parts` struct of references
to what the controller holds, and names only what its commands read. The parts are these:

- `app::Reporter` says what a command did: the log, a notice, and the journal.
- `app::Places` holds the windows and their areas. Its `placeOf()` finds the area a command acts
  on, and its `activeView()` the view the pointer last chose. Each part of it is optional. With
  no window there is no layout, view or pointer. `placeOf()` and `activeView()` then give
  nothing, and `show()` returns false.
- `app::Tools` holds the camera, select and transform tools, and chooses the select mask for
  both of the last two.
- The document, the playback, the keys chosen in the timeline, the camera profiles, the render
  view and the dialogs are each the controller's own.

A handler reads its parts when it runs, so the controller can make them in `start()`, after
every command is registered. `app::CommandSet` holds one of each class, made from one `Parts`
of everything the classes read, and registers them all. The controller registers its commands
through it. The editor's suite makes one with no window and runs every command a script can
run, as [Scripting.md](Scripting.md#commands-a-script-can-run) says. `app/Subjects.h` holds
what several classes read from a script's arguments: the items, the parts, the keys and a view.

| Class | Commands |
|---|---|
| `EditCommands` | The other `create::*`, `edit::duplicate`, `edit::remove`, `timeline::set`, `timeline::delete_keys`, `timeline::auto_key`, `transform::poly::*`, `edit::undo` and `edit::redo` |
| `MaterialCommands` | `material::*` |
| `deform::DeformerCommands` | The other `deform::*` |
| `deform::BlendCommands` | `blend::*` |
| `deform::LatticeCommands` | `create::lattice` and `lattice::*` |
| `deform::SkinCommands` | `deform::bind`, `deform::unbind`, `deform::map_group` and `deform::skin_method` |
| `deform::WrapCommands` | `wrap::bind` |
| `rig::JointCommands` | `create::joint`, `create::joint_2d` and the other `joint::*` |
| `rig::ChainCommands` | `joint::draw`, `joint::move_alone`, `select::skeleton`, and those that [change a chain](Scene.md#chains-of-joints) |
| `rig::WeightCommands` | The other `weight::*`, `select::weight_group` and `select::unweighted` |
| `rig::BrushCommands` | `weight::paint`, `brush::*` and `view::weights` |
| `rig::FigureCommands` | `create::figure`, `create::figure_from_psd`, `create::figure_images`, `create::painted_figure`, `figure::*`, `select::figure`, the other `slot::*`, `region::choose_images` and the `region::*` that any region takes |
| `rig::MeshCommands` | `region::mesh`, `region::trace`, `region::link`, `region::source`, `region::bind`, `region::unbind`, `region::weigh`, `mesh::draw`, `mesh::erase`, `mesh::image_stays` and those that [edit a mesh](Scripting.md#meshes-of-a-figure): `region::add_points`, `region::draw_edge`, `region::add_point_on_edge`, `region::move_points`, `region::remove_points`, `region::fix_edges` and `region::release_edges` |
| `rig::OutlineCommands` | `slot::add_clip`, `slot::add_box`, `slot::add_point`, `slot::add_path`, `region::draw`, `region::clip` and `region::path` |
| `rig::FigureSkinCommands` | `skin::*` |
| `rig::ImageCommands` | `image::*` |
| `rig::OrderCommands` | `slot::forward`, `slot::backward`, `slot::to_front` and `slot::to_back` |
| `ToolCommands` | `select::mask::*`, `select::add`, `camera::*`, `transform::<mode>` and the held `view::camera::*` |
| `ViewCommands` | How a view draws: `view::shade::*`, `view::cull::*`, `view::rendermode::*`, `view::show::*`, the fixed views and `view::camera::figure` |
| `AreaCommands` | `area::*` |
| `project::WorkspaceSwitcher` | `workspace::*` |
| `project::Files` | `project::*`, with the prompt's |
| `PlaybackCommands` | `timeline::playback::*` |
| `RenderCommands` | `render::*` |
| `Controller` | `search::open`, `search::run` and `view::drag` |

The table registers a handler in one of three ways:

- `press(name, handler)` registers a handler that runs on the press only. A release of the
  same binding is still accepted, and does nothing, and so is a held key's repeat, so holding a
  key runs its action once.
- `hold(name, handler)` registers a handler that receives the whole event, so it can tell a
  press from a release. The camera modifiers use it, because a camera mode lasts while its key
  is held.
- `add(name, handler)` registers a handler that receives the whole event and is not followed
  by the read back below. The area and workspace commands use it, and give the views their
  regions again instead.
- `script(name, parameters, handler)` registers a command a script can run too. It runs on a
  press, as `press()` does, and its handler fills each parameter a script left out from the
  context. `script(name, handler)` registers one that takes nothing. The journal lists every
  run of one, as [Scripting.md](Scripting.md) describes.

A command that sets a state the editor holds is registered with a check. `check(name, on)`
registers one command's, and `checks(group)` a group whose states one thing holds, such as the
active view's show flags and shading. The part that registers the command registers its check beside
it. A command registered with `press()`, `hold()` or `script()` is followed by `syncUi()`, which
reads every check and sets the check marks on the menu items and toolbar toggles that send each
command.

**How a command arrives.** Three sources produce the same `event::Event`, so all three reach
the same handler:

- **A key or mouse binding** in `data/mappings.json`. The `source` names the key; the
  `destination` names the command's context and name.
- **A menu item** in `data/vgui.json`, with `context` and `command` fields.
- **A toolbar button** in `data/vgui.json`, with the same two fields.

A command on a menu can also be run from the command search, which sends it as its menu item
would.

**The order of events.** The engine handles each SDL event in this order:

1. `Controller::onEvent()` receives the raw SDL event first. While the command search is up it
   takes the up and down arrows and Escape. The editor passes the other keyboard events to
   `ui::shell::Keyboard`, so a focused text box (such as the outliner's filter) takes its
   keys. An event either takes never reaches the bindings.
2. A key or button is published as an `event::Source` to every listener on `sink<Source>`. The
   editor does not listen there.
3. Unless a listener consumed the source, the event router sends the commands bound to it on
   `sink<Event>`. The engine listens there and runs the handler the command names, so the
   editor receives commands and never raw keys.

Mouse motion and window resizes reach the editor as `event::kind::MouseMotion` and
`event::kind::WindowResize` on their own sinks, without bindings.

**Rules.**

- An unregistered command is logged as a warning: "nothing handles ...". A menu item for a
  feature that does not exist reports itself this way.
- A second registration of the same name is refused, and the first handler stays. `start()`
  logs it as an error.
- The editor suite checks that every binding in `data/mappings.json` names a registered
  command.
- Startup logs how many commands are registered and how many of them are on a menu.
- Command names follow the editor's original UI definition, so menu items and bindings use the
  same strings. `ui::quit` uses the `ui` context, as every app's application-level commands do,
  and the engine handles it.
  `edit::undo` and `edit::redo` were added for the history.

**Adding a command:**

1. If it changes the document, add an operation to `Document` that applies itself, records
   itself and returns an `Outcome`.
2. Register a handler in the `registerCommands()` of the part's class in `src/app/`, with
   `script()` when a script should be able to run it, and `press()` or `hold()` otherwise. A
   command that acts on items, parts, keys, a frame or a view declares a parameter for each, and
   fills it from the editor's state when it is left out. A handler that runs an operation passes
   it what it acts on, and reports its `Outcome`. `Reporter::report()` logs the message and shows
   it as a notice, and `Reporter::refuse()` does the same for a request the handler turns down
   itself. Both return
   the refusal, and a handler registered with `script()` returns it in turn, as `Ran`. A
   command that cannot refuse returns nothing. A command for a part with no class yet gets a
   class of its own.
3. Bind it in `data/mappings.json`, add it to a menu or toolbar in `data/vgui.json`, or both,
   with the same context and name. A command on a menu can be searched for.
4. If it sets a state the editor holds, register its check beside it.

Playback, the Render menu and the mouse each have a controller: `Playback` and `RenderView` in
`src/control/`, and `Pointer` in `src/control/chrome/`. A command for one of them calls it.

### The command search

F3 (`search::open`) puts up a panel over the views: a field the query is typed into, and a list
of the commands that match it. `CommandSearch` in `src/control/` drives the `search` container
of `data/vgui.json`.

- **What it searches.** Every item of the editor's menu bar, and of the header of the area a key
  acts on, that sends a command, under its menu path, such as `Create > Poly > Cube`. A command
  on two menus with the same data is listed once, from the menu bar. Items that send one
  command with different data, such as the View menu's scene cameras, are each listed. A held
  command, such as a camera move's modifier, and a dialog's own buttons are on no menu and are
  not searched. Each row ends with the command's shortcut, the one its menu item shows.
- **Matching.** The query is words, matched without regard to case, and each has to be in the
  path. Commands whose own label begins with the first word come first, then those where every
  word begins a word of the path, then the rest, each in menu order. An empty query lists every
  command.
- **Keys.** Typing matches again and chooses the first row. The up and down arrows move the
  choice, wrapping at either end. Enter, or a click on a row, takes the search down and runs the
  command (`search::run`). Escape takes it down and runs nothing.

A command run from the search carries its menu item's data, as a click on the item would. The
only area header searched is that of the area a key acts on: the active area of the window the
keyboard is in. An area's command found there acts on that area.

## Tools

`v3d::editor::tool::Tool` is the interface for something that holds a gesture of the mouse open
across events: `view(view)`, `takes(position)`, `dragging()`, `motion(position)` and `button(button,
pressed, position)`. `tool::CameraControl`, `tool::Select` and `tool::Transform` implement it, and
so do `tool::JointDraw`, `tool::MeshEdit` and `tool::WeightBrush`. What a drag does is each tool's
own typed mode, which the commands set: the camera move held or latched, the select mask, and the
transform mode.
`tool::transformModes()` names each transform mode, as `selection::selectMasks()` names each mask,
and `ToolCommands` registers a command for each. `Tool` lives in the editor because no other app
holds a gesture open across events.

**`tool::Router` gives the primary button to one tool at a time.** A press is offered to each tool
in the order they were added, and the first whose `takes()` says yes has the gesture. The release
goes to that tool alone. Every tool hears every motion and every change of view. The editor adds the
camera tool, the brush, the tool that draws joints and the one that edits a figure's meshes. The
transform tool and then the select tool come after them, so a new tool has a slot in that order.
[PickingAndManipulators.md](PickingAndManipulators.md#picking) says what each one takes.

`command::Stack` and `Tool` are in the editor rather than the api. No other app has a document
to undo.

Background: [ADR-0081](../adr/engine/0081-input-key-events-and-commands-are-separate.md),
[ADR-0090](../adr/engine/0090-input-commands-are-handled-through-one-registry.md)
