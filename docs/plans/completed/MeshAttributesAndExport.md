# Mesh Attributes and Export — A Mesh With a Look, and Ways Out

Drafted 2026-12-12 against `30f6d3b7`. This plan takes up
[milestone 1](../../roadmap/completed/m01-MeshAttributesAndExport.md) of
[the production suite roadmap](../../roadmap/ProductionSuite.md). When it closes, a mesh holds UVs,
normals and vertex colours on its corners, and creases on its edges and vertices. Every modelling
operation keeps them, undo restores them, and the scene document saves them. glTF and USD import
read them. The views draw the normals and colours a mesh holds, and moya renders them. The editor
exports a scene as glTF and as USD: meshes with their attributes, cameras, lights, the hierarchy
and keys. A command runs each export, so a script and a headless run can export.

The plan follows four accepted records:

* [ADR-0097](../../adr/editor/0097-editor-faces-wind-clockwise-seen-from-outside.md): faces wind
  clockwise, seen from outside. A writer
  winds them as its format requires.
* [ADR-0098](../../adr/editor/0098-editor-topology-changes-undone-from-snapshots.md): a topology
  change is undone from snapshots, so attributes held in the snapshot are undone with it.
* [ADR-0123](../../adr/scene/0123-interchange-file-readers-fill-a-neutral-scene.md): file readers
  fill a neutral scene. The writers read one.
* [ADR-0218](../../adr/editor/0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md):
  geometry is a record that mesh items refer to. Its attributes are saved once, with it.

The plan keeps the milestone's item, with seven changes:

