# Cut-Out Rigs — 2D Figures in the Editor's Scene

Drafted 2026-12-24 against `9db517640`. This plan takes up
[CO1](../../roadmap/completed/co01-RigsInTheScene.md), the first milestone of the
[cut-out authoring roadmap](../../roadmap/CutOutAuthoring.md). A name such as CO5 is a milestone of
it. When it closes, the editor's scene holds a cut-out rig: 2D joints, slots, attachments,
skins and a draw order. An artist builds one from images, poses it and keys its joints. The views
draw it with the engine's own code, so it looks as a game will show it. A rig made in Blender reads
in, and every rig writes out as glTF with the engine's `V3D_rig` extension. A figure is in moya's
renders too, beside the scene's 3D items, and in the RIB and USD exports.

The steps are ordered so that an artist can see and pose a figure as early as possible. That is
[step 5](#step-5--the-figure-in-the-views). It needs joints, slots and image rectangles, and no
mesh, skin, panel or file. [What blocks what](#what-blocks-what) shows the shortest way there.

The plan starts from these accepted records:

* [ADR-0332](../../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md): a joint
  is an item, 3D or 2D. Slots, attachments and skins are records with ids of their own. The editor
  translates them into the engine's rig, which its preview, its constraints and its glTF export
  use, and back again on import.
* [ADR-0334](../../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md):
  a joint holds a rest, and its values and keys are measured from it. The setup pose of a figure
  is the rest of its joints. Each skinned mesh keeps its own bind.
* [ADR-0335](../../adr/editor/0335-editor-weights-are-an-attribute-listing-each-points-groups.md):
  weights are one point attribute that lists each point's groups.
* [ADR-0313](../../adr/scene/0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md): what a
  rig holds, and its form in glTF.

What a 2D joint is was settled by [step 1 of
JointsAndSkins](../JointsAndSkins.md#step-1--the-record-rest-and-bind-poses). It is a kind of item of
its own, and shares `item::Bone` with the 3D joint. Its numbers are x and y translation, one angle,
x and y scale and x and y shear, with a choice of what it inherits. Its bone runs along +x.

---

## Terms

* **Figure**: one cut-out rig in a scene, with its joints, slots, attachments and skins.
* **Slot, attachment, region, skin, draw order**: as
  [Animation.md](../../api/Animation.md#cut-out-rigs) describes them. A skin here is a set of
  attachments. The deformer that moves a mesh with its joints is the skin of
  [JointsAndSkins](../JointsAndSkins.md), and this plan calls it the skin deformer.
* **Figure's space**: the plane the figure lies in, with x right and y up.
* **Setup pose**: the figure with every joint at its rest and every slot showing its first choice.
* **Translation**: the engine's `animation::rig::Rig` and `Pose` made from the editor's records.

---

## What the survey found

The tree was read at `9db517640`.

**The engine does all the drawing.** `rig::parts()` turns a rig, a pose and a skin into parts in
draw order. `canvas::Figure` draws those onto a `canvas::World`, and `renderer::World` submits it.
The editor calls none of them. Its views draw lines, shaded meshes and pictures through a pass
that has depth, and `WindowRenderer::worldQuads()` is there to use.

**`item::Bone` holds what both joints share.** That is a rest, a length and what goes between a
rest, a placement and where a bone stands. The rest is a `type::Transform`, which has no shear.
`asBone()` lists the kinds that are bones, and only `Joint` is one.

**A 2D joint does not fit the placing node.** `PlacedNode` multiplies a parent's world matrix by a
local one. A 2D joint can refuse its parent's turn or scale, and that is measured in the figure's
space and not the world's. The rule is `compose()` in `api/animation/rig/internal/`, which an app
cannot reach.

**Every kind of item has the same nine paths.** `Properties` gives each kind three translations,
three angles and three scales. A 2D joint uses five of them: x and y translation, one angle, and x
and y scale. It adds two shears, which no kind has.

**A new kind of item changes many files.** `Item::Kind`, `Properties`, `codecOf()` and each
`scene::Visitor` name every kind. `Edit`, `Outliner`, `PropertiesEditor`, `Exporter`, `Item`,
`Parts`, `Scene`, `Picker` and `ViewPort` name them too.

**Records beside the items have two models to follow.** Materials are the scene's own list, each
with an id, a table and commands. Deformers belong to one mesh item, each with a document id and
a row, and a curve names one by `deformer.12.amount`. A slot's colour can be keyed by a path of
that form.

**The scene holds no image.** A material's texture names a file by its whole path. An image from
inside a `.glb` is written into the project's `assets/textures/`. `Renderer` has two caches of
textures, one of the editor's own art and one of rendered pictures, and neither notices a file that
changes.

**A geometry can hold a flat mesh.** A `BRep` has UVs, weights and named groups, and every
modelling operation carries them. It has faces of any number of sides, where the engine's mesh has
triangles in a set order.

**The engine's points have no bind.** `rig::attachment::Vertices` holds each point at the setup
pose. The glTF reader poses a skinned mesh by its inverse binds and keeps the result. A mesh bound
away from the setup pose is then off by 0.04 to 0.08 of a bone's length, as JointsAndSkins
measured.

**Only the asset library reads `V3D_rig`.** `asset::media` makes a `rig::Rig` and its clips. Its
reader is internal, `RigReader.cpp` has 959 lines, and `asset/media/internal` holds 15 headers,
which is the limit. `interchange::gltf` passes the extension by without a note, and reads a
figure's planes as meshes and its joints as groups. `v3dlib_interchange` does not link
`v3dlib_animation`, and `v3dlib_asset_media` links `v3dlib_interchange`.

**A file of several clips reads as one scene.** The interchange reader takes every animation at
once, and leaves out a second channel for a part that is already keyed.

**There are fixtures.** `figure.glb` and `effects.glb` in `api/asset/tests/data/rigs/` were made in
Blender 5.3 by `make_rig_fixtures.py`. Between them they have every kind of attachment, two skins,
each blend mode, a dark colour, a sequence and a joint with a shear.

**moya can draw one part of a figure, and has no order for several.** This is what a render holds:

| Of a figure | moya today |
|---|---|
| A textured part with alpha | Held. A texture reads an image's alpha, and OpenPBR's `geometry_opacity` takes it. A camera ray keeps a hit with a chance of the opacity, and a shadow ray carries what passes, through any number of layers |
| The draw order | Not held. The nearest hit wins, and two hits at one distance have no rule. The one tested first stays, or rounding decides, so parts in one plane speckle |
| A colour that no light changes | Held as emission, which is an input of every surface. `matte` and OpenPBR's base take light |
| A slot's colour, and the two-colour tint | Held by a pattern of MaterialX nodes, which moya compiles. The views mix both in display space, and a pattern works in linear light unless it converts |
| Normal blending | Held, in linear light. The views blend in display space, so a soft edge is a little different |
| Additive | Not held. A hit that is kept hides what is behind it, and one that is passed gives no light |
| Multiply | Not held as it is. Opacity is one number, so it cannot tint what is behind. Thin-walled transmission can |
| Screen | Not held |
| Clipping | Not held. The world canvas cuts parts to a polygon on the CPU, and a cut part is a plain mesh |

**The editor sends moya meshes, curves and lights.** `SceneTranslator` gives them to a session, and
`RIBExportVisitor` writes the same as RIB. A batch is that RIB for each frame, read by `moya.exe`.
Its materials are one MaterialX document for the whole batch. A rendered view tests its overlays
against the depth of the meshes alone.

**RIB holds what moya does.** `PointsPolygons` carries a part, and a `Bxdf "materialx"` its
material. RI's own `Opacity` is one number for a surface, so a part's alpha has to be in the
material. `api/rib` reads and writes any `Attribute`, so an order would be a name moya's client
reads.

**USD has no slot, draw order or blend mode.** `interchange::usd` writes a mesh with materials, a
texture's alpha as opacity, and points at each frame. A node's placement has no shear, so a joint's
shear cannot be a node's. Meshes in one plane are drawn in no set order by any reader.

**hdMoya reads a mesh, its MaterialX or preview material, and points that move over the shutter.** A
constant primvar in the `moya:` namespace sets a parameter of the instance, so a new parameter of an
instance needs no new code there. A figure needs nothing else of it that the survey found.

**Several files are at the tree's limits.** A file may hold 1000 lines and a directory 15 headers.
`src/view`, `src/app`, `src/render` and `api/interchange` hold 15 headers. `src/scene/item`,
`src/control` and `api/animation` hold 14. These sources are near 1000 lines:

| File | Lines |
|---|---|
| `vertical3d/src/store/Scene.cxx` | 988 |
| `vertical3d/src/Controller.cxx` | 986 |
| `api/interchange/gltf/internal/Writer.cxx` | 977 |
| `vertical3d/src/document/Document.cxx` | 972 |
| `api/asset/media/internal/RigReader.cpp` | 959 |
| `api/interchange/usd/internal/Writer.cxx` | 946 |
| `api/interchange/gltf/internal/Reader.cxx` | 914 |
| `vertical3d/src/Renderer.cxx` | 894 |

A step that adds to one of these puts its code in a file of its own, in a subdirectory where the
directory is full.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0338 | What holds a figure's slots, attachments, skins and draw order | [1](#step-1--the-record-what-a-figure-is) |
| 0339 | How a figure refers to its images | [2](#step-2--the-record-a-figures-images) |
| 0340 | The form of a mesh attachment's shape | [7a](#step-7--mesh-attachments) |
| 0341 | How a rig passes between a file and the editor | [11](#step-11--the-record-rigs-in-files) |
| 0342 | How a path tracer shows parts of one plane in their draw order | [16a](#step-16--the-records-a-figure-in-a-render) |
| 0343 | Whether a figure takes the scene's light or shows its own colours | [16b](#step-16--the-records-a-figure-in-a-render) |
| 0344 | What a render shows for additive, multiply and screen | [16c](#step-16--the-records-a-figure-in-a-render) |

All seven are accepted. Each record's step holds what its research found.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-what-a-figure-is) | The record: what a figure is | `docs/adr` | **0338** | done |
| [2](#step-2--the-record-a-figures-images) | The record: a figure's images | `docs/adr` | **0339** | done |
| [3a](#step-3--the-2d-joint) | The 2D joint in the scene and the document | `api/animation/rig`, `src/scene`, `src/store`, `src/command`, `src/app` | 0332, 0334 | done |
| [3b](#step-3--the-2d-joint) | The 2D joint posed in the views | `src/view`, `src/tool`, `src/manipulator` | — | done |
| [4a](#step-4--slots-and-regions) | Slots and regions in the scene and the document | `src/scene`, `src/store` | 0338, 0339 | done |
| [4b](#step-4--slots-and-regions) | The commands that build a figure | `src/command`, `src/document`, `src/app` | 0338, 0339 | done |
| [5a](#step-5--the-figure-in-the-views) | The translation into the engine's rig | `src/scene` | 0332 | done |
| [5b](#step-5--the-figure-in-the-views) | The figure drawn and picked | `src/view`, `src/tool`, `src/Renderer` | — | done |
| [6](#step-6--points-with-a-bind) | Points with a bind, in the engine | `api/animation/rig`, `api/asset/media` | 0334 | done |
| [7a](#step-7--mesh-attachments) | The record: a mesh attachment's shape | `docs/adr` | **0340** | done |
| [7b](#step-7--mesh-attachments) | Meshes and linked meshes | `src/scene`, `src/store`, `src/command`, `src/app` | 0340, 0334, 0335 | done |
| [7c](#step-7--mesh-attachments) | Clipping, boxes, points and paths | `src/scene`, `src/store`, `src/command`, `src/view` | 0340 | done |
| [8](#step-8--skins) | Skins | `src/scene`, `src/store`, `src/command`, `src/app` | 0338 | done |
| [9a](#step-9--a-figure-in-the-panels) | A figure in the outliner | `src/control` | — | done |
| [9b](#step-9--a-figure-in-the-panels) | A figure in the properties editor | `src/control` | — | done |
| [10](#step-10--the-draw-order-view) | The draw order view | `src/control`, `src/command` | — | done |
| [11](#step-11--the-record-rigs-in-files) | The record: rigs in files | `docs/adr` | **0341** | done |
| [12](#step-12--rigs-read-from-gltf) | Rigs read from glTF | `api/interchange`, `api/asset/media` | 0341, 0313 | done |
| [13](#step-13--rigs-read-into-the-editor) | Rigs read into the editor | `src/scene/exchange`, `src/command` | 0341, 0332 | done |
| [14](#step-14--rigs-written-as-gltf) | Rigs written as glTF | `api/interchange/gltf` | 0341, 0313 | done |
| [15](#step-15--rigs-exported) | Rigs exported from the editor | `src/scene/exchange` | 0341, 0332 | done |
| [16a](#step-16--the-records-a-figure-in-a-render) | The record: the draw order in a render | `docs/adr` | **0342** | done |
| [16b](#step-16--the-records-a-figure-in-a-render) | The record: a figure's light | `docs/adr` | **0343** | done |
| [16c](#step-16--the-records-a-figure-in-a-render) | The record: blend modes in a render | `docs/adr` | **0344** | done |
| [17](#step-17--a-figure-as-geometry-and-materials) | A figure as geometry and materials | `src/scene/figure`, `api/animation/rig` | 0342, 0343, 0344 | done |
| [18a](#step-18--what-moya-gains) | The order of a figure's parts in moya | `moya/libmoya` | 0342 | done |
| [18b](#step-18--what-moya-gains) | The blend modes in moya | `moya/libmoya` | 0344 | done |
| [18c](#step-18--what-moya-gains) | A surface that is seen and lights nothing | `moya/libmoya` | 0343 | done |
| [19a](#step-19--figures-rendered) | Figures in the interactive render | `src/render`, `src/view` | 0342 | done |
| [19b](#step-19--figures-rendered) | Figures in RIB and the batch | `src/render` | 0342 | done |
| [20a](#step-20--figures-in-usd) | Figures written to USD | `src/scene/exchange`, `api/interchange/usd` | 0333, 0342 | done |
| [20b](#step-20--figures-in-usd) | The stage rendered through Hydra | `moya/hydra` | 0342 | done |
| [21](#step-21--the-sections-checks) | The section's checks | `tests`, `data/scripts/examples` | — | done |
| [22](#step-22--the-documents) | The documents | `docs` | — | done |

Paths without a root are under `vertical3d/`.

## What blocks what

```
3a Joint ──┬──> 3b Posed ──────────────────────────┐
           │                                       ├──> an artist sees and poses a figure
1, 2 ADRs ─┴──> 4a Slots ──> 4b, 5a ──> 5b Drawn ──┤
                                                   ├──> 10 Draw order
6 Bind, 7a ADR ────────────────────────────────────┴──> 7b Meshes ──┬──> 7c, 8 ──┬──> 9 Panels
                                                                    │            │
6 Bind, 11 ADR ──> 12 Reader ──┬────────────────────────────────────┴────────────┴──> 13 Import ──┐
                               └──> 14 Writer ────────────────────────────────────────────────────┴──> 15 Export

16a ADR ──> 18a Order ──┬──> 18b Modes ──┬──> 18c Unlit ──┬──> 19a Interactive ──> 19b RIB, batch
16c ADR ────────────────┘                │                │
16b ADR ─────────────────────────────────┘                │
16a, 16b, 16c ADRs ──┬──> 17 As geometry ─────────────────┴──> 20a USD, after 15 ──> 20b Hydra
5a Rig ──────────────┘

9, 10, 15, 19b, 20b ──> 21 Checks ──> 22 Documents
```

* **The first figure needs steps 1 to 5 alone.** They go before everything else where two steps
  compete for a turn.
* **Steps 1, 2, 3a, 6, 7a, 11, 16a and 16b depend on nothing.** Records 0338 and 0339 are asked for
  first. Step 3a needs neither and is the first to build. Step 6 changes only `api`, so it runs
  beside any step in the editor.
* **Steps 3a, 4a, 7b, 7c and 8 all change `src/scene` and `src/store`**, so they take turns in that
  order.
* **Step 5a needs 4a, and step 5b needs 4b and 5a.** Step 5b draws a figure that a script made, so
  it does not need 3b. An artist needs both.
* **Step 7b needs 5b and 6.** Steps 7c and 8 need 7b, and either of the two can go first.
* **Step 9a needs step 8.** Step 9b needs 7c and 9a. Step 10 needs only 5b.
* **Step 12 needs step 6**, since both change the asset library's rig reader.
* **Steps 13 and 15 need steps 7c, 8 and 12.** Step 15 needs step 14 as well, and step 13, which
  its round trips read through.
* **Rendering waits for the first figure and does not delay it.** Records 0342 and 0343 wait for
  nothing, and are asked for after 0338 and 0339. Record 0344 follows 0342, since the way
  parts are ordered decides what they can blend with.
* **Step 17 needs 5a and the three records.** It takes the parts the engine gives, so meshes, clips
  and skins reach a render as soon as steps 7 and 8 land, and it need not wait for
  them. It moves a file into `api/animation/rig`, so it does not run beside step 6.
* **Step 18a needs 16a. Step 18b needs 16c and 18a**, since both change how a ray passes a part,
  and the modes are tested on parts that overlap. **Step 18c needs 16b and 18b**, since an additive
  part is both a blend mode and a surface that lights nothing. None needs a step in the editor.
* **Steps 19a, 19b and 20a need 17 and all of 18.** Step 19b follows 19a, which it is compared
  with. Step 20a also needs 7c, 8 and 15. Step 20b needs 20a.

**Steps of [JointsAndSkins](../JointsAndSkins.md) this plan needs:**

| Here | Needs there | For |
|---|---|---|
| [3b](#step-3--the-2d-joint) | [3b](../JointsAndSkins.md#step-3--joints-as-items) | The shape of a bone, its picking, and a manipulator that writes a placement measured from a rest |
| [7b](#step-7--mesh-attachments) | [5](../JointsAndSkins.md#step-5--weight-groups-in-the-document) | Weight groups saved with a geometry, where record 0340 has a mesh attachment use one |
| [12](#step-12--rigs-read-from-gltf), [14](#step-14--rigs-written-as-gltf) | [10](../JointsAndSkins.md#step-10--skins-in-the-neutral-scene-and-gltf) | A weighted attachment is a standard glTF skin |
| [13](#step-13--rigs-read-into-the-editor) | [12](../JointsAndSkins.md#step-12--skins-read-into-the-editor) | Influences of a file made into named groups |
| [20a](#step-20--figures-in-usd) | [11](../JointsAndSkins.md#step-11--usdskel), [13](../JointsAndSkins.md#step-13--skins-exported) | A weighted attachment written as a skin where USD can hold it |
| [20b](#step-20--figures-in-usd) | [15](../JointsAndSkins.md#step-15--hdmoya-reads-usdskel) | That skin rendered through Hydra |

**What this plan opens.** In [Cut-Out Authoring](../../roadmap/CutOutAuthoring.md#the-milestones), CO2,
images in, can start after step 4b. CO3, meshes from images, can start after 7b, and CO4, weights,
needs CO3. CO5, keys a rig needs, can start after step 8. CO6 needs step 5a and M8, and CO8 needs
step 15.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each step builds the objects of the files it
  changes in the `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass for a step in the
  editor. A step in `api/animation`, `api/asset` or `api/interchange` runs that library's suites.
  A step in `src/render`, `moya/libmoya` or `moya/hydra` runs moya's suites.
  Each step with code adds cases, and `failsfirst.ts` is run on the branch before it is pushed.
* **A scene with no figure is unchanged.** Its evaluations, pictures, renders and exports are the
  same as before the plan.
* **Old documents.** A document written before a step reads after it, and evaluates as it did.
* **A script and a menu agree.** Each new command run from a script and from the command table
  gives the same scene and the same history. Every edit is one named change with one undo.
* **The engine is the oracle.** A 2D joint stands where `rig::world()` puts it, and the parts a
  view draws are those `rig::parts()` gives. Renders and the RIB and USD exports start from the
  same parts. Nothing in the editor works them out a second way.
* **A render agrees with the view on what is in front.** At each pixel well inside a part, the
  render shows the part the view shows. Records 0342 to 0344 state how the two may differ.
* **Real files.** The readers are held to `figure.glb` and `effects.glb`, which Blender 5.3 made.
  What the writer makes is read by `asset::media`, passes the Khronos validator, and is read back
  by Blender through `read_exports.py`.
* **Nothing needs Blender to work.** It makes fixtures and checks interchange. Every figure a step
  shows can be made in the editor alone.

---

## Working beside the open plans

### JointsAndSkins and EvaluationAndDeformers

[JointsAndSkins](../JointsAndSkins.md) and
[EvaluationAndDeformers](EvaluationAndDeformers.md) run beside this plan. The three change
these files, so no two steps in one row run at once:

| Files | Here | JointsAndSkins | EvaluationAndDeformers |
|---|---|---|---|
| `src/scene/item/`, `src/scene/Properties`, `src/scene/Visitor.h` and each visitor | 3a, 4a | — | 9, 10 |
| `src/scene/evaluation/`, `src/scene/node/`, `src/scene/Scene.h` and `.cxx` | 3a, 4a, 5a, 7b, 8 | 6 | 7, 8, 9, 10, 11 |
| `src/store/` | 3a, 4a, 7b, 7c, 8 | 5, 6 | 9, 10, 11 |
| `src/scene/exchange/` | 13, 15, 20a | 12, 13 | 9 |
| `src/render/` | 3a, 4a, 19 | — | 9, 10 |
| `src/document/Document` | 4b, 7b, 8, 13 | 5, 6, 7, 9, 12 | 9 |
| `src/tool/`, `src/manipulator/`, `src/view/`, `src/Renderer.cxx` | 3b, 5b, 7c, 19a | 3b, 8, 9, 14 | 10 |
| `src/app/`, `src/Controller.cxx`, the menus and `data/mappings.json` | 3a, 4b, 7b, 7c, 8, 10 | 5, 6, 7, 8, 9, 14 | 9, 10, 11, 12 |
| `src/control/` | 9, 10 | 16 | 7, 12 |
| `api/interchange/` with its glTF and USD libraries | 12, 14, 20a | 10, 11 | 9 |
| `moya/hydra/` | 20b | 15 | — |
| `data/scripts/examples/`, `docs/editor/`, the user manual | 21, 22 | 17, 19 | 13, 14 |

`vertical3d/CMakeLists.txt` and `vertical3d/tests/CMakeLists.txt` list every source, and each step
that adds a file edits them. Two steps that both add editor files therefore take turns. Each step
also writes its own section of `docs/editor/`, and names the section in its state note.

* **What goes well together**: steps 1, 2, 7a, 11 and 16 beside anything. Step 18 changes
  `moya/libmoya` alone, so it runs beside any step in the editor. Step 6 goes with any open
  step of the other two plans, since neither changes `api/animation` or `api/asset`.
* **Step 3b follows step 3b there.** That step mends `manipulator/Target` for a rest, and this one
  extends it to a plane.
* **The two translations are apart.** Step 14 of JointsAndSkins makes the engine's `Skeleton` from
  3D joints, and step 5a here makes its `Rig` from a figure. What both need of joint items is one
  function, written by the step that goes first.
* **What a removed joint does to weights is that plan's**, in its step 6b. Step 7b here follows the
  same rule.

### The rest

* **[MacosHomebrew](../MacosHomebrew.md)** changes the editor's render process and controller in its
  steps 8 and 11, and `api` in step 6. Steps 3a, 4b, 5b, 6 and 19 here do not run beside
  those. Its step 7 changes moya's CPU device, and step 18 here does not run beside it.
* **[MoyaOptix](../MoyaOptix.md)** has every device step written, and its cases need an NVIDIA GPU. If
  step 18 here changes traversal and shading, it changes the CUDA back end as well. It compiles
  that in the CUDA tree and adds its case to those that plan runs on a GPU.
* **[MoyaGpuReleases](../MoyaGpuReleases.md) and [CiPackagesAndTiers](../CiPackagesAndTiers.md)** share no
  source with this plan.
* **Numbers.** This plan takes ADR-0338 to ADR-0344. A schema version, or a kind's type version,
  is the next free one when the step that needs it starts. The step names it in its state note.
* **Each commit names its paths**, with `git commit -- <paths>`.

## What this plan leaves out

* **Keys of anything but a joint's numbers.** The attachment a slot shows, colours, deforms,
  sequences, the draw order and what a joint inherits are held and shown at their setup values.
  [CO5](../../roadmap/cutout/co05-KeysARigNeeds.md) keys them. An import notes each
  such key that it leaves out.
* **Constraints and events.** CO5 and CO6 add them. An import notes them.
* **Tracing and painting.** A mesh's shape and weights come from a script or a file until CO3
  and CO4.
* **Layered images and atlases**, which are CO2 and CO8.
* **A figure read back from USD.** A stage carries a figure's picture and motion as meshes, and not
  its slots, skins and draw order as records. A rig passes between tools as glTF.

---

### Step 1 — The record: what a figure is

ADR-0332 makes slots, attachments and skins records with ids. It does not say what holds them, or
what a figure is in the scene. The options:

* **An item of a new kind, with the joints beneath it**, as Blender's armature is an object that
  holds its bones. The figure has a name, a place in the world, flags and a parent as any item
  does, and its records belong to it. It adds a kind, and a joint may be moved out from under it.
* **A record beside the items, as materials are**, which names its joints. It adds no kind. It has
  no place of its own, so its space is that of whatever holds its topmost joint, and the outliner
  and the views need a second way to select it.
* **The topmost 2D joint holds the records.** Nothing new is in the scene. A figure then has one
  root joint, and a new root above it has to take the records over.

The criteria:

* where the figure's space is, since a joint can refuse what it inherits only within that space
* several figures in one scene, a figure parented to a 3D item, and one duplicated or deleted
* one slot edited, undone, keyed by a path and overridden from a shot, as
  [ADR-0322](../../adr/editor/0322-editor-shots-reference-published-documents-and-override-them.md)
  proposes
* what a file gives and takes, since a rig in `V3D_rig` has a name and lists its joints
* how an artist selects, hides, renames and moves a whole figure

The record also settles:

* **Which joints a figure has**, whether a 2D joint may stand outside one, and what an item of
  another kind between two of its joints means.
* **Whether an attachment belongs to the figure, to its slot or to a skin**, so that one can be
  shown by two skins.
* **What becomes of a slot whose joint is deleted**, or moved to another figure.

**State: done 2026-12-24, and the owner approved the text.** The owner chose the first option: a
figure is an item of its own kind.
[ADR-0338](../../adr/editor/0338-editor-a-cut-out-figure-is-an-item-that-holds-its-rig.md)
is accepted. It also rejects a figure item that shows a shared rig record. What the research found:

* **`V3D_rig` allows several root joints.** They share one parent node, which is the rig's space.
  In both fixtures that node carries the rig's name. A figure that is an item is that node.
* **`compose()` works in the rig's space.** What a joint refuses of its parent is measured there.
* **A curve's owner is an item.** `curves.owner` refers to `items(id)`. A deformer's number is
  keyed as `deformer.12.amount` on its mesh, so `slot.12.red` on a figure item needs nothing new.
* **An attachment is on one slot in the file.** Its node gives one slot and one name, and any
  number of skins may list the node.
* **Item names are unique in the scene (ADR-0157), and each fixture has a joint named `root`.**
  With both in one scene the second is `root.001`. An export by item name would change the rig.
* **Spine**: a skeleton holds its bones, slots, attachments and animations, and a project has
  several. Each is drawn whole before the next. The draw order is one list under the skeleton. A
  skin placeholder stands under a slot, and a skin gives it one attachment. A bone or an
  attachment can be dragged to another skeleton. An animation passes to another skeleton by names.
* **DragonBones 5.5**: an armature record lists bones, slots and skins. Read in a copy of its
  format page in the npm package `dragonbones-tools`, not on a site of its own.
* **Blender**: an armature is an object with a place. Its data can be shared by several objects.
* **Godot**: `Skeleton2D` is a node, and its `Bone2D` nodes are beneath it. Drawn parts are nodes.
  Its cut-out page needs `RemoteTransform2D` to draw a part out of the hierarchy's order.
* **Unity**: a prefab's root has the Sprite Library, and a Sprite Resolver on each part asks it
  for a category and a label. A Sorting Group draws the parts together. Several prefabs can share
  one skeleton asset.
* **Rive**: the hierarchy gives the draw order. A keyed rule draws one part above or below another.
* **Not verified**: Toon Boom Harmony and Moho, whose pages were not found. That Maya's skeleton is
  its topmost joint, and what Spine does to the slots of a deleted bone, were not read.

**What the steps follow, with the record:**

* **Which joints.** A figure's joints are the 2D joints in an unbroken chain up to it. It may have
  several roots. No list is stored.
* **A 2D joint outside a figure** is allowed. It holds no slot.
* **Other items** may hang from a joint and follow it. A 2D joint beneath one of them is not in the
  figure. Grouping or parenting that would cut a joint off from its slots is refused, and the
  message names the slots.
* **An attachment belongs to one slot** and has one name there. A skin is a set of attachments, so
  two skins can list the same one. A skin with two attachments of one name on one slot is refused.
  This is the file's own rule.
* **Draw order** is one list of slot ids on the figure.
* **Deleting a joint** deletes the slots on it and on the joints beneath it. Their attachments,
  skin entries and places in the order go too, all in one undo. Meshes weighted to that joint
  follow step 6b of JointsAndSkins.
* **Moving a joint to another figure** takes its slots along. It is refused if a mesh, skin or clip
  left behind needs it.
* **The shown skin** is saved on the figure, so two figures can wear different ones.
* **Names.** Slot, attachment and skin names are unique only where they are held.
* **Joint names need a field of their own.** Item names are unique across the scene, so a second
  figure's `root` becomes `root.001`. That would change an exported rig and stop a clip matching
  another figure by name. A 2D joint also keeps the name its rig gives it, unique in its figure.
  Step 3a adds it.

### Step 2 — The record: a figure's images

The engine's `rig::Image` is a texture's name and a rectangle of it. The editor's scene holds no
image. The options:

* **Each attachment names a file by its path and a rectangle in it**, as a material's texture names
  a file. It adds no record. A file that moves, or a new pivot, is changed in every attachment that
  shows it.
* **An image is a record of the document**, with an id, a file, a size and a rectangle, and
  attachments name it. An image is replaced in one place, and a layer read again finds its record.
  It adds a table, commands and a rule for an image that nothing uses.
* **The document holds the pixels.** A figure is whole in one file. The document grows with every
  repaint, and a paint program cannot open its images.

The criteria:

* an image painted again outside the editor while the figure is open
* one image shown by several attachments, skins and sequences
* a part cut from an atlas, which every Blender fixture is
* a layered image read again after a change, for CO2, and the atlas packed for CO8
* a project moved to another folder or machine
* whether materials and figures should name files the same way, and what it means for the editor's
  other uses of images

The record also settles where the size of a region comes from: how many pixels make a unit of
length, and whether that belongs to the figure or the image.

**State: done 2026-12-24, and the owner approved the text.** The owner chose a form of the second
option: one record for each file, which holds the file's parts.
[ADR-0339](../../adr/editor/0339-editor-one-record-for-each-image-file-holds-its-parts.md)
is accepted. It also rejects a record for each picture, a folder searched by name, and ids kept
beside the files. What the research found:

* **Every region of both fixtures is a rectangle of one 64 by 64 atlas** inside the `.glb`. All
  the rectangles are on whole pixels.
* **A region's size does not follow from its pixels.** The head is 16 by 16 pixels, shown 0.35 by
  0.40 units. The size has to be held, and `V3D_rig` holds no pixels to a unit.
* **ADR-0100 names a project's file relative to the project.** Materials do not follow it yet.
  They hold whole paths, and `docs/TODO.md` lists that as a fault.
* **Materials are scene records with UUIDs**, kept when nothing uses them. They are a model here.
* **Spine**: each part is a file of its own. The skeleton has an images folder, and an attachment
  finds its file by its own name or a path. The folder is watched and changes load at once. A PSD
  import writes one PNG for each layer. Importing data again leaves or replaces what is there.
  An atlas is made on export and can be unpacked. A sequence is numbered files.
* **Rive**: an image is an asset of the file. Replacing one updates every use. A PSD gives an
  asset for each layer, and a reimport matches layers by name, so a renamed layer is a new one.
* **Unity**: a texture file holds sprites, each a rectangle, with pixels to a unit set on the file.
  Its PSD importer matches layers by id or by name, and keeps weights and bones that still fit.
  Each file has a `.meta` beside it with an id, which breaks if the file is moved without it.
* **Live2D**: a PSD is a source image of the model, with a model guide image between it and a mesh.
  A second PSD replaces the first, the old one is kept, and a layer matched wrongly is set by hand.
* **Blender**: an image is a data-block with a path, reloaded by command, and can be packed into
  the file. Paths are relative by default and are remapped when a file is saved elsewhere.
* **Godot**: an `AtlasTexture` is a resource with an atlas and a rectangle. A sprite can hold its
  own rectangle. Resources have ids since 4.0, with the path kept as a fallback.
* **Not verified**: Unity's sprite editor page was not found, so its pivots were not read. No PSD
  was opened. Whether every paint program writes layer ids that last was not tested.

**What the steps follow, with the record:**

* **Paths** are relative to the project when the file is inside it, as ADR-0100 already decides,
  and whole otherwise. One function resolves them for figures and materials, and Save As remaps
  them. Materials keep naming files directly, because colour space, wrapping and UVs belong to each
  input.
* **Size of a part on the figure.** A region holds its own width and height in the document's
  units. It cannot be worked out from pixels: the fixture's head is 16 by 16 pixels shown 0.35 by
  0.40. Pixels to a unit are kept on the file record and only size new regions.
* **A repaint** shows at once. If the pixel size changed, the region keeps its size and the console
  says so. A command then takes the new size, with undo.
* **Rectangles** are kept in pixels, with the size the file had when read.
* **Unused parts** are kept and saved, so a layer nobody uses yet is known on the next read.
  Removing one that is in use is refused, and the message names its users.
* **A layer missing on a later read** leaves its part, marked missing. It never removes an
  attachment.
* **A part can hold the layer's own name and id.** CO2 decides which is
  matched, and where a layer's pixels are kept.
* **A file record's id** is a UUID, as a material's is. A sequence is a list of parts.

### Step 3 — The 2D joint

**3a. In the scene and the document.**

* **`item::Joint2D`, or the name the step finds best, is a kind of its own** on `item::Bone`. It
  adds a shear, a rest shear and what it inherits, from the engine's five choices.
* **Its paths are its own**: two translations, one angle, two scales and two shears. `Properties`
  gives a kind its own list, and every other kind keeps the nine it has.
* **The rest applies part by part.** Translations add along the parent's axes, the angle and the
  shear add, and the scales multiply. An angle past half a turn is kept by its curve.
* **The engine places it.** `api/animation/rig` gains public functions that compose one joint
  from its parent and take it apart again. `rig::world()` and the editor's node both call them. The
  node also reads where the figure's space is. Until [step 4](#step-4--slots-and-regions) that is
  the space of the nearest item above that is not a 2D joint.
* **`create::joint` makes one** beneath the selected 2D joint, at the end of its bone. The step
  says how a script and the menu choose the 2D kind. `joint::rest`, `transform::place`, parenting
  and grouping work on it by the rules a 3D joint has.
* **It keeps the name its rig gives it**, beside its item name. That name is unique in its figure,
  where an item name is unique in the scene, so two figures of one rig can each have a `root`. A
  file's joints are read and written by it.
* **What it inherits is set by command**, with a form that leaves the joint where it stands.
* **The document saves it**, and the visitors that make pictures skip it. An export writes it as a
  node, as a 3D joint is.

Cases hold a posed chain to `rig::world()` for each choice of what is inherited, with shears,
mirrored parents and a figure turned in the world. They reparent, undo, save and read one, and key
an angle through more than a full turn.

**State, 2026-12-24: 3a is done.** The rules are under 2D joints in
[Scene.md](../../editor/Scene.md#2d-joints). `v3dtest_animation`, `v3dtest_vertical3d` and
`v3dtest_vertical3d_device` pass. What later steps need to know:

* **The joint is `item::flat::Joint`**, in `src/scene/item/flat/`, of `Item::Kind::Joint2D`. The
  figure of step 4a can go beside it. `item::Bone` now holds only the length and the tip, and the
  3D joint holds its own rest, because the two rests are not one type.
* **Its numbers are a `flat::Pose`**, in place of the item's placement, which nothing reads. The
  paths are `translation.x`, `translation.y`, `rotation`, `scale.x`, `scale.y`, `shear.x` and
  `shear.y`. Angles are degrees in the editor and radians in the engine.
* **`rig::compose()` and `rig::localise()`** are public, in `api/animation/rig/Compose.h`.
  `flat::localise()` adds what a drag needs: the nearest angle, the same axis mirrored and the same
  shear of x.
* **`evaluation::Placed::flat`** gives the world matrix of the figure's space and the joint's
  matrix in it. `evaluation::planeOf()` is the one place that finds the space, so step 4a changes
  it there.
* **A joint outside a figure** lies in the space of the nearest item above that is not a 2D joint,
  or in the world's. The 2D joints of one such space count as one figure, and their rig names are
  kept unique. `scene/RigNames.h` holds that rule, which step 4a narrows to the figure item.
* **`create::joint_2d` makes the first joint**, and either command makes a 2D joint beneath one. A
  menu item runs a command with no arguments, so the 2D kind is a command and not an argument.
* **`joint::inherit` and `joint::rig_name`** set the other two. The rig name follows the item's name
  until one is given.
* **For step 3b.** `manipulator::Target` leaves 2D joints out. They are drawn and picked as 3D
  joints are, through `Figures::enter()`. `command::Transform::Change::flat` already records a
  drag.

**3b. Posed in the views.**

* **It is drawn and picked as a bone** in its figure's plane, by what step 3b of JointsAndSkins
  draws a 3D joint with. The step can show it by a mark of its own.
* **The manipulators keep it in its plane.** Translate offers x and y, rotate the ring about z,
  and scale x and y. A drag gives the joint's own numbers through the functions of step
  3a, whatever the joint inherits.
* **Auto key keys the numbers a drag changed.**

Cases turn a joint of a chain in a front view, a perspective view and a figure turned away from
both. They check a joint that ignores its parent's turn, and that nothing moves out of the plane.

**State, 2026-12-24: 3b is done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass, and
its objects are clean in the `verify` tree. The rules are under A 2D joint in
[PickingAndManipulators.md](../../editor/PickingAndManipulators.md#a-2d-joint). The step changed
`src/manipulator/`, `src/tool/Transform`, their cases in `tests/manipulator/` and `tests/tool/`, the
two CMake lists, and the 2D joint parts of `docs/editor/`. What later steps need to know:

* **`manipulator::FlatJoint` moves one 2D joint** for a `Target`. It takes the part of a motion that
  lies in the figure's plane, and writes only the numbers the motion changes.
* **`Manipulator::offers()` says which handles there are.** A target that is only 2D joints has none
  that leaves the plane.
* **A turn changes the angle alone**, so that the bone points where it is dragged. Under a stretched
  parent the bone's y axis then follows by what the joint inherits, and no scale or shear is keyed.
* **The 2D joint has no mark of its own.** It is drawn and picked as step 3a left it, and `src/view`
  is unchanged.

### Step 4 — Slots and regions

**4a. In the scene and the document.** The records 0338 and 0339 choose, for what a first figure
needs:

* **A figure**, with its joints.
* **A slot**: a name, a joint, the attachment it shows at rest, a colour, an optional dark colour
  and a blend mode.
* **A region**: an image, a translation, an angle, a scale and a size in its joint's space, and a
  colour. It may show a sequence of images, with one shown at rest.
* **The setup draw order**, an order over the slots by id.
* **One default skin**, so the form of a skin is there before [step 8](#step-8--skins) adds others.

Each record has a document id, a name and a revision. The document saves them, and an older build
refuses a document that holds one. A reader refuses a slot whose joint is not in the figure, and
says why.

Cases change each record and check what moves the scene's revision. They save and read a figure,
and refuse each kind of broken document.

**State, 2026-12-24: 4a is done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass, and
its objects are clean in the `verify` tree. The scene document is at schema version 9. The rules are
under [Figures](../../editor/Scene.md#figures), and the tables are in
[Files.md](../../editor/Files.md#scene-documents). The step added `src/scene/item/flat/`'s `Figure`,
`Setup`, `Slot`, `Region`, `Attachment`, `Skin` and `Blend`, `src/scene/image/`,
`src/scene/Figures`, `src/scene/Images.cxx`, the codec `FigureCodec`, and `Figures`, `Images` and
`Migrations` in `src/store/internal/`. What later steps need to know:

* **The slot list is the draw order**, the back first, so no second list can disagree with it.
* **`Scene::setup()` changes a figure.** It takes a whole `flat::Setup` and refuses one that does
  not agree. A new record takes its id from `Scene::nextDocumentId()`, which the caller moves on. A
  command can keep the setup before and after.
* **For step 4b.** `Scene::remove()` drops the slots of a joint it takes out, so an undo has to put
  the setup back. `scene::cutOff()` names the slots a new parent would take from their joints, which
  Group and Parent refuse. Two things are left: taking a joint to another figure with its slots, and
  the code that makes an image's path relative to the project and finds the file again.
* **For step 5a.** `scene::figureWith()` finds an item's figure, `scene::flatJoints()` lists its
  joints, and `Scene::imageOf()` finds the file of a part. A slot shows an attachment by name, as
  the engine's rig does, and the first skin is the default.
* **For steps 7b and 7c.** `Attachment::Shape` is a variant, and the `kind` column of `attachments`
  names what a row holds.
* **Only a joint in a figure has a unique name in its rig.** `evaluation::planeOf()` needed no
  change, since the nearest item above a figure's joint is the figure. A 2D joint in no figure
  keeps the plane it had.

**4b. The commands that build a figure.**

* **`create::figure` makes one** with a root joint.
* **Images become regions.** A command takes a list of files, and gives each a slot and a region on
  the chosen joint, in the order given. The menu asks for the files with the platform's dialog.
  An artist reaches a posed figure by this, before CO2 reads layers.
* **Slots and regions are changed by command**: added, removed, renamed, placed and coloured, given
  another joint or image, and moved in the draw order. A slot given another joint can keep its
  parts where they are.
* **Duplicate and delete** take a whole figure, or one slot. Deleting a joint does what record 0338
  says.

Cases build a figure of two joints and three images from a script, with undo after each command,
and hold the menu to the same history.

**State, 2026-12-25: 4b is done.** `v3dtest_vertical3d`, `v3dtest_vertical3d_device` and
`v3dtest_ui` pass, and its objects are clean in the `verify` tree. The rules are in
[Scene.md](../../editor/Scene.md#figures) and the commands in
[Scripting.md](../../editor/Scripting.md#figures). The step added `src/command/figure/`, whose `Change`
is the one command for a figure's records, and `Insert`, `Duplicate` and `Remove` beside it. It
added `src/scene/Slots`, `src/scene/item/Copy`, `src/store/Paths`, `src/document/Figures.cxx`, and
`FigureCommands` and `FigureParts` in `src/app/rig/`. `Parent` takes a joint's slots to another
figure. `script::Type::Texts` is a list of text, and `FileDialog::openSeveral()` in `api/ui/shell`
chooses several files. What later steps need to know:

* **For step 5b.** The menu makes a figure with Create > Figure, and Create > Figure Images puts
  images on the selected joint. [Commands.md](../../manual/editor/Commands.md#build-a-cut-out-figure)
  has a script that makes one. An image's file is `store::fileOf(file.path, project directory)`.
  Nothing watches the files, and only `region::images` with `resize` reads one again. The manual's
  [scene page](../../manual/editor/CutOutFigures.md) says that the views draw no parts
  yet, which 5b changes.
* **For step 7b.** `Change::make()` checks a whole setup, so a command for a mesh is another edit of
  a `Draft`. `command::figure::moveSlot()` keeps the place of regions only, and has to learn a mesh.
* **For step 8.** A joint whose slots a second skin holds does not go to another figure. A copy of a
  slot is in the skins its original is in.
* **No command changes an image's own record**: its name, its pixels to a unit, its parts, or its
  place on disk. One that nothing shows stays in the scene. CO2 reads parts.

### Step 5 — The figure in the views

**5a. The translation into the engine's rig.** ADR-0332 has one translation, which the views, the
constraints of CO6 and the export share.

* **A figure becomes a `rig::Rig`**, with a table each way between a record's id and its place in
  the engine's lists. It is made again only when the figure's structure changes.
* **A frame becomes a `rig::Pose`**, from the joints' evaluated values and the slots' setup values.
* **It reads an evaluation**, so any frame can be posed and no document is changed. The step says
  whether it is a node of the evaluator's graph.
* **It needs no device**, so the headless editor and every case can use it.

Cases compare each joint, slot and image with a rig written by hand. They count how often the rig
is made over a playback, a pose and a new slot.

**State, 2026-12-25: 5a is done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass, and
its objects are clean in the `verify` tree. The rules are under The engine's rig in
[Scene.md](../../editor/Scene.md#figures). The step added `src/scene/figure/`, with `Places`, `Source`,
`Translation` and `Rigs`, and `tests/scene/figure/`. It changed `flatJoints()`, which now reads the
scene once, and `flat/Placement`, whose `engine()` is public. What later steps need to know:

* **It is not a node of the evaluator's graph.** Nothing in an evaluation reads a rig yet, so a
  reader holds a `figure::Rigs` and asks it after evaluating. A rig is made from a `Source` alone
  and a pose from joint poses alone. Constraints, in CO6, place joints and what
  is beneath them, and can make both into nodes then.
* **For step 5b.** `Rigs::of()` gives the rig, or a failure to show in the console.
  `Translation::pose()` gives the pose of an evaluation. `evaluation.placed(figure.id()).world` puts
  the parts in the world. The same pointer means the same rig, so what is made for its images can be
  kept with it. An image's `texture` goes through `store::fileOf()`. A picked part's `slot` is an
  index into `slots.ids()`, and the slot's `joint` into `joints.ids()`. The skin is 0 until step 8.
  One `Rigs` serves one scene.
* **For steps 7b and 7c.** A new shape needs a `shapeOf()` in `Translation.cxx` and an `imagesOf()`
  in `Source.cxx`, or neither compiles. What a mesh reads of its geometry goes into the `Source`, or
  `Rigs` does not see it change.
* **For step 8.** Every skin and what it gives is in the rig already. The joints a skin owns are
  left to add.

**5b. Drawn and picked.**

* **Each view draws a posed figure** through `rig::parts()`, `canvas::Figure` and the world canvas,
  placed where the scene has it. It is one group in depth among the scene's meshes, with its own
  draw order inside it.
* **Its images are read as a game's are**, marked straight or premultiplied, and uploaded once. An
  image that changes on disk is read again. One that is missing draws a plain part, and the console
  names the file.
* **Bones and the selection draw over the parts**, with the view's overlay switches.
* **A click picks the part in front** by the draw order, and where its image is clear the click
  passes to what is behind. It selects the joint the part's slot stands on, so an arm is clicked
  and turned. The step says how a click selects the slot or the figure.
* **A front view along the figure's plane** is one command, since a figure is flat.

Device cases hold a posed figure to a picture drawn by the engine's own calls from the same rig.
They cover each blend mode, a dark colour, a mesh in front of the figure and a hidden figure.
Others pick through a clear corner of an image, and turn the joint that was picked.

**An artist can see and pose a figure from here.** The step's report says how to make one, so the
owner can try it while the later steps go on.

**State, 2026-12-25: 5b is done.** `src/view/figure/` holds the figures as the views show them, and
the renderer and the picker read them there. The rules are in
[Scene.md](../../editor/Scene.md#figures-in-a-view) and
[PickingAndManipulators.md](../../editor/PickingAndManipulators.md#picking). The cases are in
`tests/view/figure/`, `tests/device/FigurePassTest.cxx`, `tests/tool/FigurePickTest.cxx` and
`tests/app/rig/FigureViewTest.cxx`. `tests/support/CutOut.h` makes a figure with image files.

* **A click on a part selects its joint.** `select::figure` (Select > Whole Figure) and a click on
  the figure's box select the figure. No click selects a slot, since a slot is no item.
  `Picker::Hit::slot` holds its document id.
* **`view::show::figure`** shows and hides the parts, and **`view::camera::figure`** faces a figure.

What later steps need to know:

* **For step 7b and 7c.** A mesh and a clip are drawn, picked and outlined already, from the
  engine's parts. `figure::partAt()` and `figure::triangles()` read them. A bounding box, a point
  and a path give no part, so their lines are still to draw.
* **For step 8.** `figure::Figures` asks for the parts of the skin at 0. The skin shown goes there.
* **For step 10.** The draw order view can name what was clicked by `Hit::slot`.

### Step 6 — Points with a bind

A mesh bound away from the setup pose keeps where its joints stood, as ADR-0334 has it. The
engine's `Vertices` cannot hold that.

* **`rig::attachment::Vertices` gains a bind**, and `parts()` and `outline()` move points by it.
  Two forms are known. Spine keeps each point in the space of each joint that moves it. glTF keeps
  the points once, with one matrix for each joint. The step compares them on deform targets, on
  what a frame costs and on what a file holds, and stops for the owner if the choice meets the ADR
  test.
* **Points with no bind mean what they mean now**, so a rig a game builds in code still works.
* **The glTF reader keeps the file's binds** instead of posing the points. The extension's own
  `vertices` can carry a bind, in the form a glTF skin has.
* **Deform targets are added before the joints move a point**, as now.

Cases bind a mesh at a pose far from the setup, and hold its points to glTF's formula at several
poses. `figure.glb` and `effects.glb` give the parts they gave before.

**State, 2026-12-24: done.** `Vertices::binds` holds one matrix for each joint that weights a
point, as glTF does and as ADR-0334 has a skin keep it. The rules are in
[Animation.md](../../api/Animation.md#cut-out-rigs) and [Models.md](../../api/Models.md#reading-a-rig).
The reader's part is in `api/asset/media/internal/attachment/Skinning`, and `RigReader.cpp` is at
886 lines. The cases are in `rig/BindTest.cxx` and `GltfRigBindTest.cpp`. What the two forms cost:

* **A frame**: the same, within about a tenth. For 200 meshes of 100 points on one thread, points
  in each joint's space took 222 µs with two influences a point and 438 µs with four. Points held
  once with matrices took 245 and 453 µs. With a deform the two took 247 and 247 µs, and 494 and
  469 µs.
* **Deform targets**: held once, a target has one offset for each point, as a file has it. Held in
  each joint's space, it needs one for each influence, turned by that joint's bind.
* **A file**: glTF skins hold the points once already. The extension's `vertices` take the same
  matrices in `inverseBindMatrices`, so no second form is added.
* **Changing a weight**: a joint added to a point needs only its matrix, which the mesh keeps.

What later steps need:

* **Step 7b** binds with the inverse of each joint's matrix from `rig::world()`, times the space
  the points are in.
* **Step 14** writes a joint's inverse bind matrix from its node, which has no shear or
  inheritance. It is the inverse of the node's place in the figure, times `rig::world()` at the
  setup pose, times the bind. The reader does the reverse, so a viewer without the extension stands
  the mesh right at the setup pose.
* **A file bound away from its setup pose** draws the same at the setup pose as before this step,
  and nearer to glTF in any other. Both fixtures were bound at theirs and are unchanged.

### Step 7 — Mesh attachments

**7a. The record.** ADR-0340 says what holds the shape of a mesh attachment. The options:

* **A geometry record, as a mesh item's shape is.** The attachment names a `BRep` and maps its
  groups to joints. UVs, weights, shared geometry, undo and the functions of `api/brep/weight/`
  are there already. The engine needs triangles in an order that lasts, and a `BRep` is 3D.
* **The engine's arrays, held by the attachment**: points, UVs, triangles and influences. It is
  close to the file. Every tool that changes a mesh or a weight has to be written again for it.
* **A mesh item beneath the figure, which the attachment names.** It has selection, a deformer
  stack and the weight brush with nothing added. The evaluator's skin deformer and the engine would
  each move its points, and a slot's part would also be an item in the outliner.

The criteria:

* CO3's tracing and its moved, added and removed points and inner edges
* CO4's binding, automatic weights and brush, which are M7's
* CO5's deform keys: what an offset names after a point is added or removed
* a linked mesh, which shares another's shape and weights
* the order of points and triangles through an import and an export
* the polygons and paths that are not drawn, which need points and weights and no faces

The record also settles where a mesh's deform targets are kept, since a file has them before the
editor can key them.

**State, 2026-12-24: done. The owner approved the text of the record.**
The owner chose the first option: a mesh attachment names a geometry record, as a mesh item does,
and the edges an artist set are marked on it.
[ADR-0340](../../adr/editor/0340-editor-a-figures-mesh-is-a-geometry-as-a-mesh-items-is.md) is
accepted. It also rejects an outline whose triangles are worked out.

**What the research for 0340 found, 2026-12-24:**

* **`BRep` has what a flat mesh needs.** It has points, faces, UVs, weight lists and named
  attributes, and every operation gives a new part its values. Splitting an edge or a face adds
  inner points and edges. ADR-0218's shared records and undo by snapshot apply.
* **The builder joins points at one position.** `build::mesh()` would close a slit such as a mouth
  whose lips meet at rest. A figure's mesh needs a build that keeps every point of the file.
* **The builder refuses some triangles** that the engine's lists can hold: two that run along one
  edge the same way, as a flipped triangle does, or three on an edge. The points there have to be
  split, with a note.
* **UVs are on corners.** The engine has one UV for each point, so the translation makes one engine
  point for each UV a point has. A file's mesh has one for each, so its order is kept.
* **Triangle order shows.** The engine draws a mesh's triangles in order, so a sleeve folded over
  itself shows the later one. Faces keep their order in a `BRep`.
* **Deform shapes have a place already.** Step 9 of EvaluationAndDeformers keeps a blend shape's
  offsets as a point attribute of the geometry, and its weight on the item.
* **The engine's `LinkedMesh`** has no shapes of its own. It bends by its source's keys or by its
  own keys of the same shapes.
* **Spine** (its mesh and JSON pages): hull, inner points, automatic edges and edges set by hand.
  The file holds UVs, triangles, points with a bind position for each joint, the hull's count and
  the edges. A linked mesh shares points, edges, UVs and weights. Tracing, generating or resetting
  a mesh removes its weights and deletes its deform keys.
* **Rive** (its meshes page): a contour, points and mostly automatic edges, with forced edges.
* **Unity** (its script reference and 2D Animation page): a sprite holds its points, indices, bone
  weights and bind poses. The artist edits points and edges.
* **Godot** (its `Polygon2D` page): a node holds points, UVs, polygons and each bone's weights.
* **Live2D** (its mesh pages): points joined by edges into triangles, by hand or automatically.
  Generating a mesh again may reset its deformation.
* **Not verified**: what Spine and Rive do to deform keys when one point is added by hand. Neither
  page says. Blender's page on shape keys refused the fetch. A search extract of it says a new
  point takes the same place in every shape. DragonBones and Moho were not found.
  A `BRep` of one face or of loose points was judged from its header and not tried.

**What the steps follow, with the record:**

* **A mesh attachment** names a geometry, and holds the joint of each group and the bind. A
  geometry that only an attachment names is saved.
* **Its points lie in z = 0.** A command that would move one out of the plane is refused.
* **An edge attribute** marks the edges the artist set. New triangles never cross them.
* **Deform shapes** are offsets on the geometry's points, as step 9 of EvaluationAndDeformers keeps
  a blend shape's. CO5 keys their weights on the figure.
* **A linked mesh** names its source attachment and takes its geometry, joints and bind. It keeps
  its own images, colour and keys.
* **A clipping polygon or a bounding box** is a geometry of one face, whose loop is its order.
* **A path** is an `api/curve` curve, with a list of influences for each control point.
* **Order.** Faces keep the order of a file's triangles, and a later one draws over an earlier one,
  as the engine has it.
* **A mesh of more points than the engine's 16-bit index holds** is refused.

**7b. Meshes and linked meshes.**

* **A mesh attachment** has a shape, UVs, weights, a bind for each joint, a colour and images.
* **A linked mesh** names its source attachment and has images and a colour of its own. Deleting
  the source is refused, or takes its links with it, and the command says which.
* **A region becomes a mesh** of the same rectangle by command.
* **Bind and unbind by command**, at the pose shown. Binding gives each point to its nearest joint,
  as step 6b of JointsAndSkins does, and a script sets the weights.
* **The translation carries them**, and the views draw and pick them as they do a region.

Cases bend a weighted strip of an image and hold each point to `rig::parts()`. They bind at a pose
that is not the setup pose, change the source of a linked mesh, and save and undo each.

**State, 2026-12-26: 7b is done.** An attachment can be a `flat::Mesh` or a `flat::LinkedMesh`. The
rules are in [Scene.md](../../editor/Scene.md#meshes-of-a-figure), and the commands in
[Scripting.md](../../editor/Scripting.md#meshes-of-a-figure). The code is in `src/scene/item/flat/`,
`src/scene/figure/Shape`, `src/command/figure/Meshes`, `src/store/internal/` and
`src/app/rig/MeshCommands`. The cases are in `tests/command/figure/MeshesTest.cxx` and beside the
code of each part.

* **A source that is deleted takes its links along**, and the message names them. A deleted joint
  is unbound from the meshes that stay.
* **`brep::build::Options::weld`** turned off keeps points that lie in one place apart.

What later steps need to know:

* **For step 7c.** A new shape needs an overload in each of `Shape.cxx`, `Translation.cxx`,
  `store/internal/Figures.cxx`, `scene/Slots.cxx` and `Setup.cxx`. `bindMesh()` and `weighMesh()`
  act on a `flat::Mesh` and its binds alone.
* **For step 8.** A linked mesh can share its source with a slot of another name, or of the same
  name in another skin. `linkMesh()` puts the new one in the default skin.
* **For steps 9 and 10.** No panel shows a mesh yet, and no view selects its points. A script gives
  and weighs them by number.
* **For step 13.** `brep::build::mesh()` refuses two triangles that run along an edge the same way,
  and an edge of three triangles. `makeMesh()` turns triangles to one side. A reader has to split
  the points of a mesh that folds over itself or shares an edge three times.

**7c. Clipping, boxes, points and paths.**

* **A clipping polygon** has its end slot and which side it keeps. The views clip by it.
* **A bounding box, a point and a path** are drawn as outlines where the view's overlay asks for
  them, at the place `rig::outline()` gives.
* **Each is made and changed by command**, from points in the slot's joint's space, and can be
  bound as a mesh is.
* **Their points are picked and moved** in the views, as a curve item's points are.

Cases clip a part from its slot to its end slot, move a point of each kind with undo, and save
them all.

**State, 2026-12-26: 7c is done.** An attachment can be a clip, a bounding box, a point or a path.
The rules are in [Scene.md](../../editor/Scene.md#clips-boxes-points-and-paths), and the commands in
[Scripting.md](../../editor/Scripting.md#clips-boxes-points-and-paths-of-a-figure). The code is in
`src/scene/item/flat/outline/`, `src/scene/figure/Shape` and `Translation`,
`src/store/internal/Figures`, `src/command/figure/Outlines`, `src/app/rig/OutlineCommands`,
`src/view/figure/Traced`, `src/manipulator/FigurePart`, `src/tool/Picker` and `Transform`, and
`src/command/Vertex`. `src/Renderer.cxx` draws the outlines and `src/control/chrome/Area.cxx` has
their switch. The cases are in `tests/command/figure/OutlinesTest.cxx` and beside the code of each
part. The whole `verify` tree builds clean with it.

* **A path's point and its two handles** are bound and weighed together, though the format holds a
  list of influences for each of the three.
* **A clip whose end slot goes** runs to the front, and the message names it. A clip cannot end at
  its own slot, or go to another figure without its end slot.
* **`bindMesh()`, `unbindMesh()` and `weighMesh()`** are now `bindRegion()`, `unbindRegion()` and
  `weighRegion()`, since they take every kind that has points.

What later steps need to know:

* **For steps 9 and 10.** A figure's points are numbered across its attachments, whichever its slots
  show. A mesh's points have no such numbers, so no view selects them yet. The menus have no item
  that adds a clip, a box, a point or a path.
* **For step 13.** A reader gives a clip and a box as a polygon of one face, whose loop order is its
  points' order. A path keeps the weights of each handle apart. `Path::influences` is empty for a
  path that was never bound.
* **For the steps that solve constraints.** `scene::figure::Translation` gives a path its lengths in
  the setup pose, and its joints by their places in the rig.

### Step 8 — Skins

* **A figure has any number of skins**, the default first. Each gives a slot's names their
  attachments, and can own joints that are there only while it is shown.
* **A name a skin does not give falls back to the default skin's**, which is the engine's rule.
* **The skin a figure shows is chosen** by command. The step says whether a document saves the
  choice.
* **Skins are added, duplicated, renamed, ordered and removed by command**, and an attachment is
  put into one or taken out.
* **The views leave out what the shown skin does**, its parts and its joints' bones.

Cases show a figure in two skins that share a mesh through a linked mesh. They check the fallback,
a joint owned by a skin, and undo of a removed skin.

**State, 2026-12-27: 8 is done.** The rules are in
[Scene.md](../../editor/Scene.md#skins-of-a-figure), the stored form in
[Files.md](../../editor/Files.md), and the commands in
[Scripting.md](../../editor/Scripting.md#skins-of-a-figure). The code is in `src/scene/item/flat/Setup`
and `Skin`, `src/scene/Slots`, `Figures` and `Scene`, `src/scene/figure/Translation`,
`src/store/internal/Figures`, `src/command/figure/Skins` and `Change`, `src/document`,
`src/app/rig/FigureSkinCommands` and `src/view/figure`. The cases are in
`tests/command/figure/SkinsTest.cxx` and beside the code of each part.

* **A document saves the skin a figure wears**, as `Setup::worn`. The payload of a `skins` row goes
  to version 2 for it and for the joints a skin owns. Version 1 is still read.
* **An attachment's name is unique in a skin**, and no longer in its slot. The commands of a region
  take a `skin` to say which is meant.
* **Another skin worn makes no new rig.** `Rigs` keeps the one it has.

What later steps need to know:

* **For step 9a.** The panel's actions are the `skin::*` commands. No menu has an item for them.
  `Setup::shown()` is the skin worn, and `Setup::leftOut()` gives the joints it leaves out.
* **For step 13.** `Skin::joints` holds document ids, and any skin may own joints, the default one
  too. `worn` is 0 for a rig just read.
* **For steps 15, 19 and 20.** `Translation::skin(setup)` is the index to give `rig::parts()`. A
  walk of `Showing::Renders` leaves out the joints the skin worn does, with what hangs from them.

### Step 9 — A figure in the panels

**9a. The outliner.**

* **A figure's row holds its joints, and each joint its slots.** A slot's row holds the attachments
  it can show, with the one it shows marked. Skins have a list of their own under the figure.
* **A row is selected, renamed and hidden** as an item's is, and dragging a slot onto a joint gives
  it that joint.
* **Choosing a slot and choosing a joint** are shared with the views and the other panels.
* **Each kind has an icon.**

**State, 2026-12-27: 9a is done.** `v3dtest_vertical3d` and `v3dtest_vertical3d_device` pass. Its
objects are clean in the `verify` tree. The rules are under The outliner and [Chosen
slots](../../editor/Scene.md#chosen-slots) in Scene.md. The step added `src/control/figure/`,
`src/selection/ChosenSlots` and twelve icons. It changed `src/control/Outliner`, `src/PanelSet`,
`src/tool/Select`, `src/app/Tools`, the figure commands in `src/app/rig/` and their lines in
`CommandSet`, and the Modify menu. The cases are in `tests/control/figure/`, `tests/selection/`,
`FigurePickTest` and `FigureCommandsTest`.

* **A slot is hidden by showing nothing**, since a slot has no flag of its own.
* **Every named row is renamed by a double click**, an item's too.
* **Edit > Delete, Edit > Duplicate and the Delete key act on the chosen slots**, and not on their
  joints. The owner decided the deletion on 2026-12-27. Scene.md has the rules under Copying and
  deleting. `Document::remove()` and `duplicate()` take a `scene::item::flat::SlotSet` for each
  figure, and `command::Together` makes the slots and the items one undo. The cases are in
  `tests/app/rig/SlotEditsTest.cxx`.

What later steps need to know:

* **For step 9b.** `ChosenSlots::of()` gives a figure's chosen slots, each with the attachment
  chosen with it or 0. The editor's one is `app::Tools::slots`, and `PanelSet::Parts` has it.
  `control/figure/Records` lists what a slot can show with the worn skin.
* **For step 10.** Several slots can be chosen, in the order they were clicked. A drag in the
  outliner takes the one slot it began on. `Outliner::follow()` shows how a tree row is dragged.

**9b. The properties editor.**

* **A 2D joint's numbers** are shown in its plane, with its rest, length and what it inherits.
* **A slot's** joint, colour, dark colour, blend mode and attachment are shown and changed.
* **An attachment's** image, place, size and colour are, with a clipping polygon's end slot and
  side and a sequence's images.
* **The figure's** shown skin and its size in pixels to a unit are, where records 0338 and 0339
  have them.

Cases drive each control and check the command it runs. A drag is one change.

**State, 2026-12-28: done.** The rows are in `src/control/figure/properties/`, and the properties
editor and `PanelSet` use them. The chosen slot and what it shows come above Transform on the Item
tab. A 2D joint has the heading Rest, and a figure the heading Figure. The cases are in
`tests/control/figure/PropertiesTest.cxx`, `FigureCommandsTest.cxx` and `JointCommandsTest.cxx`.

* **Commands added.** `joint::length` sets the length of a bone of either kind, by
  `command/figure/bone/Length`. `figure::pixels_per_unit` sets an image file's pixels to a unit, by
  `scaleImages()`. The button Choose Images runs `region::choose_images`, which no script can run.
* **A drag** is followed by `properties::LiveChange`. Each step undoes the one before, so what is
  recorded runs from the start of the drag to its end.
* **For step 10.** With several slots chosen on one joint the editor only counts them. No control
  changes several slots at once.

### Step 10 — The draw order view

* **A panel lists the figure's slots in draw order**, the front at the top. It is a row in
  `control::Panels::kinds()`, so any area can show it.
* **Dragging a row moves a slot**, or every selected slot, and the views follow the drag. It is one
  change, named `draw order`.
* **Commands move the selection** forward, back, to the front and to the back, and can be bound to
  keys.
* **A row shows** the slot's name, its blend mode, whether it is hidden, and where a clipping
  polygon starts and ends.
* **It is the setup order.** The panel's logic is apart from what it changes, so that CO5 can
  give it a keyed order.

Cases drag one slot and several, run each command from a script, and check undo and the parts'
order after each.

**State, 2026-12-28: done.** The panel is `figure::order::OrderPanel` in
`src/control/figure/order/`, of the kind `draw-order`. Its rules are under [The draw order
view](../../editor/Scene.md#the-draw-order-view) in Scene.md. The functions that order slots are in
`src/command/figure/order/Order.h`, and the commands in `src/app/rig/OrderCommands`. The cases are
in `tests/control/figure/OrderPanelTest.cxx`, `tests/app/rig/OrderCommandsTest.cxx` and
`tests/command/figure/OrderTest.cxx`.

* **Commands added**: `slot::forward`, `slot::backward`, `slot::to_front` and `slot::to_back`. They
  take `slots`, or act on every chosen slot, of several figures too. They are on Modify > Figure
  Slot and on Ctrl+], Ctrl+[, Ctrl+Shift+] and Ctrl+Shift+[.
* **`figure::LiveChange` moved** from `properties/` to `src/control/figure/`, since the panel uses
  it as well. `figure::RowPress` tells a drag of a tree row from a click, for the outliner and the
  panel.
* **Where a clip starts and ends** is read from the parts of `view::figure::Figures`, so the engine
  decides it.
* **For CO5.** The panel reads and changes an order only through `order::Source`. A keyed order is
  another `Source`, whose `change()` gives the command that sets a key.

### Step 11 — The record: rigs in files

ADR-0332 has the export write the engine's rig, and an import translate one back.
[ADR-0123](../../adr/scene/0123-interchange-file-readers-fill-a-neutral-scene.md) has every reader fill
the neutral scene. This record says how the two meet. The options:

* **The neutral scene holds the engine's `rig::Rig` and its clips**, with the node of each joint
  and attachment. There is one form of a rig, and one reader that the asset library and the editor
  share. `v3dlib_interchange` gains a dependency on `v3dlib_animation`, and an attachment's place
  in a list becomes part of an import.
* **The neutral scene holds a rig in its own terms**, naming nodes and meshes, as it does cameras
  and lights. Its skins and weights are those a 3D mesh has. A rig then has three forms, and each
  field is translated twice.
* **The editor reads a rig through `asset::media`**, beside the interchange read of the same file.
  Nothing is written twice on the way in. The two reads have to be matched, joint by joint, and the
  writer is still to be placed.

The criteria:

* what the `V3D_rig` reader and writer share, so that one cannot take what the other refuses
* names, order, binds, polygons and unknown fields through a round trip
* what later milestones add: keys and events in CO5, constraints in CO6 and an atlas in CO8
* a file that holds a figure beside 3D meshes, and one with several figures
* what an app that only plays rigs has to link

The record also settles what a file's several clips become in a scene with one timeline.

**State, 2026-12-24: done. The owner approved the text of the record.**
The owner chose the first option, with one library that reads and writes `V3D_rig` for games and the
editor.
[ADR-0341](../../adr/scene/0341-interchange-an-imported-scene-holds-the-engines-rigs.md)
is accepted, and amends ADR-0123 and ADR-0313.

**What the research for 0341 found, 2026-12-24:**

* **The engine's rig holds nearly all the file does**: any number of influences, a bind for each
  joint, every attachment, skins, clips, events and constraints. `skin::Skin` in the neutral scene
  is there because `animation::Skeleton` holds less than a file, with four influences a point.
* **It loses two things.** Deform targets have no names, where `effects.glb` names one `ripple`. A
  mesh's UVs are stretched over the rectangle they span, so an image part comes back cropped.
* **Angles.** The rig's clips hold an angle, and keep a turn past 180 degrees. The neutral scene's
  channels hold quaternions, which turn the short way.
* **Merged keys.** The rig's reader joins visibility keys into what a slot shows, and the slots'
  order keys into one draw order. A second reader would need the same rules.
* **Constraints can be written back.** `constraint::Ik` gives its `settings()`. The other kinds
  were not opened. Constraints and events of 3D models are in the same extension.
* **Linking.** `v3dlib_animation` links glm, `v3dlib_curve` and `v3dlib_type`, which
  `v3dlib_interchange` links already. `v3dlib_interchange_gltf` links MaterialX, so a rig reader a
  game uses cannot be in it.
* **Unknown fields** are ignored by the reader and lost, whichever form is chosen but the file's
  own.
* **Names.** Two joints of one name are not refused. Two attachments of one name on a slot in one
  skin are.
* **Both fixtures have one clip.** Merging several clips, as the 3D import does, drops the second
  key of a part.
* **Blender's exporter writes nothing of `V3D_rig`**, as Models.md states. A rig that goes through
  Blender comes back as joints and meshes.
* **3D skins went the other way.** Step 10 of JointsAndSkins writes `skin::Skin`, not the engine's
  skeleton.
* **Spine** (its import page): data can be imported again into a skeleton. Each item is ignored or
  replaced. That import takes no animations, and drops a mesh's hand-set edges when the
  nonessential data was not exported.
* **spine-unity** (its assets page): exported files are read again when they change. References to
  them stay whole and use the new data.
* **Unreal** (its Interchange and Python pages): files become an intermediary node structure, and
  factories make assets of it. A reimport applies no properties, all of them, or all but those
  changed in the editor.
* **Godot** (its `GLTFDocumentExtension` page): an extension parses its own fields and keeps them
  as additional data on the importer's state or node.
* **Unity's PSD importer** (its properties page): weights and bones last if they remain valid.
* **Not verified**: glTF-Blender-IO's import hooks and DragonBones' importers. No option was built.
  No rig was sent through Blender and back.

**Smaller points, which the record or the steps settle:**

* Put the library beside the glTF one. It links no MaterialX, so a game does not either.
* Keep a figure's joints as scene nodes, since other items can hang from them. Its attachments are
  not also meshes, and its joint keys are only in its clips.
* Keep clips apart by name. An import puts one on the timeline: the first, or one the script names.
  It notes the others until M8 adds clips.
* Match by name when a file is read again: joints, slots, skins, and attachments within their slot.
  No editor ids go in the file.
* Number duplicate joint names on import, with a note. The reader does not refuse them today.
* Add an optional rectangle to a mesh attachment in the extension. Without it, an image part
  shrinks to what the mesh's UVs cover.
* Leave the neutral scene's skins for 3D meshes. The writer reuses that skin code for weighted
  attachments.
* Scale a rig's lengths beside `rescale()`.
* The record amends ADR-0123, and ADR-0313, which places the reader in `asset_media`.

### Step 12 — Rigs read from glTF

* **`V3D_rig` is read by a library of its own**, beside the glTF one and without MaterialX. The
  asset library's reader moves into it, and both the games' loader and the interchange read call
  it.
* **The neutral scene lists each rig of a file** as record 0341 has it: the engine's `rig::Rig`,
  its clips by name, and the scene node of each joint. `rescale()` scales a rig's lengths.
* **The rig keeps two more facts**: the names of a mesh's deform shapes, and the part of its image
  a mesh stands for. The second is an optional field of the extension, and a file without it reads
  as now.
* **Another optional field says whether the scene lights the figure**, as record 0343 has it. A
  file without it holds an unlit figure. A game may ignore it.
* **A joint stays a node of the scene**, since other items can hang from it, and its keys are in
  the rig's clips alone. An attachment's node is not also a mesh or a group.
* **Images keep their pixels or their file**, with the rectangle each part shows.
* **A broken rig refuses the file** for the reasons
  [Models.md](../../api/Models.md#reading-a-rig) lists, in the same words as the asset library gives.
* **Code goes in files of its own**, in subdirectories, since both readers are near their limits.

Cases read `figure.glb` and `effects.glb` and compare each with what `asset::media` loads. They read
a file with a figure and a 3D mesh, and each refusal.

**State, 2026-12-25: done.** `v3dlib_interchange_rig`, in `api/interchange/rig`, reads
`V3D_rig`. The model loader reads a skeleton's constraints and events through it too. The rules
are in [Interchange.md](../../api/Interchange.md#rigs-in-gltf) and
[Models.md](../../api/Models.md#reading-a-rig). What the glTF reader takes for a figure is in
`gltf/internal/Figures`, and `Scene::figures` holds each `figure::Figure`. The cases are in
`rig/tests/RigsTest.cxx`, `gltf/tests/FigureTest.cxx` and `tests/RescaleFigureTest.cxx`.

* **The new facts**: `attachment::Mesh::targetNames`, `Rig::lit` from the rig's `lit`, and
  `rectangle` on a mesh or a linked mesh. The rectangle needs no member of its own, since
  `rig::Image` holds it and the mesh's uvs run across it.
* **An attachment with something of the scene beneath it** stays a node, without its mesh.
* **A material only attachments wear** is not one of the scene's. Its texture is named by the rig's
  image, and its bytes are in `Scene::images`.
* **A figure with a joint outside the scene that is read** is left out with a note.

What later steps need:

* **Step 13** reads `Scene::figures`, and took out the reader's note of each figure.
* **Steps 14 and 20a**: both writers note that a figure is left out, at the end of their setup. Each
  step removes its own. The glTF writer is at 919 lines and the USD writer at 982, so a figure's
  part needs files of its own.
* **Step 14** writes `rectangle` when a mesh's uvs do not reach the edges of its part, `lit` when it
  is true, and `extras.targetNames`.

### Step 13 — Rigs read into the editor

* **A rig becomes a figure** with its joints, slots, attachments, skins and images, under its own
  name, as one change with one undo.
* **A joint's rest is its setup**, and its translation, angle, scale and shear keys are measured
  from it. An angle past half a turn is kept.
* **A weighted mesh** gets a group for each joint, and its bind from the file.
* **One clip goes on the timeline**: the first, or the one a script names. The import notes the
  others, until M8 gives the editor clips.
* **What the editor cannot hold yet is noted**: keys of slots, deforms and the draw order,
  constraints and events.
* **The figure's light switch** is set as the file has it.
* **Two joints of one name** are numbered, with a note.
* **Images inside the file** are written into the project, as an import's textures are.
* **Lengths take the document's unit**, a joint's length and an attachment's points among them.
* **A file with no figure** imports as it did.

Cases import both fixtures, translate each figure back, and hold its parts to those the asset
library's rig gives, at the setup pose and at frames of the clip. One case imports a file twice
into one scene.

**State, 2026-12-29: done.** An import makes a figure of each cut-out rig in a glTF file. The rules
are in [Files.md](../../editor/Files.md#importing).

* **The code is in `src/scene/exchange/cutout/`**, which `Importer` calls through its `Figures`.
  `command::Import` puts the figures and their images into the scene, `document/Import.cxx` holds
  `Document::importScene()`, and `keepImages()` writes the images.
* **The cases** are in `tests/scene/exchange/cutout/FiguresTest.cxx` and
  `tests/document/ImportFiguresTest.cxx`. The first translates each figure back and compares its
  parts with the asset library's, at rest and through the clip.
* **`project::import_scene` takes a `clip`.** One that no figure in the file has is refused.
* **A figure item has a light switch**, `Figure::lit()`, saved at version 3 of a figure.
  `figure::Source` and the rig hold it. Step 19a adds its command and its row in the properties.
* **A mesh keeps its targets** as those of its geometry, and the translation writes them to the rig.
  Their keys are left out with a note. Step 15 has the targets to write, and no weights.
* **A linked mesh that does not take its source's deforms** is noted, since the editor has no such
  flag. Step 15 writes each linked mesh as one that does.
* **The glTF reader no longer notes each figure.** The editor's import is its only caller. An import
  that keeps all of a rig reports nothing left out.

### Step 14 — Rigs written as glTF

* **The library that reads `V3D_rig` writes it**, and the glTF writer calls it. It also makes the
  standard nodes under it, as [Models.md](../../api/Models.md#cut-out-rigs-in-gltf) states: quads for
  regions, skinned triangles for meshes, rest visibility, and shear, inheritance and length on the
  joints.
* **A viewer without the extension** shows the figure at its setup pose with the parts it shows at
  rest.
* **Joint keys are written** on the nodes, and a shear's through `KHR_animation_pointer`.
* **A weighted attachment is written by the code that writes a 3D mesh's skin.** A point that
  follows more than four joints keeps the four largest, normalised, with a note.
* **Each image is written once**, where the glTF writer puts a material's textures.

Cases write a rig with every kind of attachment and read it with `asset::media`, field by field.
They pass the Khronos validator, and read each fixture, write it and read it again.

**State, 2026-12-26: done.** `gltf::write()` writes a scene's figures.
[Interchange.md](../../api/Interchange.md#rigs-written-as-gltf) has the rules, and what is left out
with a note.

* **The writer is `api/interchange/rig/write`**, and `writeFigures()` in its `Figures.h` is what
  the glTF writer calls. The buffer, the influences and the skin's JSON moved there from
  `gltf/internal/`, so a mesh's skin and a figure's are one code.
* **The reader changed in four ways.** The deform keys of a mesh with more than one target are read,
  which it refused. A linked mesh that bends by its own keys is keyed by its own `weights`. A part
  that turns about z alone keeps the sign of its scale. A channel that names no node is ignored.
* **The cases** are in `gltf/tests/WriteFigureTest.cxx`, with `SameRig.h` beside it for comparing a
  rig and a clip field by field.
* **For step 15.** `Figure::joints` has to name a node for each joint, each beneath its parent's,
  with the roots beneath one node. A figure without them is left out with a note. A texture of
  the rig is a file by its whole path, or an image of the scene by its name. The keys of a
  joint belong in the figure's clips and not in the scene's channels.
* **Its `verify` objects are clean**: the object of each `.cxx` the step adds or changes.
* **For step 20a.** The USD writer leaves out a rig a scene holds, with its own note. The editor
  gives it meshes, and no rig.

### Step 15 — Rigs exported

* **Every figure of the scene is exported** through the translation of step 5a, beside the scene's
  other items. Hidden figures follow the rule hidden items have.
* **The keys of its joints are measured in the parent's space**, as the format has them. They are
  one clip.
* **Whether the scene lights a figure is written**, in the extension's optional field for it.
* **This step is the glTF export.** [Step 19](#step-19--figures-rendered) writes a figure to RIB,
  and [step 20](#step-20--figures-in-usd) to USD.
* **Import of an export** gives the same figure, and an export of an import gives the same rig in
  the same order.
* **The export runs headless** by `project::export_scene`.

Cases round-trip a figure made in the editor and each fixture. Blender reads one of each back
through `read_exports.py`, with its joints, planes and skinned meshes where the editor has them.

**State: done 2026-12-29.** `cutout::Exported` in `src/scene/exchange/` makes the figures, and
`Exporter` asks it when `Baking::figures()` says the format holds rigs. The keys code of `Exporter`
moved to `src/scene/exchange/motion/`, since a joint's keys are made as any item's are.

* **Joints keep the file's order.** `scene::flatJoints()` gave a figure's joints breadth first,
  which is not how Blender's rigs list them. It gives them in the scene's order now, each after its
  parent, and an import adds a rig's joints in the rig's order.
* **The clip is called `animation`.** A joint posed off its rest with no curve has one key at frame
  0. Keys before frame 0 are cut there.
* **Not written:** the skin a figure wears, with a note, and what the editor's records hold beyond a
  rig. [Files.md](../../editor/Files.md#figures-in-an-export) lists it.
* **The cases** are `ExportedTest`, `ExportFiguresTest` and one in `HeadlessTest`. Blender's reads
  are `blender_puppet.json` and `blender_figure.json` in `vertical3d/tests/fixtures/`.
* **For step 19.** `Document::exportRib()` counts the figures it leaves out and logs each. That note
  goes when RIB writes them.
* **For step 20.** `Baking::figures()` turns the rig on for a format. The joints then have no
  channels.

### Step 16 — The records: a figure in a render

A path tracer has no draw order and no blend modes, so three choices are open. Each record is a step
for one agent. Each builds small scenes for `moya.exe` in a scratch folder to judge its options, and
changes no code.

**16a. The draw order.** ADR-0342 says how a render shows parts that lie in one plane, back to
front. The options:

* **Each part stands a little in front of the one before it.** It works in every renderer and every
  file. The gap has to exceed a ray's rounding at the figure's distance from the origin. Parts then
  cast thin shadows on each other and shift as the camera moves to the side. Seen from behind, the
  order is reversed.
* **moya settles hits at one distance by a layer number.** Parts stay in one plane, and no gap has
  to be chosen. It changes the traversal of the CPU, HIP RT and OptiX, which round distances apart.
  The number means nothing to another renderer that reads the RIB or the stage.
* **One surface for the figure, whose material lays the parts over each other.** The order, the
  clips and the blend modes between parts are exact. Each figure has a material of its own, which
  grows with its slots and is made again as joints move. A part is not an object of its own in
  Cryptomatte, in a light link or in a stage.
* **The engine draws the figure into a picture, and the render shows that on a card.** It matches
  the view exactly, blend modes between parts included. It has a fixed resolution and needs a
  device that a headless batch may not have. Each frame has an image to keep, and motion blur is
  lost.

The criteria:

* parts that overlap, with soft edges and holes, seen from the front, the side, behind and far from
  the origin
* shadows, reflections and 3D items between two figures and close to one
* the CPU, both GPU back ends, and the same picture on every run
* what RIB and USD can carry, and what another renderer shows
* 200 slots, a joint that moves over the shutter, and a frame made again after each edit
* what the blend modes of 16c can then be given

**State, 2026-12-24: done. The owner approved the text of the record.**
The owner chose the second option: moya reads an order number within a figure and ignores distance
there. [ADR-0342](../../adr/offline/0342-offline-a-figures-parts-are-ordered-by-number.md) is
accepted.

**What the research for 0342 found, 2026-12-24:**

* **Parts in one plane do speckle.** 40 overlapping opaque quads were traced with `moya --hits`,
  from the `hip-release` build. The wrong part won at 70 to 84% of the pixels where parts
  overlap. The CPU and HIP RT disagreed on 9,770 of 25,600 pixels in one such picture.
* **How large a gap has to be**, in steps of 2^-23 of the distance from the origin, or of 1 if that
  is larger. The camera was 5 units from the figure. Wrong pixels, in percent, CPU then HIP:

  | From origin | No gap | 2 steps | 8 steps | 16 steps |
  |---|---|---|---|---|
  | 0 | 81, 77 | 6.3, 5.6 | 0.2, 0 | 0, 0 |
  | 10 | 83, 75 | 0, 0 | 0, 0 | 0, 0 |
  | 100 | 71, 70 | 0, 0 | 0, 0 | 0, 0 |

  16 steps is about 2e-6 of the distance. 200 parts then take 4 mm at 10 units and 4 cm at 100.
* **A gap shifts the picture.** At 1,000 units, 40 parts 64 steps apart showed another part than
  the flat figure at 30% of the pixels, on a figure turned by half a radian.
* **A ray that leaves a surface starts 256 floats off it** (`offsetStart`). A part closer behind
  a transmitting one is missed. A test found it from a gap of about 2e-5 to 3e-5 of the distance.
  For 200 parts that is about 6 cm at 10 units and 60 cm at 100.
* **The same offset keeps flat parts from shadowing each other**, since the ray starts past them.
* **Both faces are drawn in the views**, in draw order, so the order is the same from behind.
* **Every device asks moya's code about each hit on a cut-out surface**, so a group rule has a
  place to be. The first hit accepted hides others at its distance (Wald, arXiv 2605.16697, on
  RTX). A group's hits therefore have to be recorded and not accepted until all are seen.
* **Parts can leave the plane during a shutter.** Each placement turns by its own shortest way.
  With a figure turning 30 degrees and an arm 60, the planes are 4 degrees apart at worst, by
  calculation. Parts placed within the figure's own space, or as scene points, stay in one plane.
* **Every blend mode is light plus a share of what is behind.** From the canvas's own factors, with
  a premultiplied colour c and alpha a, over b: normal c + b(1 - a), additive c + b, multiply
  b(c + 1 - a), screen c + b(1 - c). Screen does not need to know b at the hit.
* **moya's opacity is one number.** Three of the modes need one for each colour channel. moya
  carries light by wavelength, so a channel's share is approximate.
* **An emission that varies over a surface works**, tested with a ramp on a layered material.
  `offline/Lights.md` is right, and one bullet of `offline/Materials.md` still denies it.
* **Iray** (its paper, arXiv 1705.01263, section 4.4): decals are thin layers of virtual geometry
  in a list with priorities. A ray steps through the list on the same surface, and a new ray is
  cast at the list's end. It names precision problems as the reason not to use real offsets.
* **V-Ray** (a copy of its VRayDecal page): the larger Order is on top.
* **spine-unity** (its components page): each attachment is offset by a z-spacing against
  z-fighting. Forum posts report the order reversed when the skeleton is turned 180 degrees.
* **Read only in search extracts, since the pages refused the fetch or were not opened**: Harmony's
  nudging, Grease Pencil's 2D layer order, and Cycles' coloured transparent surface. Blender's
  developers say in a bug report that which of two coplanar faces shows is arbitrary.
* **Not verified**: The gap sizes were measured for parts written as scene points. Parts each
  placed by a transform of their own were not, and may need a larger gap. OptiX was not run, since
  no NVIDIA GPU is here. The group rule was not built, so its cost with 200 parts is not known.
  Moving parts were calculated and not rendered. How RenderMan, Arnold, Redshift and Octane order
  coplanar surfaces was not found.

**What the steps follow, with the record:**

* **A part that folds over itself** shows its later triangle, as the views do.
* **Two figures in one plane** have no order between them, as any two surfaces have none.
* **Parts are placed as scene points**, or within the figure's own space, so that they stay in one
  plane while the shutter is open.
* **The figure and the number** are a moya attribute in RIB and `moya:` primvars in USD.
* **The USD export also leaves a small gap between the parts** for other renderers, as the owner
  chose on 2026-12-24. moya ignores distance within a figure, so the gap changes no order.
* **For record 0344**: every mode is added light and a share, for each colour channel, of what is
  behind. Parts blend with each other and with the scene by one surface that has both.

**16b. The light on a figure.** ADR-0343 says how a figure's painted colours meet the scene's
lights. The views show the colours as they are painted. The options:

* **A figure shows its own colours**, as emission that no light changes. It matches the view. It is
  bright in a dark scene, and it lights what is near it unless that is turned off.
* **A figure is a matte surface**, lit as any other. It sits in a 3D scene, and its colours are
  those painted only under one light.
* **The artist chooses for each figure**, with one of the two as the default. It is a setting to
  save, show and export.

The criteria:

* a flat 2D film, and a figure among 3D items
* its shadow on a floor, and what it adds to the light
* how near the picture is to the view, once the display's transform is applied
* what RIB and USD carry

**State, 2026-12-24: done. The owner approved the text of the record.**
The owner chose a switch on each figure, off for a new one, so it shows its own colours. The owner
also chose that a figure in its own colours is seen and does not light the scene, and that an
additive part keeps its own colour on a lit figure.
[ADR-0343](../../adr/editor/0343-editor-a-figure-shows-its-own-colours-unless-lit.md) is accepted.

**What the research for 0343 found, 2026-12-24:**

Scenes were rendered by `moya.exe` from the `hip-release` build, on the CPU: a card 1 by 2 units
on a grey floor under a distant light of intensity 1. Values are linear.

* **Own colours are exact in the film.** White gave 1.0 and red gave its own value, with no noise,
  whether the light was in front, behind or off.
* **A lit white card changes with the light.** It gave 0.18 lit from the front, 0.054 from the side
  and 0.045 from behind, where only the floor lit it. With no light it was 0.
* **The display view changes paint.** This is the default ACES 2.0 view against sRGB paint, worked
  out with OpenColorIO, of 255:

  | Paint | Default view | Un-tone-mapped |
  |---|---|---|
  | 255, 255, 255 | 180, 180, 180 | the same |
  | 230, 26, 26 | 177, 23, 19 | the same |
  | 128, 128, 128 | 98, 98, 98 | 127, 127, 127 |

* **Inverting the view is no answer.** White needs an emission of 128. Its card then lit the floor
  to 7.9, where the light alone gave 0.13. moya always uses the default view for a picture.
* **What an emitting card adds to the floor before it**: 0.061 for white and 0.03 for red. A lit
  white card adds 0.011. Under a light strong enough to show it as white it would add 0.062, by
  calculation. The glow is only out of place in a scene darker than that.
* **Clear parts light the scene.** At opacity 0.5 a card still added 0.057 of 0.061. `docs/TODO.md`
  has this, and step 16c found the same at opacity 0.
* **Hidden parts do too.** A white emitting card behind a black one lit the floor before them to
  0.053 of 0.061 at a gap of 2e-6, 0.022 at 1e-4 and 0 at 0.01. A shadow ray starts past the part
  in front. Parts in one plane would all leak so.
* **RIB cannot turn this off today.** `Attribute "visibility"` is reported as not read. A
  material's light has no switch either.
* **Time was no guide.** One card and 40 overlapping ones took 2 to 3 seconds in either form.
* **glTF** (`KHR_materials_unlit`): unlit is a constantly shaded surface, meant in part for
  hand-drawn looks. It does not mention tone mapping.
* **Godot** (its `SpriteBase3D` page): `shaded` is false by default.
* **Unity** (its 2D lights page): a sprite dragged into a scene uses `Sprite-Lit-Default`.
* **Blender 5.3**, run here: a Grease Pencil object and each of its layers have a switch for
  lights, on by default. A Cycles material can be left out of light sampling, by `NONE` in
  `emission_sampling`.
* **Read only in search extracts, since the pages refused the fetch or were not opened**: After
  Effects' `Accepts Lights`, and `Casts Shadows` with on, off and only. Harmony lights flat
  drawings through nodes that give them volume. A pull request for Blender proposed lights off by
  default for new layers, since many users found them confusing.
* **Not verified**: spine-unity's default shader, Moho, Arnold, RenderMan, and the GPUs. Textured
  cards, mirrors and Hydra were not rendered. A surface that does not light the scene was not
  built.

**Smaller points, which the record or the steps settle:**

* Read a figure's images as any sRGB texture. Do not invert the display view: white would become an
  emission of 128.
* Let a render choose its display view, and leave the default alone. This is a new entry for
  `docs/TODO.md`.
* Light both sides of a figure, as a matte surface with no shine.
* Keep the switch on the figure, not on each slot. A slot can gain one later.
* Write emission or a matte base into the material, which RIB and USD both carry. Add moya's marker
  for "does not light the scene". Other renderers will let the figure glow a little.

**16c. The blend modes.** ADR-0344 says what a render shows for a slot that is additive, multiply or
screen, for which moya has no surface. It follows 16a, since two of its options blend parts within
the figure already. The options:

* **moya gains a surface for each mode.** An additive one adds light and lets every ray through,
  and a multiply one tints what passes. Screen does both. Each needs an opacity for each colour
  channel, where moya's is one number.
* **Each mode becomes the nearest surface moya has**: emission with an opacity for additive and
  screen, and thin-walled tinted transmission for multiply. Nothing is added to moya, and the
  picture differs from the view.
* **The modes act within the figure alone**, where 16a's choice can do that, and the figure is laid
  over the scene behind it as a normal part.
* **Normal blending in place of a mode**, with a note that names the slot.

The criteria:

* glows, shadows and highlights, as artists use the modes
* a part over another part, and over a 3D item
* light added to the scene or taken from it, and noise
* the alpha of the picture
* what each file holds

The record also says how linear blending differs from the views' display space at a soft edge, and
whether that is left as it is.

**State, 2026-12-24: done. The owner approved the text of the record.**
The owner chose the first option: a render shows what each mode says, over the figure's parts and
over the scene, by a surface moya gains.
[ADR-0344](../../adr/offline/0344-offline-a-blend-mode-adds-light-and-passes-each-colour.md) is
accepted.

**What the research for 0344 found, 2026-12-24:**

* **Every mode is added light plus a share of what is behind**, by the canvas's blend factors. With
  a premultiplied colour c and alpha a: normal adds c and passes 1 - a, additive c and 1, multiply
  0 and c + 1 - a, screen c and 1 - c. The last two shares are for each colour channel.
* **Over nothing**, with moya's rule for a fog, alpha is one less the mean share that passes. A
  glow has alpha 0 and still adds its light. A multiply part is black with a grey alpha, so over a
  plate it darkens and does not tint. The views give multiply and screen the alpha of normal.
* **moya can make the camera's picture today** with a thin OpenPBR sheet: transmission 1, a tint,
  no specular weight, an index of 1.0001 and an emission. A glow of (0.5, 0.3, 0.1) over 0.4 gave
  0.9, 0.7, 0.5 with no noise. An ordinary part at opacity 0.5 over nothing varied by 0.017
  between pixels at 256 samples.
* **The same sheet fails elsewhere.** Its shadow on a wall under a distant light was 0, where the
  lit wall was 0.18. Its alpha over nothing was 1. Twelve clear sheets showed the surface behind
  them, and 16 showed black, since each is a bounce and `maxDepth` is 12.
* **A cut-out part's shadow is right**: opacity 0.5 let half of the light through.
* **Tints by wavelength are not tints by channel.** A grey is exact. Results, ACEScg:

  | Tint | Behind | By channel | moya |
  |---|---|---|---|
  | 0.8, 0.4, 0.2 | 0.8, 0.4, 0.2 | 0.64, 0.16, 0.04 | 0.68, 0.19, 0.04 |
  | 0.2, 0.7, 0.3 | 0.1, 0.1, 0.9 | 0.02, 0.07, 0.27 | 0.01, 0.11, 0.20 |

* **Linear light against the views' display space**, as display values from 0 to 1, by calculation
  with sRGB's curve and no view transform. The largest difference is 0.03 for multiply, 0.10 for
  screen, 0.31 for additive and 0.24 for a normal edge half covered. 0.5 added to 0.5 is 1.0 in
  a view and 0.69 in a render. A half-covered white edge over black is 0.5 and 0.74.
* **Blending within the figure alone leaves a seam.** A glow is added over the body and laid over
  the scene past its outline.
* **A lit additive part returns more light than it receives**, since it reflects and passes all of
  it. A lit screen part reflects c and passes 1 - c. A multiply part sends out no light.
* **For record 0343: an emitting cut-out lights the scene where it is clear.** A card of opacity 0
  lit a wall to 0.179, and the same card opaque to 0.203. `docs/TODO.md` already has this. A part
  that shows its own colours by emission needs it mended.
* **What files carry.** OpenPBR's and MaterialX's `surface` opacity are one float. Thin tinted
  transmission with emission says all three modes in both, and RIB and hdMoya carry such networks.
* **UsdPreviewSurface** has one float of opacity. In its `transparent` mode the emission stays at
  full weight, so additive is exact, while multiply and screen pass grey. moya reads that opacity
  as OpenPBR's, which fades emission, and Blender 5.3 does not read `opacityMode`.
* **Cycles**, read in its source on GitHub: the transparent closure has a colour. A shadow ray
  multiplies by it, alpha is one less it, and a ray that passes keeps its origin and moves its
  start distance. It counts such passes apart from other bounces.
* **Blender's 2.81 notes**, read in a copy: Eevee's additive and multiply modes were replaced by
  shader nodes that Cycles also renders.
* **Standard Surface** (its specification): opacity is a colour, and scales the emission too.
* **OpenPBR** (its specification): opacity is a float, for the presence of the whole surface.
* **Unreal** (its path tracer page): coloured shadows come from Thin Translucent or solid glass.
  The page does not name additive or modulate.
* **Spine** (its slots page): the modes are Photoshop's Linear Dodge, Multiply and Screen. It says
  nothing of transparent backgrounds.
* **A guide to premultiplied alpha** (dtrebilco/PreMulAlpha): additive is alpha 0, and one alpha
  holds only a grey multiply.
* **Not verified**: the GPUs, since these scenes ran on the CPU. Option A was not built, so its
  noise on a lit figure and its cost are not measured. Parts in one plane were not rendered with
  the modes, since 0342's order is not built. No other renderer was run on the thin sheet. Arnold,
  RenderMan, Karma, Redshift and Harmony's exports were not found or not read.

**What the steps follow, with the record:**

* **Blend in linear light, and leave the views as they are.** Multiply hardly changes. Glows look
  weaker and light soft edges look wider than in the view. The manual should say so.
* **Alpha is one less the average share that passes**, as moya already does for fog.
* **Write the mode as an OpenPBR thin sheet** with a tint and an emission, no reflection, and an
  index of one, where the part shows its own colours. OpenPBR has no matte surface that also passes
  all the light, so a lit part needs MaterialX's sum of a matte node and a clear thin one. moya
  treats either as opacity. Only a sheet with a mark gets
  this, as the owner chose, so no scene that renders today changes.
* **USD preview for tools without MaterialX:** additive is exact by the USD specification, and the
  other two pass grey.
* **An additive part has no mask or depth of its own**, because it covers nothing. The others count
  by how much they hide.

### Step 17 — A figure as geometry and materials

* **`rig::parts()` becomes meshes and materials**, once, for the translator, the RIB export and the
  USD export. It is in `src/scene/figure/`, which both the renders and the exports can use, and
  needs no device.
* **A part becomes a mesh** of its triangles in the scene's space, with its UVs. It
  lies in the figure's plane, and holds its figure and its number in the draw order, as record 0342
  has it. It has the name of its figure and slot.
* **A part's picture, colours and tint become a material**, as a `material::Material` that
  `Networks` can write. A figure the scene does not light gives an emission, marked for moya as
  seen and lighting nothing. A lit one gives a matte surface, and its additive parts an emission,
  as record 0343 has it. For a blend mode, record 0344 makes it a surface that adds that light and
  tints what passes, in the form 16c gives. Parts with the same image, colours and mode share one.
* **An image's alpha is read as the views read it.** The step checks a straight and a premultiplied
  image at a soft edge, and leaves no dark fringe.
* **A clip cuts the meshes.** `PolygonClip` in `api/render/realtime/canvas/` already cuts a part to
  a polygon, inside or outside. It has nothing of Vulkan in it. The step moves it where the figure
  and the canvas can both call it.
* **A part is kept while it does not change.** Moving a joint changes a region's place and a mesh's
  points, and no material.

Cases give it rigs written by hand with every kind of drawn part. They hold each mesh to the parts
it came from, count the materials, and check a clip of each side and a figure turned in the world.

**State, 2026-12-26: done.** Nothing is left. The rules are in
[Scene.md](../../editor/Scene.md#a-figure-as-surfaces). `PolygonClip` is now
`v3d::animation::rig::PolygonClip`, in `api/animation/rig/`, with its cases in that library's suite.
The rest is `Surfaces`, `Surface`, `Shown`, `Look` and `Paint` in `src/scene/figure/`. The cases are
in `tests/scene/figure/SurfacesTest.cxx` and `tests/render/FigureLookTest.cxx`, which renders each
look.

What later steps need to know:

* **For steps 19 and 20.** A `Shown` is made from what the views' `Posed` holds. The caller takes
  out the parts on hidden joints and slots, and never a `ClipStart` or `ClipEnd`. `Shown::rig` can
  share a `Translation`'s pointer, as `boost::shared_ptr<const Rig>(rig, &rig->rig)`.
* **`Surface::figure` is a document id of 64 bits**, and moya's `figure` holds 32. Step 19 narrows
  it.
* **`Networks` writes a look's material and not its mark.** `Look::blended` and `Surface::lightless`
  are given to moya apart, and so are `figure` and `order`.
* **`Rig::lit` is never set by the translation yet.** Step 19a adds the switch to the figure, and to
  `figure::Source`.
* **An image that is repainted** keeps its look, whose file is the same. Its texture is moya's to
  read again.
* **The images' function** gives each file whole, or relative to the working directory, since
  `Networks` takes it from there.

### Step 18 — What moya gains

What records 0342, 0343 and 0344 ask of moya, and nothing else.

**18a. The order of a figure's parts.** Record 0342 asks for it in the traversal.

* **Among one figure's parts the highest number is in front**, whatever their distances, and a
  later triangle of a part is over an earlier one. The nearest hit accepted on a GPU hides others
  at its distance, so a figure's hits are recorded until all are seen.
* **A ray that passes through a part** goes on from the same place to the next number below it.
* **The cost is measured** for a figure of 200 parts that overlap, which record 0342 leaves open.
* **RIB names the figure and the number** by an attribute moya's client reads, and constant
  primvars in the `moya:` namespace name them in USD.

**State, 2026-12-24: 18a is done.** An instance has a `figure` and an `order`, in the scene, in RIB
as `Attribute "moya" "int figure" [1] "int order" [3]`, and in USD as `primvars:moya:figure` and
`primvars:moya:order`. [Traversal.md](../../offline/Traversal.md#figures) and
[Integrator.md](../../offline/Integrator.md#through-the-parts-of-a-figure) state the rules.

* **`kernel/geometry/figure`** holds `Part` and `Front`, which keep the hit in front for the CPU,
  brute force, HIP and CUDA. The CPU compiles its search twice, so a scene without a figure does
  none of the work.
* **`kernel/integrate/figure`** takes a ray on below a part, for the path, shadow rays and caustics.
  The path calls `goOn()` where it passes a surface, and a shadow ray passes one in `passing()`.
  Those are the places where step 18b tints the ray.
* **The cost for 200 parts, about fifty deep**, as whole renders against parts a small gap apart. On
  the CPU an opaque figure takes 1.7 times as long, one of half opacity the same, and one of a
  tenth 0.6 times. On the RX 6600 they take 2.9, 1.3 and 0.8 times. The numbers are in
  `moya/bench/Baseline.md`. That leaves record 0342 standing.
* **A scene without a figure** renders to the same bytes on the CPU and the GPU, in ten references,
  and takes no longer.
* **Limits.** A ray that scatters or transmits at a part leaves the figure, and does not meet the
  parts below it. There is no medium between parts. Parts under native instances of their own in
  USD are parts of separate figures. An emissive part under another still has light samples drawn
  on it, which is for step 18c.
* **OptiX's cases** are written and compiled, and join those MoyaOptix runs. The `cuda` tree does
  not link at present, since it takes the headers of `x64-Debug`'s own OIDN before those of the
  static OIDN it links.

**18b. The blend modes.** Record 0344 asks for a surface that adds light and passes a share of each
colour.

* **A ray that passes is tinted and goes straight on.** It is not counted as a bounce. A shadow ray
  is tinted by the same share.
* **Alpha is one less the average share that passes**, as it is for fog.
* **RIB and hdMoya carry the surface** in the form 16c gives. Only a material with a mark is
  passed through so, as the owner chose, and a sheet without one stays glass. The step names the
  mark in RIB, in USD and in a material network.
* **The noise and the cost are measured** for a part that reflects light and for a stack of 200
  parts, which record 0344 leaves open.

**State, 2026-12-24: 18b is done.** A marked thin surface passes a tinted ray, on the CPU, HIP and
CUDA. moya's suites pass on the CPU and the RX 6600, and CUDA is compiled and not run. The rules are
in
[Integrator.md](../../offline/Integrator.md#blended-surfaces) and
[Materials.md](../../offline/Materials.md#a-blended-material).

* **The mark is `blend` on the scene's material.** RIB says `Attribute "moya" "int blend" [1]`, a
  MaterialX document `moyablend="true"` on its material node, and USD
  `bool inputs:moya:blend = 1` on the surface shader. A closed surface with the mark is reported.
* **The share that passes is `Bsdf::passes`.** `bounce()` in `Paths.h` takes a path on or
  scatters it, and `opacity/Clear.h` tints a shadow ray.
* **A sheet is a sample's first hit by the share it hides**, so a glow has no mask, depth or ID.
  `PathState::seen` holds what the sample has met.
* **The reference is `paths-blend`**, in RIB and USD, and the cases are in
  `renders/transport/BlendTest.cxx`.
* **A scene without a mark** renders to the same bytes, in 33 references on the CPU and the RX 6600,
  and takes no longer. A GPU compiles the surface stage twice for that, as
  [Devices.md](../../offline/Devices.md#the-gpu-layer) says.
* **The cost for 200 parts, about fifty deep**, against opaque ones: a figure of glows takes 27
  times as long on the CPU, since a path passes them all. With one glow in ten parts it takes the
  same.
* **The noise.** A lit part that passes a half takes about three times the samples of a matte at
  half opacity for the same error, and a glow makes hardly any. The numbers are in
  `moya/bench/Baseline.md`.
* **Limits.** A lit additive part, whose light and share pass one together, weakens the masks of
  what lies behind it. A deep sample holds its camera sample's whole light, so a glow's light is at
  the depth of what lies behind it. In a scene with a medium, or under a light with a shadow link,
  a shadow ray passes surfaces one at a time, and stops at 256. An emissive part has light
  samples drawn on it unless it is marked `lightless`, as step 18c says.

**18c. A surface that is seen and lights nothing.** Record 0343 asks for it, for a figure in its own
colours and for every additive part.

* **A ray gathers its emission** from the camera, and by way of a mirror or glass. A ray that left
  a matte surface gathers none.
* **It makes no light.** No light sample is drawn on it, and it is not in the light tree. Clear
  corners and hidden parts therefore light nothing.
* **It blocks light as any surface does**, by its opacity, or by the share it passes in a blend
  mode.
* **The step decides where the line is** for a rough reflection, and says so in Lights.md.
* **RIB names it** by an attribute moya's client reads, and a constant primvar in the `moya:`
  namespace names it in USD.

**State, 2026-12-25: 18c is done.** [Lights.md](../../offline/Lights.md#surfaces-that-light-nothing)
has the rules.

* **The mark is `lightless` on an instance**, and it reaches into what the instance places. RIB
  says `Attribute "moya" "int lightless" [1]`, and USD `int primvars:moya:lightless = 1`.
* **A blend mode does not imply it.** Step 17 marks each part of an unlit figure, and each part in
  the additive or screen mode.
* **The line for a rough reflection is the kind of closure.** A glossy closure shows the surface at
  any roughness, and a diffuse one takes no light from it. A floor that is both shows the reflection
  alone.
* **A hit finds the emission** through a light with no power that is not in the light tree. The path
  state holds what a path may see in `Seen`.
* **Moving a marked part** makes no lights again in the interactive render.
* **The reference is `paths-lightless`**, in RIB and USD, and the cases are in
  `renders/transport/LightlessTest.cxx`.
* **A scene without a mark** renders to the same bytes, in 34 references on the CPU and the RX 6600.
  The times are in `moya/bench/Baseline.md`. OptiX and CUDA are compiled and not run.
* **A limit.** No light sample finds a marked surface, so the reflection of a small bright one in a
  rough surface is noisier than a light's.

All three steps:

* **OptiX is compiled here and not run.** Its cases join those MoyaOptix runs on a GPU.
* **Every device does the same**: the CPU, HIP and CUDA. A device that cannot is found in the
  record's research and not here.
* **A scene that does not use it** renders to the same bytes, and takes no longer.

Cases are in moya's own suites, with a reference render. The GPU is held to the CPU as other
features are, and the benchmark is run before and after a change of traversal. Step 18b's cases put
each mode over another part, over a 3D item and over nothing, and look at its shadow. Step 18c's
cases hold the floor beside an unlit card in a dark scene to black, with the card opaque, half clear
and hidden behind another. They look at the card directly, in a mirror and by its shadow.

### Step 19 — Figures rendered

**19a. The interactive render.**

* **`SceneTranslator` gives a session each figure** from step 17, in the render view and in a
  rendered view.
* **An update sets only what changed.** A turned joint moves the parts that follow it, and a slot
  that shows another attachment makes that part again.
* **A figure or a slot hidden in renders** is left out, by the flags items have.
* **A figure has a switch for the scene's light**, off for a new one, with a command and a place in
  the document and the properties editor. A change of it makes the figure's materials again.
* **A rendered view draws its overlays** against the depth of the figure's parts as well as the
  meshes'.
* **An image that cannot be read** renders its part plain, and is logged once.

Cases render a posed figure, before and after an edit, and hold the edited picture to one made from
nothing. They check which part is in front at chosen pixels against the view's own parts, with a 3D
item in front of the figure and behind it.

**19b. RIB and the batch.**

* **`RIBExportVisitor` writes each figure** as meshes in a block named after the figure, with a
  part in a block of its own.
* **What the interactive render makes, RIB describes alike**, as it does for meshes. `moya.exe`
  gives the same bytes from the export.
* **A batch poses the figure at each frame.** Its one materials document holds every material that
  any frame needs.
* **An image is named by its whole path**, as a material's texture is.

Cases compare the description the translator gives with the one moya's client makes of the RIB. They
batch three frames of a keyed figure in a headless run, and hold a frame to the interactive picture.

**State, 2026-12-29: 19a is done.** The rules are in
[Rendering.md](../../editor/Rendering.md#figures-in-a-render) and
[A rendered view](../../editor/Rendering.md#a-rendered-view). The code is
`src/scene/figure/Rendered`, `src/render/SceneTranslator` and `MoyaDelegate`,
`src/view/figure/DepthPass` with its two shaders, `src/command/figure/light/Lit` and
`Document::light()`. The cases are in `tests/render/FigureRenderTest.cxx`,
`tests/scene/figure/RenderedTest.cxx` and `tests/device/FigurePassTest.cxx`.

What step 19b needs to know:

* **`figure::Rendered` gives the surfaces to write**, with each figure's number and what is hidden
  taken out. The export has to make them with it too, or the two describe apart.
* **A part's mesh and instance are named `<figure> <slot>`**, and an instance's points are in the
  world with no transform of its own. A block of that name inside a figure's block gives the same.
* **The looks go after the worn materials** in the one document that `Networks::of()` writes, in the
  order the surfaces first wear them. A look's mark, `blend`, is given apart from the document.
* **The images' function** comes from `view::figure::Images::picture()` in the editor. The editor's
  tools hold the `Images`, so a run with no window may have to make one.

**State, 2026-12-29: 19b is done.** Nothing is left. The rules are in
[Rendering.md](../../editor/Rendering.md#figures-in-a-render),
[Batch Render](../../editor/Rendering.md#batch-render) and
[RIB export](../../editor/Files.md#rib-export). The code is `src/render/RIBExportVisitor`, `Shot`,
`Looks`, `Networks` and `Batch`, `src/scene/figure/Pictures` and `Document::exportRib()`. The cases
are in `tests/render/FigureExportTest.cxx` and `tests/document/ExportFiguresTest.cxx`.

* **An export finds its images through `figure::Pictures`**, and not through the views' `Images`.
  The document is below the views, and an export has to see each file as it is on the disk. The USD
  export uses it too.
* **A part's block takes the world's space** by `CoordSysTransform "world"`, so its points are the
  ones the translator sends, to the bit.
* **Which looks a frame has can change**, since a moving clip can leave nothing of a part. A batch
  of a scene with figures therefore evaluates every frame twice.
* **For step 21.** Another RenderMan renderer has no order for a figure's parts, which lie in one
  plane in RIB. The USD export has a gap between them, and RIB has none.

### Step 20 — Figures in USD

**20a. Written.** ADR-0333 decides the form: what USD can hold is kept, and the rest is baked.

* **A figure is an `Xform` with a mesh for each part it shows**, with step 17's materials and
  places.
* **A region follows its joint** as a keyed transform. One whose joint is sheared, or refuses part
  of what it inherits, has points at each frame where a transform cannot hold it.
* **A weighted attachment is a UsdSkel skin** where its joints can be a `Skeleton`'s, and has
  points at each frame where they cannot.
* **A clipped part** has the shape its clip leaves. One whose clip moves has a cut that changes,
  and the step finds a form for it that readers take, or writes the first frame with a note.
* **What USD cannot say is noted** once for each figure: a blend mode a preview material cannot
  show, and an order that another renderer has only by the gap.
* **Each part has its figure and number** as `moya:` primvars, and stands a small gap in front of
  the one before it for other renderers. The gap is taken from the size of the scene, as step 16a
  measured it.
* **The preview material** shows the part's image, colour and alpha, for tools without MaterialX.

Cases pass the UsdGeom, UsdShade and UsdSkel validators, and read each point back at several frames
against `rig::parts()`. Blender opens one stage through `read_exports.py`, with the parts and
images where the editor has them.

**State, 2026-12-29: done.** The rules are in [Files.md](../../editor/Files.md#figures-as-meshes) and
[Interchange.md](../../api/Interchange.md#writing-usd).

* **The editor's part** is `src/scene/exchange/drawn/`. `Frames` poses the figures at each frame,
  `Clips` and `Cutting` find what a clip leaves, `Form` and `Placements` choose how a part moves,
  and `Drawn` makes the nodes, the meshes and the note. `figure/Cut` is the shape of a cut part,
  which the render's geometry uses too. `figure::Look::preview` is the material without a pattern.
* **The library's part** is `interchange::figure::Part` on a node and `figure::Look` on a scene. The
  USD writer makes the primvars, the blended mark and the preview material of them.
* **A clip that moves over its part** keeps the cut of the first frame that leaves something, with a
  note. A USD mesh can change its faces over time, but a reader that blends between frames then
  has no motion for its points. The scene that is written holds one set of faces for a mesh.
* **A mesh's bind was refused** at some turns of a joint, because the last row of its inverse was
  not exact. `flat::undone()` is exact there, and binding and the glTF import both use it.
* **The cases** are `DrawnTest`, `ExportFiguresTest` and `UsdFigureTest`. Blender's read is
  `blender_drawn.json` in `vertical3d/tests/fixtures/`.
* **For step 20b.** hdMoya reads each primvar and input the stage has: `moya:figure`, `moya:order`
  and `moya:lightless` as constant numbers, and `moya:blend` on the surface.
  - Each part has a placement of its own. When the figure turns out of its plane over an open
    shutter, its parts are blended each by itself, and can leave the plane between two frames.
  - UsdSkel holds a joint's keyed scale at half precision, so a skinned part can differ from
    `rig::parts()` by about a two-thousandth of the scale.

**20b. Rendered through Hydra.**

* **`moya.exe` renders the exported stage**, and Blender's add-on does, with the parts in their
  order. The survey found nothing hdMoya lacks for that but what step 18 may add.
* **A gap the picture shows is mended in `moya/hydra`**, in a file of its own, since `Walk.cxx` is
  near its limit.

Cases hold the stage's picture to the RIB export's of the same frame, in which a joint turns over
an open shutter. The figure has a soft edge, a clip, each blend mode and a weighted part.

**State, 2026-12-29: 20b is done.** Nothing is left. The rules are in
[Hydra.md](../../offline/Hydra.md#motion-over-the-shutter), under motion and under
[Blender](../../offline/Hydra.md#blender). The code is `moya/hydra/prim/figure/Pose`, which `Shape`
calls. The cases are in `moya/hydra/tests/FiguresTest.cxx` and
`vertical3d/tests/render/FigureStageTest.cxx`.

* **One gap showed, and is mended.** Between two frames each part was blended by itself. When a
  figure turned by 30 degrees and its arm by 45, the parts left the plane. A part on a skeleton that
  turned by 45 degrees shrank by a thirteenth. The pictures of the two exports were 104 and 83 of
  255 apart at the worst pixel. The delegate now samples a figure's parts more finely, and both are
  7 apart.
* **A RIB export holds one time.** The cases put the exports of 17 times over the shutter into
  motion blocks. RIB names no frame, so moya draws the samples of frame 0 for it. The cases render
  frame 0 of the stage, so that both draw the same samples.
* **Blender loses the marks.** Its USD import keeps neither `moya:` primvars nor MaterialX. The
  parts are in order by the gap, so only from in front, and a blended part shows as a normal one.
* **A limit that stays.** UsdSkel holds a joint's keyed scale at half precision, so a point of a
  skinned part can be off by a two-thousandth of its distance from the joint. It stays in the plane,
  so the order does not change.

### Step 21 — The section's checks

* **An example script makes a figure in the headless editor alone**, from images in the example's
  folder: joints, a slot of each blend mode, a weighted sleeve, a second skin and a keyed pose. It
  saves the scene, exports a `.glb`, a RIB file and a USD stage, and renders a frame. The example
  scripts' own test runs it.
* **The game's figure is the editor's.** The `.glb` loaded by `asset::media` and sampled at several
  frames gives the parts the editor draws, point by point, within float error.
* **The view's picture equals the engine's** for the same rig, pose and camera.
* **A figure made in Blender** reads in, is posed, keyed, reordered and given another skin, and
  goes out to Blender again.
* **The four pictures agree** on which part is in front: the view, the interactive render, the
  batch from RIB and the stage through Hydra. Records 0342 to 0344 state what else may differ.
* **A figure stands in a 3D scene**, with a mesh in front of it and one behind, and casts its
  shadow as record 0343 has it.
* **The time of a frame is measured** for a figure of 100 joints and 200 slots, posed and drawn in
  one view, and rendered. The figures are recorded here.

**State, 2026-12-29: step 21 is done.** Nothing is left. These cases meet the checks:

* **The example**: `LamplighterFilesTest`, and `HeadlessTest`, which runs every example.
* **The game's figure**: `a_game_plays_the_figure_the_views_draw` in `LamplighterFilesTest`.
* **The view and the engine**, from earlier steps, in `FigurePassTest`:
  `a_figure_is_drawn_as_the_engine_draws_it`, `a_bent_mesh_is_drawn_as_the_engine_draws_it` and
  `a_clip_runs_from_its_slot_to_its_end`.
* **Blender**: `a_figure_of_blender_is_edited_and_goes_back` in `ExportedTest`.
* **The four pictures**: `FigurePicturesTest` for the three renders, and
  `a_view_has_the_part_in_front_that_a_click_finds` in `FigurePassTest` for the view. All four are
  held to `figure::partAt()`.
* **The 3D scene**: `a_figure_in_a_scene_casts_its_shadow_and_lights_nothing` in `FigureRenderTest`.
  `a_cube_covers_a_figure_and_is_covered` of step 19a and
  `a_mesh_and_a_figure_hide_each_other_by_depth` of step 5b hold the rest of it.

Notes on what was added:

* **The example is `data/scripts/examples/lamplighter.ts`.** Its images are drawn by
  `tests/fixtures/make_lamplighter_images.ts`.
* **The figure of the four pictures is `tests/support/figure/Fan.h`**, which both suites build. Each
  part has a colour of its own, so a pixel says which part it shows. A picture is read only at
  points with the same part in front for 0.12 units around.
* **`fixtures/blender_edited.json` is recorded by hand.** Run the case, and copy
  `written/blender_edited.glb` to a directory as `blender_skins.glb`. Then run Blender 5.3 on that
  directory with a copy of `api/interchange/tests/data/read_exports.py`, which writes beside itself.
  Blender keeps no draw order, so the order and the skins are held to the file read back.
* **No check found a defect** in the editor, the engine or moya.

**The time of a frame**, in milliseconds, in `x64-Release` on 16 threads. Each number is the middle
of three runs' medians, over 99 frames a run for a view, and 39 and 11 for the two rows of a render.
Nothing was building, and other programs kept the processors about 16% busy. The figure has 100
keyed joints in ten chains, and 200 slots, of which 40 are meshes bound to two joints. Half of each
image is clear. Every frame poses it anew.

| Work | Time |
|---|---|
| Evaluate the scene | 0.41 |
| Evaluate, and pose the figure's 200 parts for the views | 5.1 |
| The same, and submit the parts to a view's pass | 6.0 |
| The same, drawn at 1280 by 720 and read back, where an empty view takes 0.52 | 7.5 |
| Evaluate, and make the parts' surfaces for a render | 2.7 |
| Render at 640 by 480 with 4 samples a pixel on the CPU, where a figure of 3 parts takes 880 | 3500 |

A view plays the figure at more than 100 frames a second. Most of that time poses it. The render
view's thread waits about 9 for a render to start.

### Step 22 — The documents

Each step states its own rules in the reference documents. This one reads them together.

* **[Scene.md](../../editor/Scene.md)** states what a figure, a slot, an attachment and a skin are, and
  how the views draw them. **[Files.md](../../editor/Files.md)** states what is saved, read and
  written, and **[Animation.md](../../editor/Animation.md)** what of a figure is keyed.
* **[api/Animation.md](../../api/Animation.md)**, **[Models.md](../../api/Models.md)** and
  **[Interchange.md](../../api/Interchange.md)** state the bind, the reader and the writer.
* **[Rendering.md](../../editor/Rendering.md)** states how a figure is rendered, and
  **[offline/](../../offline/README.md)** what moya, RIB and the Hydra delegate gained.
* **The user manual** gains a page on building, posing and rendering a figure from images, with no
  mention of another tool as a need. Its menus and bindings are current.
* **The changelog** has an entry for each change a user sees.
* **[The roadmap](../../roadmap/CutOutAuthoring.md)** describes the tree as it then is, and marks
  [CO1](../../roadmap/completed/co01-RigsInTheScene.md) done.

**State, 2026-12-29: step 22 is done.** Nothing is left. The new page of the manual is
[CutOutFigures.md](../../manual/editor/CutOutFigures.md). It takes over the sections on figures that
the manual's `Scene.md` held.

* **The reference documents** of the editor, the libraries and moya were read against the code, and
  no rule about figures was wrong.
* **The manual** was wrong in places. Its menus lacked Lock Camera to View and the Paint Weights
  tool, and About was under the wrong menu. `Scene.md` gave a 2D joint the numbers of a 3D item.
  `Commands.md` lacked `joint.rest()`, `joint.inherit()` and `joint.rig_name()`. moya's pages
  lacked the `figure` and `order` attributes, which `Materials.md` now explains.
* **The changelog's** entries on figures stand together. Two fixes of things no release had are
  gone.
* **The roadmap** marks CO1 done, and describes the tree as it is.
* **The page's steps** were run by script in the headless editor, with the page's own console lines.
  Nobody has tried them with the mouse.
* **The page's picture** is `lamplighter.ts`'s RIB export, rendered by `moya.exe` at 800 by 600 with
  `PixelSamples 16 16`. `scripts/pictures.ts` does not make it.

## Outcome

Closed on 2026-12-29, with every step done. The editor's scene holds cut-out figures: 2D joints,
slots, attachments, skins and a draw order. An artist builds one from images, poses it and keys its
joints. The views draw it with the engine's own code. Rigs are read from glTF and written to it with
the engine's `V3D_rig` extension. moya renders figures in the render view, in batches and from the
RIB and USD exports, with the parts in one draw order.

* **How the section was held.** The example `lamplighter.ts` makes a figure with every blend mode, a
  weighted sleeve, a second skin and keys. The game's figure matches the editor's point by point.
  The view and the three renders agree on which part is in front. A figure from Blender is edited
  and goes back to it.
* **What it costs.** A figure of 100 joints and 200 slots is posed and drawn in a view in about
  7.5 ms a frame.
* **What was left open.** These are in [TODO.md](../../TODO.md): a moving clip keeps one frame's cut
  in USD, a linked mesh on another slot loses its deform keys in glTF, the Blender add-on renders
  figures without their marks, no command changes an image file's record, posing a large figure for
  the views is slow, and `region.weigh()` gives a misleading message.
* **What the roadmap holds.** Keys for anything but joints, constraints, traced meshes, painted
  weights, layered images and atlases are CO2 to CO8 of
  [Cut-Out Authoring](../../roadmap/CutOutAuthoring.md).
