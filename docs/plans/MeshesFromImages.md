# Meshes From Images — A Painted Part Becomes a Mesh the Artist Shapes

Drafted 2026-12-30 against `e15535af6`. This plan takes up
[CO3](../roadmap/cutout/co03-MeshesFromImages.md) of
[Cut-Out Authoring](../roadmap/CutOutAuthoring.md), for release 0.5.0. When it closes, a region is
traced into a mesh that follows its image's outline. The artist adds, moves and removes its points
and inner edges in the views, and the weights and shapes of the points that stay are kept.

The plan follows these records:

* [ADR-0340](../adr/editor/0340-editor-a-figures-mesh-is-a-geometry-as-a-mesh-items-is.md): a
  figure's mesh is a `brep::BRep`, and the edges an artist sets are an attribute of it.
* [ADR-0335](../adr/editor/0335-editor-weights-are-an-attribute-listing-each-points-groups.md):
  weights are an attribute on points.
* [ADR-0358](../adr/editor/0358-editor-cdt-triangulates-a-figures-mesh.md): CDT makes the
  triangles.

## What the survey found

The tree was read at `e15535af6`.

* **`makeMesh()` builds a mesh from points and triangles it is given**, and only a script gives
  them. `linkMesh()` links one. Nothing traces an image.
* **`triangulatePolygon()` clips ears.** It takes no points inside and no fixed edges.
* **No operation in `api/brep` removes a point or changes which points an edge joins.**
  `mergeVertices()` is the nearest, and it moves what it keeps.
* **The views move the points of clips, boxes and paths.** `outline/Parts.h` numbers those points
  and gives a mesh's none, so a mesh's points cannot be picked. `manipulator::FigurePart` moves the
  selected ones from where the view draws them.
* **`view::figure::Images` holds the pixels the views show**, and reads a file again when it
  changes.

## Decisions

The owner approved these on 2026-12-30.

* **CDT makes the triangles**, as ADR-0358 records.
* **Triangles change only when an edit needs it.** Opening, posing or importing a mesh never cuts
  it again.
* **Tracing a mesh again carries its weights and shapes over**, from the nearest place on the old
  mesh, and a message says so.
* **Holes in an image are filled, and each separate island has an outline**, all in one mesh.
  Specks below a set size are dropped.

## What blocks what

* **Steps 2 and 3 need step 1**, and not each other. Step 4 needs step 3.
* **Step 5 needs 2 and 4.** Step 6 needs only 1.
* **Step 7 needs 5 and 6**, and step 8 needs all of them.
* **Step 5 reads `image::Part`, which step 3 of [ImagesIn](ImagesIn.md) changes.** That step lands
  first, or the two agree on what a part gives.

Lane 2 can take steps 2 to 4, and lane 1 takes the rest.

## How every step is verified

* `ctest`, the changed objects in the `verify` tree and the review gates pass, as
  [Testing.md](../contributing/Testing.md) and [Linting.md](../contributing/Linting.md) describe.
* Each new case fails without its change.
* A command has a case for its undo, and one that runs it from a script.

## The steps

### Step 1 — The records

ADR-0358, this plan, and the links to it from the roadmap, CO3's page, the plans index and the
release targets.

**State, 2026-12-30: done.** Steps 2, 3 and 6 can start.

### Step 2 — An outline from an image

`api/image` turns an image's alpha into simplified polygons, with a threshold, a detail and a
padding.

* The cases cover islands, holes, paint that touches the border, and an image with nothing painted.
* With the padding at zero or more, no pixel above the threshold is left outside.

