# Evaluation and Deformers — One Item Computed From Others

Drafted 2026-12-23 against `0ff17bf17`. This plan takes up [milestone
6](../../roadmap/completed/m06-EvaluationAndDeformers.md) of [the production suite
roadmap](../../roadmap/ProductionSuite.md). When it closes, the editor computes an item from the
items it depends on, and computes it again only when one of them changes. A mesh item carries an
ordered stack of deformers. The first are blend shapes, a lattice and a wrap. The views, the
picker, the renders and the exports all show the deformed mesh. A frame's result is kept for
playback, and several threads give the result one thread does.

The plan comes before the other open milestones because [Cut-Out
Authoring](../../roadmap/CutOutAuthoring.md) waits on it. Rigs in the editor need the joints of
[M7](../../roadmap/production/m07-JointsAndSkins.md), and M7 needs this evaluator. The steps are
ordered so that M7 can start once [step 6](#step-6--every-reader-takes-evaluated-geometry) lands,
beside the rest of this plan.

The plan starts from three accepted records:

* [ADR-0104](../../adr/editor/0104-editor-the-scene-evaluates-a-hierarchy-of-items.md): the scene
  evaluates a hierarchy of items, and every reader takes placement from the evaluation. It left a
  dependency graph to be a structure of its own that feeds the evaluation. Step 1 amends or
  supersedes it.
* [ADR-0120](../../adr/editor/0120-editor-a-frame-is-evaluated-not-posed-into-items.md): an
  evaluation is a value, and evaluating changes nothing in the document. This plan keeps that
  rule.
* [ADR-0218](../../adr/editor/0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md):
  several mesh items may show one geometry. Two of them may deform it differently.

---

## What the survey found

The tree was read at `0ff17bf17`.

**An evaluation holds no geometry.** `scene::Evaluation` is two maps keyed by item: `Placed`, its
matrices, and `Pose`, its placement, lens and emission. `Scene::composed()` fills them in one pass
over the items for the poses and one over the hierarchy for the matrices.

**One evaluation is kept.** `Scene::evaluated()` keeps the latest, by revision, frame and whether
pending edits show. A change to any item makes the whole of it again, and playback makes every
frame again. `evaluate()` returns a copy.

**Readers take geometry from the item.** `ShadedPass`, `WireframeVisitor`, `Picker`, `Target`,
`RIBExportVisitor`, `SceneTranslator`, `Looks` and `Exporter` each call `Mesh::geometry()`. They
have the evaluation for placement, or can ask for it. Commands read the same geometry to edit it,
and must go on doing so.

**What readers keep is made from a geometry and its revision.** The shaded view uploads a mesh
once for each geometry, and the translator sends moya only what changed. A deformed mesh needs an
identity that says when it changed, or each frame sends every mesh again.

**The scene is read and changed on one thread.** The latest evaluation is kept by a `const` method
with no lock.

**Morph targets are dropped.** The reader in
[api/interchange/gltf/internal/Reader.cxx](../../../api/interchange/gltf/internal/Reader.cxx) notes a
mesh's morph targets and a node's keyed weights, and leaves both out.

**The scene document is at schema version 7.**

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0331 | How the editor evaluates | [1](#step-1--the-record-how-the-editor-evaluates) |
| 0332 | Where the editor's rigs and skins live | [2](#step-2--the-record-where-rigs-and-skins-live) |
| 0333 | What a deformed mesh is written as in glTF and USD | [6](#step-6--every-reader-takes-evaluated-geometry) |
| 0352 | What a blend shape that runs after a skin is exported as. Step 13 of [JointsAndSkins](../JointsAndSkins.md) holds it | [9](#step-9--blend-shapes) |

Each record researches how established tools make the choice, and the owner chooses among the
options before the record is drafted. ADR-0332 gates M7 and the first section of Cut-Out
Authoring, and no step here. It is decided in this plan so that neither waits for it.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-how-the-editor-evaluates) | The record: how the editor evaluates | `docs/adr` | **0331** | done |
| [2](#step-2--the-record-where-rigs-and-skins-live) | The record: where rigs and skins live | `docs/adr` | **0332** | done |
| [3](#step-3--the-evaluators-core) | The evaluator's core | `src/scene` | 0331 | done |
| [4](#step-4--curves-and-parenting-on-the-evaluator) | Curves and parenting on the evaluator | `src/scene` | 0331 | done |
| [5](#step-5--the-deformer-stack) | The deformer stack | `src/scene`, `src/store`, `src/command`, `src/app` | 0331 | done |
| [6a](#step-6--every-reader-takes-evaluated-geometry) | The views, the picker and the renders take evaluated geometry | `src/view`, `src/tool`, `src/manipulator`, `src/render` | 0331 | done |
| [6b](#step-6--every-reader-takes-evaluated-geometry) | Targets, weights and keyed points in the neutral scene | `api/interchange` | **0333** | done |
| [6c](#step-6--every-reader-takes-evaluated-geometry) | The exports take evaluated geometry | `src/scene/exchange` | 0333 | done |
| [7](#step-7--results-cached-by-time) | Results cached by time | `src/scene` | 0331 | done |
| [8](#step-8--evaluation-on-several-threads) | Evaluation on several threads | `src/scene` | 0331 | done |
| [9a](#step-9--blend-shapes) | Blend shapes in the scene, the document and the commands | `src/scene`, `src/store`, `src/command`, `src/app` | 0331 | done |
| [9b](#step-9--blend-shapes) | Blend shapes read from files and exported | `src/scene/exchange`, `src/command`, `api/interchange` | 0333, 0352 | done |
| [10](#step-10--the-lattice) | The lattice | `src/scene`, `src/view`, `src/command` | 0331 | done |
| [11](#step-11--the-wrap) | The wrap | `src/scene`, `src/command`, `src/store` | 0331 | done |
| [12](#step-12--the-stack-in-the-panels) | The stack in the panels | `src/control` | — | done |
| [13](#step-13--the-milestones-checks) | The milestone's checks | `tests`, `data/scripts/examples` | — | done |
| [14](#step-14--the-documents) | The documents | `docs` | — | done |

Paths without a root are under `vertical3d/`.

## What blocks what

```
1 ADR ──> 3 Core ──> 4 Curves, parenting ──> 5 Stack ──┬──> 6 Readers ──┬──> 9 Blend shapes ──┐
                                                       │                ├──> 10 Lattice ──────┤
                                                       │                └──> 11 Wrap ─────────┤
                                                       ├──> 7 Cache ──> 8 Threads ────────────┤
                                                       └──> 12 Panels ────────────────────────┴──> 13 Checks ──> 14 Documents

2 ADR and 6 ──> M7, joints and skins ──> Cut-Out Authoring, CO1
```

Step 6 is three parts: 6a and 6b, and then 6c, which needs both. Step 9 is two parts, and 9b needs
9a. Steps 1 and 2 depend on nothing.
The core needs record 0331. Curves and parenting move onto it before the stack does, so the stack
is built on an evaluator that already gives every existing result. The readers need geometry in
the evaluation, which step 5 puts there. Step 5 brings a stack whose only deformers are the tests'
own, and steps 9 to 11 bring the real ones. A deformer cannot be judged until the readers show it.
The cache and the threads change how a result is reached and not what it is, so they can land
beside the deformers. Threads follow the cache, since both decide who may write a kept result.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each step builds the objects of the files it
  changes in the `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass. A step that touches
  `api/interchange` runs its suites, and one that touches `src/render/` runs moya's. Each step
  with code adds cases, and `failsfirst.ts` is run on the branch before it is pushed.
* **A scene with no deformer is unchanged.** Its evaluations, reference renders, translator
  descriptions, RIB files and exports are the same as before the plan.
* **Old documents.** A document of schema version 7 reads, and evaluates as it did.
* **The document holds authored values alone.** Evaluating moves no revision, adds nothing to undo
  and changes nothing a save writes.
* **A script and a menu agree.** Each new command run from a script and from the command table
  gives the same scene and the same history.

---

## Working beside the open plans

[CiPackagesAndTiers](../CiPackagesAndTiers.md), [MacosHomebrew](../MacosHomebrew.md),
[MoyaGpuReleases](../MoyaGpuReleases.md) and [MoyaOptix](../MoyaOptix.md) are open.

* **Step 6 changes files across the editor.** It does not run beside another step that changes the
  editor. Steps 8 and 11 of MacosHomebrew change its render process and its controller, and are
  committed before step 6 starts or after it ends.
* **This plan takes ADR-0331 to ADR-0333**, and schema version 8 of the scene document.
* **Each commit names its paths**, with `git commit -- <paths>`.

---

### Step 1 — The record: how the editor evaluates

The options:

* **A graph between items, and an ordered stack of deformers on each mesh**, as Blender evaluates.
  This is the recommendation. A stack is what an artist reads and reorders, and the graph carries
  only what crosses items: a parent, a lattice's box, a wrap's other mesh, a joint.
* **One dependency graph of every operation**, as Maya has it. A deformer's inputs can come from
  anywhere, and each connection is an object the document holds and the artist can break.
* **A stack on each item alone**, with what crosses items handled case by case.

The record also settles:

* **What a node declares**, and what happens when it reads what it did not declare. [The
  survey](../../roadmap/ProductionSuiteSurvey.md#composition-and-evaluation) reports that Maya is
  correct in parallel only when every node declares its dependencies exactly.
* **A cycle.** Whether the command that would make one is refused, as `Scene::parent()` refuses
  one.
* **Where a deformer lives.** On the item, on the geometry several items share, or as an item of
  its own. Where a blend shape's targets live, since they are offsets of one geometry's points.
* **What an edit of a deformed mesh works on.** Which points are picked and moved while the stack
  is on: the authored ones, or the deformed ones carried back.
* **What a deformer may change.** Whether it moves points alone, or may change the faces too.
* **What happens to ADR-0104**: amended or superseded.

**State, 2026-12-23: done.** The owner accepted
[ADR-0331](../../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md). It amends
ADR-0104: an item is still placed by its parent, and that is one kind of input to the graph.
[Scene.md](../../editor/Scene.md) states its rule as step 4 builds it.

Two rules follow from the record, and are too small for a record:

* **A blend shape's targets live on the geometry and its weights on the item.** A target is a
  point attribute, which ADR-0294 expects, so every modelling operation keeps it. The deformer on
  the item names a target and holds its weight, as an item maps a geometry's slots to materials.
* **An edit works on the authored points.** While a mesh's parts are being picked, they are drawn
  at their authored places over the deformed mesh. No move is carried back through the stack.

**What the research found:**

* **Blender 5.3**, checked by a script. A modifier belongs to the object, and a second object of
  the same mesh has none. Shape keys belong to the mesh, and so do their weights, so two objects
  of one mesh cannot hold different ones. The evaluated mesh is a copy, and the authored points
  stay. Two meshes that wrap each other are accepted, with a warning of a cycle in the log.
  Editing on the deformed cage is a switch on each modifier, off by default.
* **Maya.** [Using Parallel
  Maya](https://download.autodesk.com/us/company/files/UsingParallelMaya/2022/UsingParallelMaya.html)
  says all data dependencies between nodes must be known. Nodes in a cycle are evaluated one after
  another, and a cycle between attributes is unsupported.
* **OpenExec.** [Its introduction](https://openusd.org/dev/intro_to_openexec.html) has each
  computation declare its inputs, and a computation cannot author values in the scene.

### Step 2 — The record: where rigs and skins live

M7 and Cut-Out Authoring ask the same question, and one answer serves both. The options:

* **`api/animation`'s records, extended**: `Skeleton`, `Model::Influence` and `rig` held in the
  editor's document, as `api/material` is held by the editor, moya and the exports.
* **Records of the editor's own**, translated on export and import.

The record weighs:

* What the engine's records lack for authoring: more than four influences to a vertex, joints as
  items with keyable properties, and undo. An id that a published document can refer to, and names
  that survive a reorder.
* What the editor's scene cannot hold today: a 2D joint's shear and its choice of what to inherit,
  slots, attachments, skins and a draw order.
* What a round trip through the engine's glTF extension and through Blender keeps.

**State, 2026-12-23: done.** The owner accepted
[ADR-0332](../../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md).
[Scene.md](../../editor/Scene.md) states its rule as M7 builds it.

**What the engine's records are.** `Skeleton`, `rig::Rig` and `Model::Influence` are what a game
loads: whole, and unchanged while it plays.

* **They name things by position.** A joint's parent, a slot's joint, a skin's attachments and
  every track of a clip are indices, and a parent comes before its children. Adding or moving one
  joint renumbers the rest.
* **They have no lasting identity.** The document's undo, its curves, scripts and the overrides of
  ADR-0322 need an id that survives a rename and a reorder.
* **Their keys are not the editor's.** A clip holds times in seconds with glTF's tangents. The
  editor holds a curve of frames for each number.
* **A model's vertex follows four joints**, though a rig's follows any number.
* **They have two kinds of joint**, 3D and 2D, as ADR-0313 decided.

**What other tools do:**

* **Spine** keeps a project file apart from what its runtimes read. [Its
  export](https://esotericsoftware.com/spine-export) transforms the project's data, and is done
  again when the runtime changes. Data the runtime does not need is left out unless it is asked
  for.
* **Godot** makes [2D
  bones](https://docs.godotengine.org/en/stable/tutorials/animation/2d_skeletons.html) nodes of
  the scene, with the weights kept in the polygon. Its [3D
  skeleton](https://docs.godotengine.org/en/stable/classes/class_skeleton3d.html) is one node
  whose bones are records found by index, and a skin can name them.
* **Blender** keeps a vertex's weights on the mesh in named groups, any number to a vertex. Its
  glTF exporter has an option for how many influences to write.
* **UsdSkel** names [joints](https://openusd.org/dev/api/_usd_skel__schemas.html) by path, and
  allows any number of influences to a point.
* **Not checked**: Unity's 2D package and Live2D, whose pages could not be read.

**The options, weighed:**

* **The editor's own records, translated. This is the recommendation.** Joints are items, so the
  hierarchy, curves, names, ids, undo and scripts they need exist already. Weights are held on the
  geometry by group name, with any number to a point, and each item maps a group to a joint, as it
  maps a slot to a material. Slots, attachments, skins and the draw order name each other by id.
  One translation makes the `Skeleton` or `Rig`, and the preview, the constraints' solvers and the
  exports all use what it makes. The editor then shows a rig as a game plays it. The cost is that
  translation, both ways, held by round trips.
* **The engine's records, extended.** There is no translation and one shape to learn. Each record
  gains ids and authoring data that a game loads and never uses. Every edit renumbers indices
  across slots, skins and clips, and keys exist in two forms or lose the graph editor.
* **Joints as items, with the engine's slots and attachments inside a rig item.** There is less to
  write than in the first option. The slots and skins still name joints and each other by index,
  so each change to a joint has to repair them.

`api/material` is held by the editor directly, and is not a precedent for the second option. A
material is a value with an id and inputs found by name, and nothing in it is an index.

### Step 3 — The evaluator's core

`src/scene` gains the graph record 0331 chooses, apart from any one kind of item.

* **A node declares its inputs and outputs**, and reaches no value it did not declare.
* **An input may name another time.** A simulation's node reads its own result of a step earlier,
  which is not a cycle. The particles and the smoke of the roadmap's M13 and M15 need this.
* **A kind of node is added without changing the core**, such as a driven property, a joint or an
  emitter.
* **An order is found from the declarations**, and a cycle is refused as the record says.
* **A change marks what depends on it**, and only that is computed again.
* **It never sees a document it can write.** It is given authored values to read.

Cases build graphs of nodes that count their runs. They check the order, a cycle, a node that
reads its own earlier result, a change at the top, middle and end of a chain, and a value two
nodes read.

**State, 2026-12-23: done.** The graph is in `vertical3d/src/scene/graph/`, and its
cases are in `vertical3d/tests/scene/graph/GraphTest.cxx`. Both `CMakeLists.txt` files list them,
and [Scene.md](../../editor/Scene.md#the-graph) describes the graph. Nothing uses it until step 4.
The changed objects are clean in the `verify` tree.

What the later steps build on:

* **A node makes one value**, as ADR-0331 has it. A value is named by an item's id and a word.
* **Authored values are set in the graph**, and a node reads them as inputs. A node is made again
  when what it refers to changes.
* **`Graph::put()` takes several nodes at once**, so a change that turns two links round is not
  refused halfway. `Graph::cycle()` gives the values of a cycle, for a command to name its items.
* **An input at another time is always at an earlier one**, and says the first frame it is read
  at. An evaluation therefore always ends.
* **The graph keeps one frame of each value.** Step 7 replaces `Graph::keep()` with its cache. Until
  then a simulation evaluated from its first frame holds every frame's result until it ends.
* **An evaluation finds its order before it computes anything**, and step 8 can hand that order to
  threads.

### Step 4 — Curves and parenting on the evaluator

`Scene::composed()` is replaced. An item's pose reads its curves and its authored values, and its
world matrix reads its pose and its parent's matrix.

* **Every existing result stays the same**, pending edits included, to the bit.
* **An item that moves computes itself and what is beneath it.**

Cases compare the evaluator with the replaced code on generated scenes, over frames, reparenting,
pending edits and rotation orders, before the old code is deleted. Its results are kept as the
expected values of the cases that stay.

**State, 2026-12-23: done.** `Evaluator` keeps the graph, and `Scene::composed()` is gone. It is in
`vertical3d/src/scene/evaluation/`, with `Evaluation` and `Placed`. The two kinds of node,
`PoseNode` and `PlacedNode`, are in `vertical3d/src/scene/node/`. The cases
are in `vertical3d/tests/scene/evaluation/EvaluatorTest.cxx`, and
[Scene.md](../../editor/Scene.md#hierarchy) states the rule. No caller of an evaluation changed.

The evaluator was compared with the replaced code before that was deleted: 60 generated scenes, 80
edits each, at the current frame and at another after every edit. Every number was the same to the
bit. A small scene's results from the old code stay as expected values. Another case holds a scene
evaluated after each edit to one evaluated only once.

`src/scene` had passed the 15 headers a directory may hold, and was split. `evaluation/` holds what
a frame shows and how it is found, and `exchange/` the import and the export of a scene.
`src/scene` keeps 8 headers.

What the later steps build on:

* **The scene tells the evaluator of links and curves, and the evaluator reads the items.** An item
  changes without the scene being told, so each evaluation at a new revision compares every item's
  `Pose` with the one taken before. Step 5 does the same for a mesh's stack and geometry.
* **`Scene::parent()` refuses a link the graph refuses**, so a cycle through a lattice will be
  refused there as well. `Evaluator::parent()` returns the reason, which the scene drops today.
* **Pending edits are an input of a keyed pose.** Evaluating with and without them by turns computes
  each pending item again. Step 7 has to keep them out of the results it holds for other frames.
* **The evaluation is still built whole, and is slower than before.** It was timed optimised, in a
  scene of 2,000 groups in chains of ten, with one chain in five keyed at its top. A new frame
  takes about 3.5 ms, where the old code took 1.4. Moving one item takes 2.1 ms, where it took
  1.4. It was not profiled. Few nodes run, so the likely cost is finding every kept value by name,
  and filling and copying the `Evaluation`'s tables. Step 7 replaces `Graph::keep()`, and is the
  place to hand on what did not change without reading it again.

### Step 5 — The deformer stack

A mesh item holds an ordered list of deformers, each with a name, a switch and keyable values.

* **The evaluation holds each mesh's geometry** after its stack. A mesh with no deformer gives the
  authored geometry itself and copies nothing.
* **Evaluated geometry carries an identity and a revision**, so a reader knows when to make its
  own data again.
* **Normals follow the points.** A corner normal the file gave is carried through the deformation,
  and the rest are computed from the deformed faces.
* **UVs, colours, creases, slots and selections keep their places**, since the numbering stays.
* **Commands add, remove, reorder, rename and switch a deformer**, and set its values, with undo,
  from a script or a menu.
* **The document is at schema version 8.** A version 7 document reads with no deformers, and is
  migrated on its first write.

The cases use a deformer of their own that offsets points. They cover order, switches, keyed
values, undo, saving and migration, and two items that share a geometry and deform it differently.

**State, 2026-12-23: done.** [Scene.md](../../editor/Scene.md#deformers) states the rules, and
[Files.md](../../editor/Files.md#scene-documents) the `deformers` table. The new code, in
`vertical3d/src`:

* `scene/deform/` holds `Kind`, `Kinds`, `Deformer` and `Stack`.
* `scene/node/` gains `StackNode` and `ShapeNode`, and `scene/evaluation/` gains `Shape`.
* `store/internal/Deformers` reads and writes the rows. `command/Deform` is the undoable change.
  `app/deform/DeformerCommands` holds the `deform::*` commands.

The cases are in `vertical3d/tests`: `scene/deform/`, `store/internal/DeformersTest.cxx` and
`app/deform/DeformerCommandsTest.cxx`. Their two kinds of deformer are in `support/Deformers.h`.

What the later steps build on:

* **No kind ships yet.** Steps 9 to 11 add theirs to `Scene::kinds()`, which is empty in the editor.
  The commands are run by name, and none is on a menu, since a menu could add nothing. The first
  kind puts its own on one.
* **`Evaluation::shape(mesh)` is what step 6's readers take.** They key what they keep by
  `Shape::source` and `Shape::revision`. An undeformed shape is the item's own geometry, which an
  edit changes in place, so step 8 has to keep edits and evaluation apart.
* **A kind is given numbers and the geometry the item holds, and nothing else.** A lattice reads
  another item, so step 10 gives a kind its other inputs, and `Evaluator::putDeformers()` the nodes
  that read them.
* **A keyed stack is one input.** A change to one deformer runs the whole stack again.

### Step 6 — Every reader takes evaluated geometry

First the record. **ADR-0333** says what a deformed mesh is written as. USD can hold a mesh's
points at each frame. glTF holds only a rest mesh, skins and morph targets with keyed weights, so
a lattice's motion is baked to targets, written at one frame with a note, or left out with a note.

Then each reader moves:

* **The views**: `ShadedPass` and `WireframeVisitor`, with the selected parts drawn where record
  0331 puts them.
* **The picker and the manipulators**: a click selects the face it is seen to hit.
* **The renders**: `RIBExportVisitor`, `SceneTranslator` and `Looks`. The interactive render sends
  moya a mesh only when its evaluated revision changes.
* **The batch**: each frame renders its own deformation.
* **The exports**: glTF and USD, as ADR-0333 says.

Each reader takes the faces from the evaluated geometry as well as the points, and
treats their numbering as the authored one only where the evaluation says it is. An operation that
makes new faces can then join the evaluation later without another change to every reader.

Commands go on reading the authored geometry. A search shows that no other caller of
`Mesh::geometry()` is left.

Cases render, pick and export a mesh with the tests' deformer. They check that the shaded view
uploads nothing for a frame that changed nothing. moya's motion blur of a deforming mesh is not in
this step: [M12](../../roadmap/production/m12-Caches.md) brings motion blur from the editor.

**State, 2026-12-24: done, in the three parts below. M7 can start.** The owner chose option A, and
[ADR-0333](../../adr/editor/0333-editor-exports-bake-only-the-deformation-a-format-lacks.md) records
it. The owner also chose what a blend shape beneath a still lattice or wrap is written
as. It keeps its weight if it stays within that distance at every frame, and is baked if not.

The options, weighed:

* **A. Keep what the format can hold and bake the rest.** Blend shapes stay named targets
  with keyed weights. A lattice or wrap that does not move is written as the mesh's shape.
  One that moves becomes points at each frame in USD, and in glTF the fewest targets that keep
  every point within a set distance. A note names what was baked. A blend shape beneath a moving
  lattice loses its own weight, and baked glTF normals are approximate.
* **B. As A, with one glTF target for each frame.** It is exact, normals included, and takes 119
  targets where fitting needed 8. Bevy allows 256.
* **C. Bake everything, blend shapes included.** One rule, but a game cannot set an expression.
* **D. One frame, with a note.** The motion is lost.
* **E. Leave the deformers out, with a note.** The file shows a shape the editor never showed.
* **F. Refuse the export until the artist bakes.** It stops exports that could be right.
* **G. Convert the motion to joints and a skin.** The engine's games play only this today. It is
  approximate, needs M7, and suits a command of its own later.

**What the tree does today:**

* **`api/interchange`'s neutral scene** has no targets, weight channels or keyed points. The glTF
  reader notes morph targets and drops them. The USD reader reads keyed points at rest, with a
  note, so baked USD points read back at rest until it takes them.
* **`api/asset/media`** drops a model's morph weights and reports nothing, because `Model` has no
  targets. A 3D game shows the rest shape of any file that uses them. Cut-out rigs read both.
* **hdMoya** samples keyed points over the shutter. It does not read UsdSkel, so blend shapes
  written that way render undeformed. OpenUSD's `HdSiExtComputationPrimvarPruningSceneIndex` may
  present them as points, and has to be tried. Step 15 of
  [JointsAndSkins](../JointsAndSkins.md) brings this.

**What Blender 5.3 writes**, checked by a script on a sheet over 24 frames. It warned of no loss.

| Stack | glTF | glTF, Apply Modifiers | USD |
|---|---|---|---|
| Shape keys | Named targets and weights | The same | `BlendShape` with a one-joint skeleton |
| Keyed lattice | Undeformed mesh | The first frame's shape | Points and normals at each frame |
| Both | Targets, lattice lost | Not settled | `BlendShape`, lattice lost |

* **It holds an imported weight between 0 and 1.** A fitted direction that needs a negative weight
  has to be written as two targets.
* **A USD mesh cannot be relied on to hold baked points and blend shapes together.** OpenUSD's
  `BakeSkinning` ignored keyed points on a mesh with blend shapes, and moved nothing without a
  bound skeleton.

**How many targets a baked motion needs**, on a rod of 320 points over 120 frames, to 0.001 of its
height, before splitting for sign:

| Motion | Kept frames, blended in pairs | Fitted targets | Worst normal error |
|---|---|---|---|
| One eased pose | 1 | 1 | 1.0 degrees |
| Sway of three control layers | 119 | 4 | 2.6 degrees |
| A bulge travelling along it | 79 | 12 | 5.6 degrees |

The sway took 522 KB with 119 targets and 43 KB with 8 split ones, positions only. The normals were
fitted from the points' weights alone.

**Other tools**, from their documents and source:

* **[glTF 2.0](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html)** sets no limit on
  targets, and asks a client for four with normals. It applies targets before a skin.
* **[Houdini](https://www.sidefx.com/docs/houdini/nodes/out/gltf-.html)** writes a glTF target for
  each frame.
* **Maya's USD writer**, in its
  [source](https://github.com/Autodesk/maya-usd/blob/dev/lib/usd/translators/meshWriter.cpp), fails
  on another deformer beside a blend shape and asks for a bake.
* **Not checked**: Houdini's USD export, and how Unity, Unreal and Godot import many targets.

**Split into three on 2026-12-23**, since it is too large for one agent:

* **6a. The views, the picker, the manipulators, the renders and the batch.** It changes the editor
  alone. M7 and the deformers of steps 9 to 11 need it.
* **6b. The neutral scene.** `api/interchange` holds a mesh's named targets with keyed weights and
  its points at each frame. The glTF and USD writers and readers carry both. It changes no file of
  the editor, so it can run beside 6a. An import that meets targets or keyed points still notes
  what the editor leaves out, until step 9.
* **6c. The exports.** The editor's exporter follows ADR-0333, the fitted targets and the set
  distance among it. It needs 6a and 6b.

**State of 6b, 2026-12-24: done.** [Interchange.md](../../api/Interchange.md#the-scene) describes
`Mesh::targets`, `Mesh::pointKeys`, `Node::weights` and `Scene::weightKeys`, and what each
format holds of them.

* **Step 6c fills those four.** A mesh has targets or keyed points, not both. glTF leaves keyed
  points out with a note, so the exporter fits targets to a motion before it writes glTF.
* **UsdSkel plays the USD written as the scene has it**, on every frame, by its own baking. Blender
  shows both formats at the right points at three frames, for weights within 0 and 1.
* **The readers note each mesh with targets or keyed points and each node with keyed weights**, as
  read at rest. The editor shows those notes with no change of its own. Step 9 takes them out of the
  readers when the editor imports what they name.
* **An object with shape keys that Blender wrote as USD is one node.** It was a group, a mesh and a
  skeleton. A skeleton with several joints is still a node.
* **Blender does not turn a y up stage beneath the root the USD writer adds**, so what the editor
  exports lies on its back there. The writer did so before this step, and this step leaves it.

**State of 6a, 2026-12-23: done.** The views, a pick of a whole mesh, the interactive render, the
RIB export and the batch take `Evaluation::shape()`. [Scene.md](../../editor/Scene.md#deformers) says
what reads the shape and what reads the geometry an item holds. A visitor is handed a mesh's shape
with its placement, so `scene::Visitor` changed, and every visitor with it.

* **The parts of a deformed mesh are drawn and picked where the item holds them.** They go to the
  view's handle pass, which has no depth test, so the deformed surface does not hide them.
  `ViewPort::Visible::parts` says when a mask shows them.
* **What is kept is keyed by source and revision.** `ShadedPass` keys its uploads so, and
  `SceneTranslator` cuts a mesh again only for another revision or other attributes.
* **No reader matches the parts of a shape to the item's by number.** Slots and faces come from the
  shape itself, and parts are picked on the geometry the item holds. An operation that makes new
  faces needs no change here.
* **`Mesh::geometry()` is still read** by the commands, `manipulator::Target`'s parts, the parts
  drawn and picked, the panels, the document, the evaluator and the exporter. Step 6c changes the
  exporter, and with it what Scene.md says the glTF and USD exports read.
* **`batch_deforms_each_frame_test` compares pictures.** The suite had read them as text, which ends
  at a PNG's eighth byte, so its other picture comparison had compared nothing. It passes now that
  the pictures are read whole.

**State of 6c, 2026-12-24: done.** glTF and USD exports write a deformed mesh as ADR-0333 says, and
[Files.md](../../editor/Files.md#deformed-meshes) states the rule. The code is in
`vertical3d/src/scene/exchange/`: `Deformation` sorts and bakes one item's deformers, `Fit` fits
targets to a motion, and `Baking` tells them what a format holds. The cases are
`ExportDeformedTest`, `FitTest` and one in `DocumentTest`. Their deformers are the tests' own, a
blend shape among them.

* **A baked glTF point may be off by a 2,000th of the mesh's size, and a normal by five degrees.**
  The size is that of the box round the points the item holds, from corner to corner. The points
  and the normals are fitted together.
* **How many targets that takes**, split for sign, on a rod of 320 points over 120 frames:

  | Motion | Points alone | With normals to 5 degrees | To 2 degrees |
  |---|---|---|---|
  | One eased pose | 1 | 1 | 1 |
  | Sway of three control layers | 8 | 14 | 20 |
  | A bulge travelling along it | 23 | 23 | 26 |

* **Step 9 says which kind is a blend shape.** `Baking::blends` asks it of a kind, and
  `Document::exportScene()` leaves it empty, since the editor has none. Once `deform::Kind` answers
  it, the exporter can ask the kind, and the function goes. The exporter takes each number of a
  blend shape as the weight of an offset. A blend shape that is off is left out with no note.
* **Step 9 also checks files made from a real blend shape**, in a reader that is not ours, with one
  carried through a bend among them.
* **Steps 10 and 11 tell `Deformation` when a deformer moves.** It runs the stack itself, from the
  numbers and the points the item holds, and takes a deformer to move when its numbers do. A lattice
  or a wrap moves with another item as well.

### Step 7 — Results cached by time

* **A kept result is found by its inputs and its time.** Playing a range again computes nothing.
* **An edit drops only what depends on it**, at every kept time.
* **A result that no curve reaches is kept once** for every frame.
* **The cache has a bound in bytes**, and drops the least recently used. The timeline shows which
  frames are kept.

Cases compare cached playback with evaluation from scratch after each kind of edit, undo among
them, and hold the bound.

**State, 2026-12-28: done.** [Animation.md](../../editor/Animation.md#kept-frames) says what is kept
and what an edit drops, and [Scene.md](../../editor/Scene.md#the-graph) how the graph keeps it. The new
class is `graph::Cache`, in `vertical3d/src/scene/graph/`, and the timeline draws a strip in its
ruler. The cases are in `vertical3d/tests`: `scene/evaluation/PlaybackTest.cxx`,
`scene/graph/GraphTest.cxx` and `control/TimelineEditorTest.cxx`.

What step 8 builds on:

* **Only `Graph::evaluate()` keeps a result, on the thread that owns the graph.** It plans what to
  compute, computes it, and keeps it all at the end in `Graph::keep()`. A worker hands back what it
  computed and never writes to the graph or its cache.
* **A background result can be out of date when it comes back.** The owner keeps one only if no
  change has reached its value since the evaluation was planned. `Graph::changes()` counts every
  change to the graph, which is enough to refuse all of them. A count on each value would let the
  others be kept.
* **`Graph::compute()` reads the graph's entries**, for the values set from outside and those that
  are the same at every frame. A worker needs those copied into the plan, since an edit replaces
  them. A copy of a `graph::Value` shares what it holds.
* **A mesh's authored geometry is edited in place**, so a value that holds it is not a snapshot. A
  background evaluation needs a copy of it, or an edit has to wait.
* **Frames ahead are evaluated with the pending edits left out.** `Evaluator::Edits::LeftOut` does
  so, and what the current frame shows of an edit is kept apart from them.
* **Frames ahead can push out the frames in view.** The bound drops what was used longest ago, and
  spares only the last evaluation's own frame. Step 8 decides how far ahead it goes in that room.
* **`Evaluator::evaluate()` gives a shape its revision**, on the owner's thread, when the shape is
  first handed on. A shape shown again has the one it had, so evaluating another frame in between
  uploads nothing again.

What else changed:

* **The items no curve reaches are read once after a change**, and every frame's `Evaluation` shares
  them. A frame reads only the items that depend on it. This was not timed. Step 13 measures it.
* **An edit of a value a curve drives drops nothing**, since no other frame shows it.
* **The bound is a gigabyte**, in `Cache::BOUND`, and no setting changes it.

### Step 8 — Evaluation on several threads

* **Nodes that do not depend on each other run at once**, on a pool. The step reads
  `api/asset/Worker.h` and what oneTBB, already built for moya, offers before it writes one.
* **The main thread alone changes the scene.** An evaluation reads a snapshot, so an edit during a
  background evaluation neither waits nor races.
* **Frames ahead of the playhead are computed in the background** while the timeline plays.

Cases hold every result on many threads equal, to the bit, to one thread's. Clang's thread
sanitizer runs over the evaluator's cases if they can build in the portable job. If they cannot,
the state note says what stands in for it.

**State, 2026-12-28: done.** [Scene.md](../../editor/Scene.md#the-graph) says how the graph runs on
several threads, [Animation.md](../../editor/Animation.md#kept-frames) how far ahead playback goes, and
[Testing.md](../../contributing/Testing.md#sanitizers) how the thread sanitizer runs. The new classes
are `graph::Pool` and `graph::Work`, in `vertical3d/src/scene/graph/`. The cases are in
`vertical3d/tests`: `scene/graph/ThreadsTest.cxx`, `scene/evaluation/ThreadsTest.cxx` and one in
`control/PlaybackTest.cxx`.

* **The pool is our own, and not oneTBB.** oneTBB would be a new dependency of the editor's library,
  and its threads outlive `main`. `asset::Worker` is one thread that runs its work in order. The
  graph owns its pool, so the threads are joined with the scene, before `main` returns.
* **The thread sanitizer runs in the portable job**, as build.sh's `threads` stage. It takes in the
  graph's cases and the evaluator's threaded ones. The cases that need a document or the playback
  controls do not build there, and run on Windows without it.
* **Playing starts at most two frames ahead at each step of the simulation**, so planning them does
  not hold up the frame on the screen. Frames that read an earlier frame are computed one at a time.
* **40 meshes of 50,000 points took 14 ms a frame, and 67 ms before**, optimised, on Linux with 12
  threads. 2,000 groups took 0.7 ms, as before.

What later steps build on:

* **A node that takes long says so in `Node::heavy()`.** The graph wakes other threads for such
  nodes. A shape with deformers is heavy, so the kinds of steps 9 to 11 need nothing more.
* **`Kind::apply()` is called on several threads at once**, for different items and for one item at
  different frames. A kind holds nothing that a call changes.
* **A value that is edited in place is given to the graph with `Value::live()`**, or a frame ahead
  reads it while it changes.

### Step 9 — Blend shapes

**9a. The deformer.** It is evaluated, saved, and made and changed by command.

* **A target is an offset for each point it moves**, with a name and a keyable weight. Weights
  add.
* **A target is made from another mesh** of the same numbering, or from the current shape after an
  edit. An edit that changes the numbering carries the targets or drops them, and says which.

Cases blend two targets, key a weight, save and read a document, and run each command from a script
with undo.

**State of 9a, 2026-12-28: done.** The rules are in
[Scene.md](../../editor/Scene.md#blend-shapes) and [Scripting.md](../../editor/Scripting.md#blend-shapes).
No operation drops a target. The code is `scene/deform/Blend` and `Targets`,
`command/blend/Change`, `document/Blends.cxx`, `app/deform/BlendCommands` and
`store/internal/Deformers.cxx`. 9b and step 12 build on these:

* **`Kind::blends()` says that a kind adds a target**, and `Deformer::target` names it. The export
  gives `Baking::blends` nothing yet, so a blend shape is baked until 9b.
* **`carry()` in `scene/exchange/Exporter.cxx` writes every attribute.** Until 9b leaves them out, a
  file holds the targets and a held shape as plain attributes.
* **An import adds a target with `deform::addTarget()`**, and a blend shape with `Deformer::target`.
* **`blend::add` with a `source` is on no menu**, because a selection has no order that says which
  mesh is copied. The panel of step 12 can name it.

**9b. Files.**

* **glTF's morph targets and keyed weights are read in** through the neutral scene, and written
  back. Blend shapes are written to USD as ADR-0333 says.
* **A blend shape that runs after a skin is written beneath it**, in glTF and USD.
  [ADR-0352](../../adr/editor/0352-editor-a-shape-after-the-skin-is-exported-beneath-it.md) says
  how. The exporter bakes the skin until this step.
  * It covers a stack whose last skin is followed by blend shapes alone. Any other deformer after
    the skin is still baked with it, and so is a skin that USD cannot keep over moving points.
  * Each target's offset, and not the shape it gives, is turned back, through the skin as the file
    holds it: the linear one in glTF for a dual quaternion skin. The frame is the one where that
    target's weight is furthest from zero, and the earliest of equal ones.
  * A direction the skin flattens at a point is left out of the offset there. The step sets how flat
    that is by measuring, since a direction that is nearly flat gives an offset that is far too long
    at every other pose.
  * One note for each item gives the greatest distance over the frames, with all its blend shapes.
  * Skins in an export in [Files.md](../../editor/Files.md#skins-in-an-export) then states the rule.

Cases round-trip two targets and a keyed weight through glTF and USD, and read a file Blender
exported. Others export two blend shapes after one skin with their greatest weights at different
frames, and one over a joint scaled to nothing. They hold each target at its frame, and the note's
distance.

**State of 9b, 2026-12-28: done.** The rules are in [Files.md](../../editor/Files.md#deformed-meshes),
for an import and an export. The import is `scene/exchange/shape/Shapes` and `Weld`, and
`command/Import` makes the deformers. `shape/Beneath` puts a blend shape beneath the skin, which
`shape/Written` holds as the file does. `deform/Blended` is the skin's sum for one point, split from
`Skin`.

* **A direction is flat below a quarter of its length**, `shape::FLAT`. It was measured at a point
  halfway between two joints that twist apart. A shape that eases in with the twist is better left
  out below 0.27, one that eases in late below 0.16, and one held throughout below 0.50. An offset
  turned back is thus never over four times as long.
* **Blender 5.3 shows both formats where the editor does**, within 1e-6 at two frames. The strip has
  a shape carried through a still bend, a skin and two shapes after it. Two things of Blender's own
  had to be allowed for. It holds an imported weight from 0 to 1 until its range is widened. Its
  glTF importer binds a mesh again at the pose at rest, which moves points shared by two joints
  when a joint does not stand at its bind.
* **Notes of targets and keyed weights are gone from both readers.** Only points keyed at each frame
  are still read at rest, with a note.

### Step 10 — The lattice

* **A lattice is an item**: a box of control points with a count along each axis. Its points are
  drawn, picked and moved with the manipulators, and can be keyed.
* **A mesh's deformer names the lattice**, and bends the points inside its box. Trilinear and
  B-spline interpolation are offered.
* **Moving the lattice or the mesh** changes the deformation. An unchanged lattice changes
  nothing.

Cases hold a lattice at rest to the identity, check a moved corner against the formula, and delete
the lattice a deformer names.

**State, 2026-12-28: done.** The rules are in [Scene.md](../../editor/Scene.md#lattices) and
[Scripting.md](../../editor/Scripting.md#lattices). The item is `scene/item/lattice/Lattice`, whose
points are a `Cage`, and the deformer is `scene/deform/Lattice`. The changes are in
`command/lattice/`, `document/Lattices.cxx` and `app/deform/LatticeCommands`. `document/Parts.cxx`
is `Document::moveParts()`, moved out of `Document.cxx`. Steps 11 and 12 build on these:

* **`Kind::refers()` says that a kind bends by an item**, and which kind of item. `Deformer::item`
  names it by its document id. The document saves it, and refuses one that is not of that kind.
  Deleting the item leaves 0, and a copy follows the copy of the item. A wrap needs only to return
  `Kind::Mesh` for all of these.
* **`Reference::Result::Cage` gives a deformer a lattice's points** at the frame. A deformer that
  reads another mesh takes `Result::Shape`.
* **An export takes a lattice as moving with its mesh** when one parent moves both. `takeRead()` in
  `scene/exchange/Bending.cxx` asks for the kind by name. A wrap reads two world matrices too, so
  it is to be added there.
* **The properties panel shows a lattice's placement alone.** Its counts, its interpolation and the
  numbers of a selected point are for step 12. The outliner has a row for the item already.
* **`lattice::interpolate` is on no menu**, because an entry gives no parameter. The panel can offer
  the choice.

### Step 11 — The wrap

* **A wrap binds each point to the surface of another mesh** when it is made, and follows that
  surface as the other mesh deforms. It can be bound again.
* **A bind that the other mesh's numbering no longer fits** is reported, and the mesh shows
  undeformed.

Cases wrap a mesh around one that a lattice bends, and refuse two meshes that wrap each other.

**State, 2026-12-28: done.** The rules are in [Scene.md](../../editor/Scene.md#wraps) and
[Scripting.md](../../editor/Scripting.md#wraps). The deformer is in `scene/deform/wrap/`: `Wrap` moves
the points, `Round` finds how the surface turns, `Binding` holds what a bind found, and `Nearest`
finds it. The change is `command::Deform::bind()` and the command
`app/deform/WrapCommands`. `store/internal/Bindings` saves a binding in blobs, in schema version 10.
Step 12 builds on these:

* **`Kind::wraps()` says that a kind is bound to a surface**, and `Deformer::binding` holds the
  bind, or null.
* **`deform::wrap::fitting()` says why a wrap does not fit.** The panel can show the reason beside
  the wrap, with a button that binds it again.
* **Only Modify > Wrap > Bind Again is on a menu.** A selection does not say which of two meshes is
  the surface, so making a wrap needs a field for it in the panel.
* **`evaluation::beneath()` gives a mesh's points before a place in its stack.** The game shape uses
  it too, and so now bends by a lattice that runs before the skin.

### Step 12 — The stack in the panels

* **The properties panel lists the stack**, with a row to reorder, switch, rename and remove each
  deformer, and fields for its values with their keys.
* **The outliner shows an item's deformers** beneath it, and a lattice as an item.
* **A menu adds each kind of deformer** to the selected meshes, and each gives an icon.

**State, 2026-12-28: done.** The rules are in
[Scene.md](../../editor/Scene.md#deformers-in-the-properties-editor) and
[Scripting.md](../../editor/Scripting.md#deformers). `control/deform/` has `StackRows` and
`LatticeRows`, which `control/PropertiesEditor` draws, and `Records`, which gives
`control/Outliner` a deformer's name, icon and eye. `Document::addDeformer()` in
`document/Deformers.cxx` adds a deformer to several meshes as one change, for the commands
`deform::add_blend_shape`, `add_skin` and `add_wrap` on the menu Modify > Add Deformer.

* **A skin has no section of its own.** `StackRows::refersTo()` draws what each kind refers to, and
  is the place for the one that step 16 of [JointsAndSkins](../JointsAndSkins.md) makes.

### Step 13 — The milestone's checks

* **The robot's antenna bends by a keyed lattice, and its face changes by a keyed blend shape.**
  The robot's example script builds both.
* **Cached playback of every frame of the shot equals evaluation from scratch**, on one thread and
  on many.
* **The shot renders** in the interactive view and from a batch, and its exports read back as
  ADR-0333 says.
* **The time of a frame's evaluation is measured**, cold, cached and on several threads, and
  recorded here.

**State, 2026-12-29: done.** `robot.ts` cuts the antenna into four
lengths, bends it and its tip by the lattice `Whip`, and narrows the head's visor by the blend shape
`Squint`. Auto key keys both at frames 1, 13, 37 and 49. The cases are in
`tests/scene/evaluation/ShotTest.cxx`, `tests/document/RobotFilesTest.cxx`,
`tests/render/RobotTest.cxx` and `tests/HeadlessTest.cxx`. `tests/support/Evaluations` holds what
the playback cases share.

* **A defect was fixed.** With auto key on, an edit back to the value the item itself holds keyed
  the value of the curve instead. `command::Key::Target` now takes the values to key, and
  `Keyed::record()` gives them.
* **The glTF export** has the face as the target `Squint`, and the antenna and its tip as fitted
  targets. **The USD export** has the face as a blend shape, and the points of the other two at each
  frame. Each matches the editor at all 49 frames.
* **OpenUSD drops the normals of a mesh it deforms**, unless
  `USDSKELIMAGING_ENABLE_NORMAL_COMPUTATIONS` is 1. `moya.exe` now sets it for itself, so the head
  of the USD export keeps its hard edges.
* **The Blender fixtures**, `blender_robot.glb` and `blender_robot.usda`, are made again from the
  new robot by `make_blender_robot.py`.
* **Not fixed**: a drag of a lattice's point under auto key, back to exactly the value the lattice
  holds, still sets no key. `command/lattice/Held.cxx` takes such a number as unmoved.

**Times**, in milliseconds a frame, on a machine of 16 threads. The build is `x64-Release`. Each
number is the middle of three runs' medians, and the range is of every sample. Other programs kept
the processors about 17% busy, and no other build ran. Cold is an evaluator that holds nothing, at
a frame that bends. New is the next frame of playback, and kept is one played before.

| Scene | Threads | Cold | New | Kept |
|---|---|---|---|---|
| The robot, 11 items | 1 | 0.106 (0.08 to 0.26) | 0.066 (0.06 to 0.12) | 0.008 (0.007 to 0.015) |
| | 4 | 0.147 (0.13 to 0.24) | 0.077 (0.07 to 0.10) | 0.008 (0.007 to 0.011) |
| | 16 | 0.298 (0.25 to 0.49) | 0.080 (0.07 to 0.11) | 0.008 (0.007 to 0.011) |
| The robot and 2,000 still groups | 1 | 4.30 (4.1 to 6.1) | 0.087 (0.08 to 0.10) | 0.025 (0.024 to 0.028) |
| | 16 | 4.88 (4.0 to 7.2) | 0.101 (0.09 to 0.14) | 0.027 (0.025 to 0.038) |
| 16 meshes of 10,000 points, bent by a lattice | 1 | 109 (105 to 177) | 106 (104 to 112) | 0.013 (0.013 to 0.014) |
| | 2 | 53.6 (52 to 67) | 56.4 (54 to 64) | 0.013 (0.013 to 0.015) |
| | 4 | 34.0 (27 to 40) | 30.7 (29 to 37) | 0.013 (0.012 to 0.017) |
| | 8 | 21.4 (18 to 26) | 22.3 (20 to 27) | 0.013 (0.012 to 0.014) |
| | 16 | 18.8 (15 to 21) | 18.5 (17 to 20) | 0.013 (0.013 to 0.025) |

* **Threads help a heavy scene and not a light one.** Sixteen are about six times as fast as one on
  the bent meshes. On the robot they are slower, by less than a fifth of a millisecond.
* **Still items cost little after the first frame.** Two thousand add about 4 ms to the first frame
  and 0.02 ms to each one after it.

### Step 14 — The documents

* **[Scene.md](../../editor/Scene.md)** states how the scene evaluates and what a deformer is.
  **[Animation.md](../../editor/Animation.md)** states the cache. **[Files.md](../../editor/Files.md)**
  states schema version 8 and what the exports write.
* **The user manual** gains a page on deformers, and its menus and bindings are current.
* **The changelog** has an entry for each change a user sees.
* **The roadmap** marks M6 done, and M7 and Cut-Out Authoring describe the tree as it then is.

**State, 2026-12-29: done.** The new page is `docs/manual/editor/Deformers.md`. It takes over the
two sections on deformers and lattices that `Scene.md` of the manual held.

* **The reference documents** already stated the deformers, the cache, schema version 10 and the
  exports, because each step wrote its own. This step corrected one rule in `Scene.md`,
  `Animation.md` and the comment of `Evaluator.h`: moving a mesh computes its shape again when a
  skin, a lattice or a wrap bends it. `Scene.md` also says what a kind of deformer tells of itself.
* **The schema version** is 10 and not the 8 this step names. Version 9 is
  [CutOutRigs](../CutOutRigs.md)'s, and 10 came with the wrap.
* **The manual** says that a blend shape's weight and a lattice's points can be keyed. `Commands.md`
  lists the commands that change one deformer. The menu page was compared with `data/vgui.json`, and
  the bindings with `data/mappings.json`.
* **The roadmap** marks M6 done. M7, CO1, the production suite and Cut-Out Authoring describe the
  tree as it is.
* **Left**: nothing. When this plan moves to `completed/`, M6's document moves to
  `docs/roadmap/completed/`, and the links to it follow.

---

## Outcome

Closed on 2026-12-29, with every step done. The editor's scene computes each item's results from the
results they depend on, and computes one again only when something it reads changes. A mesh item has
an ordered stack of deformers, each with a name, a switch and numbers that can be keyed. The kinds
are the blend shape, the lattice and the wrap, beside the skin of [JointsAndSkins](../JointsAndSkins.md).
The views, the picker, the interactive render, a batch and the RIB, glTF and USD exports all take the
deformed mesh. Frames are kept for playback and computed on several threads, with the result one
thread gives. The properties editor and the outliner show the stack, and a script runs every
operation on it.

* **How the milestone was held.** The robot example bends its antenna by a keyed lattice and narrows
  its visor by a keyed blend shape. Every frame of its cached playback equals evaluation from scratch,
  on any number of threads. It renders alike in a view, a batch and USD, and its exports read back.
* **What turned out differently.** Step 9 became two parts, the editor's blend shapes and then their
  import and export. The wrap saves each point's binding in a table of its own, so scene documents
  are at schema version 10 and not 8. A mesh is computed again when it moves and a skin, a lattice
  or a wrap bends it. Threads make a heavy scene about six times faster, and a light one slightly
  slower.
* **What was left open.** Two items, in [TODO.md](../../TODO.md): auto key may miss a lattice point
  dragged back to where it was held, and two classes find the nearest place on a mesh.
* **What the open plans hold.** A skin's own rows in the panels are step 16 of
  [JointsAndSkins](../JointsAndSkins.md).
