# Joints and Skins — Characters Rigged in the Editor

Drafted 2026-12-24 against `fa72ce137`. This plan takes up [milestone
7](../../roadmap/completed/m07-JointsAndSkins.md) of [the production suite
roadmap](../../roadmap/ProductionSuite.md). When it closes, the editor has joints as items and meshes
bound to them, with weights set by command, by a brush and automatically. Skins are read from glTF
and USD and written to both. A skinned mesh renders deformed in moya, from the editor and from a
USD stage. A demo poses the character as the editor does.

[CO1](../../roadmap/completed/co01-RigsInTheScene.md), the first milestone of [Cut-Out
Authoring](../../roadmap/CutOutAuthoring.md), needs joints as items, and its later milestones need
weights as named groups. Those come first here. [What blocks what](#what-blocks-what) says which
milestone can start after which step.

The plan starts from four accepted records:

* [ADR-0331](../../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md): the
  scene evaluates a graph of results, and each mesh item holds an ordered stack of deformers. A
  deformer moves points and never changes their numbering.
* [ADR-0332](../../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md): a joint
  is an item. Weights are named groups on the geometry, with any number to a point, and each mesh
  item maps its groups to joints. The editor translates these into the engine's skeleton.
* [ADR-0333](../../adr/editor/0333-editor-exports-bake-only-the-deformation-a-format-lacks.md): an
  export keeps each deformation the format can hold, and bakes the rest.
* [ADR-0105](../../adr/editor/0105-editor-animation-is-scalar-curves-on-item-properties.md):
  animation is scalar curves on item properties, so a joint is keyed as any item is.

---

## Terms

* **Group**: a name on a geometry, with a weight for each point in it.
* **Skin**: the deformer that moves a mesh's points with its joints.
* **Bind pose**: where the joints stood when a mesh was bound to them. A mesh in its bind pose is
  not deformed.
* **Rest pose**: where a joint stands when nothing poses it.
* **Influence**: one joint that moves a point, with its weight.

---

## What the survey found

The tree was read at `fa72ce137`, with step 6c of
[EvaluationAndDeformers](EvaluationAndDeformers.md) in progress and not committed.

**The graph is ready for a joint.** `PoseNode` and `PlacedNode` give an item's pose and world
matrix from its curves and its parent. A joint needs no more to be placed. A `Placed` is a node of
its own, so a joint beneath the mesh it bends makes no cycle.

**A deformer cannot read another item.** `deform::Kind::apply()` is given the item's geometry and
a map of numbers. A skin also needs the matrices of its joints and of its mesh. A lattice needs
the same way in, and step 10 of EvaluationAndDeformers says it adds one.

**A new kind of item changes many files.** `Item::Kind`, `Properties`, the codecs in `src/store`
and each `scene::Visitor` name every kind. The visitors are `WireframeVisitor`, `Picker`,
`SceneTranslator`, `RIBExportVisitor` and one in the tests, and every `visit` is pure.

**A geometry has no form for weights.** Each `brep::Attributes` layer holds one value of a fixed
type for each part. `copyPart()` and `blend()` carry a layer through every modelling operation.
Material slots are a list of names beside the layers, and are the nearest thing to groups.

**The renders and the views need nothing for a skin.** They take `Evaluation::shape()`, so a mesh
a skin has moved is drawn, picked whole and rendered.

**Both readers drop skins.** The glTF reader notes one and reads its mesh at rest, though the
joint nodes and their keys arrive as nodes. The USD reader makes one node of a skeleton with
several joints. It drops a stand-in skeleton that is there only for blend shapes. The neutral
scene has no record of a skin.

**The engine's skeleton is what a game plays.** `animation::Skeleton` holds each joint's rest pose
and inverse bind, and `palette()` makes the matrices of a pose. `Model::Influence` holds four
joints and weights that sum to one. The asset loader reads one skin and one set of four
influences.

**No demo draws a skinned model.** `api/render/realtime` skins in its lit and shadow passes, and
diorama draws static models alone. The cat of the milestone is not in the tree, and the editor's
example character is the robot.

**hdMoya reads no UsdSkel.** `moya/hydra` has no code for it. The OpenUSD build has
`usdSkelImaging` and `HdSiExtComputationPrimvarPruningSceneIndex`, which may present skinned
points to the delegate as plain points.

**The brush has nothing to build on.** `src/tool` has tools for picking, moving and cameras. No
event carries a pen's pressure.

**Several files are at the tree's limits.** A file may hold 1000 lines and a directory 15 headers.
`src/store`, `src/view`, `src/app`, `api/interchange` and `api/interchange/usd/internal` hold 15
headers each. These sources are near 1000 lines:

| File | Lines |
|---|---|
| `vertical3d/src/store/Scene.cxx` | 988 |
| `vertical3d/src/Controller.cxx` | 986 |
| `moya/hydra/Walk.cxx` | 983 |
| `api/interchange/gltf/internal/Writer.cxx` | 977 |
| `vertical3d/src/document/Document.cxx` | 971 |
| `api/interchange/usd/internal/Writer.cxx` | 943 |
| `api/interchange/usd/internal/Reader.cxx` | 934 |
| `api/interchange/gltf/internal/Reader.cxx` | 914 |

A step that adds to one of these puts its code in a file of its own, in a subdirectory where the
directory is full.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0334 | Where a joint's rest pose and a skin's bind pose are kept | [1](#step-1--the-record-rest-and-bind-poses) |
| 0335 | The form weights take on a geometry | [2](#step-2--the-record-weights-on-a-geometry) |
| 0336 | How a skin blends its joints | [6](#step-6--the-skin) |
| 0337 | How weights are made automatically | [7](#step-7--automatic-weights) |
| 0352 | What a blend shape that runs after a skin is exported as | [13](#step-13--skins-exported) |

The owner chose 0334 and 0335 on 2026-12-24, 0336 and 0337 on 2026-12-26, and 0352 on
2026-12-27. Each step lists its record's options and criteria. The step researches how established
tools make the choice, and the owner chooses before the record is drafted.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-rest-and-bind-poses) | The record: rest and bind poses | `docs/adr` | **0334** | done |
| [2](#step-2--the-record-weights-on-a-geometry) | The record: weights on a geometry | `docs/adr` | **0335** | done |
| [3a](#step-3--joints-as-items) | Joints in the scene and the document | `src/scene`, `src/store`, `src/command`, `src/app` | 0332, 0334 | done |
| [3b](#step-3--joints-as-items) | Joints drawn and picked as bones | `src/view`, `src/tool`, `src/manipulator` | — | done |
| [4](#step-4--weight-groups-on-a-mesh) | Weight groups on a mesh | `api/brep` | 0335 | done |
| [5](#step-5--weight-groups-in-the-document) | Weight groups in the document | `src/store`, `src/command`, `src/app` | 0335 | done |
| [6a](#step-6--the-skin) | The skin evaluated | `src/scene` | **0336**, 0331, 0332, 0334 | done |
| [6b](#step-6--the-skin) | The skin saved, and the commands that bind | `src/store`, `src/command`, `src/app` | 0332, 0334 | done |
| [7a](#step-7--automatic-weights) | The record, and weights made from a mesh and joints | `docs/adr`, `api/brep` | **0337** | done |
| [7b](#step-7--automatic-weights) | Commands that bind and weigh with them | `src/command`, `src/app` | 0337 | done |
| [8a](#step-8--the-weight-brush) | Strokes by command, and weights as colours | `src/command`, `src/app`, `src/view` | — | done |
| [8b](#step-8--the-weight-brush) | The brush in the views | `src/tool`, `src/view`, `src/app` | — | done |
| [9](#step-9--joint-tools) | Joint tools | `src/tool`, `src/command`, `src/app` | 0334 | done |
| [10](#step-10--skins-in-the-neutral-scene-and-gltf) | Skins in the neutral scene and glTF | `api/interchange`, `api/interchange/gltf` | 0332 | done |
| [11](#step-11--usdskel) | UsdSkel | `api/interchange/usd` | 0332 | done |
| [12](#step-12--skins-read-into-the-editor) | Skins read into the editor | `src/scene/exchange`, `src/command` | 0332, 0334, 0336 | done |
| [13](#step-13--skins-exported) | Skins exported | `src/scene/exchange`, `api/interchange` | 0333, 0336, **0352** | done |
| [14](#step-14--the-skin-as-a-game-plays-it) | The skin as a game plays it | `src/scene`, `src/view`, `src/app` | 0332 | done |
| [15](#step-15--hdmoya-reads-usdskel) | hdMoya reads UsdSkel | `moya/hydra` | — | done |
| [16](#step-16--joints-and-skins-in-the-panels) | Joints and skins in the panels | `src/control` | — | done |
| [17a](#step-17--a-demo-poses-the-cat) | The cat, made by a script | `data/scripts/examples` | — | done |
| [17b](#step-17--a-demo-poses-the-cat) | A demo poses the cat | `demos/diorama`, `api/render/realtime` | — | done |
| [18](#step-18--the-milestones-checks) | The milestone's checks | `tests` | — | done |
| [19](#step-19--the-documents) | The documents | `docs` | — | done |

Paths without a root are under `vertical3d/`.

## What blocks what

```
1 ADR ──> 3 Joints ──┬──> 9 Joint tools ─────────────────────────────────┐
                     │                                                   │
2 ADR ──> 4 Groups ──┴──> 5 Document ──> 6 Skin ──┬──> 7 Automatic ──────┤
                                                  ├──> 8 Brush ──────────┤
                                                  ├──> 14 As a game ─────┤
                                                  ├──> 16 Panels ────────┼──> 17 Demo ──> 18 Checks ──> 19 Documents
10 glTF ──> 11 UsdSkel ───────────────────────────┼──> 12 Import ────────┤
                                                  └──> 13 Export ────────┤
15 hdMoya ───────────────────────────────────────────────────────────────┘
```

* **Steps 3, 6, 8 and 17 are two parts each**, and each second part needs its first. Step 5 needs
  only step 4, and step 6a needs 3a and 5. Only step 9 needs 3b.
* **Steps 1, 2 and 15 depend on nothing.** Step 4 needs only record 0335.
* **Steps 3a and 5 both change `src/store`**, so they take turns, and joints go first.
* **Step 6 is the first that moves a point.** Step 6b goes before step 7, 8, 12 or 16, which bind
  meshes by its commands or save what it saves. Step 14 needs only 6a.
* **Step 10 needs no record of this plan and no step.** A joint there is a node, and an influence
  is a number beside it. Step 11 follows it, since it fills the same records.
* **Three steps need a step of [EvaluationAndDeformers](EvaluationAndDeformers.md).** Step
  13 needs its 6c, and step 16 its 12. Step 18 needs its 7 and 8 for the check of cached playback.
* **Steps 12 and 13 need steps 6, 10 and 11.** They change different files of
  `src/scene/exchange`, but step 13's round trips read through step 12, so 12 goes first.

**What Cut-Out Authoring can start, and after which step:**

| Milestone | After |
|---|---|
| CO1, rigs in the editor's scene | [Step 3a](#step-3--joints-as-items). Its weighted mesh attachments also use [step 5](#step-5--weight-groups-in-the-document) |
| CO2, images in, and CO3, meshes from images | CO1 |
| CO4, weights | [Step 7](#step-7--automatic-weights) and [step 8](#step-8--the-weight-brush), with CO3 |
| CO5, keys a rig needs | CO1 |
| CO6, constraints, live | [M8](../../roadmap/production/m08-ConstraintsIkAndClips.md), which needs [step 14](#step-14--the-skin-as-a-game-plays-it) |

CO1 to CO5 wait for nothing after step 8, so steps 1 to 8 go before the rest where
the two compete for a turn. CO1 has a plan of its own, and that plan adds what a 2D
joint needs beyond step 3.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each step builds the objects of the files it
  changes in the `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass for a step in the
  editor. A step in `api/brep`, `api/interchange`, `moya/hydra` or diorama runs that directory's
  suites. Each step with code adds cases, and `failsfirst.ts` is run on the branch before it is
  pushed.
* **A scene with no joint is unchanged.** Its evaluations, reference renders and exports are the
  same as before the plan.
* **Old documents.** A document written before a step reads after it, and evaluates as it did.
* **A script and a menu agree.** Each new command run from a script and from the command table
  gives the same scene and the same history.
* **The engine is the oracle.** Where a skin has four influences or fewer, its points equal those
  `animation::palette()` gives, within float error.
* **Real files.** The readers are held to files Blender 5.3 exported, made by a generator script
  beside the fixtures. What the writers make is read back by Blender through `read_exports.py`.

---

## Working beside the open plans

### EvaluationAndDeformers

Its steps 6c to 14 run beside this plan. The two change these files, so no two steps in one row
run at once:

| Files | Here | There |
|---|---|---|
| `src/scene/evaluation/`, `src/scene/Scene.h` and `.cxx` | 3, 6 | 7, 8, 9, 10, 11 |
| `src/scene/deform/Kind.h`, `src/scene/node/StackNode`, `ShapeNode` | 6 | 8, 9, 10, 11 |
| `src/scene/Properties`, `src/scene/Visitor.h` and each visitor | 3 | 9, 10 |
| `src/store/` | 3, 5, 6 | 9, 10, 11 |
| `src/scene/exchange/`, `src/document/Document` | 12, 13 | 6c, 9 |
| `src/tool/`, `src/view/` | 3b, 8, 9, 14 | 10 |
| `src/app/`, `src/Controller.cxx`, the menus and `data/mappings.json` | 3, 5, 6, 7, 8, 9, 14 | 9, 10, 11, 12 |
| `src/control/` | 16 | 7, 12 |
| `api/brep/Attributes`, `Operations` | 4 | 9 |
| `api/interchange/` with its glTF and USD libraries | 10, 11 | 6c, 9 |
| `data/scripts/examples/`, `docs/editor/`, the user manual | 17, 19 | 13, 14 |

`vertical3d/CMakeLists.txt` and `vertical3d/tests/CMakeLists.txt` list every source, and each step
that adds a file edits them. Two steps that both add editor files therefore take turns. Each step
also writes its own section of `docs/editor/`, and names the section in its state note.

* **What can start now, beside step 6c**: steps 1, 2 and 15. Step 4 can follow 0335 at once. It
  changes the Meshes section of `docs/editor/Scene.md`, and leaves that edit until 6c is
  committed.
* **What goes well together after 6c**: steps 10 and 11 here with 7, 8, 10, 11 and 12 there. Step
  4 here goes with any step there but 9.
* **What a deformer may read is built once.** Step 6 here and step 10 there both need a deformer
  to read other items. The one that starts first builds it as [step 6](#step-6--the-skin)
  describes, and the other uses it.
* **hdMoya reading UsdSkel is this plan's**, in [step 15](#step-15--hdmoya-reads-usdskel). That
  covers blend shapes as well as skins, since both come from UsdSkel through the same scene
  indices. Step 9 there writes blend shapes to USD and leaves how moya reads them to step 15.
* **Step 16 follows step 12 there**, which gives the properties panel its list of deformers.

### The rest

* **[MacosHomebrew](../MacosHomebrew.md)** changes the editor's render process and controller in its
  steps 8 and 11, and `api` in step 6. Steps 3, 6 and 8 here do not run beside those.
* **[MoyaOptix](../MoyaOptix.md), [MoyaGpuReleases](../MoyaGpuReleases.md) and
  [CiPackagesAndTiers](../CiPackagesAndTiers.md)** share no source with this plan. Step 15 changes
  `moya/hydra` alone.
* **Numbers.** This plan takes ADR-0334 to ADR-0337. A schema version, or a kind's type version,
  is the next free one when the step that needs it starts. The step names it in its state note.
* **Each commit names its paths**, with `git commit -- <paths>`.

---

### Step 1 — The record: rest and bind poses

ADR-0332 makes a joint an item. It does not say what a joint holds beyond a placement, or where
the matrices that undo the bind pose are kept. The options:

* **The placement is the pose, and each skin keeps its joints' matrices at the bind**, as Maya's
  skin clusters do. A joint holds nothing new. Two meshes can be bound at two poses.
* **A joint holds a rest pose, and its placement is measured from it**, as Blender's pose bones
  are. Clearing the placement returns to rest. A joint's keys then mean something other items' do
  not.
* **The root of a skeleton holds the rest and bind poses of every joint beneath it**, as UsdSkel's
  `Skeleton` prim does. One bind serves every mesh. A joint added or moved changes a record
  elsewhere.

The criteria:

* what an artist does after binding: adding a joint, moving one without moving the mesh, returning
  to the bind pose
* what a joint's curves mean, and whether the graph editor and auto key work unchanged
* what survives a round trip: glTF has inverse binds for each skin, UsdSkel a bind and a rest pose
  for each skeleton, and `animation::Skeleton` one rest and one inverse bind for each joint
* what a 2D rig needs, where the setup pose is what a slot, a deform and a skin all start from

The record also settles:

* **Whether a 2D joint is a kind of item of its own or a joint that is told it lies in a plane.**
  Cut-Out Authoring adds the 2D joint's shear and what it inherits, and this step says where they
  go.
* **Which axis of a joint runs along its bone, and whether the joint has a length.** `rig::Joint`
  has a length and `Skeleton::Joint` has none.
* **What a skeleton is**: every joint beneath one root, or a set a skin names.

**State, 2026-12-24: the owner chose option A, and
[ADR-0334](../../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md)
records it.** The scene section of
`docs/editor/Scene.md` states its rule once step 3a is built. The options:

* **A. The joint holds a rest, its keys are measured from it, and each skin keeps its bind.**
  Zero means at rest. A rig changed after it is animated keeps its animation. A
  joint's numbers say how far it is from rest, where a group's say where it stands. Spine does this.
* **B. As A, with keys that say where the joint stands.** They mean what every other item's mean and
  pass through files unchanged. A changed rest does not reach the keys. Godot 4 does this.
* **C. No rest, and a bind on each skin.** A cut-out figure made of image parts has no skin, so it
  has no setup pose.
* **D. The top of the skeleton holds every joint's rest and bind**, as UsdSkel does. It cannot hold
  two meshes bound at different poses, and adding a joint edits another item.
* **E. The joint's own values are the rest, and only keys pose it.** Posing without a key changes
  the rest, unless a mode says which is edited. Rive does this.

What option A means in detail:

* **The rest applies part by part.** Translations add along the parent's axes, the rotation follows
  the rest's, and scales multiply. A 2D angle and shear add. A rest scale of zero is refused.
* **Each skin keeps one matrix for each joint**, from the mesh's space to the joint's at the bind.
* **A command takes the current pose as the rest.** The animation follows it, or a second form
  measures the keys again and keeps the motion.

Too small for the owner, and settled by the step:

* **A 2D joint is a kind of its own**, and shares a base class with the 3D joint for the rest and
  the length. Its numbers are x and y translation, one angle, x and y scale and x and y shear. What
  it inherits is a choice beside them. Cut-Out Authoring adds the shear and the choice. Step 3 adds
  the base class and the 3D kind.
* **A joint has a length, which is not keyed.** A 2D bone runs along +x. A 3D joint stores which of
  its six axis directions its bone runs along, +x for a new one. An import takes the length from the
  distance to a child, or from the parent for a last joint.
* **A skeleton is worked out and not stored.** It is every joint beneath one topmost joint. A skin
  may name joints of several, and an export writes them as one.

What was found:

* **Spine** stores keys measured from the setup pose, and each mesh keeps its own bind.
* **Blender 5.3** shows a bone at rest as zeros. One key of 30 degrees followed the bone when its
  rest was turned. It has one bind for an armature: of two skins with different binds in a glTF
  file, one stood up to 0.2 off on a mesh one unit wide.
* **Maya** gives a joint an orient beside its rotation, and its skin cluster holds the binds.
* **Godot 4's** pose includes the rest, and its manual warns that animations then depend on
  matching rests. Godot 3 measured from the rest.
* **UsdSkel** has a bind and a rest for each joint, any number of roots, and no length or axis.
* **Angles.** From a rest turned 90 degrees about y, a swing of 10 degrees about z reads as
  (90, 80, 90) in absolute angles and as (0, 0, 10) from the rest.

What follows for later steps:

* **USD**: two meshes bound at two poses need two `Skeleton` prims that share one `SkelAnimation`.
* **The engine**: a game sees only the first of two binds, which step 14 has to note.
* **Cut-out rigs**: `rig::attachment::Vertices` holds points at the setup pose alone. A mesh bound
  at another pose was off by 0.04 to 0.08 of a bone's length, so Cut-Out Authoring has to give
  those points a bind.
  [Step 6 of CutOutRigs](CutOutRigs.md#step-6--points-with-a-bind) does so.
* **Placing a joint by value**: ADR-0219's command takes values in the parent's space or the
  scene's, and a joint's own numbers are in neither. Step 3a has to say what the command sets on a
  joint.

### Step 2 — The record: weights on a geometry

ADR-0332 has named groups with any number to a point. This record says how a `BRep` holds them,
and says whether it amends
[ADR-0294](../../adr/editor/0294-editor-a-mesh-holds-named-attributes-on-its-parts.md). The options:

* **A list for each point of the groups it is in and their weights**, beside a list of the groups'
  names, as Blender holds vertex groups and the mesh holds its material slots.
* **A `Float` point layer for each group.** Every operation carries it already. A character with a
  hundred joints has a hundred layers, nearly all zeros.
* **Fixed-width arrays of joints and weights**, as UsdSkel's primvars are. They are compact and
  close to what files hold. One point with many influences widens every point.

The criteria:

* what each operation of `api/brep` has to do, and how `blend()` mixes two points' groups
* the time and memory of a mesh of 50,000 points and 100 groups, for a skin at each frame, a brush
  stroke, an undo and a save
* what a rename, a reorder and a removed group cost
* how a group reads to a script and in a panel

The record also settles whether the weights held for a point always sum to one, or are made to
when they are read, and what a point in no group does.

**State, 2026-12-24: the owner chose option A, and
[ADR-0335](../../adr/editor/0335-editor-weights-are-an-attribute-listing-each-points-groups.md)
records it.** The Meshes section of
`docs/editor/Scene.md` states its rule once step 4 is built. The options:

* **A. One point attribute whose value is a list of groups and weights.** The names are
  a list beside it, as material slots are. Every operation carries it as it carries UVs. Code that
  reads attributes as plain numbers has to know the new kind. Unreal has this form.
* **B. The same lists, held beside the attributes.** It is as fast and as small, and each operation
  needs a second path for weights. It amends ADR-0294. Blender has this form.
* **C. One number attribute for each group.** Operations need nothing new. It takes 20 MB for 100
  groups and skins 5 to 7 times slower.
* **D. The same number of influences for every point.** One point with many widens every point.
  USD's files have this form.
* **E. Each group lists its points.** It is the smallest. A brush dab is 14 times slower, and it
  amends ADR-0294. FBX has this form.

What was found and settled:

* **Option A does not amend ADR-0294.** It adds a type and that type's rule for blending.
* **A fifth option was added**, a list for each group, as FBX files have.
* **Measured** at 50,000 points, 100 groups, a mean of 4 influences and one point with 12, on one
  thread:

  | | A, B: a list for each point | A, B: one flat array | C | D | E |
  |---|---|---|---|---|---|
  | Memory, MB | 2.8, about 3.6 with the heap's | 1.8 | 20 | 4.8 | 1.6 |
  | Skin, ms a frame | 0.8 | 1.0 | 5.3 to 7.3 | 1.6 | 0.7 |
  | Dab on 2,000 points, ms | 0.15 | 0.75 | 0.13 | not run | 2.1 |
  | Copy for undo, ms | 3.0 | 0.2 | 5 | 0.7 | 0.05 |

* **Weights are stored as set, and divided by their sum when read.** The sum is over the groups the
  item maps to a joint the scene has. Commands and the brush keep a point's sum at one.
* **A new point mixes its sources' lists**: it is in every group any of them is in, and a group
  one of them is not in counts as 0 for that one.
* **A point in no mapped group is not moved by the skin**, as in Blender 5.3.
* **A weight is above 0 and at most 1**, and setting 0 takes the point out of the group. A list is
  in group order. Group names are unique among groups alone. A mesh has one set of weights.
* **Renaming a group changes each item's map from group to joint too.**
* **Memory holds a list for each point, and a save writes flat arrays.**
* **For steps 4 and 5**: code that visits every type of attribute has to take or skip the new one.
  That is `Attributes`, `Layer` and `Builder` in `api/brep`, `MeshCodec`, `Triangles`, `Exporter`
  and `Importer`.
* **For steps 11 and 13**: OpenUSD does not normalise when it skins, and puts a point with no weight
  at the origin. A writer normalises, and gives such a point a joint that stays with the mesh. Step
  10 has to check what glTF asks of such a point.
* **Sources**: OpenUSD's
  [skinning code](https://github.com/PixarAnimationStudios/OpenUSD/blob/release/pxr/usd/usdSkel/utils.cpp),
  Houdini's [capture weights](https://www.sidefx.com/docs/hdk/_h_d_k__geometry__capture.html), and
  Blender's `armature_deform.cc`. Blender's wish to make its groups attributes was read in a
  summary alone.

### Step 3 — Joints as items

**3a. In the scene and the document.**

* **A joint is a kind of item**, `item::Joint`, holding what record 0334 says. It takes its name,
  id, parent, curves, undo and visibility from `Item`.
* **It is evaluated by the nodes every item has.** Any item may be its parent, and it may hold any
  item, so a hat is parented to a head.
* **`create::joint` makes one**, beneath the selected joint if there is one, from the menu, the
  command table and a script.
* **The document saves it.** The scene's codecs move into a subdirectory first, since `src/store`
  is full. An older build refuses a document with a joint, as it does any kind it lacks.
* **The visitors that make pictures skip it**: `RIBExportVisitor` and `SceneTranslator`.
* **An export writes a joint as a node** and an import still reads one as a group, until steps 12
  and 13.
* **It is drawn and picked as a group's glyph** until 3b.

Cases create, parent, key, undo and save a chain of joints. They hold a posed chain's world
matrices to `animation::Skeleton`'s, for each rotation order. CO1 can start once 3a is
committed.

**State, 2026-12-24: 3a is done, and Cut-Out Authoring can start.** The rules are under Joints in
`docs/editor/Scene.md`.

* **Files.** `Bone` and `Joint` are in `src/scene/item`, `JointCodec` in `src/store/codec`, where
  every codec now is, and `Rest` and `Rekeyed` in `src/command`. The commands are in `src/app/rig`,
  and `Document`'s part is `src/document/Joints.cxx`. The visitors, the outliner and the exporter
  gained a case each.
* **`transform::place` on a joint** sets where it stands in its parent's space or the scene's, and
  keeps its rest. ADR-0219 holds as it is. `edit::set` sets the joint's own numbers.
* **A new parent, or a group, changes a joint's rest** and leaves its pose and its keys alone.
* **`joint::rest` takes the pose as the rest**, keeping the keys or the motion. No menu has it, and
  nothing yet sets a joint's length or axis but a document.
* **For Cut-Out Authoring**: `item::Bone` is the base class a 2D joint shares, with a rest and a
  length. `asBone()` lists the kinds that are bones. A rest is a `type::Transform`, so the 2D kind
  adds its own shear.
* **For 3b**: `src/manipulator/Target.cxx` reads `Pose::placement` as where an item stands in its
  parent. For a joint with a rest that is `Pose::stands()`, and what it writes back has to go
  through `item::fromRest()`. Until then a turn, a pivot or the local axes of
  such a joint are wrong in the views.
* **For step 16**: the properties editor shows a joint's own numbers under Transform, and has
  nothing for its rest, length and axis. The outliner shows it with a group's icon.

**3b. As bones.**

* **A joint is drawn as a bone**: a glyph at the joint, and a shape to each child joint. Joints
  draw over the meshes they are inside, with a switch in the view's overlay. The picker picks a
  bone.
* **The manipulators move, turn and scale it.** Turning a joint turns what is beneath it.

Cases pick a bone through a mesh, by its glyph and by its shape, and turn one with the
manipulator.

**State, 2026-12-24: 3b is done.** The rules are under Joints and Display flags in
`docs/editor/Scene.md`, and in `docs/editor/PickingAndManipulators.md`.

* **Files.** `Figure` and `Figures` are in `src/view/bone`, and the wireframe and the picker both
  use them. `manipulator::Target` keeps each item's rest beside its placement. The switches
  changed `ViewPort`, `src/app/ViewCommands.cxx`, `src/control/chrome/Area.cxx` and
  `data/vgui.json`.
* **There are two switches**, both on at the start: `view::show::joint` shows joints, and
  `view::show::joint_in_front` draws and picks them over the meshes. Each view has its own.
* **A bone belongs to the joint it starts at**, and runs to the nearest joint beneath, past a group
  between them. A joint with no shown joint beneath it draws its own length and axis.
* **For Cut-Out Authoring**: `Figures::enter()` takes an id, a world matrix and a tip, so a 2D joint
  calls it as `Joint` does.
* **For step 9**: a joint that has joints beneath it does not draw its own `tip()`, so a tool that
  sets a length has to show it.
* **Not checked**: the editor was not opened to look at the bones.

### Step 4 — Weight groups on a mesh

`api/brep` gains weights in the form record 0335 chooses.

* **Every operation carries them**: split edge, split face, extrude, inset and merge, by the rules
  each has for point values. A snapshot restores them, and `validate()` checks them.
* **Groups are named.** They are added, renamed, reordered and removed, and a name is unique in
  the mesh.
* **The arithmetic of weights is here**, as functions of a mesh, a set of points and a set of
  groups that are locked:
  * set, add and scale the weights of a group
  * normalise a point's weights, leaving locked groups as they are
  * keep the largest few influences of each point
  * drop weights below a limit
  * smooth weights along the mesh's edges
  * mirror weights across a plane, from one group to its named opposite
* **Copying weights between meshes** takes each point's from the nearest place on another surface.

Cases run each operation on a weighted mesh and check each point's groups, and hold each function
to worked examples. The limit of influences and the normalising are what the glTF writer and the
preview use, so all three agree.

**State, 2026-12-24: done.** `v3dtest_brep` and `v3dtest_vertical3d` pass. The rules are in the
Weights part of the Meshes section of `docs/editor/Scene.md`.

* **Files.** The code is in `api/brep/weight/` and its cases in `api/brep/tests/weight/`.
  `Attributes`, `Layer`, `BRep` and `Operations` in `api/brep` changed as well. In the editor,
  `MeshCodec`, `Triangles` and `Exporter` skip the new type, and `Importer` needed no change.
* **For step 5**:
  * `MeshCodec` leaves weights out of a save and does not read them, and the names of the groups are
    not saved either.
  * `command::Attribute` keeps a mesh's attributes for an undo and not its groups, so a command that
    adds, removes or orders groups has to keep both.
  * `set()`, `add()` and `scale()` leave a point's sum as it falls. A command calls `normalize()`
    after them with the group it changed among the locked ones.
  * A file's attribute that is named `weights` and holds numbers makes the functions that change
    weights refuse the mesh. `Importer` can number such a name, as it does the other names
    `api/brep` defines.
* **For step 8**: every function gives one amount to all its points. A brush with a falloff calls
  `set()` for each point, and `smooth()` needs a strength for each.
* **For step 9**: `weight::oppositeOf()` turns the side in a name.
* **For steps 10 and 14**: `weight::largest()` and then `weight::normalized()` give the influences a
  format of four holds.

### Step 5 — Weight groups in the document

* **The scene document saves the groups** with the geometry they are on. An older geometry reads
  with none.
* **Each function of step 4 is a command**, with undo, for the selected points or all of them,
  from a script or the command table. The menu has those that need no number.
* **Make Unique and shared geometry** follow the rules slots do. A group belongs to the geometry,
  so every item that shows it sees a change of weight.
* **The selection can come from a group**: the points in it, and the points in none.

Cases cover undo, saving, migration, two items that share a geometry, and a script that sets a
mesh's weights whole.

**State, 2026-12-26: done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass. The rules
are in the Weights part of the Meshes section of `docs/editor/Scene.md`, and the commands in the
Weights section of `docs/editor/Scripting.md`. `Files.md` has the written form.

* **Files.** `store/codec/MeshCodec`, `command/weight/`, `app/rig/WeightCommands`,
  `document/Weights.cxx`, `data/vgui.json` and `data/scripts/editor.d.ts`. The cases are in
  `tests/store/WeightsTest`, `tests/command/weight/` and `tests/app/rig/WeightCommandsTest`.
* **A geometry is at version 4.** The mesh kind and the schema keep their versions.
* **A command keeps each point's sum at one**, as Blender's auto-normalise does, unless a script
  gives `normalize` as false. The group that was changed gives way only where the point's other
  groups cannot take the difference.
* **Which groups are locked is an argument of each command.** Nothing stores it, nor which group is
  chosen. Steps 8 and 16 decide where those are kept.
* **For step 6**: a skin's map from groups to joints has to follow a rename and a removal of a
  group. `command::weight::renameGroup()` and `removeGroup()` make them, for every item that shows
  the geometry.
* **For step 8**: `command::weight::Change::make()` makes a change from any edit of a copy of the
  mesh, and `Document::weigh()` does it.
* **Still open from step 4**: `Importer` does not number a file's attribute that is named `weights`
  and holds numbers.
* **Not checked**: the editor was not opened to look at the menus.

### Step 6 — The skin

First the record. **ADR-0336** says how a skin blends its joints. The options:

* **Linear blending alone.** The engine's shaders, glTF and most games do this. A joint that
  twists far pinches the mesh.
* **Linear, with dual quaternions as a choice on each skin.** A twist keeps its volume, and a bend
  can bulge. UsdSkel can name either. glTF has only linear, so the export has to bake the other or
  change the shape.
* **Both, with a weight on each point that mixes them**, as Maya offers. It is the most an artist
  can ask, and no format holds the mix.

The criteria are what a game shows, what each format holds, how a joint's scale and shear blend,
what the export has to bake, and the shapes the cat's shoulders and tail need.

**State, 2026-12-26: the owner has chosen, and
[ADR-0336](../../adr/editor/0336-editor-a-skin-blends-linearly-or-by-dual-quaternions.md) records it.**
A skin blends linearly by default, and each skin can choose dual quaternions. glTF gets a dual
quaternion skin as a linear one, with a note of the greatest distance between the two shapes, which
amends ADR-0333.

* **Each tool's choices:**

  | Tool | How a skin blends |
  |---|---|
  | Maya, Houdini | linear, dual quaternions, or a mix by a value on each point |
  | Blender 5.3 | linear, or dual quaternions for the whole modifier. A second modifier with a mask can mix them |
  | OpenUSD | linear or dual quaternions, named on each mesh. The schema has no mix |
  | glTF, Godot, three.js, the engine | linear alone |
  | Unreal | its default deformer graphs are linear |

* **What exporters do with what a format lacks.** Maya's USD writer names a mixed skin dual
  quaternion. Blender's glTF writer never reads the setting, and writes a linear skin. Neither
  says so.
* **Scale and shear.** OpenUSD splits each joint's matrix into a rigid motion and the rest. It
  blends the rest linearly and the motion by dual quaternions, so a scaled or sheared joint works
  in both methods. A skin here has to split it the same way to match `BakeSkinning`.
* **The shapes**, measured on a tube with two joints whose weights ramp smoothly. The number is
  the least area of a cross-section, where 1 is the tube at rest. Dual quaternions keep 1 in each
  row, and in a bend that fullness is the bulge.

  | Turn | Twist, linear | Twist, linear, two twist joints added | Bend, linear |
  |---|---|---|---|
  | 45 degrees | 0.85 | 0.98 | 0.92 |
  | 90 degrees | 0.50 | 0.93 | 0.71 |
  | 120 degrees | 0.25 | 0.88 | 0.50 |

  A tail of many joints turns little at each, so either method suits it. A shoulder that twists
  far needs dual quaternions or twist joints.
* **The choice has a second part.** ADR-0333 bakes what a format lacks, so a dual quaternion skin
  would reach glTF as fitted targets, and a game could not pose it. The owner chose to write it as
  a linear skin instead.
* **What the choice adds**: the method in the neutral scene and in USD, which steps
  [12](#step-12--skins-read-into-the-editor) and [13](#step-13--skins-exported) have. hdMoya
  renders both methods already.

Then the code, in two parts.

**6a. The skin evaluated.**

* **A skin is a deformer of the stack**, so an artist orders it among the others. `Scene::kinds()`
  gains it.
* **A deformer can declare other inputs.** `deform::Kind` says which results of which items it
  reads, `Evaluator::putDeformers()` declares them, and `apply()` is given them. A kind never
  holds a scene or an item. A reference that would make a cycle is refused, and the reason names
  the items.
* **The item maps each group to a joint** by the joint's document id, and keeps the bind pose
  where record 0334 says.
* **The points come out in the mesh item's own space**, whatever moves the item. Moving the mesh
  and its joints together changes nothing.
* **A joint the scene does not have** leaves its group's share to the point's other joints.

**6b. The skin saved, and the commands that bind.**

* **The document saves a skin**: its map, its settings and its bind pose where the item holds it.
* **Commands bind, unbind and bind again**, and map a group to a joint. Binding makes a group for
  each joint, and gives each point wholly to its nearest joint until [step
  7](#step-7--automatic-weights).
* **Removing a joint** leaves its group with no joint, and the command says which skins it leaves
  so. Undo puts the map back.

Cases of 6a:

* A mesh in its bind pose is undeformed.
* A posed one matches `animation::palette()`.
* Two items of one geometry follow two skeletons.
* A joint sits beneath the mesh it bends.
* A frame that moves no joint keeps the shape's revision.
* The skin runs before and after another deformer.

**State, 2026-12-26: 6a is done.** `v3dtest_vertical3d` and
`v3dtest_vertical3d_device` pass. The rules are under Deformers and Skins in
`docs/editor/Scene.md`.

* **Files.** `Skin`, `Skinning`, `Split`, `Motion`, `Reference` and `Kind.cxx` are new in
  `src/scene/deform`. `Kind`, `Deformer`, `ShapeNode`, `Evaluator`, `Scene` and `Deformation`
  changed. The cases are in `SkinTest.cxx` and `ReferenceTest.cxx` in `tests/scene/deform`, with one
  in `ExportDeformedTest.cxx`.
* **The map and the bind are on the deformer**, in `Deformer::skinning`, so a mesh with two skins
  has two of each.
* **Dual quaternions are held to numbers `BakeSkinning` gave** in Blender 5.3, for joints that are
  turned, scaled and sheared.
* **For 6b**:
  * `Scene::deformers()` takes a bound stack. `Scene::bendable()` gives the reason for a refusal.
  * A save writes a skin with no binds and no method, so it has to be saved before a command binds.
  * Nothing checks that a bind names a joint, a group of the geometry, a group once, or a finite
    matrix. The commands and the codec have to.
  * `command::duplicate()` leaves a copied skin on the original joints, where a copied figure's mesh
    follows the copies.
  * `deform::add` already makes a skin, which follows nothing.
  * Removing or renaming a weight group leaves a bind that names a group there is not. The skin
    skips it.
* **For step 13**: an export leaves a skin out with a note, in `Deformation::run()`, since it does
  not evaluate the scene. A USD file matches a dual quaternion skin with scaled joints only when the
  skeleton's origin is the mesh's, so the writer puts it there or the export notes the difference.
* **For step 14**: the greatest distance between the two methods needs the shape with each. A skin
  is a value, so a copy of the stack with the other method gives it.
* **For EvaluationAndDeformers' steps 10 and 11**: `Kind::references()` names another item's world
  matrix or shape, and `Given::found` holds them. The kind says which item from its deformer, so a
  lattice needs a field on `Deformer` for the item it names.
* **Left**: nothing.

Cases of 6b save a skin and read it back, bind and unbind with undo, and remove a joint that a
skin follows.

**State, 2026-12-26: 6b is done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass. The
rules are under Binding a skin in `docs/editor/Scene.md`, the commands in the Skins part of
`docs/editor/Scripting.md`, and the written form in `docs/editor/Files.md`.

* **Files.** New are `src/command/skin/`, `src/app/deform/SkinCommands`, `src/document/Skins.cxx`
  and `src/scene/deform/Skinning.cxx`. `store/internal/Deformers`, `command/weight/Change` and
  `Groups`, `command/Remove` and `command/Duplicate` changed. The cases are in
  `tests/command/skin/SkinTest`, `tests/store/internal/SkinsTest` and
  `tests/app/deform/SkinCommandsTest`.
* **A deformer is at version 2.** The schema keeps its version. A bind is a group, a joint and
  twelve numbers.
* **The commands are `deform::bind`, `deform::unbind`, `deform::map_group` and
  `deform::skin_method`.** `skin::*` is left for the skins of a cut-out figure.
* **`deform::bind` on a skin that is bound binds it again.** It takes the pose shown, and keeps the
  weights.
* **An unbound skin stays in the stack.** `deform::remove` takes it out.
* **A skin follows 3D joints alone.**
* **For step 7**: a point that is in none of the skin's groups goes to the nearest joint, in
  `assign()` in `command/skin/Change.cxx`. `skin::Bones` gives the distance to a joint's bones. The
  groups the skin does not bind keep their weights, since another item may follow them.
* **For step 9**: `deform::bind` with no joint given is the new bind pose, for one mesh. Moving a
  joint with no change to its mesh can use `skin::Change::bind()` for each mesh that follows it.
* **For steps 12 and 13**: `deform::fits()` checks binds against a geometry. A document is refused
  when a bind names what is not a joint of it.
* **For step 16**: `deform::map_group` and `deform::skin_method` have no menu item.
* **Analysed**: the whole `verify` tree builds clean.
* **Not checked**: the editor was not opened to look at the menus.
* **Left**: nothing.

### Step 7 — Automatic weights

First the record. **ADR-0337** says how weights are made from a mesh and its joints. Cut-Out
Authoring asks that they follow the mesh's shape and not straight distance. The options:

* **Heat spread over the surface**, as Blender's automatic weights do. It is smooth, and needs a
  sparse solver. It can fail on a mesh in several pieces or with holes.
* **Distance through the mesh's inside, on a grid of voxels**, as Maya's geodesic voxel binding
  does. It takes meshes in many pieces. The grid's size decides what it can tell apart.
* **Bounded biharmonic weights.** They are the smoothest of the three. They need the inside of the
  mesh cut into tetrahedra, and a solver.

The criteria:

* a mesh in several pieces, an open one, and one that is not manifold
* a flat 2D mesh, which has no inside
* the time on 50,000 points and 100 joints
* a dependency the tree would gain, and its licence
* the same weights on every run and platform

**State, 2026-12-26: the owner has chosen, and
[ADR-0337](../../adr/editor/0337-editor-automatic-weights-measure-distance-inside-the-mesh.md) records
it.** Weights follow the distance through the mesh's inside
on a grid, measured along straight lines. Heat over the surface, bounded biharmonic weights and heat
through the grid are rejected. The grid's resolution and the falloff are settings, a small least
distance keeps weights from jumping, and what cannot be weighed is reported.

* **Each tool's choices:**

  | Tool | How it makes weights |
  |---|---|
  | Blender | heat over the surface. It stops at the first joint its solver fails for |
  | Maya | geodesic voxel, heat map, or plain distance |
  | Unreal | plain distance by default, or geodesic voxel with a grid of 256 |
  | Houdini | biharmonic on tetrahedra, or plain distance |
  | Unity's 2D animation | bounded biharmonic on the triangles of the sprite |
  | Spine | a method that follows the mesh's shape, which it does not name |

* **Measured** with a throwaway script in JavaScript, which is not in the tree. It ran on one
  thread, with a grid of 128 cells along the longest side. The fingers are the legs of a U about 5
  long, and the share is the most weight a finger gives the other's joints. The spread is how far
  the weights differ round a ring of a straight tube. It should be 0.

  | | Heat over the surface | Grid, steps between cells | Grid, straight lines |
  |---|---|---|---|
  | Spread round a tube's ring | 0.029 | 0.099 | 0.011 |
  | Greatest difference where two pieces meet | 0.33 | 0 | 0 |
  | Points of a loose button left with no weight | 26 of 26 | 0 | 0 |
  | Share, fingers 0.1 apart | 0.011 | 0.064 | 0.057 |
  | Share, fingers 0.03 apart | 0.014 | 0.49 | 0.47 |
  | 50,000 points and 100 joints | 11 s | 5 s | 80 s |

  Steps between cells go in 26 directions, so a finer grid does not remove their spread. A grid of
  256 still joins the fingers 0.03 apart, a gap of one and a half cells.
* **A flat mesh needs a least distance.** Its joints lie in it, so a point on a joint is at no
  distance from it. The weights of neighbouring points then differ by 1 with heat and by 0.5 on the
  grid. A least distance of 0.02 of the mesh's size brings the grid's to 0.13.
* **An open tube** is filled when a cell counts as inside by two of three axes. Its weights match
  the closed tube's.
* **Bounded biharmonic weights were not measured.** Their paper gives 0.09 to 12 s for each joint,
  in 2011. TetGen, which it cuts the inside with, is AGPL. fTetWild takes any triangles, needs GMP,
  and takes up to two minutes for most models.
* **Not measured by the script**: a mesh that is not manifold. Step 7a's cases cover one.

Then the code, in two parts.

**7a. Weights made from a mesh and joints.** The function is in `api/brep` and takes the joints as
segments, so a 2D mesh uses it as well. A joint outside the mesh is reported, and so is each point
it could not weigh. Cases weigh a tube of joints, two fingers close together, a mesh in several
pieces, a flat sheet, and a mesh where more than two faces meet at an edge.

**State, 2026-12-26: 7a is done.** `v3dtest_brep` passes. The rule is in the comment of
`automatic()` in `api/brep/weight/Automatic.h`.

* **Files.** New are `Automatic`, `Bones`, `Spread` and `Weighed` in `api/brep/weight`, `Cells` and
  `Paths` in its `internal`, and `tests/weight/AutomaticTest.cxx`.
* **Time in C++**: 50,000 points and 100 joints take 3.4 s in an optimised build, on one thread with
  128 cells along the longest side. With 192 cells they take 12 s.
* **Measured again in C++, as in the table above**, with a falloff of 4. The spread round a tube's
  ring is 0.010, and 0.017 for an open one. Fingers 0.1 apart share nothing. Fingers 0.03 apart
  share 0.39 on 128 cells, and nothing on 256.
* **The default least distance is 0.02 of the longest side only for a mesh with no inside.** For any
  other it is 0.005. A distance of 0.02 is 4 cm on a character 2 m tall, so three joints of a finger
  shared the middle of it equally. With 0.005 the finger's own joint has 0.81 there.
* **A flat mesh still jumps where two joints meet**, by 0.30 between points 0.025 of its size apart.
  With almost no least distance it is 0.50.
* **A joint with less than a hundredth of the greatest share of a point is left out**, so a point is
  not in every joint's group.
* **Only the joints' groups change**, so the groups of another skin keep their weights. The locked
  groups count towards the sum of one.
* **For 7b**: `Bones::Segment` is in the mesh's own space, and a joint has one for each of its
  bones, as `command/skin/Bones` has them. A mesh item with an uneven scale measures distances
  before that scale. `docs/editor/Scene.md` describes `automatic()`, and says that no
  command uses it yet.
* **Checked by hand**: clang-tidy and `/analyze` are clean on the new sources, run with the flags of
  the `verify` tree and outside it.
* **Left**: nothing.

**7b. Commands that bind and weigh with them.** Binding uses the function, and a command makes the
weights of the selected points or groups again and leaves locked groups alone. A command says which
joints are outside the mesh, and how many points it could not weigh.

Cases bind and weigh with undo, leave a locked group alone, and report a joint outside the mesh.

**State, 2026-12-26: 7b is done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass. The
rules are under Automatic weights in `docs/editor/Scene.md`, and the commands in the Skins and
Weights parts of `docs/editor/Scripting.md`.

* **Files.** New are `Automatic`, `Shares`, `Weighed` and `Weighing` in `command/skin`, and
  `tests/command/skin/AutomaticTest.cxx`. `command/skin/Bones`, `Change` and `Held`,
  `command/weight/Change`, `app/Subjects`, `app/deform/SkinCommands` and `app/rig/WeightCommands`
  changed.
* **The command is `weight::automatic`**, which is Modify > Weights > Automatic. It and
  `deform::bind` take a `resolution` and a `falloff`. The least distance has no parameter.
* **Joints are measured where they stood at the bind**, from the binds' matrices, so a posed mesh
  is weighed as it was bound.
* **A point no joint reaches is left in no group** by a bind, and is counted in the message. It
  does not go to the nearest joint.
* **Groups that are named** take their automatic weights, and the skin's others share the rest.
* **For step 8**: `skinNamed()` in `command/skin/Held.h` finds a mesh's skin, and `app::skin()`
  fills a command's `deformer`.
* **Time**: a bind blocks the editor while it weighs, for the times under 7a. In a Debug build a
  solid cube and two joints take 2 s at the default resolution, so a test gives a resolution of 16.
* **Not checked**: the editor was not opened to look at the menu.
* **Left**: nothing.

### Step 8 — The weight brush

**8a. Strokes by command, and weights as colours.**

* **A stroke changes the chosen group's weights** with an add, remove, replace or smooth brush.
  Each has a radius, a strength and a falloff.
* **It paints on the mesh as it is shown.** A posed arm is painted where it is, since a deformed
  shape has the same point numbers as the geometry. The brush follows the surface and reaches only
  what faces the view, unless it is told to go through.
* **Painting keeps the point's weights whole**: the other groups give or take the difference,
  except those that are locked. A limit on influences is kept as it paints.
* **Mirroring paints both sides at once.**
* **The view shows the chosen group's weights as colours**, with points that have too many
  influences, or none, marked.
* **A stroke is one change** in the history, and a script runs one from a list of points in space.

**8b. The brush in the views.** A tool draws the brush on the surface under the cursor, and makes
a stroke of a drag. The weights change under the brush as it moves. Keys change the radius and
strength.

The brush's arithmetic is apart from the tool, in terms of points, a radius and a mesh. CO4 of
Cut-Out Authoring uses it on a 2D mesh. A mouse has no pressure, so a brush has one
strength through a stroke.

Cases run strokes by command and through the tool on a posed mesh, and check undo, a locked group,
the limit and the mirror. A device case checks the colours a view draws.

**State, 2026-12-26: 8a is done.** `v3dtest_brep`, `v3dtest_vertical3d` and
`v3dtest_vertical3d_device` pass. The rules are under Weights, Display flags and Shaded views in
`docs/editor/Scene.md`, and the commands in the Weights part of `docs/editor/Scripting.md`.

* **Files.** New are `api/brep/weight/brush/`, `api/brep/weight/internal/Neighbours`, `Paint` and
  `Painting` in `command/weight`, `view/weight/`, `app/rig/BrushCommands`, `tests/support/Arms.h`
  and the cases `BrushTest`, `PaintTest`, `BrushCommandsTest` and `MarksTest`. The search in
  `api/brep/weight/internal/Surface`, `view/ShadedPass` and its shaders, `view/ViewPort`,
  `Renderer`, `app/Tools` and `src/script` changed.
* **The commands are `weight::paint` and `view::weights`.** `weight::paint` takes the new parameter
  type `Vectors`. `view::weights` chooses the group and the limit that is marked, for every view.
* **A point's share is the greatest a stroke gave it**, so a stroke does not build up where it
  crosses itself. Painting has no limit unless one is given.
* **For 8b**: draw a `brush::Stroke` on with `to()`, and paint its shares on a copy of the mesh the
  drag began on. `command::weight::paint()` makes the one change from the shares. Build the
  `Reflection` once for a stroke. An orthographic view gives an `Eye` that is `parallel`. The
  chosen group is `Tools::weights`.
* **For step 16**: the list of groups sets `view::weight::Shown::group`. Renaming a group does not
  change the one that is chosen, and no locks are kept.
* **Not checked**: the editor was not opened to look at the colours or the menu.
* **Left**: nothing.

**State, 2026-12-27: 8b is done.** `v3dtest_brep`, `v3dtest_vertical3d` and
`v3dtest_vertical3d_device` pass. The rules are under The weight brush in
`docs/editor/PickingAndManipulators.md`, and the commands in the Weights part of
`docs/editor/Scripting.md`.

* **Files.** New are `tool/WeightBrush`, `tool/Surface`, `view/weight/Cursor`,
  `data/icons/brush.svg` and the cases `WeightBrushTest`. `api/brep/weight/brush/Stroke`,
  `command/weight/Paint`, `view/weight/Shown`, `app/Tools`, `app/ToolCommands`,
  `app/project/Files`, `app/rig/BrushCommands`, `control/chrome/StatusBar`, `Renderer`,
  `Controller` and the menus, keys and declarations in `data/` changed.
* **`Stroke::lift()` is new**, since a drag that left the mesh and came back painted a straight line
  between.
* **The commands are `brush::*`.** `brush::set` holds the settings, with the locks, the limit and
  the mirror. `Tools::make()` makes every tool and the router.
* **For Cut-Out Authoring**: `tool::Surface` and `view::weight::Cursor` know nothing of a mesh
  item. `WeightBrush` takes its mesh from the selection and paints by `command::weight`, so a 2D
  mesh needs its own subject and change there.
* **For step 16**: a panel sets the brush by `WeightBrush::painting()`, whose `locked` holds the
  locked groups by name.
* **Not checked**: the editor was not opened to paint by hand, or to look at the rings and the icon.
* **Left**: nothing.

### Step 9 — Joint tools

* **A tool draws a chain**: each click adds a joint, placed on the construction plane, or in the
  middle of the mesh under the cursor.
* **Joints are changed by command.** One is inserted between two, removed with its children kept, or
  connected to another. Each can be turned so that its axis runs along its bone. A length can be set
  where [step 1](#step-1--the-record-rest-and-bind-poses) has one.
* **Mirroring a chain** makes the other side, with names turned from left to right.
* **Moving a joint with no change to its mesh** takes a new bind pose, by record 0334's rule.
* **Returning to the bind or rest pose** is a command on a selection or a whole skeleton.

Cases run each command from a script with undo. They hold a bound mesh still while its joints are
moved, and check the mirrored chain's names and matrices.

**State, 2026-12-29: done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass, and the
step's sources are clean in the `verify` tree. The rules are under Chains of joints in
`docs/editor/Scene.md`, and under Drawing joints and Moving joints alone in
`docs/editor/PickingAndManipulators.md`.

* **Files.** New are `command/chain/`, `command/figure/bone/Carry`, `tool/JointDraw`,
  `app/rig/ChainCommands`, `document/Chains.cxx` and `data/icons/draw-joints.svg`. `Carry` is taken
  out of `command/figure/Slots`. `tool/Transform`, `tool/Surface`, `view/ConstructionPlane`,
  `scene/item/Joint`, `app/Tools`, `app/ToolCommands`, `app/CommandSet`, `Controller`, `Renderer`,
  `control/chrome/StatusBar` and the data files changed. The cases are in `tests/command/chain/`,
  `tests/app/rig/ChainCommandsTest`, `tests/tool/JointDrawTest`, `tests/tool/TransformTest` and
  `tests/control/chrome/StatusBarTest`, over the arm of `tests/support/Limb.h`.
* **Skins are bound again by matrix**, and not to the pose shown. A mesh that is posed stays posed,
  and its bind pose stays apart from its rest.
* **What each command does with a 2D joint.**
  * `joint::draw` makes 2D joints while a 2D joint or a figure is selected.
  * `joint::insert`, `joint::remove` and `joint::connect` do what they do for any joint. Regions and
    meshes of the figure stay. A mesh bound to a removed joint and to the one above it gets the
    weights of both.
  * `joint::orient` aims its +x and refuses another axis.
  * `joint::mirror` is across x or y of the figure. The image is posed by the opposite turn, and no
    slot is copied.
  * `joint::move` and `joint::move_alone` keep it in the figure's plane.
  * `joint::to_rest` clears its own numbers. `joint::to_bind` is refused, since its bind pose is its
    rest.
* **A length** is set by `joint::length`, which was there. The last joint of a drawn chain has none.
* **For step 16**: `Tools::transform->alone()` holds whether joints are moved alone, and
  `joint::move_alone` turns it. The menu asks for no arguments, so `joint::insert` puts a joint half
  way, `joint::orient` keeps each axis and `joint::mirror` is across x. A panel can ask for them.

### Step 10 — Skins in the neutral scene and glTF

* **`interchange::Scene` holds skins.** A skin names its joints, which are nodes, each with its
  matrix at the bind. A node names the skin its mesh wears. A mesh holds any number of influences
  for each point. The step chooses the records' form, and `rescale()` scales what is a length.
* **The glTF reader fills them**, from `JOINTS_n` and `WEIGHTS_n` of every set. A skin with no
  inverse binds binds by the identity. The step takes the skins out of what the reader leaves out,
  and the editor's import notes one until step 12.
* **The glTF writer writes them** at the four largest influences of each point, normalised, with a
  note of how many points lost one. Step 4 has the same rule. The step that goes first writes it
  as a function in `api/brep`, and the other calls it. A skinned mesh's node stands at the top of
  the scene, as the validator asks.
* **Both go in files of their own**, since the reader and the writer are near the limit of lines.

Cases round-trip a skin, read one Blender exported, and pass the Khronos validator. They load a
written file through `api/asset/media` and hold its `Skeleton` and influences to the scene's.

**State, 2026-12-24: done.** The rules are under The scene, Reading glTF and Writing glTF in
`docs/api/Interchange.md`.

* **Files.** The records are `skin/Skin` and `mesh/Influence` in `api/interchange`. In
  `gltf/internal`, `SkinReader` and `SkinWriter` do the work, `Marks` names what the writer adds,
  and `Buffer` was split from `Writer` to make room. The cases are in `gltf/tests/SkinTest.cxx`,
  with a scene for them in `tests/Skins.h` that step 11 can use.
* **A point with no weight.** The glTF 2.0 specification says such a point has no matrix, since a
  skinned mesh ignores its node. The writer therefore adds the node that holds the mesh as a joint,
  bound by the identity. Blender's exporter adds a joint of its own for the same reason. In the
  neutral scene the point stays with the node that holds the mesh.
* **A skinned node with a place of its own** keeps it, and a second node at the top holds the mesh.
  Joints with no ancestor in common gain one. `read()` takes both out again.
* **For step 11**:
  * The USD writer notes that a skin is left out. The reader makes none and has no note, so the
    step adds the note glTF's reader has, for the editor to report until step 12.
    `geomBindTransform` goes into each joint's `inverseBind`.
  * `mesh::addInfluence()` keeps a point's list in order, and `skin::fits()` checks a skin.
* **For step 12**:
  * The reader notes each node with a skin, so an import says its mesh is at rest. The step takes
    that note out, with the one a USD skin has.
  * A point's weights are as the file gives them, and need not sum to one.
  * Blender's added joint reads as a node named `neutral_bone`, and becomes a joint like any other.
* **For step 13**: a skin's `inverseBind` takes a point from the space of the mesh to the joint's.
  Every joint is a node, wherever it stands.
* **For step 14**: `animation::Skeleton` has one matrix above every root joint. A skin whose root
  joints have different parents loads with the first one's. That holds for the joint the writer adds
  as well, so points with no weight can stand wrong in a game when the mesh is not beside the
  skeleton's root.

### Step 11 — UsdSkel

* **The USD reader makes a node of each joint** of a `Skeleton`, from its paths and its rest pose,
  and keys of the `SkelAnimation` it is bound to. Each mesh bound to it wears a skin, with
  `geomBindTransform` applied and any number of influences.
* **The stand-in skeletons of blend shapes** go on making no node. A mesh with blend shapes and a
  real skeleton has both.
* **The USD writer makes a `Skeleton`, a `SkelAnimation` and the bindings** for the joints beneath
  one root, inside a `SkelRoot`. Every influence is written. An item beneath a joint, which
  UsdSkel cannot hold as a joint, keeps its place with a keyed transform.
* **What the format cannot hold is noted**: a joint keyed with a shear, and a skinning method
  record 0336 leaves out.

Cases hold the written stage to OpenUSD's own `BakeSkinning` at several frames. They read a stage
Blender exported, read one written with blend shapes and joints, and pass the UsdSkel validators.

**State, 2026-12-24: done.** The rules are under The scene, Reading USD and Writing USD in
`docs/api/Interchange.md`.

* **Files.** `usd/internal/skel` holds the new code. `Rigs` sorts the joints into skeletons before
  anything is written, `SkelWriter` and `SkelReader` do the work, and `Motion` samples a node's
  keys. `skin/Wearers` holds the checks of a skin that both writers make, taken out of the glTF
  one. The cases are in `usd/tests/UsdSkinTest.cxx`, with a stage Blender exported and one written
  by hand.
* **A joint is no prim in UsdSkel**, so what is beneath one has a prim that a keyed matrix places.
  `read()` takes that prim back into the joint's node by a mark in its custom data.
* **A point with no weight** is put at the skeleton's origin by OpenUSD. The writer adds a joint for
  such points, as the glTF one does, and `read()` takes it out.
* **Shears and skinning methods.** A node of the scene holds neither a shear nor a method, so the
  writer has nothing to note. The reader notes a mesh skinned by dual quaternions, and reads it as
  linear.
* **For step 12**:
  * A joint's node is placed at its rest, and its keys are the `SkelAnimation`'s. A joint kept
    still elsewhere has one key. A joint item can take its rest from the placement.
  * The reader has the same note for each skinned node as glTF's, and the step takes it out.
  * A skin is named after its skeleton. A skeleton that places something is a node above its
    joints, as an armature Blender exports is.
* **For step 13**:
  * A mesh two nodes wear with skins is written once for each, and reads back as two.
  * An animation holds scales in half precision, so a keyed scale comes back within one part in two
    thousand.
  * Blender 5.3 puts each point of a written skin where the scene does, and
    `blender_skins_usd.json` holds what it gave.
* **For step 15**: the `SkelRoot` is the lowest prim above a skeleton and its meshes, and can be
  `/root`. One can be inside another, since a mesh of targets alone still has its own.

### Step 12 — Skins read into the editor

* **A node a skin names becomes a joint**, and any other stays the kind it was. Its keys, name and
  parent come as an item's do.
* **A mesh's influences become groups named after the joints**, the item's map names the joints,
  and its stack gains a skin. A mesh two nodes show with two skins has one geometry and two maps.
* **The bind pose comes from the file**, by record 0334's rule. The mesh shows as the file poses
  it.
* **Two joints of one name** give two groups, numbered as item names are.
* **The notes that a skin was left out go**, and the import is one change with one undo.
* **A skin's method is read.** `interchange::skin::Skin` gains the method record 0336 chose, linear
  or dual quaternions, and linear for glTF. The USD reader fills it, where it now reads the mesh as
  linear with a note, and the import gives it to the item's skin.

Cases import the fixtures of steps 10 and 11, and compare each point at several frames with the
engine's palette for glTF and with `BakeSkinning` for USD.

**State, 2026-12-27: done.** `v3dtest_vertical3d` and the four `v3dtest_interchange` suites pass,
and the step's sources are clean in the `verify` tree. The rules are under Importing in
`docs/editor/Files.md`, and under The scene and the two readers in `docs/api/Interchange.md`.

* **Files.** New are `Joints` and `Skins` in `src/scene/exchange`, and the cases in
  `tests/scene/exchange/ImportSkinTest.cxx`. `Import` and `Importer` there, `command/Import`,
  `interchange::skin::Skin` and both skin readers changed. `skeleton_forms.usda` now has points that
  follow two joints by dual quaternions.
* **Points in one place that follow different joints stay apart** in an imported mesh. Others are
  welded as before.
* **Every joint of a skin has a group**, also one that moves no point, as Blender's importer has it.
  A point's weights are its shares.
* **A joint's length and axis are made from the joint beneath it**, since no file holds them.
* **A file's attribute that is named `weights`** is left out with a note, which step 4 left open.
* **For step 13**: neither writer writes `skin::Skin::method`, and the USD one shares a skeleton
  between skins without reading it. The binds of an imported skin are in the order of the file's
  joints.
* **For step 18**: between two keys of a turn about more than one axis, an imported joint can differ
  from the file, since its three angles are interpolated and not a quaternion. On the keys they
  agree.
* **Not checked**: the editor was not opened to look at an imported skin.

### Step 13 — Skins exported

The export follows ADR-0333: a skin is kept where the format can hold it, and is baked where it
cannot.

* **A skin alone is written as one**, with its joints as nodes and their keys. Both formats apply
  blend shapes first, so a skin that runs after them is written as one too.
* **A lattice or a wrap that does not move and runs before the skin** is baked into the shape the
  skin bends.
* **One that runs after the skin**, or that moves, is baked by the record's rule, and the skin
  with it. The step checks which of these each format can hold together, and records what it
  finds. A case the record does not decide goes to the owner.
* **The joints are written though the skin is baked**, so what is parented to them still moves.
* **The note names each skin that was baked**, and the points that lost an influence.
* **A dual quaternion skin** is named as one by the USD writer, from the method step 12 adds to
  `interchange::skin::Skin`. glTF gets it as a linear skin and not a baked one, and a note gives the
  greatest distance between the two shapes over the exported frames, as record 0336 says.

Cases export each order of stack in both formats, and read each back into the editor within the
set distance.

**State, 2026-12-27: done.** `v3dtest_vertical3d`,
`v3dtest_vertical3d_device` and the four `v3dtest_interchange` suites pass. The rules are under
Skins in an export in `docs/editor/Files.md`, and under the two writers in
`docs/api/Interchange.md`.

* **Files.** New are `Bending` and `Skinned` in `src/scene/exchange`, and the cases in
  `tests/scene/exchange/ExportSkinTest.cxx`. `Baking`, `Deformation` and `Exporter` there changed,
  with `SkelWriter` and `SkinWriter` in `api/interchange` and the skin suites of both.
* **What each format holds together.** Both play targets and then one skin. glTF therefore keeps a
  skin over fitted targets. USD does not keep one over points at each frame, so there the skin is
  baked with what moves beneath it. Of two skins the last is kept in glTF, and both are baked in
  USD.
* **A blend shape that runs after the skin.** Neither format plays that order. The owner chose on
  2026-12-27 to keep both. The blend shape is written beneath the skin, turned back through it at
  the frame of its greatest weight. A note gives the greatest distance from the editor's shape.
  [ADR-0352](../../adr/editor/0352-editor-a-shape-after-the-skin-is-exported-beneath-it.md)
  records it and amends ADR-0333. The older rule is in the code until step 9 of
  EvaluationAndDeformers makes blend shapes: the skin is baked and glTF keeps the blend shape, while
  USD bakes both.
* **What the record settles beside that choice.** Each target is turned back at the frame of its own
  greatest weight, so several after one skin do not share a frame. Where the skin flattens a
  direction at a point, the target leaves that direction out, and the skin is kept.
* **What the formats and other tools do with that order**, from their own pages and source:
  * **glTF 2.0** requires targets to be applied before skinning, by its
    [specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html).
  * **UsdSkel** says that blend shapes precede skinning, in its
    [schemas](https://openusd.org/release/api/_usd_skel__schemas.html).
  * **Maya** offers both orders, and names the later one for correcting skinned characters. The same
    page says its Shape Inverter lets a blend shape be added before skinning:
    [Blend Shape options](https://help.autodesk.com/cloudhelp/2026/ENU/Maya-Modeling/files/GUID-C954C197-6D56-4EB8-BEA0-70DD1BBBAD6B.htm).
    No Autodesk page was found on how the inverter works.
  * **[cvShapeInverter](https://www.chadvernon.com/blog/cvshapeinverter/)** turns a shape sculpted
    on the posed mesh into one for the front of the chain. Its author calls Maya's `invertShape`
    the equivalent.
  * **Maya's USD writer** looks for blend shapes only upstream of the skin, so it does not find
    one that runs after. This was read in its source, and not run:
    [meshWriterBlendShapes.cpp](https://github.com/Autodesk/maya-usd/blob/dev/lib/usd/translators/meshWriterBlendShapes.cpp).
    No statement was found of what Maya's FBX export does.
  * **[Houdini](https://www.sidefx.com/docs/houdini/character/kinefx/blendshapes.html)** says blend
    shapes are typically applied before the skeleton's deformation.
* **A deformer that reads other items is now baked**, a lattice or a wrap as well as a skin, since
  `Bending` finds what it reads at each frame. Steps 10 and 11 of EvaluationAndDeformers need
  nothing more here than that `Kind::references()` names it.
* **A stage holds keys on the timeline's frames alone**, so a motion keyed before the first of them
  is cut there in USD. That was so before this step.
* **`src/scene/exchange` holds 15 headers**, which is the limit.
* **Not checked**: the editor was not opened to export a skin.

### Step 14 — The skin as a game plays it

ADR-0332 has one translation from the editor's items to the engine's `Skeleton`, which the
preview, the constraints and the export's checks share.

* **The translation** takes a skeleton's joints at any frame to a `Skeleton`, a `Pose` and an
  `Influence` for each point, and names which item each joint came from. Items that stand between
  two joints are folded into the joint below them. It is made again when the structure changes,
  and only the pose at a frame.
* **A mesh can be shown as a game shows it**: four influences to a point, blended linearly. The
  switch is the view's, it changes no document, and no render or export reads it.
* **The view says how far the two differ**, as the greatest distance between points of the skin
  and of its game form.

Cases hold the translation to a skeleton worked out by hand, joint by joint and point by point.
[Step 18](#step-18--the-milestones-checks) holds it to the one the asset loader reads from an
export. [M8](../../roadmap/production/m08-ConstraintsIkAndClips.md)'s constraints solve on what this
step makes.

**State, 2026-12-27: done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass. The rules
are in [Scene.md](../../editor/Scene.md#skins-as-a-game-shows-them).

* **The translation** is `src/scene/game/Translation`, made from a `game::Source`. It covers each
  whole skeleton, not only the bound joints. It rests at `Joint::rest()`, and what moves the items
  above a topmost joint is in that joint's pose, because an engine's root stays still.
* **The shapes** are `game::Shapes`, made by `animation::palette()` from what
  `exchange::skinnedBy()` gives an export. A mesh whose last deformer is not a skin is left as the
  editor shows it, since an export bakes it.
* **The switch** is `ViewPort::SHOW_GAME_SKINS`, `view::show::game_skins` in the menus. The view's
  top left corner says how far the two differ and on which mesh, by `src/view/game/Readout`.
* **One bind for each joint.** The readout counts the meshes bound to a joint by another matrix than
  a mesh before them, which is step 1's note on the engine.
* `deform::pointsOf()` and `deform::moved()` were taken out of `ShapeNode`, for the game's shapes to
  share.

For later steps:

* **Step 18**: a file's rest is where the item is held. It equals the translation's when no joint
  is held in an unkeyed pose. The asset loader leaves out the transform of a node that stands
  between two joints and is not one, so a rig with a group between joints loads wrong. It also
  reads one skin of a file. The game shapes are found again at each frame, with no cache of the
  skin's influences, which is worth measuring.
* **Step 19 and M8**: `Translation::items` names the item of each joint, to put a solved pose back.
* A click still picks a mesh by the editor's shape, in `src/tool/Picker`.

### Step 15 — hdMoya reads UsdSkel

A USD stage with a `SkelRoot` renders deformed through moya's Hydra delegate, in `moya.exe` and in
Blender. This step covers skins and blend shapes together, for this plan and for
EvaluationAndDeformers.

* **OpenUSD's scene indices are tried first.** `usdSkelImaging` presents a skinned mesh's points
  as a computation, and `HdSiExtComputationPrimvarPruningSceneIndex` may turn that into plain
  points. If it does not, the state note says why, and the step reports what else would.
* **The points are sampled over the shutter**, as keyed points are, so a moving character has
  motion blur.
* **Normals are found from the deformed points** where the skeleton does not carry them.
* **An edit of the animation reaches a render in progress**, as other edits do.

Cases render a stage with a skin, one with blend shapes and one with both. Each picture is held to
the same stage baked by `BakeSkinning`. One case runs the delegate in the Blender add-on's form.

**State, 2026-12-26: done.** The rules are under Skins and blend shapes in
`docs/offline/Hydra.md`.

* **Files.** `RenderDelegate.cxx` puts `HdSiExtComputationPrimvarPruningSceneIndex` before its
  other filters. `prim/Primvar` reads each primvar once, and `prim/Mesh` finds the normals. The
  cases are in `tests/SkinsTest.cxx`, with `tests/data/make_skinned_scene.py` and the two files it
  makes in Blender.
* **OpenUSD's scene indices are enough.** The filter runs the skinning on the CPU at each time of
  the shutter, and passes on the edits. Instanced characters work.
* **Normals.** OpenUSD drops the normals of a mesh it skins, and nothing the delegate reads says
  whether the mesh had any. A skinned mesh of flat faces is therefore always smooth, and an edge
  whose faces share points loses its hardness. With `USDSKELIMAGING_ENABLE_NORMAL_COMPUTATIONS` at 1
  before OpenUSD loads its plugins, OpenUSD skins the mesh's own normals and the delegate takes
  them.
* **For step 18**: `moya.exe` sets that variable for itself, so the cat's render keeps its hard
  edges.
* **For step 19**: `docs/manual/moya/Blender.md` says either export method renders the same
  picture. An armature exported by USD has smooth normals, so its hard edges differ.
* **Left**: nothing. The `verify` objects of the changed sources are clean.

### Step 16 — Joints and skins in the panels

* **The outliner shows joints** with an icon, and selects a whole skeleton from its root.
* **The properties panel shows a joint's** rest pose, length and axis, as
  [step 1](#step-1--the-record-rest-and-bind-poses) has them.
* **A skin's row in the deformer list** shows its groups and the joint of each. It has buttons to
  bind, unbind and make weights.
* **A list of a mesh's groups** picks the one that is painted, locks, renames, adds and removes
  groups, and gives the brush its settings.
* **The weights of the selected points** are shown and set as numbers, by group.

Cases drive each control and check the command it runs.

**State, 2026-12-29: done.**

- **Met before this step.** The outliner gave a joint of either kind its icon. A skin had its row
  in both lists of deformers, with its name, its order and its switch. A 2D joint had its rest,
  its length and what it inherits in the properties.
- **The outliner.** A click on a joint's icon selects it and all beneath it. `select::skeleton`,
  on the Select menu, does it from any joint of a skeleton.
- **A 3D joint** has the heading Rest: its rest, its length and its axis, in
  `src/control/rig/JointRows`. `command::Edit` now holds a 3D joint's rest and axis. A mesh bound
  to the joint moves with an edited rest, where `joint::move` leaves the mesh.
- **A skin's row** has its method, Bind to, Bind Again, Unbind, Make Weights and the groups with
  their joints, in `src/control/rig/SkinRows`. Add offers a skeleton to a mesh with no skin.
- **A mesh's weights** are under the Mesh tab and not in a tab of their own, since a fourth tab's
  name is cut short in the default layout. The headings are Weight Groups, Point Weights and
  Weight Brush.
- **The list of groups does not serve a figure's meshes.** They hold their weights on the figure's
  attachments, not on a mesh item, and this step does not ask for them.
- **Limits.** The lock and the chosen group go by name, so an undo of a new name leaves both on
  the old one. The brush's radius reads 1 until it is chosen or the brush meets its first mesh.
- **Files.** `src/control/rig/`, `src/control/deform/Pick` and `StackRows`,
  `src/control/figure/properties/Widgets`, `src/control/figure/RowPress`, `src/control/Outliner`,
  `src/control/PropertiesEditor`, `src/PanelSet`, `src/command/Edit`, `src/command/skin/Joints`,
  `src/command/weight/Reach` and `src/app/rig/ChainCommands`. The cases are in
  `tests/control/rig/` and `tests/app/rig/ChainCommandsTest`.

### Step 17 — A demo poses the cat

**17a. The cat.** An example script makes it in the headless editor: a mesh modelled from
primitives, its joints, its automatic weights and a keyed pose or two, as `robot.ts` makes the
robot. It writes the scene, a `.glb` and a USD file. The example scripts' own test runs it.

**State of 17a, 2026-12-29: done.**

- **The cat** is one mesh in six materials, bound to 24 joints under `Hips`. It stands on y = 0,
  faces +z and is 0.43 m high.
- **Its clip** runs from frame 1 to 97 at 24 frames a second. It stretches, sits and lifts a paw,
  and ends as it began, so it loops. A pose halfway between two others is keyed as well, which
  keeps the feet on the ground.
- **No point has more than four influences**, so the engine's palette leaves none out.
- **A script file may run for ten minutes.** A console line still has one second. The one second
  held for files too, and stopped a file that models a scene.
- **For 17b.** The base colours are the whole of the coat, since the model has no texture.
  `cat.glb` holds a camera, `Shot`, and a light, `Sun`, as the robot's file does.
- **Files.** `data/scripts/examples/cat.ts`, `src/app/Scripting` and `docs/editor/Scripting.md`.
  The cases are in `tests/document/CatFilesTest` and `tests/app/ScriptingTest`.

**17b. The demo.** Diorama draws the cat through the lit pass's skinned meshes, and plays its clip
through `ecs::component::Mixer`. Its shadow is skinned as well. The demo's table of assets names
the editor's script as the model's source.

The demo's suite checks that the cat loads with a skeleton, a clip and influences.

**State of 17b, 2026-12-29: done.** The rules are in [Demos.md](../../Demos.md#diorama) and
[Lighting.md](../../api/rendering/Lighting.md#the-outline).

- **The cat** stands in front of the well at 2.5 times its size, since at its own it is lost beside
  the houses. `demos/diorama/data/models/cat.glb` is what `cat.ts` exports, and `cat_files_test`
  holds it to that, as the robot's case holds `robot.glb`.
- **The clip** loops from its first key, at 1/24 of a second, to its last. A loop from zero would
  stand still for a frame each time.
- **The lit pass had all of a skin.** It lacked one thing the cat needs. An outline is in the
  model's units, so the cat's was 2.5 times as wide as its neighbours'. `component::Mesh::outline`
  multiplies the scene's outline for one entity, and is 1 by default.
- **Files.** `demos/diorama/src/Playing`, `Renderer`, `Layout` and `Diorama`, and
  `api/render/realtime/entity/Meshes` and `component/Mesh.h`. The cases are in the diorama's
  `PlayingTest` and `LayoutTest`, `LitCrowdTest`, and `tests/document/CatFilesTest`.
- **For step 18.** `demos/diorama/tests/PlayingTest` poses the file's cat by the engine's palette,
  and `CatFilesTest` compares an export of the same script with the editor's points.

### Step 18 — The milestone's checks

* **The demo's cat is the editor's.** At several frames of its clip, each point the engine's
  palette gives is within the difference four influences make of the editor's full skin, and that
  figure is recorded here.
* **The translation of step 14** gives the skeleton the asset loader reads from the cat's `.glb`,
  joint by joint.
* **Its UsdSkel renders deformed in moya**, and matches the editor's own render at the same frames
  within the renders' noise.
* **A character made in Blender** reads in, is painted, and goes out to Blender again in both
  formats.
* **The time of a frame is measured** for a skin of 50,000 points and 100 joints, evaluated and
  drawn in a shaded view, and recorded here. The time of a brush stroke is recorded as well.
* **Cached playback equals evaluation from scratch** with a skin in the scene, on one thread and
  on many. This check needs steps 7 and 8 of EvaluationAndDeformers.

**State, 2026-12-29: step 18 is done.** Nothing is left. These cases meet the checks:

* **The demo's cat**: `the_dioramas_cat_is_the_editors_point_by_point` in `CatFilesTest`. It holds
  every point to the editor's on all 97 frames. The furthest is 1.5e-7 of a unit off, on a cat
  0.43 high, which is rounding. No point has more than four joints, so four influences leave
  nothing out.
* **The translation**: `a_game_loads_the_skeleton_the_editor_makes` in `CatFilesTest`. It holds
  each joint's parent, rest, bind and pose, and the joints each vertex follows.
* **UsdSkel in moya**: `the_cats_skeleton_renders_as_the_editors_skin_does` in `CatTest`, at
  frames 25 and 73.
* **A character of Blender's**: `a_character_of_blender_is_painted_and_goes_back` in
  `CharacterFilesTest`.
* **Cached playback**: `a_kept_skin_equals_one_from_scratch` and
  `any_number_of_threads_bends_a_skin_alike` in `SkinnedTest`. The second has none, 1, 3 and 8
  threads.
* **Earlier steps' cases** compare imported and exported skins with the engine and OpenUSD, in
  `ImportSkinTest` and `ExportSkinTest`, and moya's skins with `BakeSkinning`, in `SkinsTest`.

What was found:

* **A bent mesh is shaded two ways.** The editor finds normals from the bent points. A USD export
  holds the normals at rest, and moya.exe turns those with the joints. The cat's shape is the same
  in both, and its shading is not where it bends far. On frame 73 a pixel is 8.7 standard errors
  off, where 5 are allowed, and on frame 25 it is 2.2. The case takes the normals out of the
  stage, so that moya.exe finds them as the editor does. The furthest pixel is then 3.0 off on
  frame 25, and 2.3 on frame 73.
* **Blender's USD exporter writes `Thigh.L` as `Thigh_L`**, since USD allows no dot in a name. The
  editor's does the same. A mirrored stroke still finds the side. The glTF one keeps the dot.
* **A shaded view is slow to draw a large mesh that changes shape**, as the table below shows.

Notes on what was added:

* **`tests/support/render/Framed`** holds what `RobotTest` had for comparing renders, for
  `CatTest` to share.
* **`fixtures/make_blender_character.py`** makes the character in Blender 5.3. The comment on the
  case says how `fixtures/blender_painted.json` is recorded.

**The times**, in milliseconds, in `x64-Release` on 16 threads, with nothing building. Each number
is the middle of three runs' medians, over 99 frames a run, or 21 strokes, or 41 moves of the
brush. The mesh is a tube of 50,000 points, and 100 keyed joints in one chain bend it. Automatic
weights give a point 52 joints there, since the chain is dense. The first column has them limited
to four.

| Work | Four joints a point | 52 joints a point |
|---|---|---|
| Evaluate a frame, blended linearly | 45 | 56 |
| Evaluate a frame, blended by dual quaternions | 63 | 139 |
| Show a frame that is kept | 0.1 | not kept |
| Evaluate a frame and draw it shaded at 1280 by 720 | 248 | 217 |
| Draw a frame that is evaluated already | 221 | 160 |
| Draw the same frame again, where an empty view takes 0.5 | 0.6 | 0.6 |
| Find the shape a game shows, on an evaluated frame | 92 | 131 |
| A stroke of 20 places by command | 193 | 209 |
| Move the brush 4 pixels in a stroke | 16 | 32 |
| The same, with the mesh evaluated and drawn | 262 | 307 |

Drawing an evaluated frame took 170 to 228 ms with four joints a point, and 159 to 161 with 52. Why
it varies was not looked into. A view plays such a mesh at about 4 frames a second. Most of that
goes into handing the renderer a new shape, since drawing the same shape again takes 0.6 ms. With 52
joints a point, the frames of a range of 99 do not fit in the gigabyte the evaluator keeps, since
each shape has a copy of the weights. A range played again is then evaluated again.

### Step 19 — The documents

Each step states its own rules in the reference documents. This one reads them together.

* **[Scene.md](../../editor/Scene.md)** states what a joint, a group and a skin are,
  **[Files.md](../../editor/Files.md)** what is read, written and saved, and
  **[Interchange.md](../../api/Interchange.md)** and **[Hydra.md](../../offline/Hydra.md)** what each
  format carries.
* **[Demos.md](../../Demos.md)** describes the cat in diorama.
* **The user manual** gains pages on joints, binding and painting, and its menus and bindings are
  current.
* **The changelog** has an entry for each change a user sees.
* **The roadmap** marks M7 done, and M8 and Cut-Out Authoring describe the tree as it then is.

**State, 2026-12-29: step 19 is done.** Every step of the plan is closed.

* **The manual** has the page [Characters.md](../../manual/editor/Characters.md): joints, binding,
  painting, posing, a check for a game, and export. The part on painting came from `Modelling.md`,
  and the paragraphs on joints and binding from `Menus.md`. `Commands.md` gained the commands that
  change weights by number. The menu page was compared with `data/vgui.json`.
* **The page's steps were run as commands**, in the headless editor: the arm modelled, its joints
  made, the mesh bound, painted, mirrored, limited, weighed again, keyed, duplicated and exported.
  Nobody has tried its clicks: drawing the joints, the brush, the list of groups, and the
  manipulators.
* **What was wrong in the documents.**
  * `Scene.md` said that an export does not write weights. It writes those of the groups a skin
    follows.
  * `Concepts.md` gave a group as the only way to put an item beneath another.
  * Step 18's note said that `Thigh_L` has no side. It has one, and a mirrored stroke on Blender's
    character paints `Thigh_R`.
* **What was missing** and is now stated: that an exported skin's normals are turned with its
  joints, in `Files.md`, `Hydra.md` and the manual, and that a mesh beneath a `SkelRoot` is bent, in
  moya's manual.
* **The picture** `images/cat.png` is frame 73 of `cat.ts`, exported to RIB and rendered by
  `moya.exe` with `Format 800 600 1` and `PixelSamples 16 16`. The script was run with lines added
  that make a floor, a wall and a distant light `Fill` of intensity 1 turned 20, 110, 0. The `Sun`
  has an intensity of 3 and is turned 42, 205, 0. The `Shot` stands at 0.72, 0.36, 0.86, is turned
  9.5, 221, 0 and has a field of view of 26.
* **The roadmap.** M7's document says what exists, and M8 and CO4 say what they start from.
* **Left**: nothing. When this plan moves to `completed/`, M7's document moves to
  `docs/roadmap/completed/`, and the links to both follow.

## Outcome

Closed on 2026-12-29, with every step done. The editor has joints as items, and tools to draw,
change and mirror them. A mesh holds named weight groups, and a skin in its stack of deformers bends
it by joints, linearly or by dual quaternions. Weights are made automatically, painted with a brush
or set as numbers, and the panels show them all. A view can show a skin as a game does. Skins are
read from glTF and UsdSkel and written to both, and moya renders UsdSkel through Hydra. A cat that a
script makes in the editor plays in the diorama.

* **How the milestone was held.** The game's cat is within 1.5e-7 of a unit of the editor's at every
  point, on all 97 frames. Its UsdSkel renders as the editor's skin does within the renders' noise,
  once the normals are taken out of the stage. A character of Blender's is read in, painted and sent
  back in both formats.
* **What turned out differently.** Steps 3, 6, 7, 8 and 17 were each done in two parts, and ADR-0352
  was added. A script file may now run for 10 minutes, since the cat's took more than the second it
  had.
* **What it costs.** With 50,000 points and 100 joints, a frame takes about 45 ms to evaluate, and
  about 250 ms with the shaded view drawn.
* **What was left open.** These are in [TODO.md](../../TODO.md): a shaded view is slow to draw a
  large mesh that changes shape, a kept shape copies the skin's weights, moya shades an exported
  skin a little differently, an undo of a group's new name leaves its lock behind, and the brush's
  radius reads 1 until it meets a mesh.
* **What the roadmap holds.** Painting the weights of a cut-out figure's mesh is
  [CO4](../../roadmap/cutout/co04-Weights.md)'s.