* **glTF has no creases.** The milestone's round trip through Blender keeps creases. glTF cannot
  carry them, so creases go through USD only, and the glTF writer notes each one it drops.
  [Step 19](#step-19--the-milestones-checks).
* **Creases reach moya in M4.** moya reads creases only on a subdivision surface. The editor's
  meshes stay polygons until [M4](../../roadmap/production/m04-UvsAndSubdivision.md) brings
  subdivision. This plan sends normals, UVs and colours, and saves and exports creases.
  [Step 11](#step-11--moya-receives-them).
* **A mesh needs commands that set its attributes.** The milestone names attributes that
  operations keep, but nothing in the editor sets a normal, a crease or a colour. The robot needs
  all three, so the plan adds commands for them, and the views draw them.
  [Steps 7](#step-7--commands-that-set-attributes) and [8](#step-8--the-views-draw-them).
* **The primitives give UVs.** M1 has no unwrap; that comes in M4. A cube, plane, cylinder or
  cone is made with UVs, and the operations carry them, so the robot has UVs to export.
  [Step 4](#step-4--attributes-on-the-mesh).
* **RIB export becomes a command a script can run**, with a file to write, beside the two new
  exports. [Step 15](#step-15--the-export-commands).
* **The robot is a script.** The milestone's check names a robot modelled in the editor. Nothing
  in the tree holds one, so an example script builds it, and a test runs the script.
  [Step 16](#step-16--the-robot).
* **The editor sees its world right-handed.** The checks found every export to be the mirror
  image of what the editor shows: the editor's cameras look at the world left-handed, and glTF
  and USD are right-handed. The owner chose on 2026-12-20 to turn the editor's view, not to
  mirror at the file boundary. [Steps 17](#step-17--the-record-the-hand-of-the-world) and
  [18](#step-18--the-editor-seen-right-handed).

## What the survey found

The tree was read at `30f6d3b7`.

**The mesh:**

* **A mesh holds points and topology, and one normal on each face.** `brep::Vertex` holds a point
  and an edge no operation sets. `brep::Face` holds a normal and its first half edge.
  `brep::HalfEdge` holds its end vertex, its face, its pair and its next. There is no corner
  record, and no UV, vertex colour or crease ([BRep.h](../../../api/brep/BRep.h)).
* **`BRep` owns three vectors.** It changes through `addVertex()`, `addEdge()` and `addFace()`, or
  in place followed by `touch()`. `Snapshot` copies the three vectors, and `restore()` puts them
  back.
* **`brep::build()` welds a file's split points into one vertex.** `Polygons` holds points,
  counts and indices. Its comment says a file splits points for its normals or texture
  coordinates, and `build()` joins them again, dropping whatever split them.
* **The operations are `splitEdge()`, `splitFace()`, `extrudeFaces()`, `insetFaces()` and
  `mergeVertices()`** ([Operations.h](../../../api/brep/Operations.h)). Each appends new parts, but
  merge, which compacts the vectors and renumbers them.
* **The primitives are built from `Polygons`.** The cylinder and the cone have no caps.
* **`brep::triangulate()` gives normals per face or per vertex**, computed from the faces. The
  shaded view draws from it.

**The editor:**

* **The modelling commands call `api/brep`** (`src/command/Modelling.cxx`). The editor picks the
  selected parts and reselects. `command::Topology` holds the snapshots before and after, and
  undo restores them.
* **A component move edits points and face normals in place** (`src/command/Vertex.cxx`).
* **A geometry record stores three blobs** in `geometry_buffers`, by role: `vertices`, `edges`
  and `faces` (`src/store/MeshCodec.*`). The table keys a blob by its role, so a new blob needs a
  new role and no new table. The schema is at version 6, geometry at version 1 and the mesh
  payload at version 2. `MeshCodec::decode()` requires exactly the three blobs.
* **Import builds each file mesh once** (`src/scene/Importer.cxx`), with counter-clockwise
  winding, and every node that names it shares the `BRep`.
* **RIB export is a menu command only.** `project::export::rib` writes `export.rib` in the
  project from the active view. `project::import_scene` is the one file command a script can run.
* **A key is a point on a scalar curve**: step, linear or Bezier, in frames, on paths such as
  `rotation.x`. Rotations are Euler angles in degrees, in one of the six orders. Cameras key
  `lens.*` and lights `emission.*`. A camera looks along +z, and the importer turns a file's
  camera half a turn.

**Files and renderers:**

* **`interchange::Mesh` holds points, face counts and indices.** The glTF reader, on cgltf,
  drops normals, texture coordinates, colours and materials without a note. The USD reader drops
  normals, primvars, the subdivision scheme and creases without a note.
* **There is no writer.** cgltf's `cgltf_write.h` is installed with the port and unused. The USD
  reader's library links OpenUSD's `usd`, `usdGeom`, `usdLux` and `usdShade`, which also write.
* **moya takes primvars already.** Its `mesh` and `subdivision` kinds declare primvars of any
  interpolation, face-varying included, and shading reads `N`, `st`, `Cs` and `tangent`. RIB's
  `PointsPolygons` passes every parameter but `P` through as a primvar. The Hydra delegate reads
  every primvar and the subdivision tags. `build::Mesh` takes creases and corners only with a
  subdivision scheme.
* **The editor sends points alone.** `render::Triangles::of()` gives points and indices,
  `SceneTranslator` declares no primvar, and the RIB export writes `P` alone.
* **moya.exe renders a USD stage** through the Hydra delegate, and diorama loads `.glb` models
  through `api/asset`'s glTF loader, which reads positions, normals, texture coordinates, joints
  and weights.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0294 | How a mesh stores its attributes, which parts hold them, and how normals are kept | [1](#step-1--the-record-mesh-attributes) |
| 0295 | What the suite writes for glTF | [2](#step-2--the-record-gltf) |
| 0296 | What the suite writes for USD | [3](#step-3--the-record-usd) |
| 0320 | Which hand the editor sees its world in | [17](#step-17--the-record-the-hand-of-the-world) |

Each record step researches how established tools make the choice, and the owner chooses among
the options before the record is drafted. A record that a later step shows is not needed is listed
as a number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-mesh-attributes) | The record: mesh attributes | `docs/adr` | **0294** | done |
| [2](#step-2--the-record-gltf) | The record: glTF | `docs/adr` | **0295** | done |
| [3](#step-3--the-record-usd) | The record: USD | `docs/adr` | **0296** | done |
| [4](#step-4--attributes-on-the-mesh) | Attributes on the mesh | `api/brep` | 0294 | done |
| [5](#step-5--operations-keep-them) | Operations keep them | `api/brep`, `src/command` | 0294 | done |
| [6](#step-6--the-scene-document) | The scene document | `src/store` | 0294 | done |
| [7](#step-7--commands-that-set-attributes) | Commands that set attributes | `src/command`, `src/app` | 0294 | done |
| [8](#step-8--the-views-draw-them) | The views draw them | `src/view` | 0294 | done |
| [9](#step-9--the-readers-read-them) | The readers read them | `api/interchange` | 0294 | done |
| [10](#step-10--import-keeps-them) | Import keeps them | `src/scene` | 0294 | done |
| [11](#step-11--moya-receives-them) | moya receives them | `src/render` | 0294 | done |
| [12](#step-12--the-editors-scene-as-a-neutral-scene) | The editor's scene as a neutral scene | `api/interchange`, `src/scene` | 0295, 0296 | done |
| [13](#step-13--the-gltf-writer) | The glTF writer | `api/interchange` | 0295 | done |
| [14](#step-14--the-usd-writer) | The USD writer | `api/interchange/usd` | 0296 | done |
| [15](#step-15--the-export-commands) | The export commands | `src/app`, `src/document` | 0295, 0296 | done |
| [16](#step-16--the-robot) | The robot | `data/scripts/examples`, `src/app`, `src/document`, `tests` | — | done |
| [17](#step-17--the-record-the-hand-of-the-world) | The record: the hand of the world | `docs/adr` | **0320** | done |
| [18](#step-18--the-editor-seen-right-handed) | The editor seen right-handed | `src/view`, `src/render`, `src/manipulator`, `data` | 0320 | done |
| [19](#step-19--the-milestones-checks) | The milestone's checks | `tests`, `demos/diorama`, `api/interchange/usd` | — | done |
| [20](#step-20--the-documents) | The documents | `docs` | — | done |

Paths without a root are under `vertical3d/`.

## What blocks what

```
1 ADR ──> 4 On the mesh ──> 5 Operations ──┬──> 6 Document
                                           ├──> 7 Commands ──> 8 Views
                                           ├──> 9 Readers ──> 10 Import
                                           └──> 11 moya
2 ADR ──┐
3 ADR ──┴──> 12 Neutral scene (after 4) ──┬──> 13 glTF writer ──┐
                                          └──> 14 USD writer ───┴──> 15 Commands

(6, 7, 10, 11, 15) ──> 16 Robot ──┐
17 ADR ──> 18 Right-handed ───────┴──> 19 Checks ──> 20 Documents
```

Steps 1 to 3 depend on nothing. Step 4 needs its record, and step 5 keeps what step 4 adds through
every operation, so each later step finds attributes that survive an edit. Steps 6, 7, 9 and 11
each need meshes that keep their attributes, and step 8 draws what step 7 sets. Step 10 needs the
readers of step 9. Step 12 needs both interchange records and the mesh of step 4, and each writer
needs step 12. Step 15 runs both writers. Step 16 builds the robot with everything before it. Step
18 turns the editor's view as step 17 decides, so that the exports show what the editor shows.
Step 19 holds the robot to the milestone's check, and step 20 reads the documents as a whole.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each step builds the objects of the files it
  changes in the `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** `v3dtest_brep`, `v3dtest_interchange`, `v3dtest_interchange_usd` and the
  editor's suites pass. A step that touches `src/render/` runs moya's suites as well. Each step
  with code adds cases, and `failsfirst.ts` is run on the branch before it is pushed, to show
  that each new case fails without it.
* **Old documents.** A document of every earlier schema version reads, and its meshes keep their
  points and topology, with the attributes the record gives a mesh that stored none.
* **No picture changes that the record does not name.** A mesh whose corners hold its faces'
  normals renders as before. Every committed reference render in `moya/tests/data/` still compares
  within five standard errors. A translator description or RIB file a test commits changes only
  where a step adds attributes, and the step says which.
* **A script and a menu agree.** Each new command is run from a script and from the command
  table, and both give the same scene and the same history.

---

## Working beside the open plans

[MoyaOptix](../MoyaOptix.md) and [CiPackagesAndTiers](../CiPackagesAndTiers.md) are open.
Neither changes `api/brep`, `api/interchange` or the editor's source.

* **This plan changes nothing in `moya/`.** moya already takes primvars from the scene interface,
  from RIB and from Hydra. Step 17 adds a test case in moya's suite and a committed render.
* **The new suites' cases run in the jobs that run their suites now.** A case that needs OpenUSD
  goes in `v3dtest_interchange_usd`, which runs with the other OpenUSD suites.
* **This plan takes ADR-0294 to ADR-0296, and ADR-0320.**
* **This plan takes geometry version 2** of the scene document, and a schema version only if
  step 6 needs a table.
* **Each commit names its paths.** The roadmap's documents are often staged while in progress, so
  a commit of this plan's work is made with `git commit -- <paths>` and takes nothing else.

---

### Step 1 — The record: mesh attributes

**Done.** The record answers five questions.

* **Fixed fields or named layers.** A mesh can hold a fixed set: one UV set, one normal and one
  colour on each corner, and a sharpness on each edge and vertex. Or it can hold named layers of
  any type on any part, as Blender's attributes and Houdini's point, vertex and primitive
  attributes do, with OpenMesh's and pmp's properties as the library form. Maya holds named UV
  and colour sets beside fixed normals. The record weighs what M4's UV sets and seams, M6's
  deformers and M7's skin weights will need of the same storage.
* **Which part holds each.** A UV and a colour can live on a corner, so a seam splits them, or on
  a vertex with the corner only where they differ. USD's primvars name five interpolations for
  the same choice. The record says where each attribute lives, and how a writer finds which
  corners agree.
* **How normals are kept.** A normal can be stored on every corner, as glTF and USD write it. It
  can be derived from hard edges and a smoothing angle, as Blender has since 4.1 and Maya does,
  with custom normals stored only where set. The record says which, what becomes of the normal
  each face stores now, and what a move of a point does to a stored normal.
* **The conventions.** Which way v runs in a UV, since glTF puts the origin at the top left and
  USD and Blender at the bottom left. Whether a colour is linear. What range a crease takes, since
  OpenSubdiv's and USD's sharpness runs from 0 to 10 and Blender's crease from 0 to 1.
* **A mesh with no attributes.** What an old document's mesh, a primitive and an imported mesh
  without normals hold.

**Decided, on 2026-12-12**, in
[ADR-0294](../../adr/editor/0294-editor-a-mesh-holds-named-attributes-on-its-parts.md):

* **Named, typed layers on points, edges, faces and corners**, as Blender, Houdini, OpenMesh and
  pmp hold them. A corner is a half edge. The types are bool, int, float and vectors of two,
  three and four floats. Selection, seams and a face's material can be layers in turn.
* **Edges are numbered**, so a layer on an edge has one value whether the edge has one half edge
  or two, as geometry-central and CGAL number theirs.
* **A layer lives on the part it is made on.** UVs are always on corners, as Blender's are. A
  colour is on a point or a corner, as its source has it. Creases are on edges and points.
  Values are not shared by index: a writer finds which corners agree by comparing values, as
  Blender's glTF exporter does.
* **Normals are derived.** A `sharp` flag on edges and a `flat` flag on faces are what is
  stored, as Blender has since 4.1. A custom normal is an optional corner layer, held relative to
  its corner's fan, as Blender's tangent-space normals are, so it follows a move and a deformer.
  The normal each face stores stays its geometric normal, recomputed from its points, and is no
  longer what the mesh is shaded with.
* **The conventions.** A UV's origin is the bottom left, as in USD, Blender and Maya; glTF's
  reader and writer flip v. A colour is linear float. A crease is a sharpness from 0 to 10, as
  OpenSubdiv, USD, Maya and Houdini hold it, clamped, with 10 infinitely sharp.
* **No attributes means flat.** An old document's mesh, and an imported mesh without normals,
  read with every face flat. That is glTF's rule for a mesh without normals and USD's for a
  faceted polygon mesh, and it is how the views draw a mesh now. A primitive is made with a UV
  layer and flat faces.

### Step 2 — The record: glTF

**Done.** The record fixes what the suite writes as glTF, and what it drops.

* **Axes, units and names.** glTF is y up in metres. The record says how the editor's unit of
  length becomes metres, and how names that collide or are empty are written.
* **Meshes.** glTF holds triangles, with every attribute on a vertex, so corners that differ split
  a vertex. The record says how faces are triangulated and wound, which UV sets and colours are
  written, and that creases are dropped with a note. It says whether a shared geometry is one
  glTF mesh that several nodes name, as import reads it.
* **Keys.** glTF animates translation, rotation as a quaternion, and scale. Its cubic spline is
  Hermite, with tangents scaled by the interval. The record says whether a Bezier curve is
  written as a cubic spline or sampled at the frame rate, and how three Euler curves in an item's
  order become one quaternion channel. It says what becomes of keys on `lens.*` and `emission.*`:
  `KHR_animation_pointer`, or dropped with a note.
* **Cameras and lights.** A camera's field of view and aspect, turned half a turn as import turns
  it. A light through `KHR_lights_punctual`, whose intensity is in candela and lux where the
  editor's is in watts per steradian. The record says how one becomes the other.
* **The library and the forms.** cgltf's writer, which the tree has, or another. Whether `.gltf`
  and `.glb` are both written, chosen by the file's extension.

**Decided, on 2026-12-12**, in
[ADR-0295](../../adr/scene/0295-interchange-the-gltf-writer-is-the-reader-reversed.md). The writer
reverses the reader, so a file it writes reads back as the scene it was given:

* **Axes, units and names.** No axes change, since both are y up. Every length is scaled into
  metres, the reverse of import's `rescale()`. A name is written as it is, and an empty one is
  left out; glTF does not require names to be unique.
* **Meshes.** Triangulated by `brep::triangulate()` and wound counter-clockwise. Each distinct
  set of a position and its corner's values is one glTF vertex. Normals are always written.
  Every UV layer is a `TEXCOORD_n`, with v flipped, and every colour layer a `COLOR_n`. Other
  numeric layers are written as `_NAME` attributes. Creases are dropped with a note. A shared
  geometry is one glTF mesh that each of its nodes names.
* **Keys.** A translation or a scale is written as it is keyed when glTF holds it exactly. That
  needs its x, y and z keyed at the same frames by the same interpolation. Step is written as
  `STEP` and linear as `LINEAR`. Bezier is written as `CUBICSPLINE` when every handle is at a
  third of its interval, with tangents in units a second. Otherwise it is sampled at every frame
  as `LINEAR`. A rotation is always sampled at every frame as a quaternion, since Euler curves do
  not interpolate as one.
  Keys on `lens.*` and `emission.*` are written through `KHR_animation_pointer`.
* **Cameras and lights.** A camera's `yfov` is its vertical field of view and its
  `aspectRatio` the render's, turned half a turn as import turns it. A point or spot light's
  candela are its watts per steradian times 683, and a distant light's lux its watts per square
  metre times 683.
* **The library and the forms.** cgltf writes the file, unless `KHR_animation_pointer` needs
  more of a library than it has, which step 13 finds out. `.glb` and `.gltf` are chosen by the
  file's extension, and a `.gltf` has its buffer in a `.bin` beside it.

### Step 3 — The record: USD

**Done.** The record fixes what the suite writes as USD.

* **Stage metadata.** `upAxis`, y as the editor is or z as Blender writes, and `metersPerUnit`.
  `timeCodesPerSecond` and the start and end codes from the timeline.
* **Prims.** How an item's name becomes a valid prim name, and the hierarchy prim paths. Whether
  a shared geometry is written once, as an instanceable reference or a prototype, or under each
  item. Whether a curve item is written as `BasisCurves`.
* **Meshes.** Normals as `normals` or as `primvars:normals`. The UV primvar's name, `st` as
  Blender and UsdPreviewSurface name it, and the names of further sets. Colours as `displayColor`
  or a named primvar. The subdivision scheme of a polygon mesh that holds creases, since USD reads
  creases only on a subdivided mesh: `none`, or `catmullClark` as M4 would write it.
* **Transforms and keys.** An item's order as `xformOp:rotateXYZ` and its kin. Keys as time
  samples at every frame, at keys only, or as OpenUSD's splines where the tree's OpenUSD has them.
  `lens.*` and `emission.*` keys on the camera's and the light's attributes.
* **Cameras and lights.** A camera's field of view as a focal length over an aperture, in the
  tenths of a scene unit USD uses. A light as `SphereLight`, `DistantLight`, or a sphere with
  `ShapingAPI` for a spot, with intensity and exposure from the editor's watts per steradian.
* **The forms.** `.usda`, `.usdc` and `.usdz`, chosen by the file's extension.

**Decided, on 2026-12-12**, in
[ADR-0296](../../adr/scene/0296-interchange-the-usd-writer-is-the-reader-reversed.md). The writer
reverses the reader, so a stage it writes reads back as the scene it was given:

* **Stage metadata.** `upAxis` is y, as Maya and Houdini write it, and `metersPerUnit` is the
  project's unit of length, with lengths written unscaled. `timeCodesPerSecond` and
  `framesPerSecond` are the timeline's rate, a time code is a frame, and the start and end codes
  are the timeline's.
* **Prims.** A name is kept where `SdfPath::IsValidIdentifier` takes it, UTF-8 included. A
  character it refuses becomes `_`, a leading digit gains a `_`, and siblings whose names
  collide gain `_1`, `_2` and so on. One root `Xform` is the `defaultPrim`. A shared
  geometry is written once as a prototype, and each item that names it is an instanceable
  reference to it. A curve item is `BasisCurves`.
* **Meshes.** Normals are the `normals` attribute, at vertex interpolation where every corner of
  a vertex agrees and face-varying otherwise. The first UV layer is `st` and the others keep
  their names, each a face-varying, indexed `texCoord2f` primvar. The first colour layer is
  `displayColor` and the others are primvars of their names. A polygon mesh is written with
  `subdivisionScheme` `none` and keeps its creases, as Blender writes them. Each face is reversed
  to USD's right-handed order, its corners' values with it.
* **Transforms and keys.** `translate`, the rotate operation of the item's own order, then
  `scale`. Keys are time samples at every frame of the timeline. Splines are left until they
  leave development and Blender reads them. `lens.*` and `emission.*` keys are samples on the
  camera's and the light's attributes.
* **Cameras and lights.** A camera's focal length and apertures are in tenths of a scene unit,
  and it is turned half a turn. A point light is a `SphereLight` of radius 0 with
  `treatAsPoint`, its intensity four times its watts per steradian, the reverse of the reader;
  a spot adds `ShapingAPI`. A distant light is a `DistantLight` whose intensity is its watts per
  square metre.
* **The forms.** `.usda` and `.usdc` are written as named. `.usdz` is packaged by
  `UsdUtilsCreateNewUsdzPackage`.

### Step 4 — Attributes on the mesh

**Done.** `api/brep` holds the attributes as record 0294 decides.

* **Edges.** Each half edge names its edge, and every operation keeps the numbering, so a layer
  on an edge has one value for its one or two half edges.
* **Storage.** `BRep` holds them beside its vectors. `Snapshot` and `restore()` copy them, so
  every topology command's undo restores them with no change of its own. `validate()` checks that
  every attribute has a value for each part it lives on.
* **Building.** `Polygons` carries values on corners. `build()` still welds points into one
  vertex, and keeps each corner's values, so a split for a normal or a UV becomes a corner value.
* **Primitives.** The cube, plane, cylinder and cone are made with UVs, laid out as Blender's
  primitives lay theirs, and with the normals the record gives them.
* **Triangulation.** `triangulate()` gives the stored normals, UVs and colours, so the views and
  the translator read what the mesh holds.

Cases: a build of split corners keeps their values; a snapshot restores attributes; validation
fails a mesh with a missing value; each primitive's UVs cover the unit square without overlap.

What landed, and what it leaves to later steps:

* **Two typed roles.** A layer's type is `Bool`, `Int`, `Float`, `Float2`, `Float3` or
  `Float4`, or `Uv` or `Color`. Those two hold two and four floats and say what they mean,
  as USD's `texCoord2f` and `color4f` roles and Blender's colour attributes do. Without them a
  writer could not tell a colour from a joint weight, which is also four floats on a point. The
  layers keep the order they were added in, so "the first UV layer" of records 0295 and 0296 is
  defined.
* **`brep::Attributes`** in `api/brep/Attributes.h` holds the layers. `HalfEdge::fullEdge()`
  names a numbered edge, `BRep::numberEdges()` numbers a mesh from its pairs, and
  `validateStrict()` checks the numbering.
* **Every operation keeps the numbering and the sizes**, and a new part's values are the type's
  zero. Step 5 gives them values from their neighbours.
* **`triangulate()` takes `Normals::Stored`**, the normals the `flat` and `sharp` layers
  derive, and gives every mode the first UV and colour layer's values. The shaded view still asks
  for `Face` or `Vertex`; step 8 moves it to `Stored`.
* **Custom normals are left to step 10**, the first step that stores a normal: a file's. The
  corner layer and its fan space come with it.
* **The scene document keeps no attribute yet.** `MeshCodec` numbers a read mesh's edges from
  its pairs, and a saved primitive reads back without its UVs until step 6.

### Step 5 — Operations keep them

**Done.** Every operation gives new corners, edges and vertices values from their neighbours.

* **Split edge** interpolates a new vertex's corners along the edge, on each side.
* **Split face** gives the new edge's corners the values of the corners it starts and ends at.
* **Extrude** gives the cap the faces' own values. Its side faces take the values of the edge
  each grows from, stretched along the extrusion, as Blender's extrude does.
* **Inset** interpolates the inner corners towards the face's centre.
* **Merge** keeps the values of the merged corners, and averages a vertex attribute.
* **A component move** keeps UVs and colours, and updates normals as the record says.

Each rule is written in [editor/Scene.md](../../editor/Scene.md#modelling-operations). Cases in
`v3dtest_brep` for each operation, and in the editor's `ModellingTest` that undo and redo restore
the attributes.

What landed:

* **`Attributes::blend()`** makes parts' values from weighted sums of others on the same domain,
  all from the values as they were, and a `Bool` or `Int` takes the heaviest part's. Every
  operation's rule is a copy or a blend.
* **Edges.** Split edge's two parts keep the edge's values, and an extrude's or inset's edge along
  the faces takes the outline's. Split face's new edge and the ring's edges up the extrusion are
  zero, so neither sharp nor creased.
* **Merge** averages the merged points' values. A `Bool` or `Int` keeps the lowest's, as before.
* **Cases.** The brep suite paints a cube's UVs and colours as linear functions of position and
  face, which any right blend keeps, and checks split, split face, extrude, a region's extrude and
  inset against them. `ModellingTest`'s snapshot comparison now compares the numbered edges and
  the attributes, so every undo and redo case checks them, and an extruded face's move keeps
  every attribute.

### Step 6 — The scene document

**Done.** A geometry record saves its attributes as further blobs in `geometry_buffers`, each with
a role of its own, at geometry version 2. `MeshCodec::decode()` takes the three blobs it requires
and any attribute blob. A geometry of version 1 reads with the attributes record 0294 gives a mesh
that stored none. The schema stays at 6 unless the record's layers need a table of their own.

Cases: a mesh with every attribute saves and reads back equal; a project saved before this step
opens and saves at geometry version 2; a shared geometry saves its attributes once.

What landed:

* **One blob for each attribute**, with the role `attribute 0`, `attribute 1` and on in the
  mesh's order, so the order the writers number layers in survives a save. Each blob starts with
  its domain, its type and its name, then holds its values. [editor/Files.md](../../editor/Files.md)
  gives the bytes.
* **Edge numbers are not stored.** A read numbers the edges from their pairs, as it did, and the
  writer puts an edge attribute's values in that order. A mesh read back may number its edges
  otherwise than the one saved, with each value on the same edge.
* **An older geometry is rewritten.** A geometry at version 1 reads with no attributes, keeps its
  id, and the next save writes it at version 2 though nothing changed, as an item at an earlier
  kind version is. The schema stays at 6.
* **Cases.** The store's suite saves an extruded cube holding an attribute of every type on every
  domain and compares each value through the half edges. It checks the bytes of a primitive's
  UV blob, and that a shared geometry writes one. A version 1 geometry reads flat and is
  rewritten under its id. Ten kinds of damaged attribute blob are refused. Every mesh
  the store's round trips compare now compares its attributes.

### Step 7 — Commands that set attributes

**Done.** The editor sets what step 4 stores, each command with undo and a script name.

* **Normals.** Smooth or flat shading of the selected faces, or hard and soft edges, as the record
  keeps normals.
* **Creases.** A sharpness on the selected edges and vertices.
* **Colours.** A colour on the selected vertices or faces.

Each appears in the Mesh menu and the command search, and in the manual's
[Modelling.md](../../manual/editor/Modelling.md). Cases: each command from a script and from the
table gives the same mesh and the same history, and undo restores the mesh.

What landed:

* **The menu is Modify**, where the modelling operations are, and the command search finds what
  it lists. Shade Smooth, Shade Flat, Mark Sharp, Clear Sharp and Clear Crease are on it, each a
  `transform::poly::` command of its name.
* **A value comes from the properties editor.** On 2026-12-18 the owner chose it over a paint
  setting and fixed menu values. The Mesh tab shows the crease of the selected edges and vertices
  and the colour of the selected vertices and faces. Each is the mean of the parts, as Blender's
  sidebar shows a mean crease, and a drag sets every part to it. A script gives the value:
  `transform::poly::crease` takes `sharpness` and `transform::poly::color` takes `color`, and
  neither is on a menu.
* **One command, two kinds of part.** A crease works on edges or vertices and a colour on
  vertices or faces. `app::masked()` takes several masks: the first part a script names chooses
  the kind, and with none named the mask in force does.
* **`api/brep/Assign.h`** sets `sharp`, `flat`, the creases and `color`, and reads a mean crease
  and colour. An attribute is made only when a value differs from what the mesh means without
  it. A colour on points moves onto the corners when a face is painted.
* **The building family moved to `api/brep/build/`**, in `v3d::brep::build`, so `api/brep`
  stays within the limit of headers a directory holds. `brep::build()` is `build::mesh()`, and
  `BuildOptions` is `build::Options`. The owner chose the split over listing `api/brep` as one
  family.
* **`command::Attribute`** holds each mesh's attributes before and after. Undo keeps the
  component selection, since no part is renumbered, which a `Topology` command's undo clears.
  Parts that hold the value already record nothing.
* **Cases.** The brep suite covers each assignment and reader; the editor's
  `attribute_command_test` covers each command, its undo and redo, a shared mesh and a refusal
  that puts back the meshes before it. The command table's case runs each kind from a script and
  a key, and the properties editor's drags a crease and a colour.

### Step 8 — The views draw them

**Done.** The shaded view draws the normals and the colours a mesh stores, through
`brep::triangulate()`. Creased edges are drawn in a colour of their own in edge selection.

Cases: the shaded pass's triangles carry the stored normals and colours. A picture of a
flat-shaded and a smooth-shaded cylinder is checked by running the editor and reading the log.

What landed:

* **Smooth shading draws what the mesh stores**, through `Normals::Stored`, and Flat lights every
  face by its own normal whatever the mesh stores. On 2026-12-19 the owner chose this, as Maya's
  Smooth Shade All and Flat Shade All work, over one Solid shading and over a third shading.
  Smooth is now the default, so a view shows a mesh's shading. The names a viewport's state
  keeps are unchanged, and a rendered view shades smooth until its first picture.
* **Colours** are a vertex attribute of the pass: a mesh's first `Color` layer without its alpha,
  or `ShadedPass::surface` for a mesh with none. The push constant holds only the placement.
* **Under the Edge mask** a creased edge is drawn magenta and a sharp one cyan, as Blender marks
  them, and a creased sharp edge as creased. The owner chose to mark sharp edges beside creases.
  A selected edge stays amber. `ViewPort::Visible::marked` carries the mask to the wireframe.
* **Cases.** The device suite draws a cube whose face toward the view and one beside it are
  smooth. The face leans darker under Smooth. It is its own colour under Flat, and once the
  shared edge is sharp. A painted face draws in its colour under both shadings. The wireframe
  suite counts the colours of a cube's sharp, creased, creased sharp and selected edges with
  and without the marks.

### Step 9 — The readers read them

**Done.** `interchange::Mesh` gains normals, UV sets, colours and creases on the parts record
0294 names.

* **glTF** reads `NORMAL`, every `TEXCOORD_n` and `COLOR_0`, turning v as the record says.
* **USD** reads `normals` and `primvars:normals`, `texCoord2f` primvars, `displayColor` and colour
  primvars, `creaseIndices`, `creaseLengths`, `creaseSharpnesses`, `cornerIndices` and
  `cornerSharpnesses`, at each interpolation.
* **Both note what they still drop**, among them glTF's materials, tangents and further colour
  sets, and USD's subdivision scheme and holes, which M4 reads.

Fixtures are written by Blender 5.3's exporters, by the generator in
`api/interchange/tests/data`: a mesh with two UV sets, hard and soft edges, a colour and creases.
Cases read each fixture and compare every attribute; each note is checked.

What landed:

* **`interchange::Attribute<T>`** holds a file's values under its name, on a `Domain`: the
  whole mesh, the faces, the points or the corners. These are USD's constant, uniform, vertex
  and face-varying, so the neutral scene keeps what the file said, and step 10 moves it onto
  the parts record 0294 names. `Mesh` holds optional `normals`, and lists of `uvs` and
  `colors`. `creases` holds each creased edge as its two points, and `pointCreases` each
  creased point, each with a sharpness from 0 to 10.
* **glTF reads every `COLOR_n`**, not only `COLOR_0`. Record 0295's writer writes every colour
  layer as one, and the reader is its reverse. A set is named as the file names it, such as
  `TEXCOORD_1`. An attribute some of a mesh's primitives have and others do not is left out
  with a note, as are materials, tangents and `_` attributes.
* **USD puts `st` and `displayColor` first**, then the other sets by name, since a stage gives
  its primvars by name. That is the order record 0296's writer numbers them in. A left handed
  mesh's corner values turn round with its faces.
* **A subdivision scheme is noted**, including the `catmullClark` a mesh gets when it names
  none, as USD has it. Their meshes were meant as polygons, so the hand-written
  `keyed_root.usda` and `osl_material.usda` now name `none`.
* **Custom normals stay with step 10.** A file's normal is converted into the fan space where it
  meets `brep`, which is the import.
* **Fixtures.** `make_attributes_fixture.py` has Blender 5.3 write `attributes.glb` and
  `attributes.usda`: a cube, smooth but for a sharp-edged top, with two UV sets, a colour on
  its corners, creased bottom edges and a creased corner. Blender writes a crease c as a
  sharpness of 10 c squared. `uneven.gltf` and `primvars.usda` are written by hand, for the
  interpolations, the winding and the notes no exporter writes.
* **Cases.** `GltfAttributeTest` and `UsdAttributeTest` check every attribute of the Blender
  fixtures against the cube. The flat top keeps its normals, and each face's colour matches its
  normal. The second UV set is the first halved, which holds only with v turned. They read each
  interpolation, an indexed primvar, a left handed face and each note.

### Step 10 — Import keeps them

**Done.** `scene::Importer::mesh()` passes the attributes through `brep::build::mesh()`, and shared
meshes stay shared. A file's normals become what record 0294 stores: sharp edges and flat faces
where they split, and the custom normal corner layer, held in each corner's fan space, where the
derived normal differs. The step adds that layer to `api/brep`, and the owner chooses how far a
normal may differ before it is kept. Cases in `ImportTest`: each fixture of step 9 imports with
its attributes on the right corners after welding and winding.

What landed:

* **Three choices by the owner, on 2026-12-19.** Two normals are the same within a cosine of
  1 - 10⁻⁴, about 0.8 degrees, as Blender compares them when it sets custom normals. A custom
  normal is held as Blender's fan space holds it. It is a `Float2`: the tilt from the derived
  normal over the fan's mean edge angle, and the turn from the fan's first edge over its span.
  (0, 0) is the derived normal. That was chosen over a tangent-plane offset, which does not
  follow a fan a deformer stretches. A derived smooth normal now weights each face by its angle
  at the vertex, as Blender and Houdini do, in place of a plain sum. A file's normals on an
  uneven mesh then need no custom normal. The primitives' faces meet at right angles or in even
  fans, so they light as before.
* **`brep::setNormals()`** in `Assign.h` lights each corner by a normal given for it. A face is
  flat where every corner has its own normal. An edge between smooth faces is sharp where the
  normals part at either end. A corner the flags still do not light keeps a custom normal.
  `brep::cornerNormals()` in `Triangulation.h` gives each corner's normal, custom ones
  included, and `Normals::Stored` draws from it. The fans and their spaces are in
  `api/brep/internal/Fans.h`.
* **`build::Polygons::normals`** takes a normal for each corner, and `build::mesh()` hands them
  to `setNormals()`. Two triangles are joined into a quad only where their corners agree at
  both ends of the shared edge, in every value and normal, since the quad keeps one corner at
  each point. `build::Built::vertices` gives the vertex each input point became.
* **The importer** spreads each normal, UV set and colour onto every corner it covers. The first
  UV set is `uv` and the first colour `color`, and the others keep the file's names. A colour
  the file holds on points or on the whole mesh goes back onto the points where every corner
  agrees. Creases go on the edges and vertices the file's points became. An attribute of the
  wrong count, a name another has, and a crease at points no edge joins are noted.
* **Cases.** `NormalsTest` in the brep suite checks the angle weighting and flags found from
  the normals they derive. It finds a sharp edge on a cylinder, keeps scattered normals as
  custom ones that turn with the mesh, and checks a missing normal and the refusals.
  `BuilderTest` checks the normals, the joins they and a UV seam stop, and `Built::vertices`.
  `ImportAttributesTest` in the editor's suite imports `attributes.glb`, `attributes.usda`,
  `primvars.usda` and `uneven.gltf`. It checks every corner's normal, UVs and colours against
  the file's corner it came from. It also checks the creases, the custom normal of the left
  handed square and the notes.

### Step 11 — moya receives them

**Done.** `render::Triangles::of()` gives normals, UVs and colours beside the points.
`SceneTranslator::meshOf()` declares them as `N`, `st` and `Cs` at the interpolation where their
values agree: vertex where every corner of a vertex agrees, face-varying otherwise. The RIB
export writes the same parameters on `PointsPolygons`. Creases are not sent: moya reads them only
on a subdivision surface, which M4 brings.

Cases: the translator's description and the RIB file of a smooth cylinder carry its normals;
a mesh with no stored attribute other than its faces' normals gives the description and RIB file
it gave before. A smooth cylinder renders smooth in the render view.

What landed:

* **`render::Triangles::Varying<T>`** holds a value for each point, or for each corner of
  each triangle in the order of the indices. `Triangles` holds optional `normals`, `uvs` and
  `colors` of it. Each attribute chooses its own interpolation, so a cube's UVs are face-varying
  at its seams while a colour on its points stays vertex.
* **A wholly flat mesh sends no `N`.** Its faces are all flat and none holds a custom normal, so
  moya lights each triangle by its own normal, as it did. Every primitive is made so, and its
  description and RIB file change only by its `st`.
* **`Cs` is the first colour without its alpha**, on corners or points, as the shaded view takes
  it. RI's `matte` already shades with a geometry's `Cs`.
* **The translator declares what moya's RIB client declares** of the export's parameters: the
  same name, type, width and interpolation, with the values as the fallback. A primvar is
  declared again only when it changes. A scene takes no primvar back, so a mesh that loses one,
  as a smooth mesh made flat loses `N`, is removed and made again.
* **Cases.** `RIBExportVisitorTest` checks that a mesh of no attribute writes `P` alone and a
  primitive `st` alone. A smooth cylinder writes a vertex `N`, and one with a flat face a
  face-varying `N`. A colour on points or on faces writes `Cs` of each kind, every corner
  holding its face's.
  `SceneTranslatorTest` describes a smooth, painted cylinder and a painted cube as the export
  does, and declares `N` again or makes the mesh again as its faces change. `DelegateTest`
  renders a smooth cylinder byte for byte as moya.exe renders its export, with no step between
  neighbouring pixels across it where a flat one steps from face to face.

### Step 12 — The editor's scene as a neutral scene

**Done.** A writer reads `interchange::Scene`, so the editor fills one, as import reads one.

* **The neutral scene gains** what records 0295 and 0296 need of it: a node's rotation order, a
  camera's lens in the form both writers take, and channels on lens and emission paths.
* **`scene::Exporter`**, beside the importer, fills it: the hierarchy and placements, each shared
  geometry once with its attributes, cameras turned half a turn, lights, and each item's curves
  converted as the records say.

Cases: a scene exported to the neutral scene and imported back gives equal items, placements,
attributes and keys within the records' tolerances.

What landed:

* **The neutral scene.** `Node::order` holds one of the six rotation orders, and `Scene::timeline`
  the rate and the start and end times. `Channel::Path` adds `Yfov`, `Magnification` and
  `Clipping` on a node's camera and `Colour`, `Intensity` and `Cone` on its light. Each is in
  the terms `Camera` and `Light` already hold, so glTF's `KHR_animation_pointer` targets and
  USD's attributes both follow from them. `Camera` needed nothing: `yfov`, `aspect` and
  `magnification` give glTF's lens and USD's apertures alike. `rescale()` scales the
  magnification and clipping channels. The importer gives an item its node's order and puts
  these channels on the camera or light item, so the round trip closes.
* **Exactness is decided once, in the exporter.** A channel keeps its curves' keys when every
  curve of more than one key is keyed on the same frames and the part is a sum of its curves.
  Step keys are a step channel, linear keys a linear one, and any mix of linear and Bezier a
  cubic spline, a linear key's tangents along its line. That is exact, and wider than record
  0295's "x, y and z keyed at the same frames by the same interpolation": a curve of one key or
  none is a constant any channel holds. Otherwise the part is sampled on every frame from its
  first key to its last. A rotation is always sampled, and so is the angle of a picture taller
  than it is wide, which is no sum of the editor's angle. A Bezier key's handles are always at
  the thirds, since `animation::Curve` is Hermite on its slopes. The USD writer samples these
  channels on every frame of the timeline, which is exact since each plays as its curves do.
* **`scene::exportScene()`** in `src/scene/Export.h`, with `scene::Exporter`, turns cameras and
  lights half a turn and their children back, as the importer does. It gives every mesh its
  corner normals from `brep::cornerNormals()`, and its UV and colour layers on the part that
  holds them. A layer other than those, the creases and the layers the normals already say is
  noted and left out: the neutral mesh has no field for it. Step 13 adds one for glTF's `_NAME`
  attributes. `item::acrossShorter()` and `item::vertical()` turn a lens's angle each way, for
  the importer and the exporter alike.
* **Cases.** `ExportTest` checks the nodes, the shared mesh, and the winding and attributes of a
  cube. It plays each kind of channel, kept or sampled, against the scene at every quarter
  frame. It checks the lens angle of a wide and a tall picture, and the units. Its round trip
  exports a scene in centimetres at 30 frames a second. A camera sits between a rotated parent
  and a child, with keys on each and on its angle, near distance and extent. A spot light is
  keyed on its colour, intensity, cone and soft edge. A smooth, painted, creased cylinder is
  shared by two items. It imports the
  result and checks every item's world matrix, lens and emission at every half frame. Exported
  again, the mesh gives every corner the same position, normal, UV and colour, and the same
  creases. A build numbers the points in the order the faces name them, so the indices differ.

### Step 13 — The glTF writer

**Done.** `interchange::writeGltf(scene, path)` writes `.gltf` or `.glb` as record 0295 decides,
and returns the notes of what it dropped. `interchange::Mesh` gains the numeric layers other than
UVs, colours and creases, which the writer writes as `_NAME` attributes and the exporter now
notes and leaves out. The glTF reader reads the `KHR_animation_pointer` channels the writer writes
into the lens and emission paths of step 12.

Cases: every fixture and the round-trip scene of step 12 written and read back equal; creases
and lens keys noted. Every file a case writes passes the Khronos glTF validator, run through its
npm package by a TypeScript test.

What landed:

* **The writer builds the document in Boost.JSON**, with its own buffer and `.glb` container,
  and cgltf only reads. cgltf 1.15 writes no extension on a node or a channel and has no
  `pointer` path, so it could write neither `KHR_animation_pointer` nor `KHR_node_visibility`.
  The owner chose this on 2026-12-20, over cgltf with its output patched and over tinygltf. The
  writer is `internal::Writer`, and `writeGltf()` is in `Gltf.h` beside `readGltf()`.
* **Faces are cut by `brep::triangulatePolygon()`**, the ear clipping `triangulateFace()` uses,
  taken out to work on points alone, since the writer has no `BRep`. `v3dlib_interchange` links
  `v3dlib_brep`.
* **`Mesh::others`** holds every attribute but normals, UVs and colours, each an `AnyAttribute`:
  flags, whole numbers, or one to four floats. glTF writes each as an underscore attribute of
  floats, as Blender 5.3's exporter does for every type, with a note for a flag or a whole number.
  The reader reads one back without its underscore. The exporter carries every layer on points,
  faces and corners, and notes one on edges. The importer makes a layer of its type, on the
  points where the file had it there.
* **Lens and emission keys** are a pointer for each glTF property, so `Magnification`,
  `Clipping` and `Cone` are two each. The reader joins them again, and a number no pointer keys
  keeps its value at rest, as `zfar` does for a perspective camera with no far plane. A
  perspective camera's extent has no glTF property, so its keys are noted and left out.
* **The validator is a test that imports a package**, which ADR-0158 forbade.
  [ADR-0311](../../adr/project/0311-tooling-a-test-may-import-a-development-dependency.md), chosen
  by the owner on 2026-12-20, amends it: a test may import a development dependency, and gates
  and generators still may not. `scripts/npm.ts` allows it under a `tests` directory but its
  `data`. `api/interchange/tests/validate.ts` runs `gltf-validator` 2.0.0-dev.3.10 as the ctest
  tests `interchange_gltf_valid` and `vertical3d_gltf_valid`, after their suites, and ctest.yml
  runs `npm ci`. A file passes with no error and no warning. The validator's notes are
  printed: it leaves `KHR_node_visibility` unchecked and checks `KHR_animation_pointer` only in
  part.
* **Cases.** `GltfWriteTest` writes each glTF fixture as a `.glb` and a `.gltf` and reads back
  every node, corner, camera, light and channel. A hand-made scene holds a square, a concave L
  and a triangle, every attribute type on every domain, a camera and a light of each kind and
  every channel path. It reads back with each triangle carrying its polygon's corners and
  covering its area, and with each note. `ExportTest` writes the round-trip scene of step 12
  as glTF and imports it, every item where it was at every half frame, and the mesh shared and
  covering the same area with the same corners. `TriangulationTest` cuts an L given by its
  points.

### Step 14 — The USD writer

**Done.** `usd::write(scene, path)` in `v3dlib_interchange_usd` writes a stage as record 0296
decides, and returns its notes. The neutral scene is in metres, so the writer scales it into the
unit it names as `metersPerUnit`. The USD reader reads what the writer adds. A node's rotation
order comes from its rotate operation, and the timeline from `timeCodesPerSecond` and the
start and end codes. Samples of a camera's and a light's attributes become the lens and
emission channels.

Cases: every fixture and the round-trip scene written and read back equal. Each stage a case
writes is checked by OpenUSD's C++ validators, which the tree's OpenUSD 26.08 builds:
`usdValidation` with the geometry, light and utility validators.

What landed:

* **The root is marked and skipped.** Every node is beneath one root `Xform` marked
  `Blender:generated` in its `customData`, as Blender marks its own. The reader leaves out a
  root so marked, as Blender's importer does, so a Blender stage also loses its root node. The
  owner chose this on 2026-12-20, over a root kept as a node and over no root.
* **A prim holds its node's data where it can, and a marked child otherwise.** A gprim may not
  sit beneath a gprim, by the geometry validator, and USD instancing shares only an instanceable
  prim's descendants. A mesh or curves with children, a shared mesh, and a second kind of data
  on one node go in a child marked `vertical3d:holdsParent`. A shared mesh is a `Mesh` in an
  `Xform` beneath the abstract `Prototypes`, and each holder's marked child is an instanceable
  reference to it, which the reader gives back as one shared mesh. The reader merges a child
  into an `Xform` parent that carries nothing when the child is marked or is the only child, as
  Blender's importer merges an object's data. The owner chose this on 2026-12-20, over merging
  marked children only. A Blender stage reads with each object one node, so `scene.usda` gives
  four nodes, and the editor imports four items from it.
* **No face is reversed.** The neutral scene's faces run counter-clockwise, which is USD's
  `rightHanded`. The editor's clockwise winding is turned by step 12's exporter.
* **Keys are sampled on every frame** with `interchange::sample()`, declared beside `Channel`,
  which gives a channel's value at a time by its interpolation. Rotations are written as
  angles of the node's order, each kept close to the frame before, by `internal::Rotation`.
* **Lengths are scaled into metres when read**, by `rescale()`, in place of a scale at the top
  of the hierarchy. A node then reads back with its own placement, and a stage in centimetres
  adds no `stage` group unless it is z up and keyed at its top.
* **The editor's angles give a rotation back** near a quarter turn about the middle axis. The
  middle angle is an `atan2`, and the last is what is left once the first two are taken away.
  The old `asin` and a lock taken below a sine of 0.99999 moved an item by up to a centimetre
  through the USD round trip.
* **Cases.** `UsdWriteTest` writes each USD fixture and `scene.glb` as `.usda`, `.usdc` and
  `.usdz` and reads back every node, corner, camera, light, curve and channel on every frame. A
  hand-made scene holds groups, a shared mesh, a mesh with children, every camera, light and
  curve form, a hidden node and a guide, and keys on every path. Further cases check the
  instances, the primvar names, sanitized names, centimetres, the notes, the refusals and the
  root's mark. Every stage passes the geometry, light and utility validators, whose libraries
  the suite links so their plugins load. `ExportTest` writes the round-trip scene of step 12
  as USD in centimetres and imports it, every item where it was on every frame, the rig in its
  order, and the mesh shared with its creases.

### Step 15 — The export commands

**Done.** File > Export > glTF, USD and RIB ask for the file, and `project::export_scene` takes a
`file`, relative to the project, and is a command a script can run. A headless run exports. Notes
are logged and counted in the outcome, as import's are. A RIB export with no view to take a camera
from, and no camera in the scene, is refused as a batch is.

Cases in `DocumentTest` and `HeadlessTest`: each export from a script writes its file, and the
RIB export with no view and no camera is refused. The command table's test of commands with no
views covers it.

What landed:

* **One script command, not three.** `project::export::gltf` would be declared as
  `project.export.gltf()`, and `export` is a reserved word that no namespace may take, so
  `editor.d.ts` could not declare it. `project::export_scene` takes every format and chooses by
  the file's extension, as `project::import_scene` reads either. The menu's
  `project::export::gltf`, `usd` and `rib` open the file chooser in the project's directory,
  in save mode, with the format's extensions.
* **`Document::exportScene()`** runs step 12's exporter and the writer the extension names, a
  stage in the scene's unit and glTF in metres, and logs both lists of notes as import does. It
  makes the directory, and is not a change, so the history and the dirty flag stay as they were.
* **The RIB export takes a file**, in place of `export.rib` in the project, and names the
  picture with the same stem beside it. With no active view it is seen from the one selected
  camera, else the first, through `render::shotFrom()` as a batch's frames are; with neither it
  is refused.
* **Cases.** `DocumentTest` exports an imported `scene.glb` as `.glb`, `.gltf`, `.usda` and
  `.usdc` into a directory not yet made, and imports each back as the same four items. It counts
  the curve glTF leaves out, and refuses an `.obj`. `ProjectFilesTest` runs the script command
  for each format and checks its journal line, and has the RIB export refuse with no camera and
  then be seen from one. `HeadlessTest` exports all three headless, and fails a run whose RIB
  export has no camera. `CommandSetTest`'s run of every command with no views takes the new
  command, and `BindingsTest` holds `editor.d.ts` and the menu to the commands.

### Step 16 — The robot

**Done.** `data/scripts/examples/robot.ts` builds the hovering service robot's body from the
primitives, with extrude, inset and split: a body, a head, an antenna and two arms. It sets hard
edges, creases on the body's edges, and a colour on the antenna's tip. It keys the robot rising
and falling over two seconds, turning its head, and a camera's field of view. It adds a camera and
a light, saves, and exports `robot.glb` and `robot.usda`. The examples' test runs it headless.

What landed:

* **Four commands a script lacked.** A script could not move the faces an extrude leaves in
  place, change a camera's field of view once made, name what it made, or set the timeline's
  range. The owner chose the first three on 2026-12-20, as Maya's `move -r`, `setAttr` and
  `rename` do them; the fourth runs `Document::timing()` as the timeline editor does.
  `transform::poly::move` moves parts by an offset in their item's own space as one
  `command::Vertex`, through the new `manipulator::Target::offset()`. `edit::set` sets one
  number a curve can drive, by its path, on items, as one `command::Edit`, which now holds
  several items, and auto key keys it. `edit::rename` names the item given or the one selected,
  made unique as the properties editor makes a name. `timeline::range` takes a start, an end and
  a rate, each filled from the timeline.
* **The robot.** Each part is a cube or a cylinder shaped by moving its faces in its own space.
  The body's outline is made smooth with hard, creased edges before its neck, thruster and chest
  panel are inset and pulled out, so the faces those add take both. The head's front is split
  between the middles of two edges, and a visor is set into one half. The head, the antenna and
  its coloured tip are grouped to turn, and everything to rise and fall, over frames 1 to 49.
* **Cases.** `CommandTableTest` runs each command from a script, with its refusals, its journal
  line and its undo. A rename is made unique, and a field of view is set and keyed by auto key.
  An angle is set with the others kept, a face and an edge move on a scaled item, and a range is
  filled from the timeline. `HeadlessTest` runs `robot.ts` and reads the project back: its
  items, the faces of the body and the head, the creases, sharp edges and colour, every key, and
  both exports.

### Step 17 — The record: the hand of the world

**Done.** Step 19's first renders found every export to be the mirror image of the editor's
view. The editor's cameras use the profile's default hand, whose right is up × direction, so a
view down +z shows +x on its right, as a left-handed world would. RIB's camera space is
left-handed, so the RIB export shows what the editor shows. glTF and USD are right-handed, and
Blender and moya's Hydra delegate draw them so. A cube at +x seen down +z is on the right of the
RIB render and on the left of the USD render. Nothing the editor stores depends on the hand,
since a face's normal is computed from its points and the readers and writers turn each loop.

The record weighed three answers. Unity's and Unreal's importers mirror one axis at the file
boundary, so the engine keeps its hand. Blender, Maya and Houdini are right-handed, and draw a
file as its format defines it. The third was to keep the mirror and document it.

**Decided, on 2026-12-20**, in
[ADR-0320](../../adr/editor/0320-editor-the-world-is-seen-right-handed.md): the editor sees its
world right-handed, with y up, as glTF, USD and Maya do.

### Step 18 — The editor seen right-handed

**Done.** Every camera the editor makes takes the profile's other hand, whose right is
direction × up, and the editor's views, its renders and its stock views show the world as glTF,
USD and Maya do.

What landed:

* **One place sets the hand.** `scene::item::rightHanded()` sets the hand and reads the normals
  again from the rotation. A `ViewPort` takes its profile through it, on construction and in
  `look()`. `profile_of()` sees a scene camera through it, and `render::shotCamera()` sees
  every render's camera through it, so the RIB export, the batch and the interactive render all
  hand moya the mirrored view matrix.
* **The stock views.** `data/cameras.json` places them as Maya does: Front looks from +z, Back
  from -z, Right from +x and Left from -x. Top looks from +y with -z up, and Bottom from -y with
  +z up. The perspective views start at +z. A view turned down y by its gizmo takes the same up.
* **What the hand reached.** The shaded pass counts a counter-clockwise triangle as a front
  face. The rotate manipulator read the sign of a sweep for the old hand, so a turn went against
  the cursor. It now reads the camera's hand. Picking, the other manipulators and navigation
  work from the profile's normals and matrices, and needed nothing.
* **The realtime lit pass is not the editor's.** The editor draws through its own shaded pass,
  so the lit pass and its shadows keep the hand each app gives them.
* **Cases.** `ViewPortTest` holds every stock view to Maya's placement. `DelegateTest` renders a
  cube moved along +x through the interactive render and through moya.exe's render of the RIB
  export, and finds it left of the middle in both. The tool, manipulator, picker and overlay
  cases look from +z as the new Front does. The shaded pass's fill case reads a pixel off the
  face's diagonals, since an edge that splits the face may cover the middle.
* **Pictures.** The manual's `first-scene.png` is taken again: Top shows x right and z down, and
  Left shows z to the right.

### Step 19 — The milestone's checks

**Done.** The robot is held to [the milestone's check](../../roadmap/completed/m01-MeshAttributesAndExport.md#done-when).

* **A demo loads its glTF.** Done. The diorama places `robot.glb` in the village beside the
  well, and a case in diorama's suite loads it through `api/asset`. Each normal is of unit
  length, each UV is within the texture, every triangle winds counter-clockwise seen from the
  side its normals face, and the frontmost triangle faces +z. The committed file is the editor's
  export of `robot.ts`, and the editor's robot case fails when a fresh export differs from it.
* **moya renders its USD.** Done. moya.exe renders `robot.usda` through the Hydra delegate as
  it renders the editor's RIB export of the same frame. Each block of a four by four grid is as
  bright in both, and the sun's side is the brighter in both. The case is in the editor's suite,
  where it exports the robot afresh. A committed pair in moya's suite would go stale with every
  change to either exporter, and the RIB export names its picture by an absolute path. Two things
  made the renders differ:
  * The USD export bound no material, so moya shaded it mid grey where the RIB export binds RI's
    white matte. The owner chose on 2026-12-20 that the writer binds one white matte to every
    mesh until the scene holds materials. It is a `UsdPreviewSurface` that is diffuse only,
    coloured by `displayColor`, in `root/_materials` where Blender writes its materials. The reader
    leaves out the scope that holds it.
  * The robot faced -z, the old front. It is turned half a turn, with its camera and sun, so it
    faces +z as a glTF asset does.
* **A distant light in USD is the editor's.** Done. The USD writer leaves a `DistantLight` at
  UsdLux's angle of 0.53 degrees, unnormalized, so moya spreads its intensity as a radiance over
  that cone and `robot.usda` renders black. The editor's distant light has no angle, and its
  intensity is the irradiance it gives, so the writer sets `inputs:angle` to 0, and a case in
  `v3dtest_interchange_usd` reads it.
* **A round trip through Blender keeps its attributes.** Done.
  `vertical3d/tests/fixtures/make_blender_robot.py` imports `robot.glb` and `robot.usda` into
  Blender 5.3 and exports each again, and the results are committed. A case in the editor's suite
  imports them and compares them with a fresh run of the robot. Every corner of every part keeps
  its position, normal and UV through both. The rise and fall and the head's turn keep their
  values on every key through both. The camera's angle and the body's creases keep theirs
  through USD. The robot's case fails when a fresh export differs from the committed `robot.usda`
  or from the diorama's `robot.glb`. Three things the checks found:
  * The USD writer ended the stage a frame late. A timeline's last frame is held in seconds, and
    49 / 24 as a float comes back as a little over 49 when multiplied by 24, so its code was
    rounded up to 50. A time within a thousandth of a frame of a whole frame is now that frame,
    and a case in `v3dtest_interchange_usd` holds a timeline of 1 to 49 to its codes.
  * Blender gives a camera the vertical aperture its picture's shape gives, so the generator sets
    a picture of 640 by 480, the robot shot's shape. At Blender's default of 16 by 9 the camera
    came back with a narrower vertical angle.
  * Blender writes USD with z up, so the round trip also reads a stage the reader has to turn
    upright.

### Step 20 — The documents

**Done.** The documents state the new rules in full.

* [api/Interchange.md](../../api/Interchange.md): the attributes each reader reads, what it notes,
  and the two writers.
* [editor/Files.md](../../editor/Files.md): geometry version 2's blobs, the exports and their
  commands.
* [editor/Scene.md](../../editor/Scene.md): attributes on a mesh and what each operation does to
  them.
* [editor/Scripting.md](../../editor/Scripting.md) and the manual's
  [Commands.md](../../manual/editor/Commands.md), [Modelling.md](../../manual/editor/Modelling.md) and
  [Projects.md](../../manual/editor/Projects.md): the new commands.
* `api/brep/README.md`, the changelog, the milestone's document and the roadmap's table.

What the reading found:

* **Interchange.md** said the editor imports through both libraries. It exports through them too.
  Step 19's paragraph on the writer's surface had split the reader's rule for the exporter's
  root from its last sentence.
* **Scene.md** gave `build::Polygons::corners` twice. The second said a built mesh is always
  flat, which `Polygons::normals` had made untrue.
* **Files.md** was titled for the RIB export alone, and said the RIB export draws every surface
  in its default colour, where a mesh's `Cs` now colours it. Its title in `SUMMARY.md` and the
  editor's index follow.
* **The manual's Projects.md** said a project exports as RIB alone, and did not say that a crease
  reaches USD and not glTF. Modelling.md's opening left out the attribute commands.
* **The roadmap** described the tree before the plan: the milestone's "What exists", two of the
  suite's six gaps and the modelling row of the pipeline. M2 now says what the exports bind in
  place of a material, and M4 that creases and UVs exist and creases do not reach moya.
* The changelog already recorded every step, and `Scripting.md` and the manual's
  `Commands.md` every command.

## Outcome

Closed on 2026-12-20. A mesh holds UVs, normals, colours and creases as named attributes on its
parts. Every modelling operation keeps them, undo restores them, and the scene document saves
them at geometry version 2. Commands set the shading, the creases and the colours, and the
views draw them. glTF and USD import read them, and moya receives the normals, UVs and colours.
The editor exports its scene as glTF and as USD, with meshes, cameras, lights, the hierarchy and
keys, through `project::export_scene` or the File menu. The robot example builds all of it, a
demo loads its glTF, moya renders its USD, and a round trip through Blender keeps its
attributes and keys.

* **What turned out differently.** The checks found every export to be the mirror of what the
  editor showed, so ADR-0320 turned the editor's view right-handed, as steps 17 and 18 have it.
  The USD writer gained a white matte for every mesh, and a distant light of no angle, so that
  moya renders its export as it renders the RIB export. Four commands a script lacked were added
  by step 16: `transform::poly::move`, `edit::set`, `edit::rename` and `timeline::range`.
* **What was left open.** Nothing within the plan. Creases reach moya with subdivision in
  [M4](../../roadmap/production/m04-UvsAndSubdivision.md), and materials replace the white
  matte in [M2](../../roadmap/production/m02-Materials.md).
