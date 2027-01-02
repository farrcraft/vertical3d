# The editor

These pages are for someone working on the 3D modelling editor in `vertical3d/` or on the mesh
library in `api/brep`.
Someone who models with the editor reads the [user manual](../manual/editor/README.md) instead.

The editor shows four viewports of one scene over a construction grid, an outliner of its items
and a properties editor, in areas that can be split, joined, swapped and maximised. It creates
primitive meshes, picks objects and their parts, moves them with manipulators, undoes changes,
and saves projects. The menu bar with the workspaces beside it, a tool shelf, each area's
header and the command search are drawn with `api/ui`, and a status bar and notices over the same
canvas. Files are chosen in the platform's own dialog.

| Page | Read it to |
|---|---|
| This page | Run the editor, find your way around its source, and see what is not built |
| [Scene.md](Scene.md) | Work with meshes, the scene items that hold them, and the viewports that show the scene |
| [PickingAndManipulators.md](PickingAndManipulators.md) | Change how clicks select things, and how handles move them |
| [CommandsAndUndo.md](CommandsAndUndo.md) | Add a command, or make a change undoable |
| [Scripting.md](Scripting.md) | Let a script run a command, place an item by value, run with no window, or change what the console lists |
| [Animation.md](Animation.md) | Key item properties, and play them back with the Animate menu |
| [Rendering.md](Rendering.md) | Render the scene with moya, into the render view or as a batch of frames |
| [Files.md](Files.md) | Change the project layout, the scene document format, importing, or the glTF, USD and RIB exports |

## Running it

