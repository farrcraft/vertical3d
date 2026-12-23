# Materials — A Look on Every Surface

Drafted 2026-12-20 against `a75d91b0`. This plan takes up
[milestone 2](../../roadmap/completed/m02-Materials.md) of
[the production suite roadmap](../../roadmap/ProductionSuite.md). When it closes, the editor's scene
holds materials. A material is a record of OpenPBR's parameters with textures on its inputs. It
is assigned to an item or to faces of a mesh, with undo, and the scene document saves it. The
Shading workspace edits it. A texture set from an outside painter is read in and becomes a
material. moya renders each material, from the interactive view, from a batch and from the RIB
export. glTF and USD import read materials, and both exports write them.

The plan follows five accepted records:

* [ADR-0190](../../adr/offline/0190-offline-materials-are-a-bsdf-library-and-materialx-graphs.md)
  and [ADR-0202](../../adr/offline/0202-offline-a-material-is-a-network-of-shading-nodes.md): moya's
  materials are MaterialX networks over a BSDF library arranged as OpenPBR Surface, and moya's
  scene does not interpret them.
* [ADR-0123](../../adr/scene/0123-interchange-file-readers-fill-a-neutral-scene.md): file readers
  fill a neutral scene, and the writers read one. A feature of one format waits until the neutral
  scene can describe it.
* [ADR-0218](../../adr/editor/0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md):
  geometry is a record that mesh items refer to. A material record is shaped the same way.
* [ADR-0294](../../adr/editor/0294-editor-a-mesh-holds-named-attributes-on-its-parts.md): a mesh
  holds named layers on its parts. A face's material can be one.

The plan keeps the milestone's items, with six changes:

