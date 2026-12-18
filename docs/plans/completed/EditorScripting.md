# Editor Scripting — Scenes a Script Can Finish

Drafted 2026-11-10 against `48cc20b8`. This plan takes up every section of
[the editor scripting roadmap](../../roadmap/completed/EditorScripting.md). When it closes, a script can build
a whole scene and render it, with or without a window. Each item turns in an order of its own.
Meshes that share geometry stay shared when saved. A command places an item by value, and
another sets a key's interpolation. A headless run opens a project, runs a script against it and
quits, with no window or device. A batch renders several frames at once.

The plan runs while [the moya rebuild](../../roadmap/MoyaRebuild.md) is in progress. Both change the
editor's rendering code, moya's command line and the scene document, and both commit to one
branch. [Working beside the moya rebuild](#working-beside-the-moya-rebuild) says where the two
meet and the rules that keep them apart.

The plan keeps the roadmap's order, with four changes:

* **Five decisions the roadmap leaves open are steps of their own**, each before the step that
  builds on it. They are the rotation orders, how shared geometry is stored and edited, and the
  space of a placement. The other two are the form of a headless run, and how a parallel batch
  shares the machine. [Decisions](#decisions).
* **Shared geometry reaches moya once.** The roadmap keeps meshes shared in the document. This
  plan also renders a shared mesh as one prototype with several instances, in the RIB export and
  in moya's new scene, so the scene a script builds is the scene moya holds.
  [Step 10](#step-10--shared-geometry-in-renders).
* **The roadmap's check of section 6 against moya's path tracer is done.** The old hiders ran on one
  thread, so several processes used a machine that one could not. moya's CPU device takes
  every thread by default, so several processes would each take every thread. A batch in parallel
  therefore needs moya.exe to take a number of threads.
  [What the survey found](#what-the-survey-found), [step 16](#step-16--a-thread-count-for-moyaexe).
* **Every scriptable command is tested without views.** The roadmap names the rule. This plan
  makes it a test over the command table, so a command added later is held to it.
  [Step 13](#step-13--commands-with-no-views).

## What the survey found

The tree was read at `48cc20b8`.

**Rotations:**

* **Every item turns about x, then y, then z.** `fromEuler()` and `eulerNear()` in
  `src/scene/Properties.cxx` fix the order, and the properties editor, keyed rotation and the
  importer all go through them ([Animation.md](../../editor/Animation.md#what-is-keyed)).
* **A rotation is keyed as three angles in degrees**, on the paths `rotation.x`, `.y` and `.z`.
  The item holds a quaternion, and a key takes the angles nearest the curves' values. The keys are
  therefore numbers in the one order, and a change of order has to say what becomes of them.
* **Every kind's payload is at version 1**, and the scene document's schema is at version 5
  (`store::Scene::SCHEMA_VERSION`). [Files.md](../../editor/Files.md#scene-documents) states the
  rules for a new version and its migration.
* **The RIB export and moya's new scene take each item's world matrix**, so neither reads the
  order.

**Shared geometry:**

* **Import already shares.** `scene::Importer::mesh()` builds each glTF mesh once, and every node
  that names it holds the same `BRep`.
* **The document does not.** `MeshCodec` writes each item's geometry in full, so a saved import
  reads back as copies.
* **The translator makes one prototype for each mesh item**, named after the item
  (`render::SceneTranslator`). The RIB export writes each mesh in full where it stands.
* **moya's RIB handler, `SceneClient`, reads `ObjectBegin` and `ObjectInstance`.**

**Commands and scripts:**

* **No command sets a placement by value.** The manipulators write one of translation, rotation
  and scale. `command::same()` in `src/command/Placement.h` compares two placements, and a
  gesture is undone by restoring the whole placement.
* **A script's parameter types** are `Boolean`, `Number`, `Integer`, `Vector`, `Text`, `Item`,
  `Items`, `Parts` and `Keys` ([Scripting.md](../../editor/Scripting.md#commands-a-script-can-run)).
  `Vector` holds three numbers. Camera and light creation take a translation and a rotation as
  vectors, in the one rotation order the editor uses now.
* **A key's interpolation** is `animation::Curve::Interpolation`: step, linear or Bezier. A key
  made in the editor is Bezier. No command sets it.

**Running without a window:**

* **The engine opens a window only for `Feature::Window`**, and `Engine::features()` asks for it
  by default. The editor does not override it.
* **`--script` runs at the end of `start()`**, in the window. A script that stops on a problem
  fails `start()`, so the editor does not open.
* **Each class of commands takes the parts of the editor it reads**, and reads them when it
  runs. `RenderCommands` takes the render view. A command that needs the active view and is not
  given what it would read from it refuses, as `app::viewpoint()` does.
* **`RenderView` holds the batch**, which the controller builds with the path of moya.exe.
  `render::Batch` itself depends on nothing in `control/`.
* **A batch from a scene with no camera is rendered from the view its parameters describe**,
  filled from the active view. With neither it is refused.

**Batches and moya's path tracer:**

* **A batch runs moya.exe on one frame at a time**, on a thread of its own, through
  `render::runProgram()`.
* **Nothing in `moya/libmoya` but the device starts a thread.**
* **moya's `CpuDevice` takes a thread count**, and 0 means as many as oneTBB gives.
  `moya.exe` makes its device with the default, and has no option for the count.
* **Each device gives one picture on every run**, whatever its thread count (ADR-0194).

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0217 | Which rotation orders an item takes, and what a change of order does to the item and its keys | [1](#step-1--the-record-rotation-order) |
| 0218 | How a document stores geometry several items share, and what an edit of shared geometry changes | [2](#step-2--the-record-shared-geometry) |
| 0219 | The space a placement command's values are in | [3](#step-3--the-record-the-space-of-a-placement) |
| 0220 | How the editor runs without a window: its program, how it names a project, and when it exits | [4](#step-4--the-record-a-headless-run) |
| 0221 | How a parallel batch shares the machine: processes, threads each, and where the count is kept | [5](#step-5--the-record-a-parallel-batch) |

Each record step researches how established tools make the choice, and the owner chooses among
the options before the record is drafted.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-rotation-order) | The record: rotation order | `docs/adr` | **0217** | accepted |
| [2](#step-2--the-record-shared-geometry) | The record: shared geometry | `docs/adr` | **0218** | accepted |
| [3](#step-3--the-record-the-space-of-a-placement) | The record: the space of a placement | `docs/adr` | **0219** | accepted |
| [4](#step-4--the-record-a-headless-run) | The record: a headless run | `docs/adr` | **0220** | accepted |
| [5](#step-5--the-record-a-parallel-batch) | The record: a parallel batch | `docs/adr` | **0221** | accepted |
| [6](#step-6--rotation-order-in-the-model) | Rotation order in the model | `src/scene`, `src/app` | 0217 | done |
| [7](#step-7--shared-geometry-in-the-model) | Shared geometry in the model | `src/scene`, `src/command` | 0218 | done |
| [8](#step-8--the-scene-document) | The scene document: orders and shared geometry | `src/store` | 0217, 0218 | done |
| [9](#step-9--changing-an-items-order) | Changing an item's order | `src/command`, `src/app`, `src/control` | 0217 | done |
| [10](#step-10--shared-geometry-in-renders) | Shared geometry in renders | `src/render` | 0218 | done |
| [11](#step-11--placing-an-item-by-value) | Placing an item by value | `src/script`, `src/command`, `src/app` | 0219 | done |
| [12](#step-12--a-keys-interpolation) | A key's interpolation | `src/command`, `src/app`, `src/control` | — | done |
| [13](#step-13--commands-with-no-views) | Commands with no views | `src/app` | — | done |
| [14](#step-14--the-batch-out-of-the-render-view) | The batch out of the render view | `src/app`, `src/control`, `src/Controller.*` | — | done |
| [15](#step-15--the-headless-run) | The headless run | `src/Controller.*`, `src/app` | 0220 | done |
| [16](#step-16--a-thread-count-for-moyaexe) | A thread count for moya.exe | `moya/moya.cxx` | 0221 | done |
| [17](#step-17--batches-in-parallel) | Batches in parallel | `src/render`, `src/control` | 0221 | done |
| [18](#step-18--a-script-that-finishes-a-scene) | A script that finishes a scene | `data/scripts/examples`, `tests`, `src/app` | — | done |
| [19](#step-19--the-documents) | The documents | `docs` | — | done |

Paths without a root are under `vertical3d/`.

## What blocks what

```
1 ADR ──> 6 Order in the model ──┐
2 ADR ──> 7 Shared in the model ─┴──> 8 Document ──┬──> 9 Changing the order
                                                    └──> 10 Shared in renders
3 ADR ──> 11 Placing by value (after 6)
12 Interpolation
13 No views ──> 14 Batch out of the view ──> 15 Headless (after 4, 9, 11, 12)
5 ADR ──> 16 moya --threads ──> 17 Parallel batch (after 14)

(8 to 17) ──> 18 Example script ──> 19 Documents
```

Steps 1 to 5 depend on nothing. Steps 6 and 7 each need their record, and step 8 saves what both
add, so the document changes once. Step 9 lets a user set what step 8 saves, and step 10 renders
what step 7 shares. Step 11 gives its rotation in step 6's order. Steps 12 and 13 depend on
nothing. Step 14 needs step 13, because a batch that no view owns runs where there are no views.
Step 15 needs its record and step 14, and comes after steps 9, 11 and 12 so a headless script can
do all a windowed one can. Step 16 needs its record, and step 17 needs step 16 and the batch that
step 14 moves. Step 18 runs everything before it, and step 19 checks that the documents read as
a whole.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean.
* **The suites.** The editor's suite passes. A step that touches `src/render/` or `moya/` runs
  the offline suite and moya's suites as well. Each step with code adds cases, and `failsfirst.ts`
  is run on the change to show that each new case fails without it.
* **Old documents.** A document of every earlier schema version reads, and its items keep their
  placements, keys and geometry.
* **No picture changes.** Every committed reference render in `moya/tests/data/` still compares
  within five standard errors, and every scene description the translator's tests commit stays
  as it is. The editor's render window shows the
  same picture of every scene.
* **A script and a menu agree.** Each new command is run from a script and from the command
  table, and both give the same scene and the same history.

---

## Working beside the moya rebuild

The rebuild's sections up to output for compositing are closed, the last by
[MoyaCompositing](MoyaCompositing.md), which changed nothing the editor sends moya.
[MoyaMaterials](MoyaMaterials.md) left the editor's surfaces on RI's `matte`. The
retirement of the old hiders (section 7) was [MoyaRetirement](MoyaRetirement.md), which
says where it met this plan. Interactive rendering (section 9) reaches the editor too, and
[MoyaInteractive](MoyaInteractive.md) was its plan, which says where it met this one.
Giving the editor materials is work for a plan of its own.

**Where the two meet:**

| Shared ground | The rebuild changes it in | This plan changes it in |
|---|---|---|
| `src/render/SceneTranslator.*`, `RIBExportVisitor.*`, `tests/render/` | Section 7, and the plan that gives the editor materials | Step 10 |
| `src/render/Batch.*`, `Process.*` | Section 7, which renders a batch through the path tracer | Steps 14 and 17 |
| `src/control/RenderView.*`, `src/render/MoyaDelegate.*` | Sections 7 and 9 | Step 14 |
| `moya/moya.cxx`, `docs/manual/moya/CommandLine.md` | Nothing open. MoyaRetirement's step 9 made the path tracer moya.exe's default and removed `--paths`, `--grid` and `--bucket` | Step 16 |
| The scene document's schema and kind versions | The plan that gives the editor materials, if it brings them into the document | Step 8 |
| `src/scene/RenderSettings.h` and its codec | Nothing open. MoyaRetirement's step 11 removed the hider list, and MoyaInteractive keeps the render view's channel out of the settings | Nothing |
| `docs/editor/Rendering.md` | Sections 7 and 9 | Steps 14, 17 and 19 |
| ADR numbers | MoyaRetirement, 0236 to 0240. MoyaInteractive, 0253 to 0256 | 0217 to 0221 |

**The rules:**

* **This plan changes nothing in `moya/libmoya` or `api/rib`.** Its one change to
  moya is step 16's option in `moya/moya.cxx`, which only passes a count to `CpuDevice`.
* **Step 10 is the only step that changes what the editor sends moya.** It groups shared meshes
  into one prototype or object. A scene with no shared mesh gives the same RIB and the same
  translator description as before, and no picture changes.
* **Nothing this plan adds is kept in the render settings.** A batch's process count and the
  interpolation of new keys belong to the machine and the user, as record 0221 and step 12
  settle. Sections 6 and 7 then change the render settings without this plan in the way.
* **The batch keeps its jobs' form.** A job stays a RIB file and the picture moya.exe writes
  from it. Section 7 changes which core renders the job and what file it writes, and step 17's
  processes and threads hold for either core.
* **This plan takes schema version 6 and version 2 of every kind.** A rebuild plan that brings
  materials into the document starts from them.
* **This plan takes ADR-0217 to ADR-0221.** The rebuild's next plan numbers from 0230. A record
  this plan does not need is listed as a number with no record, as the ADR index requires.
* **Each commit names its paths.** The rebuild's work is often staged while it is in progress,
  so a commit of this plan's work is made with `git commit -- <paths>` and takes nothing else.
* **Step 16's option sits beside the checkpoint options in the same two files.** `moya.cxx`
  refuses those options with `--scene` or `--hits` in `conflict()`, and keeps its option table
  in `optionsOf()`, where step 16 adds its own.

---

### Step 1 — The record: rotation order

**Done.** [ADR-0217](../../adr/editor/0217-editor-a-change-of-rotation-order-keeps-the-angles-or-the-pose.md)
gives each item one of the six orders. One command changes it, keeping the angles by default or
the pose when asked, which re-keys every rotation key.

The record answers two questions.

* **Which orders an item takes.** The six orders of three axes are what Maya, USD and Blender's
  Euler modes offer. Blender also offers a quaternion mode and an axis and angle. The record
  says whether the editor offers more than the six, and what the keyed paths are when it does.
* **What a change of order does.** It can keep the item where it is and re-key its rotation in
  the new order, or keep the keys and move the item. Blender converts the current pose and
  leaves the keys. Maya's reorient keeps the orientation. The record says which the editor does,
  and whether a script can ask for the other.

### Step 2 — The record: shared geometry

**Done.** [ADR-0218](../../adr/editor/0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md)
makes geometry a record mesh items refer to by id. An edit changes every item that shares it, a
command gives an item a copy of its own, and a geometry no item refers to is not saved.

* **How the document stores it.** The roadmap names geometry as a record of its own, which mesh
  items refer to by id, as Blender's objects refer to mesh data. Its rivals are a mesh item that
  refers to another mesh item, as Maya's instances share a shape, and copies found equal and
  merged on save. The record says which, and whether a geometry no item refers to is kept.
* **What an edit changes.** A modelling operation on one item of a shared mesh changes the
  geometry every sharing item shows, as Blender's linked duplicates do, or first gives that item
  a copy of its own. The record says which, and whether a command can make an item's geometry
  its own.

### Step 3 — The record: the space of a placement

**Done.** [ADR-0219](../../adr/editor/0219-editor-a-placement-is-set-in-the-parents-space-or-the-scenes.md)
takes values in the parent's space by default, or the scene's when asked. A rotation or scale in
the scene's space under a parent that scales unevenly is refused.

The placement command of step 11 sets translation, rotation and scale to values. The record says
whether the values are in the item's parent's space, in the scene's space, or either by an
argument. Blender's `location` is in the parent's space and its `matrix_world` in the scene's.
Maya's `xform` takes `-objectSpace` and `-worldSpace`. The record also says what a value in the
scene's space does to an item under a scaled or sheared parent, which a placement cannot always
hold.

### Step 4 — The record: a headless run

**Done.** [ADR-0220](../../adr/editor/0220-editor-a-headless-run-is-a-console-program-of-its-own.md)
makes a headless run a console program of its own over the editor's library. It takes a script
and an optional project, waits for any batch the script started, and fails when the script or a
frame does.

* **The program.** A headless run can be `vertical3d.exe` with a flag, as Blender's `-b` is, or a
  program of its own, as Houdini's `hython` is. The record weighs what each links, and what a
  farm installs.
* **The project.** A headless run can name its project on the command line, or leave the script
  to call `project.load`. The record says which, and whether a run may start with no project.
* **The end.** It says when the run exits: at the end of the script, or when the batch the
  script started has finished as well. It says what a run's exit status is when a frame fails.

### Step 5 — The record: a parallel batch

**Done.** [ADR-0221](../../adr/editor/0221-editor-a-batch-runs-frames-at-once-each-on-a-share-of-threads.md)
runs a number of frames at once, each moya.exe on an equal share of the threads. The number is a
user setting a headless run can give, and a GPU takes one process.

* **Processes and threads.** A batch can run several moya.exe processes and give each a share of
  the machine's threads, or run one at a time on every thread. Under the old hiders only the first
  used the machine. Under moya's path tracer both can, and the first also overlaps reading one scene
  with rendering another. Houdini's PDG and Deadline both size a local job by slots and threads.
  The record says how the editor sizes it, and what it does on a GPU, which one process holds.
* **Where the count is kept.** A count belongs to a machine more than to a scene. The record says
  whether it is a user setting or part of the document, and whether a headless run can set it
  from the command line.

### Step 6 — Rotation order in the model

* **Every item holds an order**, from the set record 0217 settles. A new item and every item read
  today take the order the editor uses now, so nothing moves.
* **`fromEuler()` and `eulerNear()` take an order.** The properties editor, keyed rotation,
  auto key and the importer pass each item's own.
* **`eulerNear()` locks per order.** A rotation that locks an order takes the angle that order
  leaves free as 0, as z is taken now.

**Tests:** for each order, angles turned into a quaternion and back give the same angles away
from the lock. A quaternion read at the lock of each order gives a pose that turns into the same
quaternion. An item in each order keyed and evaluated holds its rotation.

**Done, on 2026-12-06.**

* **`Item::Order` is the six orders**, `XYZ` to `ZYX`, named from the axis turned first. An item
  holds one, `XYZ` unless set, so a new item, an imported one and one read from a document turn
  as before. Setting it moves the revision and does not turn the item. Nothing sets it yet but the
  tests: step 8 saves it and step 9 changes it.
* **The order travels in the pose.** `Pose::order` is the item's, and `values()` and `posed()`
  read and set the angles in it. Set Key, auto key, the properties editor, the pending check and
  an evaluation all go through poses, so `src/command` needed no change. The importer passes the
  order of the item it keys. Camera and light creation read their rotation argument in `XYZ`, the
  order the item they make takes, until step 11 places by value.
* **`fromEuler()` and `eulerNear()` take the order and are required to.** The general reading
  takes the sine of the middle angle from the last axis's row of the first axis's column. It
  flips the signs for an order that is not a cyclic turn of x, y and z. At a lock the last
  angle is taken as 0. In `XYZ` every product, sum and sign is the one the code made before, so
  every rotation reads and composes to the same bits, and no translator description or picture
  can move.
* **Six cases in the editor's suite.** Each order turns about its letters' axes in their order.
  Each round-trips five sets of angles away from the lock, and reads its lock with the last angle
  0. A pose reads and sets its angles in its item's order. A new item is `XYZ`. An item keyed in
  each order holds both keys and turns between them through its own angles.
* **failsfirst.ts** reports all six as failing to build on the base, since the signatures are
  new. Mutations in the debug tree showed what each holds. Reading every order as `XYZ` fails the
  axes and lock cases. A pose that drops the order fails the pose and keyed cases. A setter that
  keeps the revision fails the item case. A sign that never flips for the odd orders fails the
  round trip, the lock, the pose and the keyed cases.
* **Verified:** the editor and its suite build at `/W4 /WX`, the verify preset is clean over every
  file the step touched, cpplint is clean, and the editor's suite passes.

### Step 7 — Shared geometry in the model

* **Two mesh items share one `BRep`** as record 0218 says the scene holds it. Import keeps its
  sharing as it does now.
* **A modelling operation on a shared mesh** does what record 0218 settles, and undoes in one step.
* **The outliner and the properties editor show that a mesh is shared**, and with how many items.

**Tests:** an import of a glTF mesh on two nodes gives two items with one geometry. An edit of one
changes what the record says it changes, and an undo restores both.

**Done, on 2026-12-07.**

* **The scene holds geometry as a record items refer to.** A mesh item holds its `BRep` through
  a `boost::shared_ptr`, which import already shared. `Scene::sharing()` lists the mesh items
  that show a geometry, in the scene's order, and an edit of it changes each of them. A modelling
  operation and a move of components already acted on the geometry once, and one undo puts it
  back for every item, so neither needed a change.
* **Make Unique is the record's command that gives an item a copy of its own.** No other step
  named it, so it is here. `edit::make_unique` takes `items`, the selection by default, and is on
  the Edit menu. Each item given that shares its geometry takes a copy. When every item that shows
  a geometry is given, the first keeps it. It is one change, `command::Unique`, and undo gives
  each item its shared geometry again. An item that shares nothing is refused.
  `data/scripts/editor.d.ts` declares it.
* **`Mesh::geometry()` has a setter.** An item keeps the change counts of the geometry it lets
  go, so its revision moves up even when the new geometry has changed fewer times. The scene's
  revision and a save's check of what to write follow from that.
* **The outliner and the properties editor show sharing.** A shared mesh's row reads
  `Cube (shared by 3)`, counting itself, and the filter still reads only the name. The Mesh tab
  says `Shared by 3 items`, with a Make Unique button for the item it shows.
* **The rest is for steps 8 and 10.** The document still writes each mesh's geometry in full.
  The translator and the RIB export still make one prototype for each mesh item. A copy made by
  Make Unique therefore saves and renders as any mesh does.
* **Seven cases in the editor's suite.** The scene lists the items that share a geometry, and an
  item's revision moves when it takes other geometry. A glTF file of one mesh on two nodes imports
  as two items with one geometry, a split through one changes both, and one undo puts both
  back. Make Unique copies, leaves the shared geometry alone under an edit of the copy, undoes,
  keeps the first when all are given, and refuses what shares nothing. The command table runs it
  from a key and from a script. The outliner's row and the properties editor's tab show the
  count, and the tab's button makes the item unique as one change.

### Step 8 — The scene document

* **Schema version 6** stores what record 0218 settles, and **version 2 of every kind** stores the
  item's order. A mesh at version 2 refers to its geometry as the record settles.
* **Migration.** A version 5 document reads as it does now. Each item takes the order the editor
  uses now, and each mesh its own geometry. The first write migrates it in the same transaction.
* **A newer document is refused**, as [Files.md](../../editor/Files.md#scene-documents) says.

**Tests:** a document of each schema version from 1 to 5 reads, and writes as version 6. An item
of each order saves and reads back in its order. An import with a shared mesh saves and reads
back shared. A version 2 payload with a field it does not define is refused.

**Done, on 2026-12-07.**

* **Schema version 6 adds two tables.** `geometry` holds a row for each `BRep` the scene's mesh
  items show, with the version of its blobs, `Scene::GEOMETRY_VERSION`, which is 1.
  `geometry_buffers` holds its three blobs, in the form a mesh's row held them, and goes when its
  geometry does. A geometry no mesh item shows is not written, and a read refuses one.
* **Every kind is at version 2, and its payload holds `order`**, the order's name from `XYZ` to
  `ZYX`. The store writes and reads it around each codec, so a codec never sees it.
  `scene::item::name(Order)` and `orderNamed()` give the names, which step 9's command can take
  as text. A mesh's payload is `geometry`, the id of its record, and it writes no blobs.
* **The codecs read every version of their kind.** `Codec::read()` takes the row's version and the
  document's `Records`, the geometry by id, and `Codec::payload()` takes the records the write
  will hold. A mesh at version 1 reads its blobs into geometry of its own, as before.
  `MeshCodec::encode()` and `decode()` write and read a geometry's blobs.
* **A save writes only the geometry that changed.** The store remembers each geometry's `BRep` and
  its `changes()`. A write keeps the id of a geometry the document holds, writes one that is new
  or whose count has moved, and deletes one no item shows. `Written::geometries` counts them.
* **Migration.** A version 5 document, or an older one, reads as it did. The first write creates
  the two tables and writes every row at version 1 of its kind again, whether its item changed or
  not, in the same transaction, so no row stays at version 1. A newer schema, kind or geometry
  version is refused.
* **Cases.** In the store's suite, a document of each schema version from 1 to 5 is made from one
  this build wrote. Each reads with its placements, keys and geometry, writes as version 6 with
  every row rewritten, and reads back the same. An item of each order saves its order by name and
  reads back in it, and a change of order alone writes its row. Two items that share a geometry
  save one record and read back sharing it. An edit writes the record once, a copy of its own is
  a new record, and one no item shows is deleted. The damaged documents now include these:
  * an item with no order, or an order that is not one of the six
  * a mesh with a field its version does not define, a geometry the document does not hold, or
    blobs of its own
  * a geometry with a short or missing blob, one from a later build, and one no mesh names
  * tables at version 7

  The codec cases hold a mesh's reference and its refusals. In the document's suite, a glTF mesh
  on two nodes saves, opens in another document still shared, and an edit through one item
  changes both.
* **failsfirst.ts** compares committed revisions only, so it was not run before the step was
  committed. Every new case in the store's suite uses `Written::geometries` or `Records`, so it
  fails to build on the base. The document case fails there because the base writes each mesh's
  geometry apart. Mutations in the debug tree showed what each holds. A mesh that reads a copy of
  its record, and an order that is not set on read, fail the shared, order, codec and document
  cases. A read that keeps a row at version 1 as written fails the migration case.
* **Verified:** the editor and its suite build at `/W4 /WX`, the verify preset is clean over every
  file the step touched, cpplint and the review gates are clean, and the editor's suite passes.

### Step 9 — Changing an item's order

* **A command sets the order of items**, as record 0217 says a change acts. It is one change in the
  history, and is scriptable with `items` and the order as text.
* **The properties editor shows the order** as a list beside the rotation, and choosing from it
  runs the command.

**Tests:** a change of order on an item with keys and one without, undone and redone. An order
the editor does not take is refused, and nothing changes.

**Done, on 2026-12-07.**

* **`edit::rotation_order` is the command.** It takes `items`, the selection by default,
  `order`, the order's name from `XYZ` to `ZYX` through `orderNamed()`, and `keep_pose`, false
  by default. It is one change, `command::Reorder`, named `rotation order`, and
  `Document::reorder()` makes it. A name that is not one of the six, no order, no item, and items
  all in the order already are each refused, and nothing changes. An item in the order already
  is left alone. `data/scripts/editor.d.ts` declares it. No menu item runs it, since a menu item
  gives no order.
* **It acts as record 0217 says.** Keeping the angles leaves the keys, and gives the item's own
  rotation its angles read closest to zero in the new order. Keeping the pose leaves the
  rotation, and keys every frame any rotation curve has a key on, on all three angles, with the
  same rotation in the new order. Each frame's angles are read closest to the last frame's. An
  angle with no curve takes one, and a key keeps its interpolation and slopes.
* **`Scene::order()` sets an item's order and rotation**, and reads the angles it settled at the
  last frame again in the new order. A keyed rotation with no edit pending therefore still shows
  its curves, where comparing angles read in two orders would have made it pending.
* **`Item::ORDERS` lists the six orders**, which the command's refusal and the properties
  editor's list read.
* **The properties editor's Order list** sits under the rotation's row. A choice runs the
  command on the item shown, keeping the angles, as one change.
* **Seven cases in the editor's suite.** Four are in `reorder_test`, each undone and redone. An
  item with no keys keeps its angles or its pose, and an item in the order is left alone. An
  item with keys keeps its keys and shows its curves, or keeps its pose. The
  command table refuses an order it does not take, no order, the order the item has and no item,
  each changing nothing, and runs one as one change. A script and the command table give the
  same order, rotation, curves and history. The properties editor's list gives the order as one
  change.
* **failsfirst.ts** compares committed revisions only, so it was not run before the step was
  committed. Every new case runs a command, a method or a list the base lacks, so each fails or
  fails to build there. Mutations in the debug tree showed what the command's cases hold.
  `Scene::order()` without the settled angles read again fails the case that keeps the keys. A
  command that keeps the pose without keying again fails the case that keeps the pose.
* **Verified:** the editor and its suite build at `/W4 /WX`, the verify preset is clean over every
  file the step touched, cpplint and the review gates are clean, and the editor's suite passes.

### Step 10 — Shared geometry in renders

* **The translator makes one prototype for each geometry**, and one instance for each item that
  shows it. A prototype is named after the first item that shows it, by the scene's order.
* **The RIB export writes a shared geometry once**, as an `ObjectBegin` block, and places it with
  `ObjectInstance` for each item.
* **A geometry one item shows** is translated and written as it is now.

**Tests:** a scene with a shared mesh gives one prototype with two instances, and a RIB file with
one object placed twice. moya's picture of it is the same as the picture of the two copies.
Every committed translator description stays as it is.

**Done, on 2026-12-08.**

* **Shared means shared among what a render shows.** `RIBExportVisitor::shared()` gives the
  geometry two or more mesh items show, counting only the items renders show. A geometry one
  rendered item shows is translated and written as before, whether the others are hidden from
  renders or nothing else shares it.
* **The RIB export writes a shared geometry once.** `shoot()` gives the export the shared geometry
  through `share()` before the walk. The block of the first item the walk meets that shows one
  holds `ObjectBegin`, its `PointsPolygons` and `ObjectEnd`, then `ObjectInstance`. Each later
  item's block holds `ObjectInstance` alone. Objects are numbered from `1`. An export made
  without `share()` writes every mesh in full, as the export's own suite does.
* **The translator makes what moya's RIB client makes of that object.** The client makes an
  object a `group`, which holds the mesh and an instance of it with no material. It places the
  group with an instance for each `ObjectInstance`. The translator makes the same objects under
  the same names, so the two still describe alike. The group, its mesh and the mesh's instance
  take the first item's name, and that item's own instance is its name and `2`. A geometry that
  becomes an item's own, or shared again, keeps the scene in step: the group goes or comes, and
  the items' instances change what they place.
* **The order is the walk's.** The step's "scene's order" is taken as the order the walk meets
  items, depth first, since the RIB export defines an object in the block where it first meets
  it. Among items with no parent it is the insertion order `Scene::sharing()` gives.
* **Four cases.** In the translator's suite, a shared cube is one group named after the first
  item, placed by two instances and holding one mesh, and it describes as the export does. With
  one of its items hidden from renders it describes as a cube of its own. A second case moves an
  item that places the group, which sets its transformation alone. It then gives the item
  geometry of its own and shares it again, and each matches a scene translated afresh. In the
  export's suite, the RIB is one object of the cube's twelve triangles placed twice, and a plain
  mesh once an item is hidden. In the delegate's suite, the editor's picture of a shared cube is
  byte for byte the picture of two copies and moya.exe's render of the export.
* **failsfirst.ts** compares committed revisions only, so the same check was made by hand: the
  render sources at their base version, the new tests kept, built and run. The translator's two
  cases and the export's case fail there. The delegate's picture case passes, as its comment
  says, since it checks that sending the geometry once changes no byte of the picture.
* **Verified:** the editor and its suite build at `/W4 /WX`, and the verify preset is clean over
  every file the step touched. cpplint and the review gates are clean over them, and the
  editor's suite and its device suite pass. Every existing translator case passes unchanged, and
  each compares the translator's description with the export's.

### Step 11 — Placing an item by value

* **A parameter type of three numbers** is `script::Type::Vector`, which a script writes as an
  array of three finite numbers and `editor.d.ts` declares as a tuple. It is there already.
  `transform::place` takes it in each item's own order, so a rotation vector of camera and light
  creation follows the order once items have one.
* **`transform::place`** takes `items`, `translation`, `rotation` and `scale`, each optional, and
  the space record 0219 settles. It sets what it is given as one change through the history.
  A rotation is given as angles in degrees, in each item's own order.
* **An item that cannot take a value is refused**, and nothing is set on any item.
* **With auto key on**, the command keys what it set through `command::Keyed::record()`, as the
  properties editor does.

**Tests:** each value and space, from a script and from the command table. A rotation in each
order sets the angles the properties editor then shows. Auto key keys what was set and nothing
else. A value of two numbers is refused.

**Done, on 2026-12-08.**

* **`transform::place` is the command.** It takes `items`, the selection by default, and
  `translation`, `rotation` and `scale`, each a `Vector` and none filled. It also takes `space`,
  `"parent"` by default or `"scene"`. The rotation is turned in each item's own order. It is in
  `EditCommands`, beside the other commands that change the document, and
  `data/scripts/editor.d.ts` declares it. No menu item runs it, since a menu item gives no values.
  `script::Type::Vector` already refused a list of two numbers, so `src/script` needed no change.
* **`command::place()` sets the placements.** Each item starts from the placement the current
  frame shows and takes the values given, as the properties editor does. The change is a
  `command::Transform` named `place`, passed through `Keyed::record()` with the shown placement
  as its start, so auto key keys only the paths whose values moved. `Document::place()` pushes
  it. No item, and no value, are refused. Values every item already holds change nothing and say
  so, which is not a refusal, so a script that places an item where it stands does not stop.
* **The scene's space is record 0219's.** The parent's world matrix comes from the current frame's
  evaluation. A translation is taken through its inverse. A rotation is turned back by the
  parent's orientation, and a scale divided by its amount, when the parent's scale is even: the
  same positive amount on every axis, with no shear. Otherwise a rotation or a scale is refused,
  and a parent of no size on an axis refuses every value. A refusal sets nothing on any item.
  Items are placed in order of depth. An item under one placed before it is placed under where
  that one was put, so a parent and its child given together both end where the values say.
* **Camera and light creation are unchanged.** They read their rotation in `XYZ`, the order the
  item they make takes, so their angles are already in that item's own order.
* **Eight cases.** In `place_test`, each value in the parent's space with undo and redo. A rotation
  in each order sets those angles, and `values()` at the current frame, which the properties
  editor shows, reads them back. Each value in the scene's space under a moved, turned and scaled
  parent ends where it was given. A parent and its child given child first both end at the values.
  An uneven parent refuses a rotation and a scale, leaving both items given as they were, and
  takes a translation. A parent of no size refuses a translation. Auto key keys only what was
  set, nothing when it is off, and values already held make no change. The command table's case
  holds the refusals, among them a vector of two numbers, and the journal's line, the history and
  undo. The script's case gives the same placement, curves and history as the table's.
* **failsfirst.ts** compares committed revisions only, so it was not run before the step was
  committed. Every `place_test` case includes `command/Place.h`, which the base lacks, so it fails
  to build there. The command table's and the script's cases run a command the base does not
  have, so each is refused. Mutations in the debug tree showed what the cases hold. Placing items
  in the order given fails the parent and child case. Leaving out `Keyed::record()` fails the auto
  key and script cases. Taking every scale as even fails the refusal case. Reading every rotation
  in `XYZ` fails the order case, and a scale in the scene's space taken as the item's own fails
  the scene's space case.
* **Verified:** the editor and its suites build at `/W4 /WX` and pass. The verify preset is clean
  over every file the step touched, and cpplint, the review gates, the type check, oxlint and
  oxfmt are clean over them.

### Step 12 — A key's interpolation

* **`timeline::interpolation`** sets step, linear or Bezier on the graph editor's chosen keys,
  or on keys named by `items`, a path and a `frame`. It is one change in the history.
* **New keys take an interpolation of their own**, from a user setting that `timeline::set` and
  auto key both read. The setting is the user's, as Blender's preference is, so the document does
  not change. It starts at Bezier, so a key made today is made the same.
* **The graph editor's key menu** runs the command on its chosen keys.

**Tests:** each interpolation on a chosen key and on a named one, undone and redone. A key made
under each setting takes it. A frame with no key is refused.

**Done, on 2026-12-08.**

* **`timeline::interpolation` is the command.** It takes `interpolation`, one of `step`,
  `linear` and `bezier`, with nothing to fill, and the keys by `items`, `path` and `frame`. Items
  left out are the selection and a frame left out the current frame. A frame is a number, so an
  imported key between whole frames can be named. A path left out means every curve the item
  keys on the frame, and is not filled. With none of the three given, the graph editor's chosen
  key is meant and fills all three. `Document::interpolate()` makes one change, a
  `command::Keys` named `interpolation`, through `Keys::interpolate()`. No interpolation, a name
  that is not one, an empty path, no chosen key and a key the scene does not hold are each
  refused, and nothing changes. Keys that have the interpolation already change nothing without
  a refusal. `data/scripts/editor.d.ts` declares it.
* **The graph editor's chosen key is shared.** `GraphEditor::CurveKey` became `scene::CurveKey`,
  and the chosen key is a `selection::ChosenCurveKey` the controller makes, which every graph
  editor and the command share, as the timeline's chosen keys are.
* **The key menu is the graph editor's Interpolation list**, beside Frame All while a key is
  chosen. A choice runs `Document::interpolate()` on the chosen key, as the properties editor's
  Order list runs its command.
* **New keys take `Scene::keying()`.** `command::Key` gives a key it adds the scene's
  interpolation of new keys, and a key already on the frame keeps its own. Set Key and every
  caller of `Keyed::record()` read it there, so none of them is given it. The scene carries it
  for the user: a saved document does not hold it, `clear()` keeps it and it does not move the
  revision.
* **The user's setting is in the engine's settings document**, beside the workspaces, under
  `interpolation`. The plan names no command that sets it, so `timeline::new_key_interpolation`
  does, from `interpolation`. It is not a change in the history. `EditCommands::restore()` reads
  it at startup. No menu item or widget sets it yet, since a menu item gives no value.
* **Eight cases.** In the command suites, `keys_interpolate_test` gives each interpolation to a
  key on one path, undone and redone in turn. It gives every curve's key on a frame one with no
  path, and counts no key the scene does not hold. `keys_interpolation_names_test` reads each name
  back. `key_takes_the_new_key_interpolation_test` makes a key under each setting, keeps a key set
  again, and keeps the setting through `clear()`. `keyed_takes_the_new_key_interpolation_test` is
  auto key's. In `graph_editor_test`, the list gives the chosen key each interpolation as one
  change each, undone and redone. In `command_table_test`, each interpolation on the chosen key
  and on a named one is one change, undone and redone, with the lines that set them again. Each
  refusal, a frame with no key among them, changes nothing. Another case sets each new key
  interpolation and checks Set Key, auto key, the history, the saved setting and its restore. In
  `scripting_test`, a script and the table give the same curves and history.
* **failsfirst.ts** compares committed revisions only, so it was not run before the step was
  committed. Every new case runs a command, a method or a type the base lacks, so each fails or
  fails to build there. Mutations in the debug tree showed what the cases hold. A new key made
  Bezier whatever the setting fails the four cases of new keys. `Keys::interpolate()` ignoring a
  key's path fails `keys_interpolate_test` and the command table's case. The graph editor's list
  not running the change fails its case, `restore()` reading nothing fails the new key case, and
  the chosen key not filling its path fails the command table's line.
* **Verified:** the editor and its suites build at `/W4 /WX` and pass. Every file the step
  touched is clean at clang-tidy and `/analyze` with the verify preset's commands, and cpplint,
  the review gates and the type check are clean over them.

### Step 13 — Commands with no views

* **Each command a script can run works with no views**, or refuses with a notice.
  `app::Places` holds the views as optional, and a command that needs one refuses when there is
  none.
* **A test runs every command in the table** against a context with a document and no views. Each
  must act or refuse, and none may fail. A command added later is in the test without a change to
  it.

**Tests:** the test over the table, and the commands that need a view each refusing.

**Done, on 2026-12-09.**

* **`app::Places` holds its parts as optional.** With no window the editor's own layout, views
  and pointer are null. `placeOf()` returns `std::optional<Placed>`, nothing without a layout,
  and `editorOf()` finds nothing. `show()` returns false and shows nothing, and `activeView()`
  gives nothing. The area and view commands and the command search act on nothing then. None of
  them is a command a script can run.
* **The commands that need a view refuse.** Render View refuses with no active view, as before,
  and with no render view. The render settings refuse with no areas. A batch refuses with no
  render view, since the render view runs it until step 14 moves it out. A camera or a light
  refuses with no active view for a parameter left out, as before. Render Stop with no render view
  has nothing to stop, and acts. Every other command a script can run acts on the document, the
  tools or the playback, and needed no change.
* **`app::CommandSet` holds every class of commands.** It takes one `Parts` of everything the
  classes read, and registers them all. The controller registers through it, and reaches the
  edit commands, the workspaces and the project's files through it. The test makes one with no
  window, so a command added to any class is in the test without a change to it. The tools,
  the playback and the camera profiles are made in the test, since none is a view.
* **Four cases.** In `command_set_test`, the set's commands are those a never-started controller
  declares, so a command a script can run registered outside the set fails it. Every command a
  script can run is run with nothing given, a document holding a cube and no window: each acts,
  or refuses with the refusal as the journal's last notice, and none throws. Render View, the
  render settings, a batch, both cameras and the three lights each refuse with their reason and
  make nothing, and Render Stop acts. In `places_test`, places with no window find no area and no
  editor, show nothing and have no active view.
* **failsfirst.ts** compares committed revisions only, so it was not run before the step was
  committed. Every new case fails to build on the base: the set's three use `CommandSet`, and
  the places case reads `placeOf()` as optional. Mutations in the debug tree showed what the
  cases hold. `show()` without its check of the layout crashes the render settings in the case
  over every command and in the case of commands that need a view. Render Stop without its check
  of the render view crashes both as well.
* **Verified:** the editor and its suite build at `/W4 /WX`, and the suite passes. Every file the
  step touched is clean at clang-tidy and `/analyze` with the verify preset's commands, and
  cpplint and the review gates are clean over them.

### Step 14 — The batch out of the render view

* **The batch is held where every command can reach it**, beside the document in the
  controller, and the render view reads its status from there. `RenderCommands` takes the batch
  rather than the render view.
* **A batch with no scene camera and no view is refused**, since it has nothing to render from.
* **The caption and the render view** show a batch as they do now.

**Tests:** `render::batch` with no views and a scene camera writes its files. With no camera and no
view it refuses.

**Done, on 2026-12-09.**

* **The controller holds the batch beside the document.** `buildDocument()` makes it with the
  document, so it is there with no window, and `release()` waits for its thread after the render
  view's. The caption reads its status from there.
* **`RenderCommands` takes the batch.** Its parts hold the batch beside the render view, and
  `app::CommandSet` passes it on. A batch starts it and gives the notice the render view gave.
  Render Stop stops the render view's render when there is one, and the batch always. A batch no
  longer needs the render view. It renders from each scene camera, and in a scene with none from
  the view its parameters describe. With no camera and no view, `viewpoint()` refuses it: "a
  batch with no scene camera is seen at a view, and there is no active view". A script that
  gives every parameter describes a view, and batches from it.
* **The render view no longer holds the batch.** It owns its renderer alone. Its Stop button
  runs Render Stop, as before, which stops the batch too, and the caption shows a batch as before.
  The render view never drew the batch's status, so nothing in it reads the batch.
* **Three cases, and one changed.** In `command_set_test`, with no window: a scene with a camera
  batches two frames, and both RIB files and both pictures are written and counted. Render Stop
  ends a batch of fifty large frames before it is done. A scene with no camera refuses, with its
  notice, writes no `renders/` directory and starts nothing. The case of commands that need a view
  takes the batch's new refusal. `RenderViewTest` makes its view without a batch.
* **failsfirst.ts** compares committed revisions only, so it was not run before the step was
  committed. Every new case fails to build on the base, where the set's parts have no batch.
  Mutations in the debug tree showed what the cases hold. A batch refused with no render view, as
  on the base, fails the case of a scene with a camera and the case of a stop. Render Stop that
  does not stop the batch fails the case of a stop. A batch that renders from a view whatever the
  scene holds fails the case of a scene with no camera.
* **Verified:** the editor and its suite build at `/W4 /WX`, and the suite passes. Every file the
  step touched is clean at clang-tidy and `/analyze` with the verify preset's commands, and
  cpplint and the review gates are clean over them.

### Step 15 — The headless run

* **The editor chooses its features from its command line.** A headless run, in the form record
  0220 settles, asks for no window, and the editor builds no views, areas, ui or renderer.
* **The run opens its project, runs its script and exits** as the record settles. A script that
  stops on a problem exits with a failure. A run that started a batch waits for it as the record
  settles.
* **The log goes where it goes now**, and the journal's lines are printed to the standard output,
  so a farm can read what ran.

**Tests:** a headless run in ctest that creates and places items, keys them, saves, and exits 0.
A script that throws exits non-zero. The run opens no window.

**Done, on 2026-12-09.**

* **`vertical3d-headless` is a console program of its own.** It is built beside the editor from
  `src/headless.cxx`, and runs `Controller` with `Controller::Run::Headless` through `run<T>`'s
  forwarded arguments. It shares the editor's identity, so it writes the same log and reads the
  same settings. It reads the editor's config from its own data directory, which the build copies
  and installs. It depends on the editor's target, which puts moya.exe, its libraries and
  OpenUSD's plugins in the same directory. The engine needed no change.
* **The editor chooses its features from how it runs.** `Controller::features()` asks for the
  config alone when headless, so there is no window and no input. `start()` then builds the
  document, the playback, the batch, the camera profiles and the tools. It builds no workspaces,
  views, pointer, renderer, ui, render view, file chooser or prompt.
* **`editor::HeadlessRun` is the run**, in `src/HeadlessRun.*` beside the controller that holds
  it. `--project <directory>` opens the project a directory holds, or makes the directory a new
  project that a save writes. `--script` is required. The script runs
  as a startup script does. The run then waits for the batch through the new `Batch::wait()`, and
  fails when any frame failed. `start()` quits on success, so the loop runs no frame, and returns
  the failure otherwise, which `run<T>` turns into a failed exit status. A failed run stops its
  batch in `release()`. No recovery is offered.
* **The journal is printed on the standard output** after each command and at the end of the
  run, through `script::printed()`. `editor::HeadlessRun` takes the stream it prints to. A command
  prints as its line. Anything else prints as a `//` comment, a refusal after `refused: ` and the
  problem the run stopped on after `failed: `. What a run prints is therefore a script that runs
  its commands again. The log goes where it went.
* **Two moves kept `Controller.cxx` under the size gate.** The mapping from a camera move to a
  graph's navigation is `control::GraphEditor::navigated()`. The reporter takes the journal at
  the top of `start()`. `Scripting::SCRIPT` is public, so the run can ask for it by name.
* **Eight cases.** In `HeadlessTest`, through the built program: a script that creates, places,
  keys and saves exits 0, and the project read back holds the items at their placements with keys
  on both frames. A script that throws exits non-zero and saves nothing, and so does a refused
  command. A run that batches a project with a camera exits 0 with both pictures written. A frame
  whose picture cannot be written makes the run exit non-zero. In the suite's own process, a
  headless controller starts with no window, quits, and saves. A run with no `--script`, or with
  a manifest it cannot read, fails to start with its reason, and runs nothing. An
  `editor::HeadlessRun` prints each entry once, and a run that fails prints why last. In
  `script_arguments_test`, each kind of entry prints in its form.
* **failsfirst.ts** compares committed revisions only, so it was not run before the step was
  committed. Every new case fails to build on the base, which has no headless program, no
  `Controller::Run`, no `editor::HeadlessRun` and no `script::printed()`. Mutations in the debug
  tree showed what the cases hold. A run that does not wait for its batch fails the case of a batch,
  and the case of a failed frame. A run that ignores a failed frame fails the case of a failed
  frame. A headless controller that asks for a window fails the case of no window.
* **Verified:** the editor, the headless program and the suite build at `/W4 /WX`, and the
  editor's suites pass. A run by hand prints its commands and notices and exits 1 on a refusal the
  script does not catch. Every file the step touched is clean at clang-tidy and `/analyze` with
  the verify preset's commands, and cpplint and the review gates are clean over them.

### Step 16 — A thread count for moya.exe

* **`moya --threads <count>`** gives moya's device at most that many threads, as
  `CpuDevice` takes them. With no count it takes as many as oneTBB gives, as now.
* **A count that is not a whole number above 0 is refused.**

**Tests:** a render on one thread and on four gives the same bytes. A count of 0 or of text is
refused.

**Done, on 2026-12-09.**

* **`--threads` limits oneTBB, not the device alone.** moya.exe makes its devices through
  `device::Devices`, and a USD file renders through hdMoya's own, so no count reaches a
  `CpuDevice` without a change to `moya/libmoya`. `run()` holds a `tbb::global_control` of
  `max_allowed_parallelism` instead, for the whole run. Every `CpuDevice` arena, the denoiser and
  OpenUSD then share at most that many threads, as a Hydra host's limit already did. moya.exe
  links `TBB::tbb` for it.
* **The option sits beside the checkpoint options** in `optionsOf()`. Its refusals are in
  `deviceConflict()` beside `--device` and `--gpu`, since a third check in `conflict()` took
  it over clang-tidy's limit of cognitive complexity. A count that is not a whole number above 0
  is refused, read whole with `std::from_chars`, so `0`, `four`, `2.5`, `+2` and `4x` are
  refused. It is refused with `--scene`, which renders nothing, and with `--maketexture` in
  `textureConflict()`. It applies to `--hits`. The log names the limit oneTBB then holds:
  `rendering on at most 4 threads`.
* **Two cases** in `CommandLineTest`. A render on one thread and on four writes the same bytes,
  and each run's log gives its limit. Every malformed count, and the count with `--scene` or
  `--maketexture`, is refused with its line.
* **failsfirst.ts**, run on the commit, reports both cases failing on the base. Mutations in the
  debug tree showed what the cases hold. moya.exe with the option
  renamed, as on the base, fails both cases. A limit that is never set fails the case of one
  thread and four, whose log then names the machine's count.
* **Documents.** The moya manual's [CommandLine.md](../../manual/moya/CommandLine.md) gives the
  option, its refusals and its log line. [Devices.md](../../offline/Devices.md) names it among the
  hosts that limit oneTBB, and [Dependencies.md](../../contributing/Dependencies.md) says moya.exe
  links oneTBB.
* **Verified:** moya.exe and moya's suite build at `/W4 /WX`. moya's `tools`, `stages` and
  `parts` tests pass, as do the `moya_hydra`, `rib` and `fuzz_rib` suites. `moya.cxx` and
  `CommandLineTest.cxx` are clean at clang-tidy and `/analyze` with the verify preset's commands,
  and cpplint and the review gates are clean over the step's files.

### Step 17 — Batches in parallel

* **A batch runs its jobs in several processes at once**, sized as record 0221 settles, each
  given its share of threads with `--threads`.
* **Stop ends every running process**, and starts no other. The status counts frames from every
  process, and the caption shows how many are rendering.
* **A frame that fails fails alone**, as now.

**Tests:** a batch of eight frames in four processes writes eight pictures, the same as a batch in
one. A stop during it leaves no process running. A failing frame is counted once.

**Done, on 2026-12-09.**

* **`render::Batch` runs its frames in several processes.** `start()` sizes the batch through
  the new `Batch::share()`, which runs the processes asked for but no more than there are
  frames or machine threads, and one when the render settings name the GPU. Each process gets
  the machine's threads divided by the processes, at least one, through `moya.exe --threads`.
  The batch's thread starts a thread for each process. Each takes the next frame not yet taken
  under the batch's lock, and runs it through `runProgram()` with the batch's stop. A stop
  therefore ends every running process, and no thread takes another frame.
* **The status counts every process.** `Status::rendering` is the frames rendering now. `done`
  counts each frame once when it ends, and `failed` the frames among them not rendered. A frame
  that fails fails alone. The caption reads `Batch::described()`, such as
  `rendering 4 frames, 2 of 8 done`. The text moved out of `Controller.cxx`, which stays under
  the size gate.
* **The count is the user's setting, as record 0221 settles.** `render::batch_processes` sets
  it on the batch and keeps it in the user's settings as `batch_processes`. It takes a whole
  number from 1 to the machine's threads, and a count left out keeps the batch's own.
  `RenderCommands::restore()` gives the batch the kept count when the editor starts, after the
  edits' restore. A batch with no setting runs a quarter of the machine's threads at once, and at
  least one, as Houdini's local scheduler sizes its slots. A headless run's `--processes <n>`
  gives the count for that run alone, and a count that is not a whole number above 0 fails the
  run before its script runs. `data/scripts/editor.d.ts` declares the new command. It is on no
  menu, and the console runs it.
* **Seven cases.** In `BatchTest`: eight frames in four processes write the same pictures as in
  one, four render at once, and moya's log shows every process on its share of the threads. A
  stop once four are rendering ends them all, leaves none rendering and no picture of a frame in
  flight. A frame whose picture cannot be written, among eight in four processes, is counted once
  as failed, and the other seven are written. `share()` sizes the processes and threads, the
  GPU's one included, and `described()` gives the caption's text. In `command_set_test`, the
  command refuses 0, 2.5 and more than the machine's threads, sets the batch and the setting, and
  a new batch restores it. In `HeadlessTest`, `--processes 3` gives the batch three, and 0,
  `two`, 2.5, -1 and `4x` fail the run before its script.
* **failsfirst.ts**, run on the commit, reports every new case failing to build on the base,
  which has no `Batch::processes()`,
  `share()`, `described()`, `Status::rendering`, `RenderCommands::PROCESSES` or
  `HeadlessRun::PROCESSES`. Mutations in the debug tree showed what the cases hold. A batch that
  runs one process whatever it is given fails the case of four processes and the case of a stop.
  A batch that passes no `--threads` fails the case of four processes, whose log then shows no
  share.
* **Documents.** [Rendering.md](../../editor/Rendering.md) states how a batch sizes, shares, stops
  and counts. [Scripting.md](../../editor/Scripting.md) names the command and `--processes`, and
  the manual's [Commands.md](../../manual/editor/Commands.md) names the command.
* **Verified:** the editor, the headless program and the suite build at `/W4 /WX`, and the
  editor's suites pass. Every file the step touched is clean at clang-tidy and `/analyze` with
  the verify preset's commands, and cpplint and the review gates are clean over them.

### Step 18 — A script that finishes a scene

* **An example script** in `data/scripts/examples/` builds a scene: it imports a mesh used twice,
  places its items, sets one item's order, keys a rotation with linear keys, saves, and starts a
  batch.
* **It runs headless in a test**, with the batch's frames checked for existence and the saved
  document read back.

**Tests:** the script itself, in the suite that runs the example scripts.

**Done, on 2026-12-09.**

* **A script imports by name.** No command a script could run imported a file. File > Import
  chooses one through the file chooser, which a headless run does not have. The new
  `project::import_scene` takes `file`, a glTF file or a USD stage, and imports it through
  `Document::importScene()` as one change. A relative path is read from the project's directory,
  wherever the editor was started, so a script and the files it imports move with the project.
  With no file it is refused. It is on no menu, and `data/scripts/editor.d.ts` declares it. The
  name is not `import`, which TypeScript reserves.
* **`data/scripts/examples/pillars.ts` finishes a scene.** It imports `pillars.glb`, which ships
  beside it and places one mesh on two nodes. It places `LeftPillar` and `RightPillar`, gives the
  right one the order `YXZ`, keys its rotation on frames 1 and 3, and makes both keys linear. It
  then makes a perspective camera and a distant light with every value given, saves, and starts
  a batch. The keys are made linear by `timeline.interpolation`, since
  `timeline.new_key_interpolation` would change the settings of whoever runs the example.
* **`pillars.glb` is written by Blender's own glTF exporter.**
  `vertical3d/assets/make_example_pillars.py` links one eight-sided column into two objects and
  exports them, as the diorama's models are made. It ran on Blender 5.3, the version now installed.
* **The example scripts run headless.** The case that ran them moved from `scripting_test`, where
  the console ran each over the edit commands alone, to `HeadlessTest`. Each example runs through
  a headless `Controller` in the suite's own process. It is made from the directory the build puts
  the headless program in, so its config, its commands and the moya.exe its batch runs are the
  program's. The project holds a cube, a timeline of three frames and renders of 32 by 24 pixels
  at one sample, and the files beside the examples are copied into it. What the run prints is
  caught, and the case fails when the run fails or prints no command.
* **Three cases.** In `HeadlessTest`, every example runs headless to its end. The project
  `pillars.ts` saved reads back with the two items sharing one geometry at their placements. The
  right one is in `YXZ`, with linear keys of its rotation on frames 1 and 3. Its batch wrote all
  three frames from the camera it made. In `project_files_test`, an import reads a relative file
  from the project's directory and an absolute one where it is, lists its line, and one undo takes
  it back. No file and a missing file are refused.
* **failsfirst.ts**, run on the commit, reports the case of the pillars and the case of an import
  failing on the base, which has no `project::import_scene`, `pillars.ts` or `pillars.glb`. The
  case over every example runs the three older examples there and passes, as the case it
  replaces did, and its comment says so. Mutations in the debug tree
  showed what the pillars case holds. An example without its two lines of interpolation fails it
  on the keys, and one without its batch fails it on every frame.
* **Documents.** [Scripting.md](../../editor/Scripting.md) names the command, how it reads a file
  and how the examples run. The manual's [Commands.md](../../manual/editor/Commands.md) names the
  command and the fourth example, and the changelog says so.
* **Verified:** the editor, the headless program and the suite build at `/W4 /WX`, and the
  editor's suites pass. A run of `pillars.ts` by hand on a new project rendered the timeline's 120
  frames at its default size, and the pillars show in them. Every C++ file the step touched is
  clean at clang-tidy and `/analyze` with the verify preset's commands, and cpplint and the review
  gates are clean over the step's files.

### Step 19 — The documents

* **[Scripting.md](../../editor/Scripting.md)** names the new parameter type, the new commands,
  the headless run and its exit status, and the rule that every command works without views.
* **[Animation.md](../../editor/Animation.md)** states rotation orders, what a change of order does,
  and the interpolation of new keys.
* **[Files.md](../../editor/Files.md)** states schema version 6, version 2 of each kind, shared
  geometry and their migrations.
* **[Scene.md](../../editor/Scene.md)** states what an edit of shared geometry changes.
* **[Rendering.md](../../editor/Rendering.md)** states where the batch is held, parallel batches,
  and how shared geometry is rendered.
* **The editor manual** names the order list, the interpolation menu and the headless command
  line. **The moya manual's [CommandLine.md](../../manual/moya/CommandLine.md)** names `--threads`.
* **`data/scripts/editor.d.ts`** is written again from the command table.
* **Each record's `Documented in` line** names the reference page that states its rule.
* **[The roadmap](../../roadmap/completed/EditorScripting.md)** moves to `completed/` when this plan closes.

**Done, on 2026-12-09.** Each step had written its own part of the documents, so this step read
each page against the code in `vertical3d/src` and fixed what had drifted or was missing.

* **[Scripting.md](../../editor/Scripting.md).** The table of commands that take arguments left
  out `edit::hide`, `edit::isolate`, `edit::make_unique` and `edit::rotation_order`, and so said
  they take nothing. It now lists them, and a third column names the page that states each
  command's rule. A camera's or a light's `rotation` is now said to turn in `XYZ`, the order a
  new item takes.
* **[Animation.md](../../editor/Animation.md)** named what a change of order does, but not the
  six orders, the command or the properties editor's Order list. It now names them and points
  to Scene.md for the command.
* **[Files.md](../../editor/Files.md).** The RIB export was still said to write a `Polygon` for
  each triangle, in blocks named such as `mesh2`, and moya was said to dice four corners of a
  polygon. It now writes one `PointsPolygons` in a block named after the item, and shared
  geometry once as an object. The import names `project::import_scene`.
* **[Rendering.md](../../editor/Rendering.md)** held the batch in two places, one inside the
  render view's section. A section of its own, Batch Render, now holds where the batch is kept,
  its files, its processes and its status. A scene with no camera was said to render from the
  active view, and is now said to render from the view the batch's parameters describe. The
  count's fill and its restore at startup are stated.
* **[Scene.md](../../editor/Scene.md)** stated the order, the command, shared geometry and Make
  Unique correctly, and is unchanged.
* **The manuals.** The editor manual already named the Order list and the Interpolation list.
  Its [Rendering.md](../../manual/editor/Rendering.md) still showed a batch's caption as one
  frame at a time, and now gives the frames at once, `render.batch_processes()` and the stop of
  every frame. [Commands.md](../../manual/editor/Commands.md) gains how to run a script with no
  window: the command line, what each option does, what the run prints and its exit status.
  The moya manual's [CommandLine.md](../../manual/moya/CommandLine.md) already named `--threads`.
* **`data/scripts/editor.d.ts`** is written by `script::declarations()` from the command table,
  and `the_shipped_declarations_match_the_commands` in `BindingsTest` compares the two. The case
  passes on a build of the suite, so the file was not changed.
* **The records.** Each of ADR-0217 to ADR-0221 was accepted, and its `Documented in` line now
  names the section that states its rule. ADR-0217's line adds Files.md, which states how the
  order is saved.
* **What was left open.** ADR-0220 says a script can open its project through commands, and no
  command a script can run opens or makes one. The interpolation of new keys and the batch's
  count have no widget. Both are in [TODO.md](../../TODO.md#editor).

## Outcome

Closed on 2026-12-09. A script builds a whole scene and renders it, with or without a window.
Each item turns in one of six orders, and a change of order keeps the angles or the pose. Mesh
items share geometry in the scene, in the document and in renders, and Make Unique gives one a
copy. `transform::place` places items by value in the parent's space or the scene's.
`timeline::interpolation` sets a key's interpolation, and new keys take the user's. Every
command a script can run acts or refuses with no views. `vertical3d-headless` runs a script
against a project and waits for its batch. A batch renders several frames at once, each moya.exe
on a share of the threads through `--threads`. `pillars.ts` does all of it, and runs headless in
the editor's suite.

* **What turned out differently.** `moya.exe --threads` limits oneTBB for the whole run rather
  than passing a count to `CpuDevice`, since moya.exe makes its devices through `device::Devices`.
  Make Unique and `project::import_scene` were not named by any step, and steps 7 and 18 added
  them. The new key interpolation's command, `timeline::new_key_interpolation`, was added in
  step 12 for the same reason.
* **What was left open.** Two items, both in [TODO.md](../../TODO.md#editor): commands for a
  script to open or make a project, and widgets for the two user settings.