Build the `vertical3d` target, then run `out/build/x64-Debug/vertical3d/vertical3d.exe`. The
editor reads its data from the `data/` directory beside the executable, as
[Assets.md](../api/Assets.md#the-asset-manager) describes, and its log is where
[api/engine/README.md](../api/engine/README.md#logging) says.
[contributing/Build.md](../contributing/Build.md) covers the build.

The `vertical3d-headless` target builds the editor as a console program beside it, which runs a
script with no window, as [Scripting.md](Scripting.md#the-headless-run) describes.

The default bindings are in `vertical3d/data/mappings.json`. The user manual lists them in
[Bindings.md](../manual/editor/Bindings.md), and every menu in [Menus.md](../manual/editor/Menus.md).

**Icons.** Each icon is an SVG file in `data/icons/`, drawn in white, and `data/icons.json` names
them. The renderer draws every icon into one image, each scaled to fit a square cell at the ui's
icon size in device pixels. When the scale changes, it draws them again and points the ui's
images at the new texture. Whatever draws an icon tints it: a button or menu item the colour of
its label, and the editor's own panels as they choose. An icon is named in the ui as `icon:` and
its name. Only the subset of SVG that NanoSVG draws is drawn: shapes, paths, fills, strokes and
dashes, with no text, filters or embedded images.

Background: [ADR-0139](../adr/editor/0139-editor-icons-are-svg-drawn-at-the-ui-scale.md)

## Source layout

The editor's directories are in layers. A directory includes only the directories below it in
this table, so they have no cycle between them. A change that needs a lower directory to include
a higher one is in the wrong place.

| Path | Holds | Includes |
|---|---|---|
| `src/scene/` | The model. `item/` holds the kinds of item and their parts: which parts of each mesh are selected, and the items made from a view. The root holds the scene, its evaluation, animation and render settings, and the items an imported scene becomes. `look/` holds what makes a file's materials the scene's, and `game/` skeletons and skins as the engine plays them | nothing of the editor's |
| `src/selection/` | What a select mask takes, the keys chosen in the timeline, the chosen slots of figures, and the chosen material | `scene/` |
| `src/script/` | What a script names: a command's parameters and arguments, the text forms of items and parts, and the journal of what was run | `scene/` |
| `src/store/` | The project directory and the scene document it saves, with a codec for each kind of item | `scene/` |
| `src/render/` | Rendering the scene with moya: the RIB export, a shot, live render and batches, and the colours a display shows for a material's | `scene/` |
| `src/view/` | The viewports and their layout, the construction plane, the wireframe and its glyphs, and the shaded pass. `figure/` holds the cut-out figures as the views draw and pick them, `weight/` which weights the views show, and `game/` what a view says of skins shown as a game shows them | `scene/`, `selection/`, `render/` |
| `src/manipulator/` | The translate, rotate and scale handles, and what they move | `scene/`, `selection/` |
| `src/command/` | The undo records, the stack that holds them, and the modelling operations that make them | `scene/`, `manipulator/` |
| `src/tool/` | The camera, select and transform tools, the brush that paints weights, the tool that draws joints, the one that edits a figure's meshes, the router that gives each press to one of them, and picking | `scene/`, `selection/`, `view/`, `manipulator/`, `command/` |
| `src/document/` | The document: the scene, its history and its project, and every operation on them | `scene/`, `store/`, `render/`, `command/` |
| `src/control/` | The editors and panels: the controllers for playback and the Render menu, the workspaces, the command search, the icon sheet, the table of panels, the outliner, and the properties, timeline, graph, console, render view and render settings editors. `constraint/` holds the rows of the constraints that join an item to others. `deform/` holds the rows of a mesh's deformers and of a lattice. `figure/` holds the rows of a cut-out figure in the outliner and the properties editor, what they change, and the draw order view. `rig/` holds the rows of a joint's rest, of what a skin follows and of a mesh's weights. `shading/` holds the materials panel, the material editor and the pattern graph. `chrome/` holds the window's furniture: the routing of the mouse, the areas' headers, the View menu's scene cameras, the top bar, the divider hint, and what the status bar and notices say | `scene/`, `selection/`, `script/`, `render/`, `view/`, `command/`, `tool/`, `document/` |
| `src/app/` | The commands: the parts of the editor they act on, the `CommandTable` they register in, and a class of commands for each part of the editor. `project/` holds the open project's files, the file dialog and the questions asked about them, and the workspace the project is shown in | every directory above it here |
| `src/Controller.*` | The app: building the parts and wiring them together, the ui that shows them, the routing of input, and the command search | any |
| `src/PanelSet.*` | The panel of each kind of editor an area can show, made from the parts it reads | `control/`, `selection/`, `script/`, `render/`, `document/` |
| `src/Windows.*` | The windows the editor opens beside its own: opening, keeping, reopening and closing them, and which one the keyboard is in | any |
| `src/Renderer.*` | Builds each frame's passes from the viewports and the ui | any |
| `src/HeadlessRun.*` | The headless run: opens its project, runs its script, waits for the batch and prints the journal | any |
| `src/main.cxx` | `main`, which calls `v3d::engine::run<Controller>` | `Controller.h` |
| `src/headless.cxx` | `main` of the headless program, which runs the controller with no window | `Controller.h` |

Beside the sources:

| Path | Holds |
|---|---|
| `shaders/` | The shaded pass's vertex and fragment stages, compiled into the editor at build time |
| `data/` | Config documents: bindings, ui, window, camera profiles, layout |
| `tests/` | The `vertical3d` Boost.Test suite, with one directory for each `src/` subdirectory, and the `vertical3d_device` suite |

Every source but `main.cxx` and `headless.cxx` builds into the `v3dlib_editor` library, which
both executables and both editor suites link.

Each directory under `src/` is a namespace under `v3d::editor`: `src/scene` is
`v3d::editor::scene`, and `src/store/internal` is `v3d::editor::store::internal`. The files
directly in `src/` are in `v3d::editor`. Code names what another directory holds by that
directory, as `scene::item::Mesh` from `tool`, and a class drops its directory's name from its own:
`tool::Select`, not `tool::SelectTool`. Includes are written from the repository root,
for both the api and the editor's own headers: `#include <api/brep/BRep.h>`,
`#include <vertical3d/src/scene/Scene.h>`. A header in the same directory is included by its
bare name in quotes.

The `vertical3d` suite runs without a window or a GPU. `vertical3d_device` draws the shaded
pass on a headless device, and is skipped where there is none. Run both with
`ctest --test-dir out/build/x64-Debug -R vertical3d`.

## What is not built

[TODO.md](../TODO.md#editor) lists the open work. In short:

- Every menu command has a handler. What is open is new work, not menu items left unwired.