**State, 2026-12-30: done.** `outline::trace()` in `api/image/outline/` gives the outlines, as
[Images.md](../api/Images.md#outlines) describes, and `api/image/tests/outline/TraceTest.cxx` checks
it. For the steps that use it:

* The detail is `Settings::tolerance`, in pixels, and a larger one gives fewer points.
* The points are in pixels from the image's top left corner, with y down.
* Islands whose padding meets have one outline, and padding is cut off at the image's sides.

### Step 3 — Triangles inside an outline

`api/brep` takes outlines, points inside them and fixed edges, and gives triangles. A spacing, when
given, adds points inside. The `cdt` port joins the manifest and
[Dependencies.md](../contributing/Dependencies.md), with its notice.

* No triangle crosses a fixed edge.
* Fixed edges that cross each other, or leave the outline, are refused with a reason.

**State, 2026-12-30: done.** `flat::cut()` in [api/brep/flat/Cut.h](../../api/brep/flat/Cut.h) takes
a `flat::Shape` and an optional spacing, and `api/brep/tests/flat/CutTest.cxx` checks it. `cdt`
2.0.2 is in the manifests and is a module of the Flatpak, and its notice says where its source is.
For the steps that use it:

* `Shape::of()` takes the outlines `outline::trace()` gives. Points and edges are added by place.
* The shape's points keep their places in the cut, and points a spacing adds come after them.
* `Cut::edges` holds the fixed edges as sides of triangles. One that runs through a point is in
  parts there, so an attribute on edges is set from `Cut::edges` and not from the shape's own.
* An outline inside another is a hole. A point placed on an outline becomes a point of it.
* A spacing adds no point to an outline, so a long side with no points on it has thin triangles.
* Triangles wind from x toward y, which is `Winding::CounterClockwise` where y points up.

### Step 4 — A mesh cut again

`api/brep` adds, moves and removes points and fixed edges of a flat mesh, and cuts it again.

* A point that stays keeps its weights, its blend shape targets and its held shape exactly.
* A new point's values are blended from the triangle it is put in.
* An attribute on edges marks those the artist set.
* A mesh that folds over itself, or whose points have several UVs, is refused with a reason.

**State, 2026-12-30: done.** `addPoints()`, `addPointOnEdge()`, `movePoints()`, `removePoints()`,
`fixEdges()` and `releaseEdges()` in [api/brep/flat/Edit.h](../../api/brep/flat/Edit.h) edit a flat
mesh, and `api/brep/tests/flat/EditTest.cxx` checks them. For the steps that use them:

* `flat::FIXED`, the attribute `fixed_edge`, marks the edges the artist set.
* Each edit gives a `Recut`: where each vertex went, the new ones, how many fixed edges went with a
  removed point, and whether the mesh was cut. A cut gives new faces and numbered edges, so a
  selection of those is lost.
* A move cuts the mesh only when a triangle would turn over or have no area. Fixing an edge the mesh
  has, and releasing one, never cut it.
* A moved point keeps its UV, so the image follows it. For an image that stays, step 5 gives the
  moved points the UVs their new places had.
* A point is put into an outline with `addPointOnEdge()`. One given to `addPoints()` is seldom
  exactly on a side.
* A mesh with two points in one place, such as closed lips, is refused, as the cut is.
* `brep::Surface` in [api/brep/Surface.h](../../api/brep/Surface.h) finds the nearest place on a
  mesh. Tracing a mesh again can take its shapes from there, as `weight::transfer()` takes weights.

### Step 5 — The commands

Commands trace a region or a mesh, and add, move and remove a mesh's points and edges. Each is one
undo, runs headless, and says what it could not keep.

* The image stays where it is, or follows the points, as the command is told.
* A linked mesh follows its source through every edit.

**State: not started.**

### Step 6 — A mesh's points in the views

The points and edges of a figure's mesh are numbered, drawn, picked, taken by a band and moved by
the manipulator, on a posed figure as well. On a linked mesh they are those of its source.

**State, 2026-12-30: done.**
[PickingAndManipulators.md](../editor/PickingAndManipulators.md#component-selection) describes it,
and `tests/tool/FigureMeshTest.cxx` checks it with the tests beside each source. For the steps that
use it:

* A figure's points are numbered by `flat/outline/Parts.h`, meshes included, and its edges by
  `flat/outline/Edges.h`. `outline::pointAt()` and `outline::edgesAt()` give the mesh and its own
  vertices, which `flat::Edit.h` takes.
* An edge has one number, as `HalfEdge::fullEdge()` names it, so an edge less `firstEdge()` is what
  `releaseEdges()` takes.
* `command::figure::give()` clears the selected parts when the number of points changes. A command
  that adds or removes points selects what it leaves selected after that.
* A drag, and `transform::poly::move`, move points through `movePoints()`, and the image follows
  them. The switch for an image that stays belongs to step 5's command and step 7's tool.
* A fixed edge is drawn in a colour of its own, `view::figure::FIXED_EDGE`.

### Step 7 — A mesh edited in the views

A tool adds points, draws edges and removes both, with a switch for whether the image stays or
follows. The menus and the properties editor have the trace with its settings, and Link Mesh.

**State: not started.**

### Step 8 — The documents

An example script, the manual's page on figures, the reference documents and the changelog. CO3's
check is run from start to finish, in a view and in moya, and by a headless test:

* A painted sleeve is traced, given an edge along its elbow, and bent with no gap at its outline.
* A second sleeve is linked to it and bends the same way.
* A point added to a weighted mesh leaves the weights of the others as they were.

**State: not started.**

## What this plan leaves out

* **Automatic weights, the weight brush on a figure and welding.** They are
  [CO4](../roadmap/cutout/co04-Weights.md).
* **Keys of a mesh's shape.** They are [CO5](../roadmap/cutout/co05-KeysARigNeeds.md).
* **The artist's edge marks in glTF.** `V3D_rig` has no field for them, so a rig exported and read
  back loses the marks and keeps its triangles.
