# Design Debt — The Review's Defects Fixed, and Each Rule in One Place

Drafted 2026-11-22 against `78af1431`. When this plan closes, every defect in
[DesignReview.md](../../audits/completed/DesignReview.md) is fixed with a test that failed first, or recorded as
not a defect. Each rule the review found written in several places has one implementation. A
failure is reported by one stated rule. The editor's classes that grew with every feature are
split by job, and the tree has one text stack.

The plan works off the review's list, and names each item by the review's id. It follows
[HeaderBoundaries](HeaderBoundaries.md), which split `ri::SceneClient` by job and put
internal state behind private implementations.

---

## What the survey found

The review is the survey. Its verdict, in short:

* **41 defects.** Five end a run or lose work: R-D1, MS-D1, MS-D2, EA-D3 and EA-D1. Five give a
  wrong picture: MR-D1 and MK-D1 to MK-D3, with MK-D4 and MK-D5 plausible. Two make picking choose
  the wrong item: EV-D1 and EV-D2. A-D1 is plausibly the cause of the TODO entry on a surface left
  when the editor and voxel quit.
* **Most of the defects come from a rule copied by hand** (the review's X1). Fixing the defect
  without the copy leaves the next one to drift, so each defect step below takes its copy with it.
* **Failures follow no stated rule** (X3). The api, moya and the editor each use three conventions.
* **Six classes grow with every feature** (X4), and **seven lists** must be joined by hand when a
  kind is added (X5).
* **`font::texture` repeats the newer text stack** (A10). It rasterizes a face into an atlas and
  lays text out as quads, without shaping. `face`, `text` and `glyph::Store` do the same with
  shaping, eviction, colour glyphs and decorations. Nothing outside its own tests uses it. The one
  thing only it has is coverage of three channels for subpixel displays.

MS-D1 to MS-D3 were fixed by step 3 of HeaderBoundaries, which moved the code they are in.

## Decisions

| ADR | Decides | Step |
|---|---|---|
| [ADR-0261](../../adr/project/0261-code-expected-failures-are-values-bugs-throw.md) | How a failure is reported: thrown, returned in a value, or logged | [1](#step-1--the-record-how-a-failure-is-reported) |
| [ADR-0262](../../adr/engine/0262-loop-the-engine-holds-a-games-pause.md) | Who pauses a game: the engine or the game | [2](#step-2--the-record-who-pauses-a-game) |
| [ADR-0263](../../adr/engine/0263-assets-an-app-registers-the-loaders-it-uses.md) | Who registers the media loaders | [3](#step-3--the-record-who-registers-the-media-loaders) |
| [ADR-0264](../../adr/offline/0264-offline-each-client-walks-its-source-into-shared-builders.md) | How the editor's scene reaches moya's | [4](#step-4--the-record-the-editors-path-into-moyas-scene) |

Each record step researches how established projects make the choice, and the owner chooses among
the options before the record is drafted. Its number is taken when it is drafted.

---

## The steps

| | What | Where | Review | State |
|---|---|---|---|---|
| [1](#step-1--the-record-how-a-failure-is-reported) | The record: how a failure is reported | `docs/adr` | X3 | done |
| [2](#step-2--the-record-who-pauses-a-game) | The record: who pauses a game | `docs/adr` | A2 | done |
| [3](#step-3--the-record-who-registers-the-media-loaders) | The record: who registers the media loaders | `docs/adr` | A6 | done |
| [4](#step-4--the-record-the-editors-path-into-moyas-scene) | The record: the editor's path into moya's scene | `docs/adr` | EV2 | done |
| [5](#step-5--runs-that-end-and-work-that-is-lost) | Runs that end, and work that is lost | `api/render`, `vertical3d/src` | R-D1, EA-D1, EA-D3 | done |
| [6](#step-6--wrong-pictures) | Wrong pictures | `moya/libmoya` | MR-D1, MK-D1 to MK-D5 | done |
| [7](#step-7--picking) | Picking | `vertical3d/src` | EV-D1 to EV-D3, EV-D5 | done |
| [8](#step-8--windows-and-the-device) | Windows and the device | `api/render`, `api/ui/shell`, `demos/voxel`, `vertical3d/src/view` | R-D2 to R-D4, A-D1 | done |
| [9](#step-9--the-uis-held-items-and-menus) | The ui's held items and menus | `api/ui` | U-D1 to U-D6 | done |
| [10](#step-10--moyas-and-ribs-other-defects) | moya's and rib's other defects | `moya`, `api/rib` | MS-D4 to MS-D7, MR-D2 to MR-D5 | done |
| [11](#step-11--the-editors-and-the-engines-other-defects) | The editor's and the engine's other defects | `vertical3d/src`, `api/engine`, `api/log` | EA-D2, EA-D4, EV-D4, EV-D6, EV-D7, A-D2, A-D3 | done |
| [12](#step-12--failures-reported-by-the-record) | Failures reported by the record | the tree | X3 | done |
| [13](#step-13--the-kernels-copies) | The kernel's copies | `moya/libmoya/kernel` | MK1 to MK3, MK5 to MK12 | done |
| [14](#step-14--moyas-copies) | moya's copies | `moya/libmoya` | MS1 to MS4, MS7 to MS11, MR2, MR5, MR6, MR10, MR13 | done |
| [15](#step-15--moyas-structure) | moya's structure | `moya/libmoya` | MR3, MR4, MR7 to MR9, MR11, MR12, MR15, MR16, MS12 | done |
| [16](#step-16--renderrealtime) | render/realtime | `api/render/realtime` | R3 to R8, R10, R12, R13 | done |
| [17](#step-17--the-ui) | The ui | `api/ui` | U3, U4, U6 to U9 | done |
| [18](#step-18--the-editors-controller-and-panels) | The editor's controller and panels | `vertical3d/src`, `src/control` | EA1, EA2, EA5, EA13, EA14 | done |
| [19](#step-19--the-editors-commands-and-context) | The editor's commands and context | `vertical3d/src/app`, `src/document` | EA4, EA6 to EA12, EA15, EA16 | done |
| [20](#step-20--the-editors-scene-and-tools) | The editor's scene and tools | `vertical3d/src`, `api/brep` | EV1, EV3 to EV6, EV11, EV12 | done |
| [21](#step-21--the-editors-path-into-moyas-scene) | The editor's path into moya's scene | `vertical3d/src/render`, `moya/libmoya/ri` | EV2 | done |
| [22](#step-22--games) | Games | `api/engine`, `api/ui/shell`, `demos` | A1 to A3, A8, A9 | done |
| [23](#step-23--the-apis-edges) | The api's edges | `api/asset`, `api/image`, `api/event`, `api/interchange`, `api/window` | A4, A6, A11 to A13 | done |
| [24](#step-24--one-text-stack) | One text stack | `api/font` | A10 | done |
| [25](#step-25--the-documents) | The documents | `docs`, `imagetool`, `scripts` | X7, A14 | done |

## What blocks what

```
1 ADR ────────────────────────────────────> 12 Failures
2 ADR ────────────────────────────────────> 22 Games
3 ADR ────────────────────────────────────> 23 Edges
4 ADR ──┐
HB 2-6 ─┴─────────────────────────────────> 21 Editor into moya
HB 7 ─────────────────────────────────────> 15 moya's structure
5, 8 Windows ─────────────────────────────> 16 render/realtime
6 Pictures ───────────────────────────────> 13 Kernel's copies
9 ui defects ─────────────────────────────> 17 ui
10 moya defects ──────────────────────────> 14 moya's copies
11 editor defects ──┬─────────────────────> 18 Controller ──> 19 Commands
7 Picking ──────────┴─────────────────────> 20 Scene and tools
24 Text, and every step ───────────────────> 25 Documents
```

The records in steps 1 to 4 and the defects in steps 5 to 11 depend on nothing, and can be taken in
any order. The defects go first because each removes a fault a user can meet. Each later step
works on code a defect step has already fixed, so the two do not collide. Step 13 follows step 6,
which already joins the two copies of light sampling. Step 16 follows steps 5 and 8, which make
the frame-turn id and the one kind of window it builds on. Step 21 needs the record, and reuses
the parts HeaderBoundaries split the handler into. Step 15 splits the session behind the private
implementation HeaderBoundaries gave it. Step 24 depends on nothing.

## How every step is verified

* **A defect is fixed with a case that fails first.** Each defect step adds a Boost.Test case that
  fails on the tree before the fix and passes after it, and runs `failsfirst.ts` on it. A defect
  the review marked plausible is confirmed by that case first. A plausible defect the case cannot
  produce is recorded in the step's state note as not a defect, with the reason.
* **A copy removed changes no behaviour.** A step that joins copies passes the suites of every
  copy's callers unchanged. Where one copy had drifted, the step names which behaviour it kept, and
  adds a case for it.
* **A picture is checked against its reference.** A change to the kernel passes moya's reference
  renders and its statistical oracle. A change to `render/realtime` passes the device suite here,
  and its golden images across drivers on the pull request.
* **A step on a render path is measured.** Steps 6, 13, 15 and 16 run `moya/bench` or a frame of
  diorama before and after, and record both in the state note.
* **The verify preset builds each step.** x64-Debug and the gates run neither clang-tidy nor
  `/analyze`, so each step is clean at `/W4 /WX`, at `/analyze`, at clang-tidy and at every gate.

---

### Step 1 — The record: how a failure is reported

**The question.** Which failures throw, which return a value that carries the problem, and what
the log is for. The answer decides how a caller learns that a call failed and why, in every
library and app.

**The options:**

* **A value for an expected failure, a throw for a broken precondition.** A call that can fail on
  good input, such as opening a file, returns `std::expected<T, Problem>` or a result that carries
  the problem. A broken precondition, such as an index out of range, throws. The log only
  describes. LLVM's `Expected<T>` and Abseil's `StatusOr<T>` work this way, without the throw.
  The tree already returns `std::expected` from `asset::Worker`.
* **A throw for every failure.** A call that cannot do its job throws, as the C++ Core Guidelines
  advise (E.2, E.3). A caller that expects the failure catches it. moya's scene edits work this way
  now.
* **A false or null and a line in the log, with the reason returned beside it.** The api's present
  rule, kept, with every such call also giving the reason to its caller. SDL and most C libraries
  work this way.

The record also settles whether a handler may throw through the RIB reader (MS6), and what a
script sees of a command that failed (EA3).

**State: done.** [ADR-0261](../../adr/project/0261-code-expected-failures-are-values-bugs-throw.md)
chooses the first option. A failure on good use returns `std::expected`, a broken precondition
throws, and the log only describes. A RIB handler returns its refusal, and a command returns its
outcome. Conventions.md states the rule.

### Step 2 — The record: who pauses a game

**The question.** Whether the engine or each game holds a game's paused state, and how a command
says it runs while paused. Five demos write the rule by hand today, and two have drifted (A2).

**The options:**

* **The engine holds it, and a command declares that it runs while paused.** The engine skips
  `simulate()` while paused, and the registry drops a command not marked to run while paused.
  Godot gives each node a process mode of pausable, always or when paused. Unreal stops the
  world's tick, and an input binding can execute while paused.
* **The game holds it, through one helper.** The shell gives a game a paused flag and a wrapper
  for its commands, and the game gates its own simulation. Unity's games set the time scale to
  zero themselves.

The record also settles whether the isometric controller's rotation (A1) pauses with the game.

**State: done.** [ADR-0262](../../adr/engine/0262-loop-the-engine-holds-a-games-pause.md)
chooses the first option. The engine holds the pause and the shell's menu sets it. While it is
set, the loop skips `simulate()`, and the registry drops each command not registered to run while
paused, except a release. The isometric controller's rotation pauses with the game.

### Step 3 — The record: who registers the media loaders

**The question.** Whether `engine` registers every media loader, so it carries every decoder, or
something above it does (A6).

**The options:**

* **The engine, as now.** Every app reads every format with no setup. A tool that runs the engine
  without a window carries PNG, JPEG, SVG and glTF.
* **The shell.** A game gets every loader through the shell it already uses. A tool that links
  only the engine gets none, and registers what it reads.
* **Each app.** An app registers the loaders it uses, as an app that uses SDL_image links it
  itself. Godot registers each format's loader in the module that brings it.

**State: done.**
[ADR-0263](../../adr/engine/0263-assets-an-app-registers-the-loaders-it-uses.md)
chooses the third option. An app calls the `registerLoaders()` of each kind it reads, and a
manager asked for an extension with no loader returns an error that names it.

### Step 4 — The record: the editor's path into moya's scene

**The question.** How the editor's scene becomes moya's retained scene. Today
`render::SceneTranslator` repeats, by hand, what moya's RIB handler does with the editor's RIB
export (EV2). Each RI feature then has three implementations.

**The options:**

* **One mapping that both call.** The parts of the RIB handler that HeaderBoundaries split out
  take values, not requests, and the translator calls them. Each rule lives once, in moya.
* **The translator replays its RIB through the handler.** The editor writes RI calls straight into
  a `SceneClient`, and its scene is diffed against the last. Each rule lives once, and the
  translator holds no mapping. Each edit costs a replay of the scene.
* **The editor translates on its own, kept in step by a test.** Blender's Cycles syncs from
  Blender's scene by code of its own, apart from any exporter. RenderMan for Maya translates
  Maya's scene directly, not through RIB. `SceneTranslatorTest` pins the two paths together.

**State: done.**
[ADR-0264](../../adr/offline/0264-offline-each-client-walks-its-source-into-shared-builders.md)
chooses a fourth option. Each client keeps its own walk, and moya offers typed builders for the
ideas every client writes: lights, a camera from a lens, an output from a file name, a mesh and
curves. The RIB client, the translator and a later Hydra delegate call them.

### Step 5 — Runs that end, and work that is lost

* **R-D1.** A dropped frame advances the ring's frame-turn id. `LitScene` checks that id rather
  than `recording()`. The case draws, drops a frame and draws again.
* **R2.** Every per-frame holder checks the same frame-turn id lazily: `StreamRing`,
  `FrameUniforms`, `Lit`, `LitScene` and `Timings`. `Headless::draw` then stops growing a list on
  each draw.
* **EA-D3.** The startup script runs after recovery is answered, or recovery is not offered when a
  script is given. The step chooses by which loses no work in either order.
* **EA-D1.** A failed save posts a notice and a refusal, and a script's save fails with it. The
  whole of EA3 waits for step 12.

**State: done.** `Ring::turns()` is the frame turn, and now changes on a submit as well as on a
begin and a skip, so a holder no longer has to check `frame()` beside it. `LitScene`,
`StreamRing`, `FrameUniforms` and `Lit::object` check it. `FrameUniforms::begin()` is gone, so
`Headless::draw` no longer adds a camera slot each draw. `Ring::begin()` changes the turn and
resets `Timings` itself, so `Timings` has nothing to check. For EA-D3 the script waits
for the recovery answer: not offering recovery would leave the autosave to be removed by the
script's first save, and so loses work in one order. A failed save, Save As or Save answer is
refused.

### Step 6 — Wrong pictures

* **MR-D1 and MR1.** The integrator's parameters are built in one place, and the profiled variant
  rebinds that template rather than copying it. The case checks that a counted render stops where
  an uncounted one does.
* **MK-D1 and MK4.** Light sampling at a surface and in a medium become one routine, and it checks
  each closure's own limit.
* **MK-D2.** A shadow ray applies a primitive's opacity once, with or without media.
* **MK-D3.** A rejected near root of a quadric or a curve is followed by its far root.
* **MK-D4 and MK-D5.** Each is confirmed first: a coated sphere in a water medium against a
  reference, and a furnace under a dome scaled by (1, 2, 1).

**Tests:** the reference renders and the oracle pass, each case fails first, and `moya/bench` is
recorded.

**State: done.** The integrator's parameters are `PathInputs`, which `Paths` extends with its
traversal and texture access. The profiled entry point copies them whole, and `Session` builds
them in one function. Light sampling at a surface and in a medium is one routine,
`sampledLight()`, and each closure checks its own kind's depth limit, through `within()` beside
`counted()` in PathState.h. MK-D2 and MK-D3 had one cause: a traversal offered each primitive to
its filter once, at its nearest place. `primitive::nearestAccepted()` now offers the places beyond
a refused one, and both traversals call it. `Keeping` hashes the place on the primitive too, so a
sphere's far side draws apart from its near side. A shadow ray then takes each side a ray
crosses once, with media or without, as a camera ray does. MK-D4 is confirmed: the
coat and the opaque specular layer took their index against air. MK-D5 is confirmed, 95 sigmas
apart: the dome's density is now divided by `domeStretch()`. The cut-out filters moved to
`integrate/opacity/` to keep `integrate/` within the header limit. `compositing-denoise` changed
by MK-D1 alone and `compositing-deep` by the cut-out fix, and both references were rendered again.
`moya_bench` ran at AVX2, six times before and four after. In Msamples a second, the lit room
went from 1.437 to 1.401, the textured room 0.287 to 0.289, fog 0.293 to 0.285, subsurface 0.776
to 0.796 and hair 1.115 to 1.091. Coherent rays over the small triangles went from 11.3 to 10.8
Mrays a second. Every change lies within the spread of the runs.

### Step 7 — Picking

* **EV-D1.** Every candidate offers one measure of depth. A mesh and a glyph in a perspective view
  are then compared fairly.
* **EV-D2 and EV7.** One predicate answers whether an item is drawn and pickable in a view, from
  the display flags and the camera looked through. Drawing, the picker and the transform tool all
  ask it.
* **EV-D3.** One rule says which camera a render takes. The render view, the RIB export and the
  batch all call it, and it never takes the view's widened profile.
* **EV-D5.** Confirmed first, with two items on one geometry.

**State: done.** Every candidate offers its depth in the view, a mesh at the point the ray meets
it, so a glyph and a mesh compare fairly in either projection. `ViewPort::Visible`, from
`ViewPort::visible()`, says what a view draws from its flags and the camera it looks through.
`WireframeVisitor`, the picker, the transform tool's one `grab()` and the renderer ask it, so a
hidden kind, a hidden handle and the camera looked through are not picked. Groups and curves are
now drawn in a view that hides meshes, cameras and lights together, as they were already picked.
`view::shot()` beside `lookedThrough()` is the one rule for a render's camera: the selected
camera, else the camera the view looks through with its own lens, else the view. The render, the
export and the batch take it through `Context::shot()`, and `render::shotFrom(scene, view)` is
gone. EV-D5 is confirmed: an import gives two nodes on one mesh one `BRep`. A component target
takes each vertex of a geometry once, as the first mesh on it places it.

### Step 8 — Windows and the device

* **R-D2 and R1.** The main window becomes one output among the others, and the presenter loops
  over equal swapchains. A minimised window then skips only itself.
* **R-D3.** A pipeline marks a layout it does not own, and the resources destroy only their own.
* **R-D4.** Confirmed first, with validation on: a recording throw, then a frame begun again.
* **A-D1 and R11.** voxel's renderer and the editor's `ShadedPass` hold the services they use, not
  the device context. The TODO entry on a surface left at quit is closed when validation on both
  apps reports none.

**State: done.** Every window is a `Presenter::Chain`, the context's own among them, and
`acquire()` takes an image of each chain that has one. A frame is skipped only when none does, so
a minimised window skips only itself. `WindowContext::refresh()` rebuilds any window's swapchain,
and `Swapchain::roomFor()` asks the surface whether it has an area, so a minimised window is not
rebuilt every frame. R-D4 is confirmed: the layer reported an acquire on a semaphore still
signalled. A chain now holds an image acquired and not presented, and the next frame presents it.
A pipeline built on a caller's layout marks it borrowed, and `Resources` destroys only the layouts
its pipelines own. A-D1 is confirmed for voxel: its descriptor pool, palette buffer, mesh pool and
mesh builder held the device, and its surface, past `shutdown()`. Its renderer now releases them
there, and keeps no context. The editor's cause was elsewhere. Its panels keep `paint::Type`s
past shutdown, and the screen's glyph pages held the textures, and through them the device. The
pages now hold the textures weakly. `ShadedPass` holds the device, uploader and ring it uses
rather than the context. With validation on, neither app leaves a surface when it quits, and the
TODO entry is gone.

### Step 9 — The ui's held items and menus

* **U-D1, U-D2 and U1.** `forEachHeld()` beside `forEachDrawn()`, as an exhaustive switch over the
  component's type. Search, the hover test and image resolution walk through it, and the strip
  walks stop casting.
* **U-D3 and U2.** One test of whether a component takes input, used by the keys, the cursor and
  the keyboard.
* **U-D4, U-D5 and U5.** Strips and bars return the item chosen, and one place sends its command,
  as ADR-0038 decides. A disabled item is skipped by keys as by the mouse, and an input item
  captures its value in a bar as in a menu.
* **U-D6.** A document whose containers share a name is refused.

**State: done.** `forEachHeld()` in DrawOrder.h visits a component's children and then what it
holds outside them, by an exhaustive switch over its type. `Container::get()`, image
resolution and the test `Interface::remove()` makes of what a container held walk through it. A
named toolbar button, menu bar menu or menu item is then found, and a hovered toolbar button is
let go with its container. A submenu's own icon is now resolved too. `asStrip()` beside it says
which strip a component is, and the arranger, the cursor and the keys ask it rather than casting.
`accepts()` beside `usable()` says whether a component and everything holding it are shown and
enabled. The cursor's strips, picking, the tab order, a toolbar's buttons, a menu bar's items, the
keys' open bar and the game menu's navigation all ask it. A strip's `press()` and a menu bar's
`key()` return a `component::Taken` holding the item chosen. The cursor or the keys send its
command through `input::command()`. That now carries a menu item's value, and sends nothing for
an item that is not usable. `Menu::dispatch()` sends through it too. A toolbar no longer holds a
dispatcher. An input item chosen in a bar starts a capture on the menu the bar opened: the bar
takes typed text, a key input takes the next key's name, and return sends the value. The shell
keyboard turns text input on while a bar captures text. It checks after each key, so a capture
a press starts takes text from the key after the first. A document naming two containers alike
fails the load and the add.

### Step 10 — moya's and rib's other defects

* **MS-D4 and MS5.** A primitive interface that `Handler` extends, which `deformation()` returns.
  One dispatch turns a request into a shape for either sink. `Handler` then holds RI's requests
  alone, as ADR-0025 decides.
* **MS-D5.** A handle a later light makes is removed from those that failed.
* **MS-D6.** The lexer's error is kept as the cause.
* **MS-D7.** `Pz` is read as RI defines it, or listed as unread with a warning.
* **MR-D2 and MR14.** One library function chooses a render's outputs from the scene and the
  override, and `moya.cxx` calls it.
* **MR-D3.** The displacement fingerprint keeps every bit of each value.
* **MR-D4.** The EXR readers form their slice base through `based()`.
* **MR-D5.** One unit of passes before and after a resume.

**State: done.** `rib::Geometry` holds the thirteen primitive requests. `Handler` extends it, and
`deformation()` returns a `Geometry`, so the recorder's and moya's motion-block sinks take
primitives alone. `ri::Shaping<Base>` turns each primitive into a shape for the scene client and
for `Deforming`. It is explicitly instantiated for the two bases, so `SceneClient.h` includes
nothing internal. A `Volume` repeated in a motion block now reaches the sink. Its kind holds
nothing that may move, so the later pose is logged and left out. A volume's grids ride on its
shape, and only the client makes them into fields. A light made under a handle that failed before
takes the handle back. The reader replaces a request's failure with the lexer error that caused it.
The reader no longer counts vertices from `"Pz"`, which RI defines only on a patch. moya logs a
`"Pz"`, and does not make a primitive whose points are `"Pz"` alone. `output::outputsWritten()`
chooses a render's outputs from the scene and `--output`, and adds the denoised beauty once each
output's format is fixed. `moya.cxx` calls it. The displacement fingerprint prints `max_digits10`.
MR-D3 has no case that fails first: every shader input already reaches MaterialX as text of six
digits, so the fingerprint saw every digit the compile kept. That rounding is a TODO entry of its
own. All five EXR readers, the deep checkpoint entries among them, form their slice base through
`based()`. It moved to `libmoya/internal/ExrBase.h` so that `texture` reaches it too. MR-D4 has no
case that fails first: the undefined pointer arithmetic gives the right pixels on MSVC, and moya's
suites do not run under the undefined behaviour sanitizer. `Session::passes()` and the checkpoints'
`stop` count the whole passes the film holds. That is what a checkpoint stores, so a picture-making
session's growing passes count only once they add up to a whole pass.

### Step 11 — The editor's and the engine's other defects

* **EA-D2.** The command search keeps each item's data and runs it with that data.
* **EA-D4.** Confirmed first. If it holds, opening a project cancels a pending properties edit.
* **EV-D4.** Derived moya names cannot meet an item's name.
* **EV-D6.** A name made unique on load marks the item changed, so it is saved.
* **EV-D7.** Confirmed first. If it holds, a posed lens and emission are clamped to their valid
  range.
* **A-D2.** Confirmed first. If it holds, a key release always reaches the input devices.
* **A-D3.** The first logger is made once, whichever thread asks first.

**State: done.** A search entry holds its item's whole event, data included, and is told from
another by its command and its data. Each of a scene's cameras is then listed, and runs with its
own. EA-D4 is confirmed: opening a project clears the history in place, and the next draw ended
the open edit into the new history. `Stack::clears()` counts the clears, and an edit begun
before one is dropped. For EV-D4 the translator numbers a name its kind already holds in an
update, in the order the walk meets them, as moya's RIB client does, so the two paths still
describe alike. A read marks an item that the scene renamed as unsaved, so the next write
rewrites its row. EV-D7 is confirmed: curves keyed at different frames can cross between keys,
so a lens's far distance falls inside its near one. The evaluation clamps the posed lens and
emission through `Lens::clamped()` and `Emission::clamped()`. A-D2 is confirmed: a key pressed
before the ui took the input stayed held in `KeyState`. A release the app consumes now reaches
the device that holds its key or button, and the command bound to it. A release no device holds
goes no further. For A-D3, one lock covers looking up and making the log, in `open()` as in the
constructor.

### Step 12 — Failures reported by the record

Each library and app is brought in line with
[ADR-0261](../../adr/project/0261-code-expected-failures-are-values-bugs-throw.md). A failure on good
use returns `std::expected`, a broken precondition throws, and the log only describes. The
libraries move in the order of their dependencies, so each one moves after those it calls already
return values. Each part is one commit.

* **12a. The error type.** One type in `api/type` carries a failure: a reason a person can read,
  and the place in the input where there is one. Every call that can fail on good use returns
  `std::expected` of it and is `[[nodiscard]]`. Types.md states the type.
* **12b. The gate.** A gate reports, in the lines a change adds, a `std::string*` out-parameter
  that carries a problem, and a function that returns false or null on a path that logs an error.
  Gates.md lists it.
* **12c. The leaves.** brep's and curve's problem strings, grid's refusals, script's
  `Result`, asset's and image's null-and-log loads, and the input checks in animation's
  constructors that throw today (A7).
* **12d. interchange, interchange_usd and asset_media.** `Imported::problem` becomes the error,
  and what cgltf and OpenUSD throw is caught at the library's edge.
* **12e. font, audio, window, event and engine.** Their null-and-log loads return the error, and
  so do the demos' loaders built on them. engine/README.md's account of failures is rewritten
  to the record.
* **12f. render.** A `VkResult` a correct caller can meet, such as memory running out, a lost
  device or a surface out of date, becomes a value at the device's edge. A throw that guards the
  renderer's own contract stays a throw.
* **12g. ui.** A document that fails to load or to apply returns its reason, and so does the
  shell's start, built on it.
* **12h. rib and moya's scene.** A handler returns its refusal, and the reader stops there and
  reports it with its line (MS6). The scene's checks of input become values, and its checks of
  its own preconditions stay throws. An option read returns the error its kind names (MR2's
  error half), and `moya.cxx` reports the reader's error.
* **12i. moya's other libraries:** output, texture, film, geometry, volume, material, colour,
  device and integrate. What MaterialX, OpenVDB, OpenColorIO and `boost::filesystem` throw is
  caught at moya's edges.
* **12j. The editor's store and project.** A read or a write returns the codec's error, and the
  document says what failed (EV8).
* **12k. The editor's commands and scripts.** A command returns its outcome, and
  `CommandTable::run` takes it rather than reading the journal. `document::Outcome` becomes the
  error type, and a script sees a failed command as an error (EA3).
* **12l. What the parts left.** The editor's layout reader, its view factory and the api's file
  writers, which no part above moved.

**Tests:** each part adds a case that a failure's reason reaches the caller, and the case fails
or fails to build before the part. A throw that becomes a value changes its callers' suites only
where they expected the throw. Every other suite passes unchanged.

**State: done.** 12a is done. `v3d::type::Failure` holds the reason and an optional `Place`, which
is the source, the line and the column. `describe()` writes it as one line, and `fail()` makes the
`std::unexpected` a call returns. Types.md states the type, and Conventions.md names it.

12b is done. `failures.ts` reports the two shapes, as `problem-out` and `logged-failure`, and runs
before each commit and in CI. The branch already adds eight such lines, in `font::texture`, rib's
reader, the ui's component reader, moya's IES reader and its shading document. Those files are
on the gate's list `OLD_WAY`, and the part that moves each file removes its entry: 12g for the
ui, and 12h for rib and moya. Step 24 removed `font::texture`, and its entry with it.

12c moves one library to a commit. brep is done: `build()` returns `std::expected` of `Built`,
whose mesh is never null, and `validate()` and `validateStrict()` return the reason in the
failure. The topology operations still return an empty `std::optional` with no reason. They move
with the editor's modelling commands in 12k, which are where their reasons are reported.

curve is done: `validate()` replaces `problem()`, and `Curves::add()` and `set()` return the
failure. The editor's import now leaves out a curve it cannot draw with a note giving the reason,
where it dropped the curve without a word. The store's curve codec passes the reason on in its
problem string until 12j.

grid is done: `TileGrid::validate()` and `GridSet::validate()` replace `refusal()`, and
`fromPicture()` returns `std::expected` of `Picture`, with a ragged row placed at its line. The
`TileGrid` constructor and `GridSet::add()` still throw, since a caller checks first. odyssey's
`Map::load()` returns the failure and no longer holds a logger. `World::read()` logs the reason
and returns null, so `World.cpp` is on `OLD_WAY` until 12e moves the demos' loaders.

script is done: `strip()` and `Runtime::run()` return `std::expected` of the code and of the
value, and `Problem`, `Result` and `Stripped` are gone. A failure's place names the source a run
was given. The editor's `Scripting::startup()` logs the failure and returns false, so
`Scripting.cxx` is on `OLD_WAY` until 12k.

image is done: every reader and writer, and the factory, return `std::expected`, as `Decoded` and
`Encoded`, and none of them takes a logger. A decode that fails says what the format found, with
libpng's or libjpeg's own message where there is one. `drawIcon()` and `encodeIcon()` return the
failure too. Callers whose part comes later keep their shape and log the reason:
`asset_media`'s image loader and render's `Capture::write()` are on `OLD_WAY` until 12d and 12f.

asset is done: a loader returns `asset::Loaded`, whose asset is never null. `Manager::load()` and
`load<T>()` return the loader's reason, or say that nothing is registered for the file or that it
is of another kind. `Manifest::load()` returns the failure, naming the file an entry could not
load, and no longer takes a logger. A loader and the manager still log what they do. Because a
loader's return changed, the image, glTF and wav loaders return their reasons too, and the image
loader is off `OLD_WAY`. glTF's embedded textures still log and load without the texture, until
12d. Callers whose part comes later log the reason: `Player.cpp`, `Engine.cpp`, `Settings.cpp` and
tetris's `GameBoard.cxx` are on `OLD_WAY` until 12e, and the shell's `Shell.cpp` until 12g. A
model's albedo that does not load is still drawn white with a warning, which lacks the reason until
12f.

animation is done, and with it 12c: `Curve`, `Track` and `SpriteClip` each have a `validate()`
that returns why keys or frames cannot make one, naming the key or frame. Their constructors
throw for what `validate()` refuses, so a caller holding a file's keys checks first. The editor's
import leaves out keys it refuses with a note giving the reason, and its store passes the reason
on in its problem string until 12j.

12d is done. `readGltf()` and `usd::read()` return `interchange::Read`, a `std::expected` of
`Imported`, whose scene is no longer optional and which has no `problem`. A glTF failure says
which of cgltf's results stopped it. A USD failure carries the errors OpenUSD posted while
opening the stage, and what OpenUSD throws is caught in `usd::read()`. cgltf is C and throws
nothing. OpenUSD reports a composition problem, such as a missing sublayer, as a warning rather
than an error, so it does not reach the notes. asset_media's glTF loader puts what it leaves out
in `kind::Model::notes()`, with the reason, where before it only logged it: the six kinds of
dropped data and an embedded texture that does not decode. The loader still logs each note.
The glTF loader and the interchange reader still describe cgltf's results apart, until A11
joins their preamble in step 23. render's model loading does not pass the notes on yet, until
12f.

12e moves one library to a commit. font is done: `Face::open()` returns `std::expected` of the
face, which is never null, and takes no logger. Its failure names the file and says whether the
library did not start, the file could not be read, FreeType does not read it as a font, or it has
no Unicode character map. The ui's text renderer and diorama's sign log that reason and go on
without the face. `Segmenter` still logs rules that do not load and falls back to splitting by
code point, since a caller has nothing to do with the reason but go on.

audio is done: `AudioClip::load()`, `Player::initialize()`, `Player::load()` and
`Events::bank()` return `std::expected`. A clip names its file with the mixer's message, and
the player's device gives SDL's. A sound config that is malformed names the entry that is wrong.
One whose clips do not all load names each that did not, with its reason, and keeps the rest. A
`Resolve` returns the clip's reason, so the asset manager's reaches the caller, and `Player.cpp`
is off `OLD_WAY`. pong and diorama log the reason and play on silent. `play()` still logs a
track the mixer will not give and returns `Voice::None`, since a sound that does not start is
silence to a game. `events()` still logs FMOD's refusal to start and returns the null backend.

window is done: `create()` and `fullscreen(on)` return `std::expected`, with SDL's reason, and
window has a suite of its own, on SDL's dummy video driver. `icon()`, `textInput()` and
`relativeMouse()` still warn and return false, since a platform that refuses one leaves the app
working. The engine logs the reason until its own part.

event is done: `Bindings::load()` returns `std::expected`, and its failure names the mapping
that is wrong by its place in the list. `rebind()`, `reset()` and `restore()` keep their bool,
since each rebuilds a document that already loaded and is refused only when none has. The
engine logs the reason until its own part.

engine moves in three commits. The first is its readers: `Settings::load()` returns
`std::expected` of whether a document was read, and `save()` and `CameraProfiles::load()`
return the failure. Each names the document, or the profile by its place or its name. The
engine and the editor's workspace switcher log a settings failure and go on with defaults. The
editor's `Controller.cxx` logged a camera failure and refused to start until the third commit.

The second is its startup. `initialize()` returns `std::expected`, with the reason a feature
could not be built, and `run<T>` logs it as the reason the app cannot start. `Launch::parse()`
returns a refused command line as a failure, where it threw. `addWindow()` returns the window or
why there is none, and the editor logs that and opens no window. `Engine.cpp` and
`Settings.cpp` are off `OLD_WAY`. `appPath()`, `userPath()`
and `documentsPath()` still log and fall back, since each runs before there is a caller to
tell, and the log is opened from what they return.

The third is the apps. An app's `start()` returns `std::expected`, and `initialize()` returns
its failure, so an app no longer logs a reason before refusing to start. odyssey's
`World::load()` and the region read beneath it return their reasons, and a region read in the
background logs its own, since nothing waits on it. tetris's shapes return theirs. The editor
returns its camera failure. A shell, a ui or a script that does not start still logs its own
reason, and the app returns that it did not start, until 12g and 12k. `World.cpp`,
`GameBoard.cxx` and `Controller.cxx` are off `OLD_WAY`, and with them 12e is done.

12f moves render in two commits, because render throws from its constructors and changing
every one would change nearly every class in realtime. The owner chose to catch at the
renderer's public calls instead, as Dawn and wgpu report a lost device or memory running out at
the device or the frame rather than at each call. The first commit is the frame's edge.
`device::check()` throws `device::Refused` for a failed `VkResult`. Each other refusal
of the driver, the device or the platform throws it too, such as no loader, no device that qualifies
or a window the device cannot present to.
`WindowRenderer`'s `initialize()`, `open()`, `beginFrame()`, `renderFrame()` and `capture()`
catch it and return `std::expected`. `open()` and `capture()` before `initialize()` throw
`std::logic_error`. A capture that cannot be taken or written is the frame's failure, where it
was only logged, and `Capture::write()` returns why. An app's `render()` and the engine's
`eventLoop()` return `std::expected`, so `run<T>` logs why a run stopped. The shell's
`Screen::begin()` passes on the frame's failure, and each app's renderer has a `start()` that
returns the engine's. The editor logs a window it cannot open with the reason and opens none,
until 12k. `Capture.cxx` is off `OLD_WAY`. `asset::writeFile()` still returns a bool, so a
capture that cannot be written does not say why, until 12j moves the store's writes.

The second commit is render's loads. `Textures::texture()` returns `std::expected`, with why the
device refused it, and a texture array with every slot taken is a refusal too. `decodeModel()`
returns why a file is not a model. A decoded model carries notes: what the glTF loader left out,
then each albedo drawn white, with the reason it did not load. `MeshRegistry::load()` returns
the handle with those notes, or why the model could not be loaded, and a model's content that
cannot be drawn is a failure rather than a throw. `add()` of a model built in code still throws
for one, since its caller built it. A request has no caller to tell, so it logs its failure and
its notes. diorama returns a model that does not load from `start()` and logs the notes.
tetris returns its atlas's refusal, and odyssey and the editor log a texture refused and draw
without it. The ui's glyph and curve pages are made while text is drawn, where nothing can be
returned, so a page refused is logged and drawn blank until 12g moves the ui.

The renderer's constructors still throw `device::Refused`, and `run<T>` reports it as a failure.
That covers a scene, a render target, a pipeline and the lazy quads, lines and world quads, which
an app builds or asks for once. The public calls above are where a refusal becomes a value, and
with them 12f is done.

12g moves the ui: its documents, then its pages of glyphs. The theme reader and the component
reader return `std::expected`. The failure names the member that is wrong and each part it is
inside, from the outermost: the theme and the style, or the container, the components and the
menus. An optional member of the wrong type is still logged as a warning and read as absent.
`Interface::load()`, `add()`, `beneath()` and `activeTheme(name)` return the failure, and so does
the shell's `start()`, which names the document that did not load. The demos return the shell's
failure from `start()`. The editor's `buildUi()` returns it too, or its own, such as a ui config
with no menu bar. The editor's area headers and top bar build their documents in code, so a
refusal of one is a bug and throws. `Shell.cpp` and `ComponentReader.cpp` are off `OLD_WAY`.

For the pages, a glyph page's or a curve texture's create callback returns why the
device refused it, and the pages keep the first refusal until `refused()` takes it. The page is
still drawn blank, because it is made while text is drawn. `Screen::begin()` returns the refusal
as the frame's failure a frame later, before it begins the frame, and diorama's renderer does the
same for its sign. With them 12g is done.

12h moves rib, then moya's scene. The first commit is rib's handler. Every method of `Handler`
and `Geometry` returns `rib::Accepted`, a `std::expected` of nothing, and the reader stops at a
refusal. `Reader::read()` returns `std::expected`, whose failure gives the reason and the
source, the line and the column where the read stopped. A refusal's reason names the request it
refused. The lexer's failure carries its place too. The writer refuses a request once its stream
has failed, and a recording's replay stops at a refusal. The editor's export sends nothing after
a refusal, and `shoot()` and `writeShot()` return it, so an export whose file cannot be written
says why. `moya.cxx` prints the reader's failure with its place. moya's scene client accepts
every request until the scene's checks become values, and a check that throws still ends a
read with no line. `Reader.cxx` is off `OLD_WAY`.

The second commit is moya's scene and its RIB client. `Declaration::admits()`,
`Schema::validate()` and `Schema::admits()` return why a value, a declaration or a primvar is
refused. `Scene::admits()` says why `declare()` would refuse a primvar, or `set()` samples over
the shutter, and edits nothing. The owner chose to keep the edits throwing for what those refuse,
as grid's and animation's constructors do, since a client holding a file's values asks first. A
handle that names no object stays a throw. The RIB client checks the inputs of a `Pattern`, a
`Bxdf`, a `Surface` and a `Displacement` where the request arrives, and a primitive's primvars
before it makes anything, and returns the refusal. A `Bxdf` with a parameter named `shader` now
stops the read at its line, where it ended moya with no line (MS6). A motion block's times and a
deforming primitive's poses are checked rather than caught. `documentMaterial()` returns why a
document gives no material. A document whose node has an input the scene would not take now
gives none and is heard, where it ended the run. `Document.cxx` and `Document.h` are off
`OLD_WAY`.

The third commit is the IES reader and the readers of an option. `parseIes()` returns
`std::expected` of the photometry, and `Ies.cxx` and `Ies.h` are off `OLD_WAY`. Each of the four
readers of an option throws `std::out_of_range` for one the options kind does not declare, as a
read of the scene does. The outputs' reader returned zero for one, and the other three threw
`std::invalid_argument` (MR2's error half). A name an option reader is given is the renderer's own,
so one the kind lacks is a bug and stays a throw. The four become one in step 14. With them 12h
is done.

12i moves one library to a commit. output is done: `writeExr()`, `writeDeepExr()`, `writePng()`,
`writeCheckpoint()`, `view::writeHits()` and `write()` return `std::expected`, and
`readCheckpoint()` returns the state. What OpenEXR and `boost::filesystem` throw is caught in
each, and the failure names the file. A checkpoint that is not one, is of another scene, or lacks
a channel says which. A part that names one output twice, or two channels that take one name in
the file, is a failure too, since a scene's `Display` can ask for either. A checkpoint's floats
that clash are refused the same way. The other checks of the parts stay throws, since `write()`
makes the parts from the film. moya prints why a picture or a hit view was not written. The
render session throws the failure of a checkpoint it reads or writes, as `output::Refused` and
`std::runtime_error`, until integrate moves.

texture is done: `make()` returns why it made no texture, and `Cache::open()` returns the texture
or why the file is not one. What OpenEXR, OpenColorIO and `boost::filesystem` throw is caught in
each. A width `widthAllowed()` refuses still throws, and RIB's `MakeTexture` now checks it first
and logs it, as moya's `--maketexture` does. The textures a render reads log an image that cannot
be made or opened with the reason, and give its node's default, as before.

geometry is done: `triangulate()`, `varyingCount()` and `cut()` return `std::expected`, and
so do the spreads of a primvar over each kind of primitive. `subdivision::Surface::validate()`
says why OpenSubdiv cannot refine a topology, and the constructor throws for what it refuses, as
animation's constructors do. The walk reports each refusal and leaves the primitive or primvar
out, as it did, without catching a throw. film reports no failure on good use: each of its throws
is a check of its caller, since the RIB reader refuses a filter width before the scene holds it.

volume is done: `read()` returns why a grid cannot be read: OpenVDB cannot read the file, it
holds no grid of the name, or the grid is not of floats. The walk reports the field with the
reason and no longer catches a throw.

material is done: `Library::read()` returns why there are no libraries: the directory is
missing or cannot be listed, or a file in it is not a valid MaterialX document.
`Library::installed()` gives what its first read gave, the libraries or why there are none. A
material compiled with no libraries is diffuse, encloses no medium and does not displace, with
the reason in its report, as before, and geometry no longer catches a throw for it.
`readDocument()` returns MaterialX's reason a document cannot be read.

colour is done: `Config::open()` returns why a configuration cannot be used, and refuses one whose
working space cannot reach ACEScg, so `working()` never fails. `input()`, `display()` and `data()`
return the failure. The owner chose that a colour in a space the configuration lacks is read in the
working space and reported, where it ended the render. An image that cannot be read gives its node's
default the same way. `colour::Inputs` makes each space's conversion once and notes such a space,
replacing the copies of that cache in the surfaces and the materials. The surfaces, the materials
and the lights convert through it, and the session logs the notes. A light's texture in such a space
is read the same way. A session's `show()` and a PNG output's write return a display the
configuration cannot show, and the editor reports it. `output::readExr()` returns its failure too,
which output's part missed.

device is done: `CpuLibrary::open()` and `CpuDevice::module()` return why the CPU's library cannot
be used. The platform cannot load it, it exports no table, or its table is of another version or
instruction set. The failure names the file, with the platform's reason when it cannot load it,
and the device keeps it for each later call. view's `hits()` and `trace()` return it when the
hierarchy is asked for, and moya prints it for `--hits`. The render session throws it as
`std::runtime_error`, until integrate moves.

lpe is done, though the list above leaves it out. `parse()` and `compile()` return `std::expected`
of `type::Failure`, and `lpe::Failure` and `lpe::Refused` are gone. An expression that cannot be
read is placed on line 1, at the column from 1 where reading stopped. A set whose automaton grows
past `kMostStates` is a failure, and the light paths log it and leave the channels at zero
without catching a throw.

integrate is done, and with it 12i. `render()` returns `integrate::Rendered`, a `std::expected`
of the snapshot, and a session's `advance()` returns the failure in place of a pass. A render
fails when the CPU device's library cannot be used, or a checkpoint cannot be written. It fails
too when the checkpoint to resume from cannot be read, is of another scene, or lacks the coverage
or deep lists the render keeps. `wait()` and `stop()` return the failure that stopped the session's
thread, and still rethrow what it threw. `output::Refused` is gone. moya prints why a frame was not
rendered once the scene is read, and the render fails. The editor reports an advance's failure as
the render's. The session's checks of its own structures stay `std::logic_error`.

12j is done. A codec's `read()` returns `store::Decoded`, the item or why the row is not one, and
`store::Scene`'s `read()` and `write()` return `std::expected`. The reason names the document,
then the item or curve at fault. `Project`'s and `Document`'s open, save, save as, autosave and
recover return the store's failure, or the manifest's, and none of them logs an error. A null
scene throws `std::invalid_argument`. The editor's notice for a save, an open or a recovery that
fails gives the reason (EV8). An open and a recovery that failed showed nothing before. An
autosave that fails is logged as a warning, since nothing asked for it. The damaged document
that stood for an unknown kind named `curve`, which is a kind now, and names `teapot`.

12k moves in three commits. The first is the modelling operations. brep's `splitEdge()`,
`splitFace()`, `extrudeFaces()`, `insetFaces()` and `mergeVertices()` return `std::expected`,
and say which face, corner or vertex stopped them. A merge says which of its refusals it met, where
the editor gave both. The editor's modelling commands return `command::Modelled`, the change or
why there is none, and no longer fill a problem string.

The second is the commands. `document::Outcome` is a `std::expected` of `Done`, the message
and whether undo takes the change back, or of the failure. A command a script can run returns
`Ran`, a `std::expected` of nothing, and `CommandTable::run()` returns what the command
returned rather than reading the journal for a refusal (EA3). `Context::report()` and
`refuse()` return the refusal they show, and `items()` returns the failure for its caller to
report. A command with no timeline to delete keys in refuses, where it did nothing. A batch that
cannot write its files is a refusal, where it said it was rendering no frames.

The third is the scripts and the windows. `Scripting::startup()` returns why a startup script
did not run to its end, and `start()` returns it. A script run once recovery is answered has
no caller, so the editor logs the reason and quits. `Batch::start()` returns which file it
could not write, and the batch's notice gives it. `openWindow()` returns why a window did not
open, and an editor shown in a tab instead logs it. A camera profile a key names that does not
exist, and a workspace that cannot be exported or imported, are notices, where they were only
logged. `Scripting.cxx` is off `OLD_WAY`, which is then empty, and the gate no longer has the
list. With them 12k is done.

**12l. What the parts left.** Three failures follow no part above.

The layout reader is done. `AreaLayout::load()` returns why a layout cannot be read, naming the
member at fault by its path from the root, and no longer takes a logger. `Workspaces::load()`,
`keep()` and `imported()` return the failure. A set's reader gives the workspaces it kept and
why it left out each other, and the log says why. The editor's start returns the reason no
workspace can be shown. A window says why its layout cannot be read. An import that keeps
nothing, and a save that cannot keep the workspace, show the reason as a notice.

The view factory is done. `Controller::makeView()` returns why a viewport editor has no view,
and `AreaViews::sync()` makes the rest and returns which editor has none and why. The editor's
start returns it, and a window that would hold such a viewport does not open and says why. A
sync after the areas change ignores it, since each viewport an area gains takes a profile that
exists.

The file writers are done. `asset::writeFile()` and `writeDocument()` return why a file was
not written. The temporary beside it could not be opened, could not take every byte, or could
not replace the file, which gives the platform's reason. Or the document holds a number JSON
cannot.
The settings, a capture, a project's manifest, a workspace export, moya's PNG output and
imagetool pass the reason on. With them 12l is done, and with it step 12.

### Step 13 — The kernel's copies

* **MK1.** One `Compensation.h` for the lobe shape, the bounced colour, the table alpha and the
  face-up flip.
* **MK2.** The albedo a closure adds is derived from what it reflects. The models take one
  signature, so each operation is one switch.
* **MK3.** Exhaustive switches over a light's shape.
* **MK5.** One iterator over majorant segments.
* **MK6.** Helpers take the lights, surfaces, settings and sampler they use, not the whole `Paths`.
* **MK7.** A closure's shared core and its model's payload, measured on `moya/bench` against the
  present layout. The layout that wins is kept.
* **MK8 to MK12.** One pick-and-stretch, one constants header, one warp header, one specular index
  rule, one ACEScg conversion, and each light's inverse kept beside it.

**State: done.** MK1 to MK5 and MK8 to MK11 are done in one commit, since MK1, MK2 and MK3 share
files with MK5. MK1's `Compensation.h` holds the lobe shape, the bounced colour, the table alpha,
the visible-normal share and the face-up flip. The conductor, the specular layer, the dielectric
and its slab read it, and Oren-Nayar and fuzz take the bounce and the flip. The review's drifted
copy was not found: the four copies of the shape agreed.

MK2: every model is a type of static functions that take its closure and `scattering::Shared`,
the albedo tables, the wavelengths and the fibre. `bsdf::modelled()` is the one switch over a
model, and the BSDF's value, density, sample, scatter, kind of bounce and albedo each go through
it. A model that spreads light satisfies `Spreads`, and one whose closure can be singular
`Scatters`. A closure's albedo is its weight's mean times the mean of what its model reflects,
so the estimate is no longer written twice. `Closure::singular()` and `spread()` still switch
over the model, since they read the closure's own fields.

MK3: the light's shape is an exhaustive switch in `drawLight()`, `lightDensity()`,
`arrivingFrom()`, `pickByTree()` and `chanceByTree()`. MK5 found two copies of majorant stepping,
not three: `media::Flight` flies a tracked path and a shadow ray from one collision to the next.
MK8's `sample::Pick` picks a closure, a hair lobe and a branch of the light tree, and stretches
the number. MK9's `kernel/Constants.h` names pi and its parts once in the kernel, and
`sample/Warp.h` holds the concentric mapping and Duff's basis. The light's widest cone is
`kWidestCone`. MK10's `Layering::specularIndex()` is the rule the dielectric, the walk and the
medium a layered material encloses take. The review's second half, a medium taking another index
than its surface, was not found on the tree. A thin wall encloses no medium. A layered
material's medium takes the specular index its dielectric reads, and any other material's takes
its dielectric's own.
MK11's `spectrum::toAcescg()` replaces four of the
five compositions. The film keeps its own, since its moments read the XYZ.

The moya suite passes unchanged after each part. `moya_bench` ran at AVX2 in x64-Release, seven
times at `fe0ba0d3` and seven after, alternating. The machine was not quiet: coherent rays over
the small triangles, which no part touches, ranged from 7.4 to 12.2 Mrays a second within one
build. In Msamples a second, the fastest run of each went from 1.639 to 1.594 for the lit room
and 0.304 to 0.305 for the textured room. Fog went from 0.291 to 0.310, subsurface from 0.864 to
0.880 and hair from 1.219 to 1.188. Every change lies within the spread of the runs.

MK6 and MK12 are done in a second commit. MK12: a light is evaluated through its pose,
`light::Pose`, its transformation into the world and the inverse. A light that holds still keeps
`toLocal` from when the lights are built, and `Lights::placement()` inverts one that moves once
for each evaluation. Before it, emitting from a rect inverted the transformation three times. The
instance chains of mesh and volume lights still invert where they stand, since the chain moves
with its instances.

MK6: a function that traces a ray or writes a record takes the whole `Paths`, and every other
takes the parts it reads. The helpers that pick, draw and weigh a light now take what they read,
as do the volume lights' helpers and the crossings of volumes. The same holds for
`Flight::fly()`, `metShare()`, `glowShare()`, `passesBy()`, `attenuate()`, `passVolumes()`,
`endIn()` and `mayScatter()`. `Flight`'s volume majorant is `bound`, since its old name was the
volumes' own.

The moya suite passes unchanged after MK12 alone and after both. `moya_bench` ran at AVX2 in
x64-Release, seven times at `b46dfbd3` and seven after, alternating. In Msamples a second, the
fastest run of each went from 1.559 to 1.604 for the lit room and stayed at 0.312 for the
textured room. Fog went from 0.298 to 0.308, subsurface from 0.852 to 0.851 and hair from 1.134
to 1.118. Every change lies within the spread of the runs, which for the lit room was 1.290 to
1.559 before.

MK7 keeps the present layout. The rival kept the model, the flags, the weight, the albedo, the
alphas, the indices, the roughness and the film as a shared core. It overlaid the conductor's
Fresnel factor on the colours the other models read, since no closure reads both. A closure fell
from 140 bytes to 104, and a BSDF's closures from 1120 to 832. `moya_bench` ran at AVX2 in
x64-Release, seven times at `ba9ee37d` and seven with the rival, alternating. In Msamples a
second, the fastest run of each went from 1.489 to 1.596 for the lit room and 1.488 to 1.527 for
the textured room. Fog went from 0.380 to 0.417, subsurface from 1.430 to 1.378 and hair from
3.069 to 2.938. The medians moved both ways, by at most 6 percent, and the lit room alone ranged
from 1.265 to 1.596 in the rival. No change lies outside the spread of the runs, so the rival
does not win. It also read a union member other than the one written, which the present layout
does not.

### Step 14 — moya's copies

* **MS1.** One writer of shading graphs: a node, a connection and an input declaration.
* **MS2.** One helper runs a program's fill with its fallback, and one moves it into `Compiled`.
* **MS3.** A scene read that yields only the live handles of a parameter, and every reader uses it.
* **MS4 and MR2.** One `scene::option()`.
* **MS7, MS9 and MS10.** One function names an RI definition, one integer range, and one table
  for each declaration word.
* **MS8 and MR10.** One `device::uploaded()`.
* **MS11.** The RI search path moves to a module that both `texture` and `material` read.
* **MR5, MR6 and MR13.** One table of raw channels, one home for EXR naming and chromaticities, and
  each constant named once.

**State: done.**

MS1: `ri/internal/shading/Graph` writes every shader node, connection and input the RIB client
makes. `Materials`, `Network` and the MaterialX document's reader write through it, and
`primitives` keeps only the read of a parameter's primvar. A document gave a `vector3` three
elements of one float, where RIB's `float[3]` gave one element of three, and a `matrix44`
sixteen floats, where RIB's `matrix` gave one matrix. Both now take RIB's shape, and a new case
covers each. The compiler reads an input's floats in order, so no picture changes.

MS4 and MR2: `scene::option()` in `Kinds.h` reads an option or the options kind's fallback, and
`Schema::fallback()` gives any kind's. Seven readers had their own copy. Two of them, the shader
search path's and the background's, read nothing while the scene had no options, where the others
took the fallback. Both fallbacks are empty, so every reader now takes the fallback. A camera's
parameter of a kind with no such parameter threw `std::invalid_argument`, and now throws
`std::out_of_range` as every other read does.

MS3: `Scene::targets()` gives the objects a handle parameter names that the scene still holds,
and `target()` the first. The channels an output names, the instances a light links and the
shadow links took a removed object's handle as live. An output naming a removed channel threw,
and a new case covers it. A group's membership keeps its own read, since a null group is the
world and a removed one places nothing.

MS2: `programOf()` compiles a terminal's inputs with the fallback of every node's default when the
program overflows, and `programInto()` puts it into `Compiled`. MS7: `material/internal/RiNames.h`
names an RI definition in each role and reads the shader back. A displacement definition of an
empty shader name no longer counts as one, as a surface's did not. MS9: `rib::integerRange` is the
one range of a RIB integer. The client's trace depth and texture memory were held to the most a
32-bit integer holds by a float bound, which let 2147483648 through to a cast that overflowed,
and a new case covers it. MS10: `rib::Declaration` reads and writes its words through one table
each, and MS-D3's copy was already gone. MS11: the search path is `scene/SearchPath.h`.

MS8 and MR10: `device::uploaded()` in `Device.h` replaces nine copies. MR5: `output::kRaws` holds
each raw value's name, reading, components, default combine and denoiser guide, which five places
stated. MR6: `moya/libmoya/internal/ExrHeader.h` holds the component names, the channels a picture
reads, and the read and write of a header's chromaticities. The EXR image reader took a file with
G or B but no R, and a Y, as grey, where the texture reader took it as colour. Both take it as
colour now. MR13: the host's pi is `kernel::kPi`, or `std::numbers::pi` where it works in
doubles, and the denoiser reads ACEScg's luminance row from `Acescg.h`.

The moya and rib suites pass.

### Step 15 — moya's structure

* **MR3.** `Session` splits into a structure builder, a film owner and a picture maker, behind the
  private implementation HeaderBoundaries step 7 gave it. One-shot and edited sessions are two
  strategies of the builder.
* **MR4.** One threading model. The editor's delegate uses the session's own thread, or the
  session's thread is removed.
* **MR7.** EXR reading and chromaticities move below `output`, and the channel setup moves beside
  `integrate`.
* **MR8 and MR9.** `Lights` reads the materials `Surfaces` converted, and `gather()` takes the
  session's device and colour configuration.
* **MR11, MR12 and MR15.** Kind categories in the schema; one hierarchy builder, with still and
  moving builds from one template; and a table of converters in `Walk`.
* **MR16 and MS12.** `Session::picture()` reuses its denoiser. The texture cache's precondition on
  `open()` is stated, and closed numbers are reused.

**State: done.**

MS12: no texel is read while a texture opens or closes, which every caller already kept, so the
unlocked read is not a defect. `Cache::open()` states it, and gives a texture the least number no
open texture holds. A new case covers the reuse. MR16: the session holds one `denoise::Denoiser`,
which makes OIDN's device when it first denoises, for its pictures and for each `picture()`.

MR11 and MR15: a `scene::Kind` has a `Category`, and `Schema::category()` and `Schema::named()`
read them. The instance's and the mesh light's targets, `Walk`'s dispatch, the shaped lights and
the lights' list of kinds read the categories. `Walk` converts every quadric alike and each other
surface through a table of converters. `quadricAt()` finds a shape by a table and throws for a
kind that is no quadric, where it took one as a torus. A new case covers the categories.

MR8: `Lights` reads the materials from the shading's surfaces. MR9: `gather()` takes a CPU
device and a colour configuration, which displacement runs on and converts by, and the assembler
passes the session's. A caller with no device has `gather(scene, logger)`, which makes one
device for the gather, where displacement made one for each surface.

MR12: `internal::assembleKeeping()` builds an assembly, keeping each hierarchy that is still
sound. The assembler runs it over what it holds, and `assemble()` runs it keeping nothing. The
still and moving hierarchies collapse to wide nodes through one template, and their binary
builders join parts through `internal::BinaryOf`. No hierarchy changes.

MR3: `Session` keeps the order of a pass and three parts behind its private implementation.
`internal::structures::Builder` builds what a render traces and shades, from a `Source`: the
prototypes `Given`, built once, or those an assembler has `Gathered` at each version.
`internal::Sampling` owns the camera, the sampler, the film and the checkpoint.
`internal::Picturing` makes the coarse and the progressive pictures and holds the denoiser.

MR4: the session's own thread is removed. The editor's delegate already ran the session on a
thread of its own, since it calls `show()`, `again()` and `resume()` between passes, which the
session's thread could not take. That is also how a Hydra render delegate drives its renderer.
Every caller now runs `advance()` on its thread, and `edited()` drops a pass from any thread. The
case of the session's thread renders on a thread of the test's, and the checkpoint case reads its
failure from `advance()` alone.

MR7: `moya/libmoya/exr/` holds what reads and describes an EXR file: the header's channels and
chromaticities, the base a slice is addressed from, the linear spaces, and `exr::readImage()`.
`moya/libmoya/channel/` holds the channel setup: a channel and its source, the table of raw
values, the Cryptomatte layers, and `channelsOf()` and `filmChannelsOf()`, with the names of the
beauty and the sample count. `light` and `texture` no longer include `output`, and `integrate`
and `denoise` reach `output` only for the scene's outputs, the checkpoint and the display. Nothing
else changed.

The moya and editor suites pass. `moya_bench` ran at AVX2 in x64-Release, three times at
`8df6009d` and three after, alternating. In Msamples a second, the fastest run of each went
from 1.585 to 1.574 for the lit room and 0.313 to 0.309 for the textured room. Fog went from
0.308 to 0.309, subsurface from 0.896 to 0.952 and hair from 1.135 to 1.139. The painted room's
first picture from nothing went from 1775 ms to 1839 ms, after a camera move from 172 ms to
188 ms, and after a light change from 284 ms to 223 ms. Every change lies within the spread of
the runs, which reached 20 percent within one build.

### Step 16 — render/realtime

* **R3.** A pipeline can be released through the ring, and each renderer releases what it added.
* **R4.** One keyed set of pipeline variants, which builds and picks.
* **R5.** The sRGB test moves to `Formats.h`, and the text modes are numbered once for C++ and
  GLSL.
* **R6.** Renderers take a narrow struct of services, and `DeviceContext` stops including them.
* **R7.** One growable per-frame buffer.
* **R8 and R10.** `Pass::reset` clears every per-frame field, and every texture registers
  through `Textures`. R9, `Lit::object` checking the frame turn, was done in step 5.
* **R12 and R13.** The inline barrier moves to `Barriers.h`, and `Recorder::check` refuses a
  pipeline whose formats the pass cannot attach.

**State: done.**

R12: `memory::bufferUploaded()` is the barrier after a copy into a device-local buffer, and
`DeviceBuffer::upload()` records it. No barrier is written outside `Barriers.h`. R13:
`Recorder::check` refuses a pipeline built for a depth format in a pass that attaches no depth.
It reads the rule the recorder attaches depth by: the pass tests depth and the target has a depth
view. A new case covers both ways a pass attaches none.

R5: `vulkan::pipeline::encodesSrgb()` in `Formats.h` is the sRGB test, which `Quad`, `World`
and `Grade` read. `renderer/internal/TextModes.h` numbers the text modes for C++ and for both
fragment stages, which numbered the distance field and the curves the other way round in
`world.frag`. No picture changes, since each side matched its own shader.

R8: `Pass::reset()` drops the scene set with the items, since the set is written for one frame
in flight. A lit scene removes the shadow passes of cascades it does not draw, which stayed in the
frame and cleared their layers every frame after. A case covers each.

R10: `Resources` takes a texture only from `Textures`. `Textures::unslotted()` registers one
bound through a set of its own, as the grade's table and scene are, and `slot()` throws for it
where it gave the white texture's. A new case covers it.

R7: `vulkan::frame::PerFrame` hands out a frame's entries from the front and starts again at each
frame turn, which `StreamRing` and `FrameUniforms` each did by hand. `vulkan::frame::Growing` is a
buffer that doubles until it fits and retires the one it replaces, which `StreamRing` and `Lit`
each wrote. Lit's object buffer now starts at its starting room exactly, where it started at the
next power of two from one matrix. A new case covers a grown buffer keeping what was written.

R3: `Resources::release(PipelineHandle)` retires a pipeline through the ring as a material is
retired, and destroys the layout it owns with it. `FullScreen` releases its pipeline when it goes,
voxel releases its own and its material as it shuts down, and the editor's shaded pass releases
its own through a set of variants. R4: `resource::Variants<Key>` builds a renderer's pipelines from
one function of their key, picks one by key, and releases them all when it goes. `Quad`, `Line`,
`World` and `Lit` keep theirs in one. A new case covers a released pipeline, and another a
renderer releasing what it built.

R6: a renderer is built from a `renderer::Services`, which `DeviceContext::services()` gives, and
no renderer includes the context. The context holds the renderers it builds by forward declaration,
so a file that draws through `quads()`, `lines()` or `worldQuads()` includes that renderer itself.
`frame::RenderTarget` also takes a device and a ring, for `Lit's` map with no shadow. Nothing
changed in what is drawn, and the suites pass.

The render suites pass, here on one GPU. Their golden images are checked across drivers on the
pull request. Diorama ran in x64-Release at `175fe6ff` and after, three times each, alternating,
timed over 3000 frames less 100. Every run of both held the display at 16.3 to 16.7 ms a frame.
This driver offers no mailbox mode, so an uncapped window falls back to FIFO, and no difference
smaller than a frame can show there. With no swapchain, the lit scene, lit crowd, release and post
suites took 7.06, 7.07 and 8.10 s before and 7.05, 7.06 and 8.11 s after, running four more cases.

### Step 17 — The ui

* **U3.** Tab boxes, bar labels and strip placement move into `Arranger`, called from `walk()`. The
  renderer then holds no layout, as internals/ui says.
* **U4.** One line drawing for the text box and the immediate text field, with one baseline rule.
* **U6.** `onFocus` and `onTyping` return a connection that removes only its own listener.
* **U7, U8 and U9.** Strips are hit in the order they are drawn; image resolution leaves
  `Interface`; and a press works out the new focus before changing it.

**State: done.**

U6: `Interface::onFocus()` and `Immediate::onTyping()` are entt sinks, and any number of
listeners connect. `shell::Keyboard` holds a scoped connection to each, so an adapter that goes
releases its own and leaves an app's listener and its successor's connected. Setup.md and the
cost line of ADR-0058 said one listener, and now say any number.

U7: `Cursor::strips()` collects a container's menu bars and toolbars from `ordered()`, last drawn
first, so the strip drawn on top takes a point. They were collected in add order. U9: a press
works out where it lands, then moves the focus once. A press from one text box to another used
to pass through nothing, which turned text input off between them. A case covers each.

U4: `paint::drawLine()` draws a line being edited, its selection, its composition and its caret,
for the text box and the immediate text field. `paint::baseline()` sets it a quarter of a line
below the box's middle, the rule the immediate ui sets every line by. The text box set its line
at seven tenths of its height, which in a box one line and a padding tall differs by a tenth of
a pixel. A case covers a taller box, where the two differed. The other retained widgets keep
`WIDGET_BASELINE`, which suits a box shorter than a line, as a button on a strip is.

U8: `ui::Images` resolves the images a ui's themes and components name, and `Interface` holds
none of it. A pass returns how many it set and each source it could not resolve, and the editor
logs those. The interface logged them itself, which left the reason only in the log.

U3: `Arranger::tabs()` places a tab bar's tabs, and `walk()` calls it as it places the bar, so a
tab can be pressed before the bar is drawn. `Arranger::bar()` places a menu bar and its titles,
`Arranger::title()` shares out a title's room, and `Arranger::drop()` is where each open panel
hangs. The renderer paints at the boxes they give, and computes none. A strip's draw still calls
the arranger first, as `walk()` does, because an app and the tests draw a strip on its own.

The ui suites pass with eight new cases, and every other suite passes.

### Step 18 — The editor's controller and panels

* **EA2 and EA13.** A `Panel` interface, registered by kind in one table, with a `forget()` that
  prunes a closed editor's state. `Area::kinds()` and `drawAreas` read the table.
* **EA1.** A window manager and the camera-menu sync leave `Controller`, which then wires the parts
  together.
* **EA5.** A toggle is registered with its state, and `syncUi` reads the registry.
* **EA14.** `Context::areaOf` is removed for `placeOf`.

**State: done.**

EA2: each kind of editor but a viewport is drawn by a `control::Panel`, which the editor gives to
`control::Panels` by kind at start. `Panels::kinds()` is the one list of kinds, with what the
Editor menu calls each, and the Editor menu, the strip's + and the area commands read it. The
controller draws every area through the table, and logs a kind left without a panel. A render
view keeps the channel it shows in its editor's state itself, and holds what its buttons asked
for until the controller takes it.

EA13: each frame the table is given every editor the windows' layouts hold, and each panel's
`forget()` drops what it held of one that has gone. The console, the graph, the properties, the
render settings and the timeline kept every editor's state for the life of the editor. A case for
each drops a closed editor's state, and fails with `forget()` emptied.

EA5: a command that sets a state the editor holds registers its check beside it, through
`CommandTable::check()` or, for a group such as the active view's, `checks()`. `syncUi` reads
the registry and holds no command's state.

EA14: the command search reads the area a key acts on through `placeOf`. `areaOf` ignored the
other windows, so the search offered the main window's area while the keyboard was in another.
It now offers the header of the active area of the window the keyboard is in.

EA1: `Windows` opens, keeps, reopens and closes the editor's other windows, and records which one
the keyboard is in. `chrome::CameraMenu` lists the scene's cameras on the View menu. The
controller builds the parts and wires them together.

The editor's suites pass with fifteen new cases. The editor opens a render view window from a
startup script, and closes cleanly. Every other suite passes.

### Step 19 — The editor's commands and context

* **EA11.** Each command class takes the pieces it uses, not the whole `Context`. The chosen keys
  move out of the timeline panel.
* **EA4.** Reparenting, render visibility and units become document operations, and the properties
  editor takes the document as its siblings do.
* **EA6, EA7 and EA8.** One table of select masks, a typed viewport state, and one test of whether
  an item has a part.
* **EA9 and EA10.** A script's selection respects the mask, and each command declares the inputs
  it reads, so the journal replays it.
* **EA12, EA15 and EA16.** One helper for a document operation, one plural, and a timeline test
  that tells the rule from a reset.

**State: done.** EA4 and EA6 to EA12, EA15 and EA16 are done.

EA11: `app::Context` is gone. Each command class takes a `Parts` struct naming only what its
commands read. The parts are an `app::Reporter` for what a command says, the `app::Places` of
the windows and their areas, and the `app::Tools`. The document, the playback, the camera
profiles, the render view and the dialogs are each a part of their own. `AreaCommands` takes
the places alone. The controller holds each part, and the workspace switcher holds the
workspaces it makes. The chosen keys are a `selection::ChosenKeys`, which every timeline editor
and Delete Keys share, so the timeline panel no longer deletes them.

EA6: `selection::selectMasks()` lists the nine masks with their names in the menus' order. The
`select::mask::` commands, the mask menu and its checks read it, and the menu's separator falls
where the masks stop selecting whole items.

EA7: `view::AreaViews::State` reads a viewport editor's camera, the camera it looks through, its
lock, its shading and its pixel size with their defaults, and writes them back. The controller,
the view and area commands and the area chrome read and write the state only through it.

EA8: `scene::item::hasKind()` and `holds()` say which parts an item has. The select tool and a
script both ask them. A script kept a curve's handles where the tool did not: a curve with no
Bezier curve had handles for a script. The tool's rule is kept, and the script's case says so.

EA9: a modelling operation run from a script refuses parts of another kind than it works on. It
chooses its mask before it selects them, so the selection never holds two kinds, and a refusal
changes neither.

EA4: `Document::reparent()`, `renders()` and `units()` are operations, and the properties
editor takes the document and a report, as the timeline and the graph do.

EA10: the moves to a key declare `items`, and the play toggle declares `on`. Delete Keys declares
`keys`, written as `Cube@12`. Making a light declares its `translation` and `rotation`, and a
camera its lens as well. A batch declares the same and `orthographic`, and fills them only for a
scene with no camera. Two parameter types are new for them, `Keys` and `Vector`. Render View
declares nothing. The render view renders the shot again whenever the shot or the scene changes,
so its line starts the same live render, which has no input of its own to replay.

EA12: `Document::commit()` does a change and records it, and hide, show and show all share one
builder. EA15: `document::counted()` is the one plural. A refused batch already said why, since
step 12. EA16: the range test sets the frame inside the new range first, so a reset to the start
fails it.

The editor's suites pass with ten new cases and the changed ones. Every new case fails first.

### Step 20 — The editor's scene and tools

* **EV1.** Each kind's properties are one table of path, read and write. Properties, values, poses
  and the codecs read it.
* **EV3.** The scene indexes its items by id, and one evaluation is kept per revision per frame.
* **EV4.** `codecs()` is built from `codecOf()`.
* **EV5.** The picker cuts faces with `triangulateFace`, as everything else does.
* **EV6.** Primitives build through `brep::build()`, and `BRep`'s second builder is removed.
* **EV11 and EV12.** Each tool takes a typed mode, not `activate(name)`. A scene revision replaces
  the delegate's signature.

**State: done.** EV1, EV3 to EV6, EV11 and EV12 are done.

EV1: `scene::added(kind)` is the one table of what a camera's lens and a light's emission add to
the placement. Each entry holds a number's path, the field and element a document stores it at,
and how to read and write it in a `Pose`. `properties()`, `values()` and `posed()` read it. The
camera's and the light's codecs write and read their numbers through `store::writeNumbers()` and
`readNumbers()`. A document's fields keep their names and shapes. Only the order a light's fields
are written in changes, which a reader does not depend on.

EV3: the scene finds an item by its id or document id in a table, and keeps its latest evaluation
with the frame, the pending edits and the revision it was made at. The views, passes and tools of
one frame evaluate the scene once. An item added twice was held twice, and is now added once.

EV4: `codecs()` is built by walking `codecOf()` up from the first kind, so the exhaustive switch
is the one list.

EV5: the picker cuts each face with `brep::triangulateFace()`. Its fan covered the notch of a
concave face, so a click outside the face picked it. The case builds a dart from each corner, and
two of the four starts failed before.

EV6: the primitives build through `brep::build()`, through `Polygons::of()`, which packs faces
given as point lists. `BRep::addFace(points, normal)` and the vertex and pair searches behind it
are removed. Their numbering was the same as `build()`'s, and a face's normal is now found from its
points rather than given. Every test that built a mesh face by face builds through `build()`. A
test that needs a malformed face lays its parts by hand.

EV11: `Tool` has no `activate()` or `deactivate()`. The camera control holds, releases and
latches a typed `CameraMode`, the select tool takes a mask and the transform tool a mode.
`tool::transformModes()` names each transform mode, as `selectMasks()` names each mask, and the
commands are registered from it.

EV12: `Scene::revision()` is the scene's own count of changes, taken from a count every scene
shares, and the sum of its items' revisions. The delegate keeps the revision, the camera and the
settings it last handed the render, in place of its signature of every item's values.

The editor's suites pass with seven new cases and the changed ones, and the brep suite with its
tests built through `build()`. The picker's case fails on the tree before the fix, and the case of
an item added twice fails there too. The case of a lens's and an emission's stored fields passes
there, since it holds the format to what it was. The case of the kept evaluation checks that an
edit is never hidden by it, which the tree before held without a cache.

### Step 21 — The editor's path into moya's scene

moya gains the builders
[ADR-0264](../../adr/offline/0264-offline-each-client-walks-its-source-into-shared-builders.md)
decides, and the RIB client and `render::SceneTranslator` both call them.

* **The builders.** A point, spot and distant light each come from their terms, and a camera
  from a lens. The options come from a size and a sample count, an output from a file name, and a
  mesh and curves from their points. offline/Scene.md gains a section that states them.
* **The RIB client** calls them from `Lights`, `Frame`, `Outputs` and `Shapes`, and its suites
  and moya's reference renders pass unchanged.
* **The translator** calls them in place of its own mapping. Its walk and its diff stay its own.
* **The editor's copies.** The mesh triangulation and the curve runs that the RIB exporter and
  the translator each write become one helper in `vertical3d/src/render`.

**Tests:** `SceneTranslatorTest` and the delegate's picture test pass unchanged, and each builder
has a case of its own.

**State: done.** The builders are in `moya/libmoya/scene/build/`: a `Light`, a `Lens`, a
`Picture`, an `Output`, a `Mesh` and `Curves`, each holding an idea's terms and giving its
parameters. A light also gives its kind and its placement. The RIB client's `Lights`, `Frame`,
`Outputs` and `Shapes` build through them, and so does the translator. Each client still sets
what is its own: the RIB client a transformation over the shutter and a light's group, the
translator its instances, its material and the output's channels. RI's ambient light stays the
RIB client's, since no other client names one.

The translator gives each object its whole list, and a parameter it set before and no longer
gives goes back to its fallback. That one rule replaces its two resets, the spot's cone and the
orthographic camera's field of view. The RIB client changes in two places a description shows.
An orthographic Projection no longer sets a field of view it was given, and a point light's
placement ignores a `to` it was given. Neither changes a picture. `render::Triangles`,
`render::runs()` and `render::Aim` are the editor's one mesh cut, curve runs and light aim, which
the RIB export and the translator share.

The builders have seven cases of their own, each failing to build on the tree before. The
translator's cases and the editor's suite pass unchanged. moya's scene client, shape, curve and
output cases pass unchanged, and every test scene still reads into its committed description.

### Step 22 — Games

* **A2.** The engine holds the pause, as
  [ADR-0262](../../adr/engine/0262-loop-the-engine-holds-a-games-pause.md) decides.
  `simulate()` is skipped and the registry drops a command not registered to run while paused,
  except a release. The menu's commands run while paused. The five demos drop their own pause,
  and keep only the pointer and their audio buses in the shell's `Suspend`. Loop.md gains a
  section that states the rule, and Input.md and Shell.md follow it.
* **A1.** The isometric controller registers its commands in the engine's registry, as ADR-0090
  decides, so its rotation pauses with the game.
* **A3.** One end of a frame and one release, in the shell, so the order lives once.
* **A8 and A9.** tetris and voxel take a `type::Random`. The audio player is started and stopped
  in one place.

**State: done.** `event::Commands` holds the pause. Each registration says what it does while
paused, `Paused::Drops` by default or `Paused::Runs`, and a paused registry drops the first kind
but for a release. `Engine::pause()` sets it, the loop neither simulates nor accumulates time
while paused, and `held()` reads a dropped command as not held. The shell's menu pauses the
engine before it calls a game's callback, and its commands, the statistics command, `ui::quit`
and `ui::fullscreen` run while paused. The five demos drop their own pause. pong's and tetris's
menu items run while paused. voxel keeps the pointer in its callback and checks `paused()` for
mouse look, and diorama checks it for the wheel. voxel's `GameState`, which held only the
pause, is removed. No demo pauses a bus. pong's sounds come only from play, and the diorama's
well plays on behind its menu.

`IsometricController` registers its rotates and its held pans and zooms in the registry as it
is built, and removes them as it is destroyed. The diorama builds it in its constructor, so a
rotate no longer turns the camera behind the menu.

`Shell::begin()` and `Shell::end()` open and close each demo's frame. `end()` draws the ui,
submits the canvas to the pass the renderer names or to the colour pass, and renders the frame.
`Shell::release()` waits for the device first, so diorama no longer reaches the Vulkan ring to
wait before releasing. The editor opens its frame with `begin()` and keeps its own end, since
it draws over the ui and renders more than one window.

tetris's board and voxel's world take a seed and draw from a `type::Random`, and each game seeds
it from `std::random_device`. A voxel chunk is given its block type, and voxel's `main` is the
same as every other game's. `audio::Player::open()` registers the loader, opens the device and
loads the sound document, and pong and diorama call it. Stopping was already one call,
`shutdown()`.

Loop.md gains a section that states the pause, and Input.md, Shell.md, Audio.md and Demos.md
follow it. The new cases are in the event, engine, shell, audio, tetris and voxel suites. pong's
cases of its own pause are removed, and the one that steered a paused scene keeps its checks
without the pause.

Thirteen of the fourteen new cases fail to build on the tree before the step. The fourteenth,
pong's case of a key let go, is the paused case with the pause taken out, and passes before it
as it states.

### Step 23 — The api's edges

* **A6.** Each app registers the loaders it reads, as
  [ADR-0263](../../adr/engine/0263-assets-an-app-registers-the-loaders-it-uses.md)
  decides. engine stops linking `asset_media`, and the editor and the demos call
  `asset::media::registerLoaders()` where they read pictures or models. A manager asked for an
  extension with no loader returns an error naming it. Assets.md's Loaders section states the
  rule.
* **A4.** `image::Factory` lists the kinds it reads and writes, and the asset loaders and
  imagetool read the list.
* **A11 and A12.** One glTF preamble, in `interchange`. The checked JSON reads and `readFile` move
  to a leaf, or the manifest's comment states why `event` and `interchange` depend on `asset`.
* **A13.** `serializeDocument` tests a subtree by reference.
* **`window`** leaves the graphics flag to the renderer that needs it.

**State: done.** The engine registers no loader. The editor, diorama, odyssey and tetris call
`asset::media::registerLoaders()` in `start()`, since the manager is built as the engine
initializes, after the app's constructor. ADR-0263 said the constructor, and now says
`start()`. pong and voxel read no picture or model. A manager's refusal for an extension no
loader reads names the extension. Assets.md's Loaders section, Build.md and UsingTheApi.md
state the rule, and say that opening an `audio::Player` registers the sound loader.

`image::Factory::readable()` lists the formats a reader is registered under, and `reads(kind)`
asks for one. The media loaders register an extension for each, and imagetool packs the files of
a directory the factory reads.

`interchange::GltfFile` opens a glTF file: it reads the file and its buffers through
`asset::readFile`, validates it, and frees it when destroyed. The scene reader and the media
model loader both open through it, and the media loader's refusals take the scene reader's
reasons. Its header declares `cgltf_data` rather than including cgltf.

The manifest's comments state why `event` and `interchange` link `asset`. A leaf library for
`readFile` and the checked JSON reads would save each only Boost.Filesystem, and `log` for
`interchange`, so the helpers stay. `serializeDocument` tests an array or an object by
reference, with no copy.

`Window::create(size, presents)` takes the flags of the renderer that presents to the window, and
`WindowRenderer::WINDOW_FLAGS` holds Vulkan's. `Engine::presentWith(flags)` names them for every
window the engine opens. The shell names them as it is built, and the starter example in its
constructor. Window.md, Shell.md and the api README state the rule.

The new cases are in the asset, asset_media, image, window and engine suites.

Of the six new cases, the manager's refusal naming the extension fails on the tree before the
step, and the other five fail to build there.

### Step 24 — One text stack

* **`font::texture` is removed**: `Font`, `FontCache`, `TextBuffer`, `Buffer`, its internal
  headers and its three suites. Its section in Fonts.md goes with it.
* **Text is drawn one way.** A text drawn at one size into an atlas is a `glyph::Store` at that
  size, laid out by `text`.
* **Coverage of three channels for subpixel displays is dropped.** The newer stack stores one
  channel, or four for colour, and nothing draws text for a subpixel display. A text needing it
  later adds it to `glyph::Store`.
* **`image::TextureAtlas` stays.** tetris and `image::Pack` use it.

**Tests:** the font suites pass without the removed three, and no file names `font/texture/`.

**State: done.** `font::texture` and its three suites are removed, with its section and its row
in Fonts.md. Nothing outside its suites used it, so no text is drawn differently. The font suites
pass without them.

### Step 25 — The documents

* **A5.** The table of libraries' dependencies in docs/api/README.md is checked against the
  manifest by a gate, as `librarytable.ts` checks the list of libraries.
* **A15, EV9 and EV10.** Demos.md names the right `run<T>`. The two comments of ADR-0121's rejected
  option state its rule. The editor's include table matches the includes.
* **A14.** imagetool returns its status rather than calling `exit()`.
* **The records' statuses** are set, the review moves to `audits/completed/`, and this plan moves
  to `completed/` with an outcome.

**State: done.** `librarytable.ts` checks the table of dependencies as well as the table of
libraries. Each library has one row, naming what the manifest's `REQUIRES` and `PACKAGES` list,
and each row comes after the rows of the libraries it links. The table names a package by its
project's name, which the gate's `PACKAGE_NAMES` gives, and a package the map lacks is reported.
The gate found six rows wrong: `image` lacked NanoSVG, `font` HarfBuzz, ICU and ThorVG,
`asset_media` `type` and cgltf, and `engine` `image`, and `ui` named `image`, which it does not
link. Build.md, Gates.md and Review.md state the rule.

Demos.md names `run<T>(argc, argv, identity)` and `Main.h`. UsingTheApi.md passed a string where
`run<T>` takes an `Identity`, and now passes one. The comments in `scene/item/Item.h` and
`tool/Select.h` say the scene's `Components` holds a mesh's component selection, not its parts.
The editor's include table gives `view/` `selection/` and `render/`, and `control/` `selection/`
and `command/`, which each includes.

imagetool returns its status from every path, and `readImage` returns null on a file it cannot
read. A14 has no case that fails first. imagetool has no suite, and `exit()` and a return from
`main` give the same status, so the two differ only in the destructors `exit()` skips.

The seven new cases in `scripts/tests/librarytable.test.ts` fail to load against the gate before
the step. The four records were accepted in steps 1 to 4, and their statuses stand.

---

## Outcome

Closed 2026-11-30. Every defect in [DesignReview.md](../../audits/completed/DesignReview.md) is
fixed with a case that failed first, or recorded in its step as one no case can produce. MR-D3
and MR-D4 are the two of those, MS12's unlocked read was found not to be a defect, and MK-D4 and
MK-D5 were confirmed. Each rule the review found copied by hand has one implementation. A failure
is a `type::Failure` returned in a value, a bug throws, and `failures.ts` reports the two older
shapes. The engine holds a game's pause, each app registers the loaders it reads, and the editor
and moya's RIB client build moya's scene through shared builders. The editor's controller, its
commands, its context and its scene are split by job, and the tree has one text stack.

- **What turned out differently.** ADR-0263 said an app registers its loaders in its
  constructor. The manager is built as the engine initializes, after the constructor, so step 23
  registers them in `start()` and the record says so. Step 12 was taken in parts, 12a onwards,
  each moving one area to the record. Step 25 found that the dependency table had drifted
  further than A5 said, in six rows, and that UsingTheApi.md's `main` did not compile.
- **What was left open.** MR-D3's rounding of shader inputs to six digits is an entry in
  [TODO.md](../../TODO.md).