* **moya binds a material to faces.** An instance in moya's scene names one material, and the
  Hydra delegate drops a material bound to a `GeomSubset` with a warning. A mesh with materials on
  its faces cannot be rendered until moya can. [Step 3](#step-3--the-record-assignment) decides
  how, and [step 11](#step-11--moya-binds-materials-to-faces) builds it.
* **`api/image` reads what painters write.** It reads 8-bit PNG, JPEG, BMP and TGA, and holds no
  colour space. A painter writes 16-bit PNG and EXR, and the editor has to show and check what it
  reads. The roadmap moves EXR and OpenColorIO down from moya to `api/image`; this plan does that
  for reading. Deep images and layers stay with [M18](../../roadmap/production/m18-SlapCompsAndExr.md).
  [Steps 4](#step-4--the-record-images) and [8](#step-8--images-and-colour).
* **The interface gains widgets.** `api/ui` has no colour picker, no file dialog and no node
  graph. The Shading workspace needs all three. [Step 14](#step-14--widgets-for-a-look).
* **The views draw a material's base colour.** The shaded view draws a mesh in its first colour
  layer or one grey. Without materials in it, an assignment cannot be seen until a render.
  Textures and lobes in the views stay with [M3](../../roadmap/production/m03-OneLookInBothRenderers.md).
  [Step 15](#step-15--the-shading-workspace).
* **The texture set is made by Blender, in Painter's names.** Substance Painter is closed and
  sold by subscription, and nothing in the tree can run it. Blender 5.3 bakes the robot's set and
  writes it with the file names and channels Painter's export presets give. A set exported from
  Painter itself is read by the same code, since only the names are read.
  [Step 21](#step-21--the-robot-in-colour). The owner confirms this when the plan is reviewed.
* **Games read no more of a material.** `api/asset`'s glTF loader reads the base colour and its
  texture, and the realtime lit pass draws an albedo. What else a game reads of a material is
  [M3](../../roadmap/production/m03-OneLookInBothRenderers.md)'s, since it follows how the realtime
  renderer evaluates one. This plan's glTF export is checked by `api/interchange`'s reader and
  by Blender.

## What the survey found

The tree was read at `a75d91b0`.

**The editor:**

* **There is no material.** `scene::Kind` is mesh, camera, light, group and curve
  (`src/scene/item/Item.h`). A new kind is added through the switches the compiler finds, in
  the visitor, the codecs, the properties, the exporter, the outliner, the properties editor and
  the picker.
* **Shared geometry is a record, not an item.** A `Mesh` holds a `boost::shared_ptr<brep::BRep>`,
  and sharing is pointer identity. `store::Records` maps record ids to pointers both ways, and a
  mesh's payload is `{"geometry": id}`. A write gives each geometry an id, writes only those that
  changed and deletes those no item names. A read refuses a geometry no mesh names.
* **The document is at schema version 6**, geometry version 2 and payload version 2 for every
  item kind. Migration chains SQL from each older version. A read takes an old file as it is,
  and the first write migrates it.
* **A face can hold an integer.** `brep` layers are bool, int, float, vectors, UV and colour, on
  points, edges, faces or corners. No face integer layer is used. An operation copies a face's
  value to the faces it makes, and an integer blended from several takes the value of the
  greatest weight. Attribute edits undo through `command::Attribute`, which swaps whole
  attribute sets.
* **There is no general property system.** `scene::Properties` covers the float paths a curve can
  drive: placement, `lens.*` and `emission.*`. The properties editor writes each kind's panel by
  hand. A colour is three drag fields.
* **Script commands are registered by name** with typed parameters: boolean, number, integer,
  vector, text, item, items, parts and keys. `data/scripts/editor.d.ts` is generated from them
  and a test holds the two together.
* **The Shading workspace** is a perspective view shaded smooth beside the properties
  (`data/layout.json`). Panels are registered in `src/control/Panels.cxx`.
* **`api/ui` has no colour picker, no file dialog and no node graph.** It has drag fields,
  sliders, combos, images, tables and a drawing surface. The graph editor is the animation
  curve editor.
* **The shaded view draws one colour.** `ShadedPass` draws a mesh's first colour layer, or the
  grey `{0.62, 0.64, 0.68}`, and reads nothing else of an item.

**Rendering from the editor:**

* **Every render uses RI's matte.** `SceneTranslator::material()` makes one `shader` of language
  `ri` named `matte`, with white `Cs` and `Os`, in one `material`. Every placing instance names
  it, double sided. The RIB export writes `Surface "matte"` once after `WorldBegin`.
* **Primvars are `N`, `st` and `Cs`**, from the first UV layer and the first colour layer
  (`src/render/Triangles.h`). Nothing is sent per face.
* **A batch writes a RIB file a frame** and runs `moya.exe` on each.

**moya:**

* **A material is a network the scene does not interpret.** A `shader` names a MaterialX
  definition such as `ND_open_pbr_surface_surfaceshader`, with its inputs declared as primvars of
  the same name. A `connection` joins an output to an input, and a `material` names a surface, a
  displacement and a volume. Every OpenPBR input but `geometry_thin_walled` reaches the program.
  A colour constant carries its colour space and is converted to ACEScg.
* **UsdPreviewSurface, Standard Surface and glTF's PBR are rewritten onto OpenPBR** before a
  network is flattened.
* **An instance names one material.** There is no face set in the scene interface. The Hydra
  delegate drops a `GeomSubset` bound to a material with a warning. A mesh can carry uniform
  primvars, and a material can read one through `geompropvalue`.
* **The texture cache reads tiled, mipmapped EXR**, and makes one from EXR or an 8-bit PNG,
  JPEG, TGA or BMP, kept in a cache directory by a hash of its bytes and space. A 16-bit PNG and
  a TIFF make no texture. A file names its colour space on its string value; otherwise an EXR
  follows its chromaticities and an 8-bit image is sRGB. `<UDIM>` names tiles 1001 to 1100.
* **RIB names a network** through `Pattern` and `Bxdf` with MaterialX definitions, and
  `reference` parameters. `Bxdf "materialx"` reads a `.mtlx` document. RIB has no way to name a
  colour space on an inline `Pattern`'s file.
* **The Hydra delegate reads the `mtlx` context, or else the universal one.** `UsdUVTexture`'s
  `sourceColorSpace` becomes a colour space.
* **The statistical oracle** is `moya/libmoya/film/Compare.h`, with
  `moya/tests/support/References.h`. `Stages.cxx` holds a USD stage rendered through `moya.exe`
  to its RIB render on the CPU within five standard errors. The editor's suite compares the
  robot's two renders by the brightness of sixteen blocks.

**Files:**

* **The neutral scene has no material, texture or image.** The glTF reader notes a primitive's
  material as left out. The USD reader notes each `UsdShadeMaterial` as left out.
* **The glTF writer writes no material.** The USD writer binds one diffuse `UsdPreviewSurface`,
  coloured by `displayColor`, at `root/_materials/Surface`, in a scope marked
  `vertical3d:surface`. The reader leaves out a scope so marked.
* **OpenUSD is built without MaterialX.** The overlay port has a `materialx` feature that
  `vcpkg.json` does not ask for, so `usdMtlx` is not built. The USD write test drops OpenUSD's
  shader compliance check because its registry has no `UsdPreviewSurface`.
* **MaterialX 1.39.5, OpenColorIO 2.6.0 and OpenEXR 3.5.3 are moya's.** They are found only when
  moya or the apps are built, and only `v3dlib_moya` and moya's suites link them. No api library
  links MaterialX.
* **`api/image` reads 8-bit PNG, JPEG, BMP and TGA**, and holds no colour space. moya's texture
  maker reads through it, and reads EXR itself.
* **No fixture holds a texture set**, a glTF material extension or a `UsdUVTexture` in a scene.
  moya's `materials-surfaces` scene reads `blocks.png` into an OpenPBR base colour in RIB and USD.

**The robot:**

* **`data/scripts/examples/robot.ts`** builds six meshes from cubes and a cylinder, two groups, a
  camera and a sun, keyed over frames 1 to 49. The antenna's tip is painted orange. It exports
  `robot.glb` and `robot.usda`.
* **The meshes have UVs from their primitives**, one island to a face. A baked texture set needs
  UVs that do not overlap. M4's unwrap comes later, so the robot's UVs are laid out by the
  script.
* **`HeadlessTest` holds both exports to committed files byte for byte**, reads Blender's round
  trips of them, and renders the USD and RIB exports and compares their blocks. Its comment says
  both carry the same matte surface.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0321 | What a material is: its parameters, its textures, its patterns and where the code lives | [1](#step-1--the-record-what-a-material-is) |
| 0322 | How a scene is composed, drafted and left proposed | [2](#step-2--the-record-composition-drafted) |
| 0323 | Where a mesh's materials live, and how a face holds one | [3](#step-3--the-record-assignment) |
| 0324 | Which images `api/image` reads, and where colour is managed | [4](#step-4--the-record-images) |
| 0325 | How a texture set's files map onto a material's inputs | [5](#step-5--the-record-texture-sets) |
| 0326 | What the suite writes and reads for materials in glTF and USD | [6](#step-6--the-record-materials-in-gltf-and-usd) |
| 0327 | How moya binds materials to a mesh's faces | [3](#step-3--the-record-assignment) |

Each record step researches how established tools make the choice, and the owner chooses among
the options before the record is drafted. A record that a later step shows is not needed is listed
as a number with no record, as the ADR index requires. Record 0322 is drafted and left proposed:
[M5](../../roadmap/production/m05-ShotsFromSharedAssets.md) accepts or changes it.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-what-a-material-is) | The record: what a material is | `docs/adr` | **0321** | done |
| [2](#step-2--the-record-composition-drafted) | The record: composition, drafted | `docs/adr` | **0322** | done |
| [3](#step-3--the-record-assignment) | The record: assignment | `docs/adr` | **0323**, **0327** | done |
| [4](#step-4--the-record-images) | The record: images | `docs/adr` | **0324** | done |
| [5](#step-5--the-record-texture-sets) | The record: texture sets | `docs/adr` | **0325** | done |
| [6](#step-6--the-record-materials-in-gltf-and-usd) | The record: materials in glTF and USD | `docs/adr` | **0326** | done |
| [7](#step-7--the-material-library) | The material library | `api/` | 0321 | done |
| [8](#step-8--images-and-colour) | Images and colour | `api/`, `moya/libmoya` | 0324 | done |
| [9](#step-9--materials-in-the-document) | Materials in the document | `src/scene`, `src/store` | 0321, 0322 | done |
| [10](#step-10--assignment) | Assignment | `src/scene`, `src/command`, `src/app` | 0323 | done |
| [11](#step-11--moya-binds-materials-to-faces) | moya binds materials to faces | `moya/libmoya`, `moya/hydra`, `api/rib` | 0327 | done |
| [12](#step-12--moya-renders-the-editors-materials) | moya renders the editor's materials | `src/render` | 0321, 0323 | done |
| [13](#step-13--texture-sets-read-in) | Texture sets read in | `api/`, `src/command`, `src/app` | 0325 | done |
| [14](#step-14--widgets-for-a-look) | Widgets for a look | `api/ui` | — | done |
| [14b](#step-14b--the-editor-uses-the-platforms-dialogs) | The editor uses the platform's dialogs | `src/app` | — | done |
| [15](#step-15--the-shading-workspace) | The Shading workspace | `src/control`, `src/view`, `data` | 0321, 0323 | done |
| [16](#step-16--the-pattern-graph) | The pattern graph | `src/control` | 0321 | done |
| [17](#step-17--the-readers-read-materials) | The readers read materials | `api/interchange` | 0326 | done |
| [18](#step-18--import-keeps-them) | Import keeps them | `src/scene` | 0326 | done |
| [19](#step-19--the-writers-write-them) | The writers write them | `api/interchange`, `src/scene` | 0326 | done |
| [20](#step-20--commands-and-scripts) | Commands and scripts | `src/app`, `data/scripts` | — | done |
| [21](#step-21--the-robot-in-colour) | The robot in colour | `data/scripts/examples`, `tests/fixtures` | — | done |
| [22](#step-22--the-milestones-checks) | The milestone's checks | `tests`, `moya/tests` | — | done |
| [23](#step-23--the-documents) | The documents | `docs` | — | done |

Paths without a root are under `vertical3d/`.

## What blocks what

```
1 ADR ──┬──> 7 Library ──┬──> 9 Document ──> 10 Assignment ──┬──> 12 moya renders (after 11)
2 ADR ──┘                │                                    ├──> 15 Workspace (after 14) ──> 16 Graph
                         │                                    └──> 18 Import (after 17)
3 ADR ──> 11 moya faces ─┘
4 ADR ──> 8 Images ──> 13 Texture sets (after 5, 9)
5 ADR ──┘
6 ADR ──> 17 Readers (after 7) ──> 18 Import
      └─> 19 Writers (after 7, 10)

(10, 12, 13, 19) ──> 20 Commands ──> 21 Robot ──> 22 Checks ──> 23 Documents
14 Widgets depends on nothing ──> 14b Dialogs ──> 15 Workspace
```

Steps 1 to 6 depend on nothing, and step 14 needs no record. The library of step 7 needs record
0321, and record 0322 shapes the identity it gives a material. The document of step 9 stores the
library's records, and assignment in step 10 needs both. moya's face binding in step 11 needs only
its record, and step 12 sends the editor's materials through it. Step 8 reads the images that
texture sets hold, so step 13 needs it, with its record and the document. Step 14b
moves the editor's file commands onto step 14's dialogs. The workspace of step 15
edits what step 10 assigns, with the widgets of step 14, and the graph of step 16 extends it. The
readers of step 17 fill the library's records, import in step 18 keeps them, and the writers of
step 19 write them. Step 20 gives scripts every command, step 21 builds the robot with them, step
22 holds it to the milestone's check, and step 23 reads the documents as a whole.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each step builds the objects of the files it
  changes in the `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** The new library's suite, `v3dtest_image`, `v3dtest_interchange`,
  `v3dtest_interchange_usd`, `v3dtest_ui` and the editor's suites pass. A step that touches
  `moya/` or `src/render/` runs moya's suites. Each step with code adds cases, and `failsfirst.ts`
  is run on the branch before it is pushed, to show that each new case fails without it.
* **Old documents.** A document of schema version 6 reads, and every mesh in it renders as it did:
  white matte, coloured by its colour layer.
* **No picture changes that a record does not name.** Every committed reference render in
  `moya/tests/data/` still compares within five standard errors. A scene with no material
  renders as before. A translator description or RIB file a test commits changes only where a
  step adds materials, and the step says which.
* **A script and a menu agree.** Each new command is run from a script and from the command
  table, and both give the same scene and the same history.
* **A dependency is linked where it is used.** A library that gains MaterialX, OpenEXR or
  OpenColorIO links it itself, and an app names only the `v3dlib_*` targets it uses, as
  [Build.md](../../contributing/Build.md#linking-rules) has it. A game's build gains no new package
  unless a record says why.

---

## Working beside the open plans

[CiPackagesAndTiers](../CiPackagesAndTiers.md), [MacosHomebrew](../MacosHomebrew.md),
[MoyaGpuReleases](../MoyaGpuReleases.md) and [MoyaOptix](../MoyaOptix.md) are open.

* **Step 11 changes moya's scene interface**, which MoyaOptix's devices read. A face's material
  reaches the devices through the same stages as an instance's, and the HIP device's suite runs
  in the `hip` tree. An OptiX build is compiled before the step is committed.
* **Step 8 adds OpenImageIO to the editor's and moya's dependencies.** CiPackagesAndTiers builds
  vcpkg's packages into one feed, and MacosHomebrew packages for macOS. OpenImageIO, built now
  only for OSL, is added to both wherever the editor and moya are built. Step 17 builds OpenUSD
  with its `materialx` feature, which both take in turn.
* **This plan takes ADR-0321 to ADR-0327**, and schema version 7 of the scene document.
* **Each commit names its paths.** The roadmap's documents are often staged while in progress, so
  a commit of this plan's work is made with `git commit -- <paths>` and takes nothing else.

---

### Step 1 — The record: what a material is

The record answers six questions.

* **Parameters or a graph.** A material can be OpenPBR's parameters stored directly, with a
  texture or a pattern on any input, as Painter's texture sets, glTF's materials and Blender's
  Principled BSDF are shaped. Or every material can be a MaterialX graph whose surface is an
  OpenPBR node, as Omniverse and Houdini's Karma hold them. The record weighs undo, scripting
  and the properties panel against what a graph can express, and what M3's realtime evaluation
  will read.
* **What an input holds.** A constant, a texture, or a pattern. For a texture: its file, its
  colour space, its UV layer, its wrap and filter, a transform of its UVs, and a channel of a
  packed image. Whether a normal map is an input of its own, since OpenPBR's normal is a
  geometry input that MaterialX feeds through `normalmap`.
* **Patterns.** Whether a pattern is a MaterialX node graph held in the record, a `.mtlx` file the
  record names, as RIB's `Bxdf "materialx"` reads, or both. What a pattern's inputs are bound to,
  and how far M2's Shading workspace edits one.
* **Which OpenPBR.** Version 1.1, and the parameter names, ranges and defaults of its
  specification. Whether a parameter outside it, such as `geometry_thin_walled`, displacement or
  a volume, belongs to the material.
* **A material's identity.** A name unique in its scene, as items are, and an id that record 0322
  can refer to across documents.
* **Where the code lives.** The roadmap's shared foundations name a materials library used by the
  editor, moya and the realtime renderer. Whether it is a new `api/` library with no MaterialX,
  holding parameters and texture inputs, with MaterialX in a library beside it for graphs, as
  `api/interchange/usd` sits beside `api/interchange`. What a game links to read a material.

**Decided, on 2026-12-20**, in
[ADR-0321](../../adr/scene/0321-materials-openpbr-inputs-fed-by-textures-and-patterns.md):

* **Inputs fed by textures and patterns**, as Blender's Principled BSDF, Painter's channels and
  glTF's materials are shaped. A material has a surface, a displacement and a volume, as
  MaterialX, UsdShade and moya's `material` name them. Its surface is OpenPBR Surface by default,
  so another surface, such as hair, is a different surface on the same terminals.
* **An input is a constant, a texture, a mesh attribute or a pattern's output.** A mesh attribute
  is read by name, as MaterialX's `geompropvalue` reads it, so an old document's colour layer
  still shows. A texture holds its file with `<UDIM>`, its colour space, its UV layer, and its wrap
  and filter. It holds a transform of its UVs as `KHR_texture_transform` has it, a channel of a
  packed image, and a scale and a bias. A normal map is a texture on `geometry_normal` with a
  scale and a convention for its green channel; the evaluator inserts MaterialX's `normalmap`.
* **Patterns are held in the material**, as nodes named by MaterialX definitions with names
  unique in the material, never as a `.mtlx` file it refers to, since a file is outside undo and
  overrides. `.mtlx` documents are read in and written out.
* **OpenPBR 1.1, by its own names.** Only the inputs an artist sets are stored, and the rest take
  the specification's defaults, so "unset" and "set to the default" differ. The material records
  the version of its surface's model. `geometry_thin_walled` belongs to the surface.
* **A name and an id.** The name is unique in the scene, for people and scripts. The id is a
  UUID made when the material is, kept through saves, duplicates as references and publishes.
* **A core library with no MaterialX**, holding the material, OpenPBR's table of inputs and the
  patterns as data, and a library beside it that reads and writes MaterialX documents and checks
  them against MaterialX's definitions. Its suite holds the core's table to
  `ND_open_pbr_surface_surfaceshader`. A game links the core alone.
* **Rejected**: every material a MaterialX graph, a template with instances, fixed parameters
  with no patterns, and MaterialX in the core library.

### Step 2 — The record: composition, drafted

The record is drafted now and left proposed, because a material is the first record an asset
publishes. [M5](../../roadmap/production/m05-ShotsFromSharedAssets.md) accepts or changes it.

* **References in the document or USD layers as the document.** The
  [survey](../../roadmap/ProductionSuiteSurvey.md#composition-and-evaluation) points to references
  and overrides in the editor's document, with USD as the format a published asset is written in.
  No USD editor gets undo from USD, and translating DCCs lose data on the round trip.
* **What it asks of a material now.** A material can be named from another document: its id is
  stable across saves, and an assignment names the material rather than copying it. An override
  of one input of a referenced material is a change to that input alone, so the record holds its
  inputs by name.
* **What it asks of a mesh's faces.** A face's material is named by something that survives a
  reference: a slot on the geometry that the item maps to a material, or the material's id.
  Record 0323 decides which, and this record says what each allows.

**Drafted, on 2026-12-20**, in
[ADR-0322](../../adr/editor/0322-editor-shots-reference-published-documents-and-override-them.md),
proposed:

* **References and overrides in the editor's document**, one value at a time, with undo.
* **A reference resolves to the published editor document**, as Blender's library overrides
  apply to linked data in its own format, so a shot sees the asset as its artist made it. Every
  published version is also written as USD beside it, for moya and other tools.
* **An override names a record's id and one of its values by name.** For a material, that is an
  input, or a pattern node's input. A material's id is stable across documents, which the ids of
  `store::Records` are not.
* **Slots on the geometry allow what composition needs**: items sharing a geometry wear different
  looks, and a shot changes an item's look without editing the geometry.
* **Rejected**: references that resolve to the published USD, and USD layers as the document.

### Step 3 — The record: assignment

The record answers four questions.

* **Where a mesh's materials live.** Blender holds an ordered list of slots on the mesh's data or
  on the object, and a face holds a slot's index. Maya assigns shading groups to an object or to
  a set of its faces, for each instance. USD binds a material to a prim or to a `GeomSubset` of
  its faces, and glTF gives each primitive one material. The record says whether slots belong to
  the shared geometry or to the item, so two items sharing a geometry can differ. It says how a
  face's slot is held: an integer face layer named `material`, as Blender holds it, or a set of
  faces for each material.
* **Defaults.** What an item with no material renders as, and what a face with no slot, or a slot
  past the end, takes. The record says whether the white matte of today stays the default.
* **What operations do.** A new face takes its source's slot, as `brep` copies a face's value. A
  merge of two meshes with different slot lists maps one list onto the other. Deleting a
  material or a slot leaves faces with a number that names nothing.
* **How moya binds a material to faces.** moya's instance names one material. moya can gain a
  face set: a kind that names a mesh's faces and a material, as USD's `GeomSubset` and Hydra's
  `HdGeomSubset` hold them. Or the editor can split a mesh into one mesh a material, as glTF's
  primitives are split and as some Hydra delegates do. Or a material can switch on a uniform
  primvar. The record weighs what RIB and the Hydra delegate read, what the devices pay, and what
  an edit to one face costs in an interactive render.

**Decided, on 2026-12-20**, in two records, since moya's binding has rivals and readers of its
own:

* **[ADR-0323](../../adr/editor/0323-editor-items-map-a-geometrys-slots-to-materials.md): items map
  a geometry's slots to materials.** A geometry holds an ordered list of named slots, and each
  face holds its slot's number in an integer face layer named `material`, which every operation
  and undo already keep. Each item maps the slots to materials, so items sharing a geometry wear
  different looks, and a shot overrides one slot on one item without editing the geometry.
* **Defaults.** A slot mapped to nothing, or a number that names no slot, has no material. It
  renders as moya's surface for none, and an export writes no material for it. The white matte
  stops being every surface's default.
* **Operations.** A new face takes its source's slot. A merge matches slots by name, appends the
  rest and renumbers the incoming faces. Deleting a material empties the mappings that name it.
  Deleting a slot renumbers the layer, and every sharing item's mapping drops it.
* **[ADR-0327](../../adr/offline/0327-offline-an-instance-lists-the-materials-of-its-slots.md): an
  instance lists the materials of its slots**, as Arnold, Cycles, OSPRay and OptiX hold them. A
  mesh holds a uniform integer slot for each face, and a hit takes that entry of the nearest
  instance that names a list, as it takes a single material now. A USD mesh's face sets become
  its slots and their bindings the list. Cut-outs, the build without spatial splits and
  displacement are decided per slot.
* **Rejected**: slots and materials on the geometry, materials listed on the item alone, Blender's
  per-slot links, a material's id on each face, and sets of faces in the editor. In moya: a kind
  for a set of faces, a mesh split by material, one material switching on a face's value, and
  HdPrman's copy of the mesh for each material.

### Step 4 — The record: images

The record answers three questions.

* **What `api/image` reads.** A painter writes 8-bit and 16-bit PNG, 16-bit and 32-bit float EXR,
  and TIFF. The editor needs to read them to show a texture, check a set's size and depth, and
  hand moya a file it can make into a texture. The record says which formats and depths
  `api/image` reads, and whether an `Image` holds 16-bit and float channels or a second type
  does.
* **Where colour is managed.** OpenColorIO is moya's. The editor shows textures, and the colour
  pickers of step 14 work in a space. The record says whether OpenColorIO moves down to an api
  library, as the roadmap's shared foundations have it, and which configuration the editor and
  moya share. It says what names a texture's colour space: moya's names now, OpenColorIO's
  roles, or USD's `sourceColorSpace` values.
* **What a game links.** `api/image` is linked by every game. The record says whether EXR and
  OpenColorIO join it, behind an option, or sit in a library beside it as `api/interchange/usd`
  sits beside `api/interchange`, so a game's build does not grow. Whether moya's 16-bit PNG and
  TIFF gaps close through the same reader.

**Decided, on 2026-12-20**, in
[ADR-0324](../../adr/scene/0324-images-production-formats-through-openimageio-colour-apart.md):

* **An image holds 8 or 16-bit integer, half or float channels.** A deep image and a layered file
  are types of their own, which [M18](../../roadmap/production/m18-SlapCompsAndExr.md) adds.
* **`api/image` reads the formats games ship**, and PNG at 16 bits.
* **A library beside it reads and writes the production formats through OpenImageIO**: TIFF, EXR,
  PSD and HDR among them. The editor, imagetool and moya's texture maker read through it, so
  moya makes textures from 16-bit PNG and TIFF. moya's tiled texture files stay on OpenEXR, as
  ADR-0225 has them; that record rejected OpenImageIO's texture system, not its readers.
* **OpenColorIO moves from moya to a colour library of its own**, shared by the editor and moya,
  since pickers, constants and lights need colour with no image.
* **Colour spaces are named by the ASWF Color Interop Forum's ids**, such as `lin_ap1_scene`,
  `srgb_rec709_scene` and `data`, which OpenColorIO 2.5, OpenUSD and MaterialX share. That is
  reference material for [offline/Colour.md](../../offline/Colour.md) and
  [api/Images.md](../../api/Images.md), not a decision. A studio configuration read through `$OCIO`
  would amend ADR-0198.
* **Rejected**: one library with production formats behind a build option, readers of the tree's
  own, and OpenImageIO as `api/image`.

### Step 5 — The record: texture sets

The record answers three questions. It may be reference material rather than a decision, and if
the research shows that, the step lists 0325 as a number with no record and states the mapping in
the reference document.

* **How a set is found.** Painter names a set's files by mesh, set and channel through its export
  presets. Mari names channels as its artist does. Both write UDIM tiles with `<UDIM>` or
  `1001`-style numbers. The record says what the editor reads: a folder, one file of the set, or a
  pattern of names, and how it groups files into sets.
* **How a channel maps onto an input.** Base colour, metallic, roughness, normal, height,
  emissive, opacity, ambient occlusion, and Painter's OpenPBR channels. Packed images such as
  glTF's occlusion, roughness and metallic in one image. Which colour space each channel is
  read in, and which normal convention, since Painter writes OpenGL or DirectX normals. What
  becomes of a channel OpenPBR has no input for, such as ambient occlusion.
* **A table or a preset.** Whether the mapping is a fixed table of Painter's and Mari's default
  names, a preset file a project can change, or both, as Blender's add-ons and Houdini's
  importers have it.

**Decided, on 2026-12-20**, in
[ADR-0325](../../adr/scene/0325-materials-texture-sets-are-read-and-written-by-presets.md):

* **Presets as data**, as Mari's Material Ingest reads sets and as every painter's exporter writes
  them. A preset names a set's files, the channels each holds and how they are packed, the colour
  space of each and the convention of its normal maps. The same preset reads a set and writes
  one, so a baked set reads back.
* **Defaults ship** for Painter's metallic and roughness export, Painter's OpenPBR naming, glTF's
  packing of occlusion, roughness and metalness, and a generic list of tags drawn from Substance
  Sampler's, Fab's and Node Wrangler's. A project adds presets in its own folder, so a publish
  carries them. A set read with no preset named is matched against the defaults in turn and
  reports the one it matched.
* **How a set is found** is common to every preset. It starts from a folder or one file of it,
  and splits names into tokens. Files are grouped by what is left once the channel and the tile
  are taken out, and duplicate and unplaced files are reported. A number from 1001 to 1100 is a
  tile, and a channel's tiles become one file with `<UDIM>`.
* **Nothing is guessed.** A normal map is OpenGL unless the preset or a `dx` or `directx` token
  says DirectX. A preset's colour space gives way where the file rules of a configuration a studio
  supplies name one. The built-in configuration's rules are not followed, as the owner chose on
  2026-12-22, since they name ACES2065-1 for every `exr`. With it, the space is the one the file
  states, or else the preset's.
* **Ambient occlusion** has no OpenPBR input, so it is noted and left out.
* **The presets live in an api library beside the material library**, so a pipeline command
  line reads sets with no editor.
* **The channel table is reference material** for the library's document.
* **Rejected**: a fixed table in code, and a built-in table whose name tags a project can edit.

### Step 6 — The record: materials in glTF and USD

The record amends [ADR-0295](../../adr/scene/0295-interchange-the-gltf-writer-is-the-reader-reversed.md)
and [ADR-0296](../../adr/scene/0296-interchange-the-usd-writer-is-the-reader-reversed.md). It
answers five questions.

* **The neutral scene's material.** Record 0123 lets the neutral scene hold only what both formats
  and the editor share. The record says what `interchange` holds: the material of record 0321, or
  a subset both files carry, and how a mesh's faces name one.
* **glTF.** `pbrMetallicRoughness` and the material extensions: `KHR_materials_clearcoat`,
  `sheen`, `transmission`, `volume`, `ior`, `specular`, `emissive_strength`, `iridescence`,
  `anisotropy`, `dispersion` and `diffuse_transmission`. No ratified mapping onto OpenPBR exists.
  The record fixes one in both directions, and says what is dropped with a note. It says how
  textures are packed for glTF's channels, and whether images are written beside the file or
  embedded in a `.glb`. It says how a mesh is split into primitives by material.
* **USD.** An OpenPBR node in the `mtlx` render context, a `UsdPreviewSurface` in the universal
  context, or both on one material, as Painter and Blender write it. How a face's material is a
  `GeomSubset` with a binding. Where materials are written, and what becomes of the white surface
  and the `vertical3d:surface` mark. Whether OpenUSD is built with MaterialX, so the shader
  compliance check and `usdMtlx` can read what is written.
* **Reading.** What import reads from each: OpenPBR and Standard Surface in MaterialX,
  `UsdPreviewSurface`, glTF's materials and extensions, and what it notes. How it maps a
  `UsdPreviewSurface` or a glTF material onto OpenPBR, which moya already does for rendering.
* **Files.** Where an imported texture lives: named where it is, or copied into the project. How
  a written texture is named, and whether a path is relative to the file.

**Decided, on 2026-12-20**, in one record,
[ADR-0326](../../adr/scene/0326-interchange-files-carry-the-editors-openpbr-materials.md), which
amends 0123, 0295 and 0296, since the neutral scene's material decides what both writers hold:

* **The neutral scene holds the editor's material in full**, as record 0321 defines it, and a mesh
  holds its slots and a face layer that numbers them. Each format maps that material and notes
  what it drops.
* **glTF** carries its core and every ratified `KHR_materials_` extension: anisotropy, clearcoat,
  diffuse transmission, dispersion, emissive strength, ior, iridescence, retroreflection, sheen,
  specular, transmission and volume. The drafts aligned with OpenPBR, such as `coat`, `fuzz` and
  `scatter`, are noted as dropped until Khronos ratifies them. A mesh is one primitive to a slot,
  and a shared geometry whose items differ is one glTF mesh for each assignment. A `.glb` embeds
  its images and a `.gltf` writes them beside it. glTF's own default renders as rough metal, so
  a face with no material is written with an explicit plain material.
* **USD** carries OpenPBR in the `mtlx` context and a `UsdPreviewSurface` derived from it in the
  universal context, on one material, as Blender and Maya-USD write. A face's slot is a
  `GeomSubset` in the `materialBind` family with its binding. Materials are written in an `mtl`
  scope under the root, the name the ASWF's asset structure gives. The white surface and the
  `vertical3d:surface` mark go, since a face with no material has none.
* **OpenUSD is built with MaterialX**, so `usdMtlx` reads a `.mtlx` file a stage refers to, and
  the shader compliance check runs again.
* **Both readers translate onto OpenPBR by moya's translations** of `UsdPreviewSurface`, glTF's
  material and Standard Surface, which move to the MaterialX library of step 7, so a file reads
  as moya renders it. A network in another renderer's context is noted and left out.
* **Textures are named where they are.** One with no file of its own, inside a `.glb`, a `.usdz`
  or a data URI, is copied into the project's `assets/textures/` folder. A written texture's
  path is relative to the written file.
* **Rejected**: a material both files can hold, the source's network kept beside the material,
  glTF's drafts written as well, OpenPBR in USD alone, and a mapping of the interchange library's
  own.

### Step 7 — The material library

Two libraries hold a material as record 0321 defines it, each in the namespace its directory
gives.

* **The core, with no MaterialX.** A material holds its name, its id, its terminals and the
  inputs an artist set, by OpenPBR's names, each a constant, a texture, a mesh attribute or a
  pattern's output. OpenPBR 1.1's table gives each input's type, range and default, and a value
  outside its range is reported. A texture holds what record 0321 lists, with a colour space by
  the names record 0324 gives. A pattern is a graph of named nodes held as data.
* **The MaterialX library beside it** writes a material as a MaterialX document and reads one
  back, converting a surface other than OpenPBR onto OpenPBR. It checks a pattern's nodes
  against MaterialX's definitions. moya's compiler is the reader its documents are checked
  against.
* **moya's translations move into the MaterialX library**: `UsdPreviewSurface`, glTF's material
  and Standard Surface onto OpenPBR, as record 0326 has it. moya links the library and translates
  through it, and its renders do not change.

Cases build a material of each input kind and read and write it. They report each value out of
range, and hold the core's table to `ND_open_pbr_surface_surfaceshader` in MaterialX's library.

**State, 2026-12-21: committed as b414f5cf, and the fixes of its `verify` findings as
4df55366.** The core is `api/material`
(`v3dlib_material`, `v3d::material`): `Id`, `Input`, `Material` with `check()`, and
`OpenPbr`'s table, with its suite `v3dtest_material`. The MaterialX library is
`api/material/materialx` (`v3dlib_material_materialx`, `v3d::material::materialx`):
`Libraries.h`, `Document.h` and `Translate.h`, with `internal/Reader`, `Writer`, `Values`
and `TranslationGraphs`, and its suite `v3dtest_material_materialx`. Both are registered in
`cmake/v3dApiLibraries.cmake`, MaterialX is found for them in `cmake/v3dDependencies.cmake`, the
root `CMakeLists.txt` adds them to moya's narrowed selection, and `scripts/librarytable.ts` names
MaterialX. moya's translations of UsdPreviewSurface, glTF PBR and Standard Surface live in the
MaterialX library; RI's surfaces stay in moya. `moya/libmoya/material/internal/Translate.*` call
the library, `Library.cxx` reads the libraries through `readLibraries()`, and
`internal/Translation.h` and `internal/TranslationGraphs.*` are deleted.
`moya/libmoya/CMakeLists.txt` links the library. `docs/api/Materials.md` is new, with rows in
`docs/api/README.md` and `docs/SUMMARY.md`, and `docs/offline/Materials.md` says where the
translations live. For `filelocal.ts`, each of the core's types has its own header: `Type`,
`Constant` (with `Value`), `Texture`, `Attribute` and `Output`, which `Input.h` gathers into the
variant, and `Shader` and `Node` beside `Material`. `check()` names an input's place by a
string, with no type of its own. The MaterialX library's `Reader` and `Writer` are classes
declared in `internal/Reader.h` and `internal/Writer.h`, their helpers private static members,
and `Translation` is `internal/Translation.h`. Every file includes the headers of the types it
names. The `verify` tree's clang-tidy findings are fixed, and none is suppressed. A message
built in a loop uses `std::format`, and a returned pointer is not const. `Reader::shader()`
takes only the terminal and reads its input as `<terminal>shader`. `Reader::textAt()` falls
back to the node definition's default, not to one it is passed. `Writer::textureNodes()` is
split into `imageNode()`, `normalNodes()` and `adjustedNodes()`. The suites read an optional
through `required()` in the new `api/material/tests/Required.h`, which throws when it holds
none. Every object under `api/material`, and moya's `material/Library.cxx` and
`material/internal/Translate.cxx`, builds clean in the `verify` tree.

### Step 8 — Images and colour

Images and colour take the shape record 0324 gives them. The step is done in three parts, each
committed on its own: 8a, then 8b, then 8c.

**8a, the core images. Finished on 2026-12-21.**

* **`Image` gains a channel type**: 8 or 16-bit integer, half or float. Every operation on an
  image says which types it takes, and a game's image is 8-bit as before.
* **`api/image` reads PNG at 16 bits**, with libpng as now.

State of 8a: `Image` has `ChannelType`, a constructor that takes a format and a type, and
`values<>()` for the channels. `Reader::Depth`, given to `Factory` or `reader::Png`, says whether a
16-bit PNG reads as 8 bits, the default every caller keeps, or as the file stores it. The PNG
writer writes both depths. `crop()` and the premultiplying functions take every type, and
`compare()` the integer ones. The other writers, `pack()`, `encodeIcon()`, the renderer's
`TextureFactory` and `Grade::table()` refuse any type but 8 bits. Files: `api/image` with its
tests and three 16-bit PNG fixtures in `tests/data`, `Grade` and `TextureFactory` in
`api/render/realtime` with `GradeTest.cpp` and `TextureUpdateTest.cpp`, and `docs/api/Images.md`.
The part's findings in the `verify` tree, in `Compare.cxx`, `reader/Png.cxx` and `writer/Png.cxx`,
are fixed and none is suppressed.

**8b, the colour library. Finished on 2026-12-21.**

* **The colour library** holds moya's OpenColorIO code, with spaces named by the interop ids and
  a configuration's own names accepted. moya reads its configuration through it, so the editor and
  moya name and convert spaces alike.

State of 8b: the library is `api/colour` (`v3dlib_colour`, `v3d::colour`): `Config`, `Transform` and
`Inputs`, moved from `moya/libmoya/colour`, with the suite `v3dtest_colour`, moved from moya's
`ColourTest.cxx`. `input()`, `data()` and `outputIn()` take a space by the configuration's own name,
role or alias, or by its interop id, which OpenColorIO requires to be a name or alias too.
`moya/libmoya/colour` keeps `RgbTables.h`, which kernel code reads. moya, its bench, its delegate,
its suites and the editor's `MoyaDelegate.h` name `v3d::colour` and link the library. The manifest,
`v3dDependencies.cmake`, the root's selection for moya and `scripts/librarytable.ts` name it and
OpenColorIO. `docs/api/Colour.md` is new, and `docs/offline/Colour.md` says how moya uses the
library. The colour suite, moya's suites and the editor's pass in `x64-Debug`. The changed
objects build clean in the `verify` tree, and the OSL and HIP suites pass in the tree that has both.
`OptixTest.cxx` compiles against the OSL and CUDA tree's packages, and no CUDA suite was built.

**8c, the production library. Finished on 2026-12-21.**

* **The production library** reads and writes through OpenImageIO, with each file's colour space
  where the file states one. What it does with each format is written down.
* **moya's texture maker and imagetool** read through the production library. A texture moya
  made before keeps its hash.

State of 8c: the library is `api/image/production` (`v3dlib_image_production`,
`v3d::image::production`): `readHeader()`, `read()` and `encode()`, with a suite and fixtures its
own generator writes. `docs/api/ProductionImages.md` says what it does with each format.
`api/image/Channels.h` gains `toBytes()` and `toColour()`. `api/colour/Chromaticities.h` takes
the table of linear spaces from `moya/libmoya/exr`. moya's `texture/Maker.cxx` and imagetool read
through the library, and imagetool writes through it but for a sprite sheet. The manifest's
`moya` feature holds OpenImageIO, which the `osl` feature held. `v3d_refuse_links()` in
`cmake/v3dHelpers.cmake` fails the configure when a demo links this library or `api/colour`.
`TextureFormatsTest.cxx` in moya's suite makes a texture from each fixture, and checks the names
of made textures against hashes worked out apart from moya.

* **A made texture keeps its name, so an old one is still read.** One made from a 16-bit PNG
  before 8c holds 8 bits until `moya-textures` is deleted.
* **The image, production, colour and moya suites pass in `x64-Debug`.** The changed
  objects build clean in the `verify` tree, and the OSL and HIP suites pass in the tree that has
  both. No CUDA tree and no Flatpak is built with 8c.

Cases read a fixture of each format and depth through each library, and compare its texels and
its space. moya's texture suite makes a texture from each. Every committed moya render still
compares within five standard errors. A game's build is checked to link neither library.

### Step 9 — Materials in the document

The scene holds materials, and the document saves them.

* **The scene holds a list of materials** by id and by name, as record 0321 shapes them, with
  names unique in the scene. A material is not an item: it has no placement and no place in the
  hierarchy, and the outliner lists it apart.
* **Commands create, rename, duplicate and delete a material, and set an input**, with undo.
  Deleting a material that is assigned leaves what record 0323 says.
* **The document is at schema version 7.** A `materials` table holds each material's id, name,
  type version and inputs. A material no item names is kept, as a library of looks is. A version
  6 document reads, with no materials, and is migrated on its first write.
* **Ids are stable across saves**, as record 0322 asks.

Cases save and reload every input kind, undo each command, read a version 6 document and its
migration, and keep an unassigned material.

**State, 2026-12-21: finished.** `scene::Scene` holds the materials in
the order of their names, each a `boost::shared_ptr<const material::Material>` that an edit
replaces. `command::Material` creates, duplicates, renames, deletes and sets an input, and refuses
an input that gives the material a fault `material::check()` finds. `store::MaterialCodec` writes
the payload, and `src/store/internal/Materials.*` the table's rows. The outliner lists the
materials under a row of their own. `material::check()` reports a number that is not finite.

* **The suites.** New are `scene/MaterialsTest.cxx`, `command/MaterialTest.cxx` and
  `store/MaterialsTest.cxx`, with cases in `SceneVersionsTest.cxx`, `OutlinerTest.cxx` and
  `MaterialTest.cxx`. `v3dtest_vertical3d` and `v3dtest_material` pass in `x64-Debug`.
* **The analysers.** The objects of the 14 changed sources build clean in the `verify` tree. The
  whole tree is analysed before the push.
* **For step 10:** deleting a material changes no item, since none names one. A mapping to a
  deleted material has to read as mapped to nothing, and undo gives the material back under its
  id.
* **For steps 15 and 20:** `document::Document` has no material operations yet, so nothing in the
  running editor makes a material. The outliner's material rows have no icon, since the icon
  sheet has none for a material.

### Step 10 — Assignment

A material is assigned to an item and to faces of a mesh, as record 0323 says.

* **An item names its materials**, or its geometry does, with the slots the record gives.
* **A face's slot** is held as the record says. If it is a face layer, `brep`'s operations already
  carry it, and cases hold each operation to it.
* **Commands assign a material** to the selected items, and to the selected faces of each selected
  mesh, with undo. A geometry shared by several items keeps its sharing unless the record makes
  slots the item's.
* **Make unique, merge, import and delete** keep each face's material, or say what they do with it.

Cases assign to an item and to faces, and run every modelling operation on a mesh with two
materials. They undo and redo each, and save and reload. If the record allows it, they share a
geometry between items that name different materials.

**State, 2026-12-21: finished.** `brep::BRep` holds the slots, `Attributes::MATERIAL`
names the face layer, and `api/brep/Slots.*` changes them together. `scene::item::Mesh` maps each
slot's name to a material's id. `command::Look` assigns to items and to faces, and renames and
removes a slot, and `document::Document` runs each. Deleting a material takes it off its slots, and
undo gives it back.

* **The document** stays at schema version 7. A geometry at version 3 has a `slots` blob, and a
  mesh at version 3 a `materials` object. An older row is written again on the first write.
* **An assignment changes no item that shares the geometry.** It adds a slot where it has to, and
  [Scene.md](../../editor/Scene.md#materials) has the rules.
* **Merge.** No operation in the editor joins two geometries, so nothing matches slots by name yet.
  Merging vertices keeps the slots.
* **The suites.** `v3dtest_brep`, `v3dtest_material`, `v3dtest_vertical3d` and
  `v3dtest_vertical3d_device` pass in `x64-Debug`. The cases are in `SlotsTest.cxx`, both
  `MaterialsTest.cxx`, `MaterialTest.cxx`, `DocumentTest.cxx` and `ExportTest.cxx`.
* **The analysers.** The objects of the 25 changed sources build clean in the `verify` tree. The
  whole tree is analysed before the push.
* **For step 12:** `Mesh::worn(face)` gives a face's material, and a nil id is none.
* **For steps 15 and 20:** no menu, panel or script runs an assignment.
* **For steps 18 and 19:** an import makes no slots. An export leaves out the slots and the
  `material` layer, with one note for each mesh.

### Step 11 — moya binds materials to faces

moya renders a mesh whose faces take different materials, as record 0327 says. The step is done in
two parts, each committed on its own. 11a is the scene interface, the hits, the work decided per
slot and every device, tested with scenes built in code. 11b is RIB, the Hydra delegate and the
scene committed in both.

* **The scene interface.** A mesh declares a uniform integer slot for each face, and an
  instance's `material` takes a list. A single material stays a list of one. Both are edited
  while rendering, so a change of a face's slot or of a slot's material reaches the picture
  without a rebuild of the hierarchy.
* **Each hit** finds its face's slot and the entry of the nearest instance that names a list. A
  slot with no entry has no material.
* **Per slot**: the cut-out flag, the build without spatial splits, displacement, the GPU's sort
  by material and Cryptomatte's material layer.
* **RIB** names the list on an instance in moya's syntax, as RIB names every other kind.
* **The Hydra delegate** turns a mesh's `materialBind` face sets into its slots and their
  bindings into the instance's list, in place of dropping them, and the warning goes. Faces in no
  set take the mesh's own binding.
* **Every device** shades each face with its own material: the CPU, HIP and, compiled, OptiX.

A scene of one mesh with two materials on its faces is committed in RIB and USD, and its renders
are held to each other within five standard errors. A case changes one face's material while
rendering. The `hip` tree runs its suite.

**State, 2026-12-21: 11a is done.** A mesh and a subdivision surface declare
`slot`, and an instance's `material` is a list that may hold null handles.
`kernel::surface::Surfaces::materialOf()` gives a hit's material. `geometry::slot::Slots` and
`geometry::slot::CutOuts` give the materials a geometry's faces take and whether it is cut out. The
walk's part is in `geometry/internal/WalkMaterials.cxx`. An emitting or enclosing material makes a
light of the faces that take it. `accel::Assembler` builds no hierarchy for an edit of `slot` or of
a list, unless it changes whether a mesh is cut out or how a face is displaced.

- Descriptions print the two parameters, so the 50 in `moya/tests/data/*/scenes` hold
  `material handle[1]` and a `slot` line for each mesh and subdivision surface.
- The cases are in `moya/tests/geometry/FaceMaterialsTest.cxx` and
  `moya/tests/support/cases/FaceMaterials.cxx`, which the CPU's, HIP's and OptiX's suites all
  run. The session's cases edit a face's slot and a slot's material on each of them.
- `accel::triangleSweep()` read a sample time of a mesh that holds still, which has none. It
  reached a closed mesh of an emitting medium, and is fixed.
- The objects of the 36 changed sources build clean in the `verify` tree. The whole tree and
  `failsfirst.ts` are still to run before the push.

**State, 2026-12-21: 11b is done.** RIB names materials, lists them on an instance and gives each
face a slot. The Hydra delegate makes slots of a mesh's bound face sets.

- **In RIB**, `Attribute "moya" "string materialName"` names the material in force, and
  `"string[n] materials"` lists names by slot. `"uniform int slot"` gives the faces theirs. Names
  are kept in `ri/internal/shading/Materials`.
- **`api/rib` counts a uniform parameter's values** by the faces of a mesh or the curves of a
  `Curves`. It counted one, and warned of every other length.
- **In the delegate**, `Subsets` holds the face sets and `Walk::slotAll()` gives the slots.
  `Fields` is split from `Walk`, which had passed the length limit. `SubsetSprim` stops OpenUSD
  posting an error for every subset.
- **The scene** is `moya/tests/data/materials/materials-faces`, in RIB and USD.
- The suites of moya, the delegate and RIB pass in x64-Debug, `moya_hip` on an AMD GPU, and the
  OSL, materials and lights suites in the OSL tree. The CUDA tree compiles, and has not run.
- The objects of the changed sources build clean in the `verify` tree. The whole tree and
  `failsfirst.ts` are still to run before the push.

### Step 12 — moya renders the editor's materials

The editor sends its materials in place of the one matte surface.

* **`SceneTranslator`** creates a network for each material: an OpenPBR `shader` with its inputs,
  a `shader` for each texture with its file and space, and the connections. Each instance names
  its material, and faces are bound as step 11 allows. An edit to an input updates the network
  while the view renders.
* **Primvars** send every UV layer a texture input names, by name, not only the first.
* **The RIB export** writes the same networks through `Pattern` and `Bxdf`, so a batch renders
  what the view shows.
* **An item with no material** renders as record 0323's default, and an old document renders as
  before.

Cases compare the translator's description of a scene with materials with its RIB export's, as
`SceneTranslatorTest` does now, and render a textured cube through both within five standard
errors.

**State, 2026-12-22: finished.** `render::Looks` finds what each mesh item wears and which items
can be one shape, `render::Networks` makes the materials' networks, and `render::Layers` names the
attributes they read. `SceneTranslator` and `RIBExportVisitor` both send them.
`tests/render/MaterialsTest.cxx` holds the cases, and [Rendering.md](../../editor/Rendering.md#materials)
the rules.

* **The export writes a MaterialX document**, which `Bxdf "materialx"` names, in place of inline
  `Pattern` and `Bxdf` requests. An inline parameter has no colour space, and an inline network no
  displacement.
* **The pictures are the same bytes** in the view and from moya.exe, for a textured cube and after
  an edit. An item with no material renders the bytes `matte` gave, with a colour layer or without.
* **A mesh in which only some faces have a material loses its colour layer on the others**, which
  are moya's mid grey. moya's `Cs` replaces the base colour of every material on a mesh, so such a
  mesh cannot send one. Changing that is moya's to do.
* **The step's eleven objects are clean in the `verify` tree**, at clang-tidy and `/analyze`. The
  whole tree was not built.

### Step 13 — Texture sets read in

A texture set becomes a material, as record 0325 says.

* **A library beside the material library** reads and writes presets, and the default presets
  record 0325 names ship with it.
* **It finds the sets** in a folder or from one file, and groups their files. It maps each
  channel onto an input with its colour space and normal convention, by a preset named or by the
  first default that matches. It notes a file it cannot place, a set with mismatched sizes and a
  missing UDIM tile, and says which preset it used.
* **It writes a set** from a material's textures by a preset, for M20's baking.
* **A project's presets** are read from its folder, beside the defaults.
* **A command** reads a set into a new material, or into the inputs of an existing one, with undo,
  and can assign it to the selection.

Fixtures are sets in the names of each default preset, with a UDIM set, a packed image and a
DirectX normal map. Cases read each and check every input, space and note, write each back by its
preset and read it again, and read a set by a project's own preset.

**State, 2026-12-22: finished.** `api/material/textures` (`v3dlib_material_textures`) holds the
presets, `find()`, `apply()` and `write()`, as [Materials.md](../../api/Materials.md#texture-sets)
describes. `command::TextureSet` and `Document::readTextures()` run it in the editor, and File >
Import > Texture Set reads a set from one of its images. `colour::Config::ruledSpace()` gives the
space a configuration's file rules name.

* **`Config::ruledSpace()` names no space for a built-in configuration**, so no caller has to know
  which kind it holds. `write()` puts a colour in the space a studio's rules name for the file, so a
  set reads back in the space it was written in.
* **A texture names its file by its whole path.** `render::Networks` takes a relative one from the
  working directory, so a project that is moved loses its textures.
* **Height is noted and left out**, as ambient occlusion is, since OpenPBR has no input for it.
* **The names of Painter's own OpenPBR export are not confirmed.** `painter-openpbr` uses the names
  of OpenPBR's inputs, whatever their case and separators.
* **For steps 15 and 20:** `Document::readTextures()` takes a preset, a set and a material of the
  scene. The menu gives none of them, and no script command runs it.
* **The step's objects are clean in the `verify` tree**, at clang-tidy and `/analyze`. The whole
  tree was not built.

### Step 14 — Widgets for a look

`api/ui` gains three widgets, each with its keyboard and scaling rules as
[docs/api/ui/](../../api/ui/README.md) has them for the others.

* **A colour picker**: a swatch that opens a picker of hue, saturation and value, with fields for
  each channel, working in the space the caller names.
* **A file dialog**: SDL3's open and save dialogs, behind a call that runs on the UI thread and
  hands back a path. A headless run gets no dialog and a script passes a path.
* **A node graph**: nodes with named inputs and outputs, links between them, selection, moving
  and panning, drawn on the existing surface.

Cases in `v3dtest_ui` drive each widget: a colour set by its fields and by
dragging, a link made and removed, a node selected and moved.

**State, 2026-12-22: finished.** `Immediate::colour()` draws the swatch and its picker,
`shell::FileDialog` opens SDL's dialogs, and `graph::Graph` is the node graph.
[ImmediateMode.md](../../api/ui/ImmediateMode.md#picking-a-colour) and
[ShellComponents.md](../../api/ui/ShellComponents.md#filedialog) hold their rules. `Immediate` also
gains `scale()`, `disc()`, `plate()`, `clip()` and `unclip()`, which the graph is drawn with.

* **`api/ui` converts no colour.** The caller names the space and passes the conversion that draws
  it. Hue, saturation and value are worked out from the numbers in that space, so an edit of one
  channel leaves the others exact, and a colour outside the display's gamut is kept.
* **The graph holds no nodes or links.** `draw()` returns the edits of a drag on the frame it ends,
  and the caller applies them, so each is one undo entry.
* **The editor's chooser is unchanged.** The survey missed `shell::FileChooser`, which the editor
  opens and saves with, drawn in its own ui. Nothing in the editor uses `FileDialog` yet.
* **No dialog has been opened by hand.** The cases cover the answer's way to the ui thread, and
  SDL's refusal of a bad filter. Step 15 still has to choose a file in the platform's dialog.
* **For step 15:** the app calls `FileDialog::update()` once a frame, and binds `Graph::cancel()`
  and a delete of `Graph::selection()` to keys.
* **The step's objects are clean in the `verify` tree**, at clang-tidy and `/analyze`. The whole
  tree was not built.

### Step 14b — The editor uses the platform's dialogs

**Open.** The owner chose on 2026-12-22 that the editor chooses every file with the platform's
dialogs, `shell::FileDialog`. A game keeps the drawn `shell::FileChooser`, which a fullscreen game
can show and theme.

* **Every command of the editor that shows the drawn chooser** shows the platform's dialog: opening,
  saving, importing and exporting a project, and reading and writing workspaces. Each names its
  file types and starts where the drawn chooser did.
* **The drawn chooser leaves the editor**, with its components in the editor's config and its key
  routing. `shell::FileChooser` stays in `api/ui`.
* **A headless run and a script** pass a path as they do now.
* **What asks before work is lost** still asks, before the dialog opens.

Cases run each command to the dialog's request, answer it with a path, a cancel and a failure, and
check what the document does. The app is opened once, and a file chosen in the platform's dialog.

**State, 2026-12-22: finished.** `app::project::FileChoice` asks for every file, and
`Controller::tick()` hands the answers over. `vertical3d/src/app/project` holds it with the
project's `Files` and the `WorkspaceSwitcher`. `src/app` keeps 13 headers, of at most 15.
[Files.md](../../editor/Files.md#open-save-and-save-as) holds the rules.

* **The prompt asks where the platform cannot.** SDL adds no extension to a name typed without one,
  so the editor adds it, and asks before that name replaces a file.
* **Open asks again** when a clean project was changed in another window while the dialog was up.
* **`FileDialog::start()` is new.** SDL reads a directory with no separator after it as a file name,
  so the dialog would have started one directory too high.
* **Opened in the app, by a script's window messages:** Ctrl+O showed Windows' dialog in the
  project's parent directory, and the project chosen there was read. The save dialog has only been
  answered in the cases.
* **The changed sources are clean in the `verify` tree**, at clang-tidy and `/analyze`. The whole
  tree was not built.
* **One close did not end the process.** Of 66 scripted runs that asked for the dialog and then
  closed the window, one was still running 15 seconds after it logged "Shutting down engine...". The
  cause is not known: no stack was taken, and none of the 64 later runs repeated it.
* **For step 15:** a texture is chosen with `project::FileChoice::open()`. `src/control`
  holds 14 headers, of at most 15, so the materials panels need a directory of their own there.

### Step 15 — The Shading workspace

The Shading workspace edits materials.

* **A materials panel** lists the scene's materials, with create, rename, duplicate, delete and
  assign to the selection.
* **The material editor** shows the selected item's materials and their slots. It shows each
  input grouped by OpenPBR's lobes: base, specular, metalness, transmission, subsurface, coat,
  fuzz, thin film, emission and geometry. Each input is a field, a slider or a colour picker,
  with a texture chosen through the file dialog, and each change is one undo entry.
* **The shaded view draws a material's base colour**, on every face that takes it, so an
  assignment is seen without a render. A face's colour layer still shows where no material is
  set.
* **The layout** places a rendered view beside the shaded one in the Shading workspace, so a
  change is seen in moya as it is made.

Cases run each panel's commands, check the colour the shaded view gives a face, and take the
workspace's picture for the manual.

**State, 2026-12-22: done.** `src/control/shading` holds the materials panel and the material
editor. `document::Document` has the operations on a material, `render::DisplayColours` the colours
a display shows, and `view::ShadedPass` draws a face in its material's base colour. The panels are
made in `src/PanelSet`, out of `Controller`. Shift+F3 and Shift+F8 show the two panels. A slider of
`Immediate` now finishes its edit as it is let go. The manual's picture needed a script to build a
look, so `material::create`, `material::set` with a constant, `material::assign` on items and
`workspace::open` are script commands already. The rest of the material commands are step 20's.

### Step 16 — The pattern graph

The Shading workspace shows and edits a material's patterns, as far as record 0321 says, through
the node graph of step 14. Nodes are MaterialX's standard library, listed from its definitions.
Each edit is one undo entry and reaches a rendering view as step 12 sends it.

Cases build the pattern of moya's `materials-patterns.mtlx` through commands, and hold its
render to moya's committed reference within five standard errors.

**State, 2026-12-23: finished.** `shading::PatternEditor` is the pattern graph, under the two views
of the Shading workspace. `shading::PatternGraph` makes the graph of a material and
`shading::PatternList` lists MaterialX's definitions, which `materialx::Definitions` gives as plain
data. `InputRows` gave its widgets to `shading::InputWidgets`, which both panels draw with.
`command::Pattern` adds, deletes, renames, moves and links nodes. A material with nodes is now held
to MaterialX's definitions as it is edited.

Where a node is shown is a `position` on `material::Node` and `material::Shader`. MaterialX's
documents hold it as `xpos` and `ypos`, and a material's payload is at version 2 for it.

The reference case, `tests/render/PatternReferenceTest.cxx`, builds the three materials by script
commands and renders `materials-surfaces` and `materials-displaced` with them. It needed
`material::add_node`, `material::link`, and `node`, `terminal`, `vector` and `space` on
`material::set`. For step 20 are left deleting, renaming and moving a node, clearing an input, and
setting a string, a file, a flag, a vector of two or four, a texture or an attribute. For step 23 is
left the manual: it does not describe the graph, and its picture of the Shading workspace is from
before it.

The step's sources and its tests are clean in the `verify` tree. The keys a panel takes are read in
`PanelSet::key()`.

### Step 17 — The readers read materials

`interchange` holds materials as record 0326 says, and both readers fill them.

* **The neutral scene** holds materials as record 0321 defines them, and a mesh its slots and
  the face layer that numbers them.
* **glTF** reads `pbrMetallicRoughness`, the normal, occlusion and emissive textures, samplers and
  `KHR_texture_transform`, and every ratified material extension. A mesh's primitives become its
  slots. A draft extension, or retroreflection if cgltf cannot read it, is noted.
* **OpenUSD is built with MaterialX**, through the overlay port's `materialx` feature. The
  manifest's `usd` feature then carries MaterialX, which only the `moya` feature brings now, so
  `v3dlib_material_materialx` builds in a tree without moya.
* **USD** reads `UsdShadeMaterial`s in the `mtlx` context, or else the universal one: OpenPBR and
  Standard Surface nodes, `UsdPreviewSurface`, `UsdUVTexture` and `UsdPrimvarReader`, and a `.mtlx`
  file a stage refers to. A mesh's `materialBind` face sets become its slots. The note that every
  material is left out goes, and a network in another renderer's context is noted.
* **Both** translate onto OpenPBR through the MaterialX library of step 7, and note what they
  drop.

Fixtures are written by Blender 5.3's exporters, by the generators in
`api/interchange/tests/data`: a mesh with two materials on its faces, textures on each lobe Blender
writes, and glTF's extensions. A hand-written file covers what no exporter writes. Cases read each
and compare every input.

**State, 2026-12-22: finished.** The glTF reader and writer are a library of their own,
`api/interchange/gltf` (`v3dlib_interchange_gltf`), since a game's model loader links
`v3dlib_interchange` and must not gain MaterialX. `interchange::Scene` holds `materials` and
`images`, the images a file holds within itself, and a `Mesh` its `slots` and `faceSlots`. The parts
of a mesh, its slots with them, are in `api/interchange/mesh`. Each reader's
`internal/Materials` fills a material in its file's own surface, and `materialx::onOpenPbr()`
translates it. `internal/Folder` in `api/material/materialx` works each input out to a value, a
texture or an attribute, and what is none of them is the translation's own node. Notes for the
steps that follow:

* The editor's import reads the materials and drops them, with no note, until step 18. A file whose
  materials sit in a `Scope` of their own imports without that group.
* A texture names an image the file holds by the name of one of `Scene::images`, whose bytes the
  import has to write into the project.
* Blender renames a mesh's first UV set to `st` in USD, and its textures still read `UVMap`. The
  import has to take a set the mesh does not have as its first.
* A masked opacity and a textured sheen are read as `ND_gltf_pbr_to_open_pbr_surface` or
  `ND_UsdPreviewSurface_to_open_pbr_surface` nodes. Step 19 writes or bakes them.
* The Flatpak's OpenUSD module sets `PXR_ENABLE_MATERIALX_SUPPORT`, and has not been built.
* `interchange_gltf` is in build.sh's `libraries` stage, whose suites run on Linux and macOS. It
  brings the `material` and `material_materialx` suites with it. The stage has not been run.

### Step 18 — Import keeps them

Import creates a material in the scene for each the file holds, named as the file names it, and
assigns it to items and faces. A texture's file is kept as record 0326 says. A material imported
twice is two materials, as a mesh is.

Cases import each fixture of step 17 and check the scene's materials and assignment.

**State, 2026-12-22: finished.** `look::importMaterials()` in `src/scene/look` makes a file's
materials the scene's, `scene::Importer` gives a geometry its slots and each item what it wears, and
`command::Import` adds and removes the materials with the items. `keepImages()` in
`src/document/HeldImages.h` writes an image within a file into the project's
`assets/textures/` folder.
[Files.md](../../editor/Files.md#imported-materials) has the rules.

* **The folder is the owner's choice**, on 2026-12-22: `assets/` is where a project keeps its
  textures, as ADR-0100 has it. An import makes the folder when the project does not have it. The
  presets of texture sets stay in `presets/textures/`.
* **A material whose surface is not read** is given OpenPBR's defaults. With no surface it could not
  be edited, and a RIB export of a mesh that wears it is refused.
* **UV sets.** An import names a mesh's first set `uv`, and what names it, or a set the mesh lacks,
  reads the first. Meshes that share a material and disagree leave the name as it was, with a note.
* **The fixtures' `Tile` and `Sheet`** each lay several faces on the same points, which the editor's
  mesh cannot hold, so each imports as a group. Their materials are still checked.
* **The suites.** `document/ImportMaterialsTest.cxx` imports each fixture, and
  `scene/look/ImportedTest.cxx` holds the rules for layers. `v3dtest_vertical3d` passes in
  `x64-Debug`, and the changed sources are clean in the `verify` tree. The whole tree is analysed
  before the push.
* **For step 19:** an imported texture names its first UV set by an empty name, and its file by a
  whole path. The export still leaves out the slots and the materials.

### Step 19 — The writers write them

The editor's scene becomes a neutral scene with its materials, and both writers write them.

* **glTF** writes each material as record 0326 maps it, with its textures embedded in a `.glb`
  or beside a `.gltf`. A mesh is one primitive to a slot, a shared geometry whose items differ is
  one mesh for each assignment, and a face with no material gets an explicit plain material.
* **USD** writes each material in an `mtl` scope, with OpenPBR in the `mtlx` context and a
  derived `UsdPreviewSurface` in the universal context. It binds each to a mesh or to a
  `GeomSubset`, and copies the textures beside the file. The white surface and the
  `vertical3d:surface` mark go.
* **Each writer reads back** what it wrote as the scene it was given, as records 0295 and 0296
  require.

Cases write a scene of every input kind and read it back. OpenUSD's validators check the stage,
with the shader compliance check restored. Blender imports both exports in a fixture generator,
and a case compares what it reads.

**State, 2026-12-22: finished.** The writers take an
`interchange::MaterialTools`, which `Document::exportScene()` fills with MaterialX's directory, the
colour conversion and the image composition of `api/material/textures`, because neither writer links
the colour or the image library. A glTF material is made in `internal/Look`, its images in
`internal/Images`, and its tangents in `internal/Tangents`, since a normal map needs them. A USD
material is made in `internal/Looks`, its network in `Network`, its preview in `Preview` and its
images in `Textures`, and `Bindings` binds it. `read_exports.py` records what Blender 5.3 reads of
`blender.glb` and `blender.usda` in `blender_reads.json`. Notes for the steps that follow:

* The robot's committed exports, `robot.glb` and `robot.usda`, and their round trips through
  Blender are made again from the same `robot.ts`. The glTF gains the plain material, and the stage
  loses the white surface. Step 21 makes them again with the robot's look.
* A mesh with no material is bound to nothing in USD, so a viewer shades it by its own default.
  `the_robot_renders_alike_through_its_usd_and_rib_exports` gives every part a material.
* Blender 5.3 ignores a preview's `opacityMode`, and reads a constant opacity as a transmission.
* OpenUSD logs in the USD suite that `usdHydra` cannot be loaded, because the shader check asks for
  every plugin that finds shaders and the suite does not hold that library. No case depends on it.

### Step 20 — Commands and scripts

Every material command of steps 9, 10 and 13 is a script command with typed arguments, so a
script and a headless run can build a look. A material is a new parameter type if a name is not
enough. `editor.d.ts` is regenerated and its test passes. The console's completion lists the new
commands.

Cases run each command from a script and from the command table, and compare scenes and history.

**State, 2026-12-23: finished.** `app::MaterialCommands` registers 17 commands, and
`app::MaterialInputs` reads what a script says of an input. New are `duplicate`, `rename`, `remove`,
`set_texture`, `clear`, `remove_node`, `rename_node`, `move_node`, `assign_faces`, `rename_slot`,
`remove_slot` and `read_textures`. `set` also takes a flag, a text, a file, an attribute, and
vectors and colours of any width. [Scripting.md](../../editor/Scripting.md#materials) holds the rules.

* **A material is named by its name**, which is unique, so it needs no parameter type.
  `script::Type` gains `Pair` and `Numbers`, for the lists of numbers a material takes.
* **The names of a texture's choices** moved from `store::MaterialCodec` to `scene/look/Choices.h`,
  so a document and a script use the same ones.
* **The console has no completion.** The step's text expected one, but nothing in the editor offers
  names as a line is typed. An author's editor completes the commands from `editor.d.ts`.
* **The suites.** `tests/app/MaterialCommandsTest.cxx` is new, and `HeadlessTest.cxx` builds a look
  in a headless run. `v3dtest_vertical3d`, `v3dtest_vertical3d_device` and `v3dtest_material` pass
  in `x64-Debug`.
* **The analysers.** The objects of the changed sources and tests build clean in the `verify` tree.
  The whole tree is analysed before the push.
* **For step 21:** `robot.ts` reads its set with `material.read_textures` from a path in the
  project, and dresses the head with `material.assign_faces`.
* **For step 23:** the manual describes `material.create`, `set` and `assign`, and
  none of the others.

### Step 21 — The robot in colour

The robot gains a look.

* **`robot.ts` lays out UVs** for each part that do not overlap, so a set can be baked onto it.
* **A texture set** is made by a Blender 5.3 generator in `tests/fixtures`: base colour, metallic,
  roughness, normal and emission baked onto the robot's UVs, written in the names and channels of
  Painter's default OpenPBR export. The generator is committed beside its output, as the Blender
  fixtures are.
* **`robot.ts` reads the set** into a material, assigns it to the body, and assigns plain
  materials to faces of the head, so the robot holds both kinds of assignment.
* **The committed exports** of the robot are made again: `robot.glb` in the diorama, with its
  textures, and `tests/fixtures/robot.usda`.

**State, 2026-12-23: finished.** `robot.ts` lays the UVs of its six parts on one sheet, 315 texels
to the metre at 1024, and reads its set from `data/scripts/examples/robot/`. The body and both
arms wear the set, as the material `Robot`. The head wears `Enamel` with `Visor` on its visor's
faces, the antenna `Steel`, and the tip `Beacon`, whose base colour reads the colour the tip is
painted. [Scripting.md](../../editor/Scripting.md) says how the set, the exports and Blender's round
trips are made again.

* **`transform::poly::project_uvs` is a new script command**, because nothing in the editor laid
  out UVs. It lays faces flat in a rectangle of the texture. `command::projectUvs()` in
  `src/command/Uvs.h` does the work, since only the editor uses it until M4.
* **The set ships with the example**, not with its generator,
  `tests/fixtures/make_robot_textures.py`, because the script reads it from the project. Its names
  are those of the `painter-openpbr` preset, which are not confirmed against Painter.
* **`fixtures/robot_textures/` holds the images again**, since `fixtures/robot.usda` names them
  beside it. `blender_robot.usda` names the same files. The suite holds both copies to be the
  same.
* **No case that compares the robot's pictures changed.**
  `the_robot_renders_alike_through_its_usd_and_rib_exports` still gives every part one clay. The
  robot's cases now copy the set into their project first.
* **The suites.** `the_robot_example_is_laid_out_and_dressed` checks that no UVs overlap and what
  each part wears. The editor's, the diorama's and interchange's suites pass in `x64-Debug`, and
  the objects of the changed sources are clean in the `verify` tree.
* **For step 22:** the robot has no part without a material, so its USD and RIB renders should
  agree under the oracle. The steel shows only the sun, as the scene has no dome light. The
  diorama draws the base colour image, and no case checks that yet.
* **For step 23:** the manual describes neither `project_uvs` nor the set `robot.ts` reads.

### Step 22 — The milestone's checks

The robot is held to [the milestone's check](../../roadmap/completed/m02-Materials.md#done-when).

* **moya renders it from the editor with every map.** A case renders the robot through the
  `SceneTranslator` and through the RIB export, and holds the two within five standard errors.
  It renders it again with each map of the set left out in turn, and each picture differs by more
  than five standard errors, so every map is shown to reach the render.
* **Its USD export renders the same in the Hydra delegate.** `moya.exe` renders the USD export,
  and the statistical oracle holds it to the RIB render within five standard errors, as moya's
  `Stages.cxx` holds its stages. The block comparison of today's case is replaced by the oracle.
* **Its glTF export reads back.** The diorama loads `robot.glb` and its base colour texture
  through `api/asset`, and `api/interchange` reads every map. Blender's round trip keeps each
  material and its maps.

**State, 2026-12-23: finished.** The suites of moya, the editor, interchange, the diorama and
`api/asset` pass in `x64-Debug`, and the changed sources are clean in the `verify` tree.

* **`tests/render/RobotTest.cxx` holds the render cases**, at 48 by 36 pixels and 256 samples
  each. The view and its RIB render are the same picture. Leaving out a map moves its furthest
  pixel by 16 errors for the base colour, 12 for the metalness, 425 for the emission, 14 for the
  normal and 6 for the roughness. The USD and RIB renders lie 2.6 apart at most.
* **Two defects are fixed.** `render::Triangles` wound every triangle clockwise from outside, so
  the editor's view and its RIB export gave moya a surface facing inwards. The USD export wrote
  meshes as single sided, so the delegate drew them unlike the editor. It now writes
  `doubleSided`, and `fixtures/robot.usda` is made again. Blender's copies come out the same.
* **`tests/document/RobotFilesTest.cxx` holds the file cases.** `robot.glb` gives every map as the
  set's own texels. Blender's two round trips keep each material, each map and what each part
  wears. An input at its default may be absent, since a reader leaves it out.
* **The diorama's `LayoutTest.cxx`** decodes `robot.glb` and compares its base colour with the
  set's.
* **`tests/support/Headless.*`** holds what these cases share with `HeadlessTest.cxx`.
* **The set is Blender's, not Painter's**, as the milestone's check now says.

### Step 23 — The documents

The documents state the new rules in full.

* The material library's reference document, new, with its row in
  [api/README.md](../../api/README.md).
* [api/Images.md](../../api/Images.md): the formats, depths and colour spaces.
* [api/Interchange.md](../../api/Interchange.md): materials in each reader and writer.
* [editor/Scene.md](../../editor/Scene.md) and [editor/Files.md](../../editor/Files.md): materials,
  assignment, schema version 7, and texture sets.
* [offline/Scene.md](../../offline/Scene.md), [offline/Rib.md](../../offline/Rib.md) and
  [offline/Hydra.md](../../offline/Hydra.md): materials on faces.
* [api/ui/](../../api/ui/README.md): the three widgets.
* The editor's manual: the Shading workspace, materials, texture sets and the new commands.
* The changelog, the milestone's document and the roadmap's table and gaps.

**State, 2026-12-23: finished.** Steps 7 to 22 had stated their rules in the reference documents
already, so none of those needed a change. Their sections on materials were read, every function
they name was looked up in the tree, and the versions and counts they give were compared. Their
other sentences were not checked against the code again. What changed:

* **The manual has a page for materials**, `docs/manual/editor/Materials.md`. It holds what
  `Scene.md` said of them, and describes the pattern graph, images and slots. `Commands.md`
  describes every material command and `transform.poly.project_uvs`, and says to copy the `robot`
  folder into the project before running `robot.ts`.
* **Two pictures are made again.** `shading.png` shows the pattern graph, with a chequered pattern
  that `scenes/shading.ts` builds by script. `diorama.png` shows the robot in colour.
* **`Testing.md` names `make_robot_textures.py`** and the two copies of the set it writes.
* **The roadmap describes the tree as it is**: what M3, M5 and M18 find, the suite's gaps, and M2
  done.

---

## Outcome

Closed on 2026-12-23. The editor's scene holds materials: records of OpenPBR's inputs, fed by
constants, textures, mesh attributes and MaterialX patterns. Each is assigned to items or faces with
undo, saved at schema version 7, and edited in the Shading workspace by a materials panel, a material
editor and a pattern graph. A texture set is read into a material by a preset. moya binds a material
to each face, and renders the editor's materials interactively, from a batch and from the RIB
export. glTF and USD import read materials, and both exports write them. A script runs every one of
these operations. The robot example is in colour, and its checks hold every map it wears to
reaching moya, and its USD render to its RIB render.

* **How the milestone was held.** Its check asks for a texture set from Painter. The owner decided on
  2026-12-23 that [M2](../../roadmap/completed/m02-Materials.md) closes on the set Blender bakes, in the
  names and channels of Painter's OpenPBR preset.
* **What turned out differently.** Step 14b was added, so the editor uses the platform's file dialogs.
  The glTF reader and writer became a library of their own, so no game links MaterialX.
  `transform::poly::project_uvs` was added, since nothing laid out UVs. The checks found that the
  editor gave moya triangles facing inwards and that a USD export was single sided, and both are
  fixed. The console offers no completion, so step 20 had none to extend.
* **What was left open.** Reading a set exported by Painter itself is in
  [TODO.md](../../TODO.md#editor), with the defects the steps found and did not fix: textures named by
  whole paths, colours lost beside a material, a view that draws one colour two ways, and a mesh with
  no material that renders darker from USD. [ADR-0322](../../adr/editor/0322-editor-shots-reference-published-documents-and-override-them.md), on composition, stays
  proposed for [M5](../../roadmap/production/m05-ShotsFromSharedAssets.md) to accept or change.
  Textures and lobes in the views are
  [M3](../../roadmap/production/m03-OneLookInBothRenderers.md)'s.
