# Meshes, the scene and viewports

The editor's data: half-edge meshes from `api/brep`, the scene items that place them, and the
four viewports that draw it.

## Meshes

`api/brep` holds `v3d::brep::BRep`, a half-edge mesh. It is the only mesh type the editor
models with.

**Parts and indices.** A `BRep` stores three arrays: vertices, half edges and faces. Each part
is named by a `brep::Index`, a `uint32_t` offset into its array. A half edge stores five
indices:

- `vertex`: the vertex the half edge ends at
- `face`: the face it borders
- `pair`: the half edge running the other way along the same edge
- `next`: the next half edge around its face
- `fullEdge`: the numbered edge it is one side of

A face stores its normal and one of its half edges. The normal is the face's geometric normal,
found from its points. It is not what the face is shaded with, which its attributes decide.

**Numbered edges.** Both half edges of a pair name one numbered edge, and a half edge with no pair
names one of its own. An attribute on edges therefore has one value for each edge, however many
faces it has. `BRep::fullEdgeCount()` gives how many there are. `addEdge()` gives a half edge that
names none a new number, and `addFullEdge()` adds one for half edges to name. `numberEdges()`
numbers a mesh's edges from its pairs alone, in half edge order, and gives every attribute on edges
the type's zero. It is for a mesh whose numbers were not kept, such as one a scene document stores.

**Attributes.** `BRep::attributes()` holds the mesh's named attributes, a `brep::Attributes` in
`api/brep/Attributes.h`. Each attribute is a `Layer`: a name, a domain, a type and one value
for each part of its domain.

- **Domains.** `Point` is a vertex. `Edge` is a numbered edge. `Face` is a face. `Corner` is a
  half edge, standing for the corner of its face at the vertex it ends at. A layer lives on the
  domain it was made on. A UV is always on corners, a colour on points or on corners, and a
  crease on edges or points.
- **Types.** `Bool`, `Int`, `Float`, `Float2`, `Float3` and `Float4` are plain values. `Uv`
  holds what `Float2` does and `Color` what `Float4` does, and the type says what the values
  mean, as USD's `texCoord2f` and `color4f` roles do. `values<T>(name)` gives the values as
  `std::vector<T>`, with `bool` for `Bool`, `std::int32_t` for `Int` and `glm::vec2` for a
  `Uv`, or null when the name or the element type does not match. `Weights` is a list and not a
  fixed count of numbers, as [Weights](#weights) describes.
- **Names.** A name is unique across every domain. Nine names have a meaning brep defines, each
  a constant on `Attributes`:
  - `sharp`, a `Bool` on edges
  - `flat`, a `Bool` on faces
  - `crease`, a `Float` on edges, a sharpness from 0 to 10, where 10 is infinitely sharp
  - `point_crease`, the same on points
  - `custom_normal`, a `Float2` on corners, a normal set on a corner in place of the one it
    derives, as [Normals are derived](#meshes) says
  - `uv`, the first texture coordinate set
  - `color`, the first colour
  - `material`, an `Int` on faces, the material slot each face is in
  - `weights`, a `Weights` on points, the weight groups each point is in
- **Material slots.** `BRep::slots()` is an ordered list of names, and `material` holds the place
  in it of each face's slot. Names are not empty and no two are the same, which `validate()`
  checks. A face is in no slot when its number names none, such as `NO_SLOT`, which is -1. Every
  face is in none when the mesh has no `material` attribute. The mesh holds no material: each
  item that shows it says which one a slot has, as [Materials](#materials) describes.
  `slotOf()`, `addSlot()`, `renameSlot()` and `removeSlot()` in `Slots.h` read and change the
  list. Removing a slot renumbers the faces of those after it and leaves its own faces in none.
  Every operation keeps the slots, and a new face takes the slot of the face it came from.
- **Conventions.** A UV's origin is the bottom left, with v running up. A colour is linear, in
  floats.
- **Order.** The layers keep the order they were added in. A writer numbers a format's sets in
  that order, and the first `Uv` or `Color` layer is the one a view draws.
- **New parts.** Adding a vertex, half edge, face or numbered edge gives every layer on its domain
  the type's zero: `false`, 0, a vector of zeros, or an empty list. An operation then gives the
  part its values, as **Changing topology** below lists. Code that changes a layer's values in
  place calls `touch()`.
- **Blending.** `copyPart()` copies every layer's value on a domain from one part to another.
  `blend()` makes parts' values from other parts' on the same domain, each a list of parts and
  weights. A `Float`, a vector, a `Uv` or a `Color` is the weighted sum. A `Bool` or an `Int`
  takes the value of the part with the most weight, the first of those that tie. A `Weights` is
  mixed: the part is in every group any of the others is in. Every value is
  made from the values as they were before the call, so a part can be blended into and from at
  once.

**Normals are derived.** No normal is stored for shading. `brep::cornerNormals()` gives the
normal each corner is lit by:

- **A flat face** is lit by its own normal at every corner.
- **A fan** is the corners round a vertex that the surface joins smoothly. It runs from a corner
  of a smooth face across each edge that is not sharp and has a smooth face beyond it, as far as
  it can either way. A sharp edge, a flat face or the boundary ends a fan. A
  corner of a flat face is a fan of its own.
- **A fan's corners share one normal**, the sum of their faces' normals, each weighted by the
  face's angle at the vertex, as Blender and Houdini weight them. A face that is a sliver at the
  vertex counts for little. Where every angle is zero the sum is unweighted, and where the sum
  cancels each corner takes its own face's normal.
- **A custom normal** in `custom_normal` lights its corner in place of the derived one. It is
  held as two numbers relative to the corner's fan, as Blender holds its custom normals. The
  first is the tilt from the derived normal over the mean angle between that normal and the
  fan's edges, negative for a tilt beyond that mean. The second is the turn about the derived
  normal from the fan's first edge over the angle the fan's edges span, negative for a turn
  beyond its last edge. A fan right round its vertex starts at its lowest numbered corner. (0, 0),
  the zero a new corner is given, is the derived normal, so a custom normal moves, turns and
  stretches with its fan. A fan whose first edge lies along its derived normal cannot hold one.
- **Defaults.** A mesh with no `flat` layer has every face flat. An old document's mesh and an
  imported mesh without normals read that way. A mesh with no `sharp` layer has no sharp edge,
  and one with no `custom_normal` layer no custom normal.

`brep::setNormals()` in `api/brep/Assign.h` lights each corner by a normal given for it, as a
file's normals light its mesh. Two normals are the same within `SAME_NORMAL`, a cosine of
1 - 10⁻⁴ or about 0.8 degrees, as Blender compares them. A face is flat where every corner's
normal is the face's own. An edge between two smooth faces is sharp where the normals either
side of it differ at either end. A corner whose normal still differs from the one those flags
derive keeps it as a custom normal. A normal that is zero or not a number takes what its corner
derives. Background:
[ADR-0294](../adr/editor/0294-editor-a-mesh-holds-named-attributes-on-its-parts.md)

**Winding.** A face's loop runs clockwise when seen from outside, and its stored normal points
outward. Every primitive is built that way, and a normal recomputed from a face's points follows
the same rule, so a move never turns a face inside out. An importer of a counter-clockwise format
reverses each face's loop. Background:
[ADR-0097](../adr/editor/0097-editor-faces-wind-clockwise-seen-from-outside.md)

`brep::INVALID_ID` (`1 << 31`) marks a
reference to nothing, such as the `pair` of an edge on an open boundary. **Do not change
`INVALID_ID`.** Scene documents store it, so a new value breaks every saved project.

**Building.** `brep::build::mesh()` in `api/brep/build/Builder.h` makes a whole mesh from
`build::Polygons`: a list of points, and each face as a run of indices into it. The building
family is in `api/brep/build/`, in `v3d::brep::build`. It is the one way to build a mesh from
faces. The primitives, the importers and the tests build through it. It finds shared vertices and
pairs through hash tables, and finds each face's normal from its points. The lower-level
`addVertex`, `addEdge` and `addFace` overloads that take a `Vertex`, `HalfEdge` or `Face`
append exactly what they are given, which an operation on a mesh uses. The one exception is that
`addEdge` numbers a half edge that names no numbered edge.

- Points at exactly the same position become one vertex, and -0 counts as 0.
- `build::Options::winding` says which way the input's faces run seen from outside. A
  counter-clockwise face is reversed.
- `build::Options::weld`, which is on, makes one vertex of points that lie in one place. With it off
  each point is a vertex of its own, and has the number it was given as.
- `build::Options::joinTriangles` joins pairs of triangles back into quads. A pair is joined
  across the edge they share when that edge is the longest of each, the quad is convex, and the
  normals differ by no more than `joinAngle`. They are not joined where their corners at either
  end of that edge hold different values or different normals, since the quad keeps one corner
  at each point. Where a triangle could join either of two neighbours, the flatter pair is
  joined first. A flat grid of triangulated squares gives back its squares, never one large face.
- `Polygons::corners` holds attributes on the input's corners, each on the `Corner` domain with
  one value for each entry of `indices`. Each value stays on the corner it was given for, through
  welding, reversing and joining, so a value a file split a point for stays on its corner when
  the point is welded. Where two corners in a row are at one vertex, the first one's values
  are kept.
- `Polygons::normals` holds a normal for each corner, or none, and the built mesh is lit by them
  through `setNormals()`. Without them the mesh has no `flat` layer, so every face is flat.
- `build::Built::vertices` says which vertex each input point became, so a caller can put
  values the input gives by point, such as creases, on the right vertex.
- A face with fewer than three distinct corners is left out and counted in `Built::skipped`.
- A pair of half edges is given one numbered edge, and a half edge with no pair one of its own,
  in the order the half edges are made.
- `mesh()` returns a `std::expected` of `build::Built`, whose `mesh` is never null. The input is
  refused, and the `v3d::type::Failure` says why, in five cases:
  - an index or a count is out of range
  - a point is not finite
  - a corner attribute is not on the `Corner` domain, or does not hold one value of its type
    for each index
  - a face visits one vertex twice
  - two faces run along one edge in the same direction. This happens where three or more faces
    meet at an edge, or where neighbouring faces disagree about which side is outside.

**Validation.** `BRep::validate()` checks that every reference points at a part the mesh holds: a
half edge's vertex and numbered edge always, its face, pair and next unless they are `INVALID_ID`,
and a face's edge always. Every attribute must hold one value for each part of its domain, of the
alternative its type holds. Material slots and weight groups must each have a name of their own,
and every point's weights must be as [Weights](#weights) says. A `next` chain that does not close
is allowed, because an unfinished modelling operation can leave one. A scene document is read
against this rule.

**Strict validation.** `BRep::validateStrict()` is the check a topology change is tested
against. It runs `validate()` first, then requires that:

- every pair is mutual, and no half edge is its own pair
- both half edges of a pair name one numbered edge, and no other half edge names it
- every face's `next` chain returns to the face's first edge
- every half edge in a face's loop names that face
- no two half edges of one face run between the same two vertices

Both return a `std::expected<void, v3d::type::Failure>`, whose reason names the edge or face at
fault. An edge with no pair passes, because an open mesh has a boundary. Every primitive the
editor creates passes it. It does not check that a surface is manifold at a vertex.

**Walking a mesh.** Use the functions in `api/brep/Topology.h` instead of following `next()`
yourself:

| Function | Returns |
|---|---|
| `faceLoop(mesh, face)` | The half edges of a face in order, each at most once. A chain that never returns to the face's first edge yields the edges walked before it repeats one or ends, which is an open path rather than a ring |
| `loopSegment(mesh, loop, entry)` | The two endpoints of one entry of a loop, or nothing when either cannot be resolved |
| `ownsEdge(mesh, edge)` | Whether this half edge represents its edge. The lower-numbered half of a pair owns it; an unpaired half edge owns itself |
| `center(mesh, face)` | The average of a face's vertices |
| `faceUV(mesh, face, &u, &v)` | Two perpendicular unit vectors in the plane of a face. `u` runs along the first edge with a length, and the first edge after it that is not parallel sets the plane. A face of fewer than two edges, or whose vertices all lie on a line, leaves `u` and `v` unchanged |
| `edgesFrom(mesh, vertex)` | The half edges leaving a vertex, in index order |
| `facesAround(mesh, vertex)` | The faces meeting at a vertex, each once, in index order |
| `newellNormal(mesh, face)` | A face's unit normal by Newell's method, which holds for a face that is not quite planar. It points outward, the side the loop runs clockwise when seen from. Zero for a face with no area |

`edgesFrom` and `facesAround` scan every half edge, because nothing keeps a vertex's own `edge`
current. Each costs time in proportion to the whole mesh.

**Snapshots.** `BRep::snapshot()` copies the three arrays, the number of numbered edges, the
material slots, the weight groups and the attributes as they stand. `BRep::restore()` puts a
snapshot back whole, so an undo restores the attributes with the shape. A topology command keeps
one from before an operation and one from after it.

**Counting changes.** `BRep::changes()` counts the mesh's changes, and never goes down. Adding a
part and `restore()` each count one, so every function in `Operations.h` counts, because they work
through them. A part changed in place, through the pointer `vertex()`, `edge()` or `face()`
returns, is not seen by the mesh, so the code that changes it calls `BRep::touch()`. The editor's
component move (`Target::move`) and a vertex command's undo and redo do.

**Changing topology.** The functions in `api/brep/Operations.h` change which parts a mesh holds.
Each leaves a mesh that passes `validateStrict()`. Each returns `std::expected`, and a refusal
says why and changes nothing. Each appends its new parts, so no existing index changes, apart from
`mergeVertices`. It compacts the arrays, so every part after a removed one is renumbered.

Each keeps the edges numbered and every attribute sized. Which numbered edge each new half edge
names:

- **Split edge.** The half edge split keeps its number, and so does the part of its pair beside
  it. The two parts beyond the new vertex share a new one.
- **Split face.** The new edge's two halves share a new number.
- **Extrude and inset.** The ring's edge beside the faces left outside keeps the outline's
  number. The region's own half edge and the ring's side beside it share a new one. Each rising
  side shares one with the falling side of the next quad round the outline.
- **Merge.** Every part left keeps its values. A pair is given the number of the first of its
  half edges, and its values with it, so two edges a merge joins keep the values of the one
  whose half edge comes first.

Each gives its new parts values from their neighbours. A value halfway between two parts is
blended equally from both, so a `Bool` or an `Int` takes the first's:

- **Split edge.** The new vertex's values are halfway between the edge's ends. In each face
  beside the edge, the corner at the new vertex is halfway between the face's corners at the
  edge's ends. Both parts of the edge keep its values.
- **Split face.** The new face takes the face's values. Each half of the new edge takes the
  face's corner at the vertex it ends at. The new edge's values are the type's zero, so it is
  neither sharp nor creased.
- **Extrude.** A copy of a vertex takes its values, and the faces keep theirs. Each quad of the
  ring takes the values of the face it grows from. Its two corners at one end of its outline
  edge take that face's corner there, so its values run along the outline and do not change up
  the extrusion, as Blender's do. The ring's edge along the faces takes the outline's values, and
  the edges up the extrusion the type's zero.
- **Inset.** The ring takes values as an extrude's does. The copy's points and corners then
  move their values toward the averages of the face's by the fraction its points move, and the
  ring's corners at those points take the face's. A UV laid flat across a face stays flat across
  the copy and its ring.
- **Merge.** The merged vertex takes the average of the merged vertices' values, so a `Bool` or
  an `Int` takes the lowest-numbered one's. Every corner left keeps its own.

| Function | Does |
|---|---|
| `splitEdge(mesh, edge)` | Adds a vertex at the middle of an edge and splits both its halves, keeping the pairs mutual. A split half edge keeps its index and ends at the new vertex; the part beyond it is a new half edge that follows it. Returns the new vertex |
| `splitFace(mesh, face, first, second)` | Joins two corners of a face with a new edge, making two faces. The face keeps the corners from the second round to the first, and the new face holds the rest. Both keep the winding and get a normal from their points. Refuses corners that are the same or next to each other. Returns the new face |
| `extrudeFaces(mesh, faces)` | Moves each face onto copies of the corners on its outline, and joins the copies to the corners left behind with a ring of quads. Faces that share an edge extrude as one region, so only the region's outline gains a ring. The copies sit where the corners are, so the ring's quads have no area and a zero normal until the faces are moved. Each face keeps its index and its half edges. Returns the ring's faces |
| `insetFaces(mesh, faces, fraction)` | Makes a smaller copy of each face inside it, joined to its outline by a ring of quads. Each face is inset on its own. Each corner of a copy is `fraction` of the way to the face's centre. Each face keeps its index and becomes the copy. Returns the rings' faces |
| `mergeVertices(mesh, vertices)` | Merges vertices into one at their centre. Edges that lose their length go, faces left with fewer than three corners go, and vertices nothing uses go. Edges that now run between the same two vertices are paired, so a merge can join two open boundaries. Refuses a merge that would leave an edge shared by more than two faces, a face that meets itself, or nothing at the merged point, and then changes nothing. Returns the merged vertex |

**Setting attributes.** The functions in `api/brep/Assign.h` set the values a mesh's defined
names hold, and leave its parts alone. Each returns whether it changed the mesh, or why it
refused, and a refusal changes nothing. Each refuses a part the mesh does not hold, and an
attribute of the name that has another domain or type. A value set in a mesh with no attribute
of the name, equal to what the mesh means without one, makes no attribute and changes nothing.

| Function | Does |
|---|---|
| `setSharp(mesh, edges, sharp)` | Makes numbered edges sharp or smooth. `sharp` is made, with every edge smooth, the first time an edge is made sharp |
| `setFlat(mesh, faces, flat)` | Makes faces flat or smooth. A mesh with no `flat` is all flat, so it is made, with every face flat, the first time a face is made smooth |
| `setCrease(mesh, domain, parts, sharpness)` | Gives numbered edges a `crease`, or points a `point_crease`, clamped to 0 to 10. Each is made, at 0 everywhere, the first time a part is creased. A sharpness that is not a number is refused |
| `setColor(mesh, domain, parts, colour)` | Paints points or faces a linear colour in `color`, as below. A channel below 0 or not a number is refused |
| `creaseOf(mesh, domain, parts)` | The mean crease of numbered edges or points, 0 where there is none |
| `colorOf(mesh, domain, parts)` | The mean colour of points or faces, read as `setColor` paints them, opaque white where there is none |

A colour lives on points or on corners. Painting points paints `color` on points, or every
corner at them when it is on corners. Painting a face paints its corners. A colour on points
moves onto the corners first, each corner taking its point's colour, and keeps its place among
the layers. A face painted the colour its points hold already moves nothing. With no `color`,
one is made on the domain painted, points or corners, with every part opaque white.

**Geometry only.** A `BRep` has no id and no placement. It is described about its own origin,
and the scene item that holds it places it. `v3dlib_type` is the only api library `v3dlib_brep`
links. A `BRep` can be copied, and the copy is a separate mesh with the same parts. A `BRep` holds
no selection; [PickingAndManipulators.md](PickingAndManipulators.md#component-selection) describes
where it lives.

**Cutting a flat area.** `brep::flat::cut()` in `api/brep/flat/Cut.h` cuts a `flat::Shape` into
triangles. A shape is a list of points, its outlines, and its fixed edges, which name points by
place. An outline inside another is a hole. No triangle crosses an outline or a fixed edge. The
shape's points keep their places in the result. A spacing adds even points inside, each at least
half the spacing from every outline, fixed edge and point of the shape. `Cut::edges` gives the
fixed edges as sides of the triangles, in parts where one runs through a point. Triangles wind from
x toward y. A shape is refused, with a reason, when:

- its outlines cross or touch, or it has none
- a fixed edge leaves the outlines, or crosses another where no point is
- a point is outside the outlines, or in the same place as another
- the spacing is not above 0, or is too small for the shape's size

**Editing a flat mesh.** The functions in `api/brep/flat/Edit.h` edit a mesh whose points are all in
the plane z = 0. Each returns a `flat::Recut`, or why it refused, and a refusal changes nothing.

| Function | Does |
|---|---|
| `addPoints(mesh, places)` | Adds points inside the mesh, with values blended from the triangle each is in |
| `addPointOnEdge(mesh, ends, share)` | Adds a point on the edge between two points, with values blended from them. An outline or a fixed edge then runs through it |
| `movePoints(mesh, moves)` | Moves points, which keep every value, their UV included. The mesh is cut again only when a triangle would turn over or have no area |
| `slidePoints(mesh, moves)` | Moves points under an image that stays. Each point that moves takes the UV the mesh had at its new place |
| `replaceOutlines(mesh, outlines, spacing)` | Gives the mesh other outlines, with points inside that far apart when there is a spacing. Each point has the values of the nearest place on the old mesh, and the image stays. The fixed edges are lost, and `Recut::released` counts them |
| `removePoints(mesh, points)` | Removes points. An outline closes past them, and a fixed edge that ends at one is released |
| `fixEdges(mesh, edges)` | Fixes edges between points, so that no triangle crosses them. The mesh is cut again only when it does not have one of them |
| `releaseEdges(mesh, edges)` | Releases numbered edges, and keeps the triangles. It returns whether an edge was released |

- **The fixed edges** are marked by `fixed_edge`, a `Bool` on edges that `flat::FIXED` names.
- **A cut keeps** every value on the points and corners of a point that stays, exactly. An edge
  between the same two points keeps its values, and a new triangle has those of the face it is in.
  Slots and weight groups stay. Faces and edges get new numbers, and `Recut` says where each vertex
  went.
- **A mesh is refused** when it folds over itself, when a point has several UVs, or several values
  of another attribute on corners, and when two points are in one place. An edit is refused when
  `cut()` refuses its shape, when a hole would leave the mesh, or when an outline would be inside
  another.
- **`flat::Chart`** takes a place on a mesh to its UV, and a UV to its place. Past the sides of the
  mesh the image runs on as it does in the nearest triangle.

### Weights

A mesh holds **weight groups**: names, each with a weight for every point in it. A skin moves a
point with the joints its groups stand for, and the mesh does not say which joints those are.
[Skins](#skins) says what does.

- **The names** are `BRep::groups()`, an ordered list. A name is not empty, and no other group has
  it. A material slot may have the same one.
- **The weights** are the `weights` attribute, of the type `Weights` on points. A point's value is
  a `brep::weight::Influences`: a list of the groups it is in, by place in the names, with its
  weight in each. The list is in group order and has each group once. A weight is above 0 and at
  most 1, and a point whose weight would be 0 is not in the group.
- **A mesh has one set of weights.** `Attributes::add()` refuses a `Weights` of any other name or
  domain.
- **Weights are kept as they were set**, and need not sum to one. What reads them divides them by
  their sum, so a point in one group follows it wholly however small its weight.
- **Operations carry them as they carry any point value.** A point made from others is in every
  group they are in. Its weight there is the sum of theirs, each times that point's share, where a
  point not in the group counts as 0.

The functions are in `api/brep/weight/`, in `v3d::brep::weight`. Each that changes a mesh returns
why it refused, and a refusal changes nothing.

**The groups**, in `Groups.h`:

| Function | Does |
|---|---|
| `groupNamed(mesh, name)` | The place of the group of a name, or nothing |
| `addGroup(mesh, name)` | Adds a group after the others, with no point in it. Returns its place |
| `renameGroup(mesh, group, name)` | Gives a group another name. No point changes |
| `reorderGroups(mesh, order)` | Puts the groups in another order, given as every group once. Each point stays in its groups |
| `removeGroup(mesh, group)` | Takes a group out, and its points out of it. Their other weights stay. The `weights` attribute goes with the last group |
| `oppositeOf(name)` | The name with its side turned, or nothing where it has none. The side is the first whole word that is `l`, `left`, `r` or `right`, in small letters, in capitals or with a first capital. `arm.L` gives `arm.R` and `LeftFoot` gives `RightFoot`. A single letter before a digit is not a side |

**The weights**, in `Edit.h`. Each function is given the points to change and the groups that are
locked. It leaves every other point and the weights of the locked groups as they are. It returns
whether anything changed.

| Function | Does |
|---|---|
| `weightOf(mesh, point, group)` | A point's weight in a group, 0 when it is not in it |
| `set(mesh, points, group, weight, locked)` | Gives the points a weight in a group, clamped to 0 to 1. 0 takes them out |
| `add(mesh, points, group, amount, locked)` | Adds an amount, which may be negative, held within 0 to 1 |
| `scale(mesh, points, group, factor, locked)` | Multiplies the weights of the points that are in the group, held to at most 1 |
| `normalize(mesh, points, locked)` | Makes each point's weights sum to one. The unlocked groups share what the locked ones leave, in the proportions they had. Where the locked ones leave nothing, the point leaves the others. A point in no unlocked group stays as it is |
| `limit(mesh, points, count, locked)` | Keeps the `count` influences of each point with the most weight, the earlier group of those that tie. Locked groups stay, and count |
| `prune(mesh, points, below, locked)` | Takes each point out of the groups its weight is below a limit in. It can leave a point in no group |
| `smooth(mesh, points, group, strength, locked)` | Moves each point's weights towards the average of the points an edge joins it to, for one group or for every unlocked one. All are made from the weights before the call |

Only `normalize()` restores a sum. To change one group and keep the sum at one, call `set()`,
`add()` or `scale()`, then `normalize()` with that group among the locked ones. The point's other
groups then take the difference.

**From a surface**, in `Transfer.h`. Each takes a point's weights from the nearest place on a
surface, mixed from the three points of the triangle it is in:

| Function | Does |
|---|---|
| `transfer(mesh, points, from, toSource, locked)` | Gives points the weights of another mesh. `toSource` takes a point from the mesh's space to the other's. Groups match by name, and those the mesh does not have are added. Each point leaves every unlocked group its new weights are not in |
| `transferWithin(mesh, points, from, within, locked)` | Gives the points within a distance of another mesh's surface its weights, as `transfer()` does. Groups match by the pairs in `within`, and none is added. A point in the place of one of the other mesh's points gets an equal list. Returns the points it took, those whose weights changed, and those on an outline of the other mesh that has no point there |
| `mirror(mesh, points, from, to, plane, locked)` | Gives points, in one group, the weight another group has at their reflection in a plane. With one group for both, the points given take the other side's weights |

**From joints**, in `Automatic.h`. [Automatic weights](#automatic-weights) says how the editor uses
it:

| Function | Does |
|---|---|
| `automatic(mesh, points, joints, spread, locked)` | Weighs points by each joint's distance through the inside of the mesh, on a grid of cells. Reports the joints outside the mesh and the points no joint reaches |
| `automatic(parts, joints, spread)` | Weighs points of several meshes as if they were one, on one grid. Each `Part` is a mesh with its points, a matrix into the space the meshes share, its own group for each joint and its locked groups. A joint in one mesh reaches the others where their cells touch |

**With a brush**, in `brush/`, in `v3d::brep::weight::brush`. The brush does not depend on a
view or a tool. It is given places in space, a radius and a mesh, which may be flat:

| Type or function | Does |
|---|---|
| `Brush` | The kind, `Add`, `Remove`, `Replace` or `Smooth`, with a radius, a strength, a falloff and the weight a `Replace` moves points toward |
| `Stroke::on(shown, world, brush, eye)` | Begins a stroke on a mesh as it is shown. `to(place)` draws it on, `lift()` has the next place begin a new line, and `shares()` is how much of the brush has reached each point, from 0 to 1 |
| `Reflection::of(mesh, plane)` | Matches the points of the undeformed mesh across a plane. `across(shares)` is the stroke's mirror image |
| `paint(mesh, coats, brush, keeping)` | Changes the weights by the shares, in one group or several at once. `Keeping` has the locked groups, the limit, and whether each point stays whole |

- **The brush is set down on the surface**, at the place nearest to each place of the stroke, and at
  steps of an eighth of its radius between them. It reaches nothing where the surface is farther
  than the radius.
- **It follows the surface.** It reaches a point only across triangles that touch within its radius,
  and, with an eye, only across those that face it. A finger beside the painted one is not reached.
  A brush that goes `through` reaches every point within its radius.
- **A point's share is the greatest the stroke gave it.** Crossing a point twice in one stroke
  counts once, and the speed of a drag changes nothing. A second stroke adds to the first.
- **The strength** is how much an `Add` or a `Remove` changes the weight at the middle of the brush.
  For a `Replace` and a `Smooth` it is how far the weight moves toward its goal, where 1 reaches it.
  A `Smooth` moves toward the average of the points an edge joins the point to.
- **A stroke that grows** is painted from its start each time, on a copy of the mesh it began on.

**One point's list**, in `Lists.h`. A writer or a preview that is held to a few influences uses
these, so that each keeps the same ones:

| Function | Does |
|---|---|
| `largest(influences, count)` | The influences with the most weight, as `limit()` keeps them |
| `normalized(influences)` | Each weight over the sum of them all |
| `mixed(held, from)` | The list of a point made from others, by the rule for operations |

A scene document saves the groups and the weights with the geometry, as
[Files.md](Files.md#scene-documents) describes. An export writes the weights of the groups a
[skin](#skins) follows, as the [influences of that skin](Files.md#skins-in-an-export). It leaves out
every other group. A render gives a shader no value for weights.

#### Changing weights in the editor

Each function above that changes a mesh is a command, which
[Scripting.md](Scripting.md#weights) lists. Modify > Weights has six that need no number: Add Group,
Normalize, Smooth, Limit to 4 Groups, Prune and Automatic. Select > Unweighted Points selects the
points in no group. Each takes [a mesh of a figure](#meshes-of-a-figure) too, which is the chosen
slot's when none is named.

- **A group belongs to the geometry.** Every item that shows the geometry sees a change to its
  groups or weights. Make Unique gives an item groups and weights of its own.
- **A command acts on one mesh**, the one it names or the one selected. It changes the points of the
  parts it names. With none named it takes those of the selected parts, where an edge brings its two
  vertices and a face its loop's. With no part selected it takes every point.
- **A command keeps each point's weights at a sum of one.** After a change to one group, the point's
  other groups take the difference, in the proportions they had. Locked groups do not. Where the
  others cannot take all of it, the group that was changed does, so a point in one group keeps a
  weight of 1 there. A script can leave the sums as they fall.
- **A stroke of a brush paints one group**, by `weight::paint`. It paints the mesh where the current
  frame shows it, so a posed arm is painted where it is. It keeps each point's sum as the other
  commands do, but a point it would leave in no group keeps its weights. With a limit, a point that
  enters the group leaves the others it has least weight in, and never a locked one.
- **A stroke on a figure's mesh** is laid where the joints bend it, by
  `scene::figure::mesh::bent()`. That works for a mesh no slot shows at the frame too. A stroke on a
  linked mesh paints its source.
- **A stroke over a weld** paints each mesh it reaches that the figure shows, as one change, and the
  same whichever mesh is named. `weight::Canvas` joins their surfaces, so the brush goes on from one
  to the other. Each group is matched by the joint it follows. A mesh is bound to the joint when the
  brush gives it weight there, and a group that follows no joint is painted on the named mesh alone.
  A group locked in the named mesh is locked in the others. The held points take the weights of
  their source. Where the figure does not show the source, the message counts them as left out. A
  brush that smooths averages the points of each mesh by themselves.
- **A mirrored stroke paints both sides at once.** The sides are matched on the mesh before its
  deformers, so the pose does not matter. The other side is painted in the group of the opposite
  name, such as `arm.R` for `arm.L`, which is added when the mesh does not have it. A group whose
  name has no side takes both.
- **A drag of the brush in a view makes the same change.**
  [PickingAndManipulators.md](PickingAndManipulators.md#the-weight-brush) describes the tool.
- **A group taken out** leaves the points that were in it with their other weights, which are scaled
  to sum to one.
- **Skins keep up with the groups.** Every [skin](#skins) of every item that shows the geometry
  follows a group under its new name, and gives up one that is taken out. An undo puts both back.
- **Locked groups are named for each command.** The document does not hold which groups are locked.
  The brush holds the ones locked in [the properties editor](#weights-in-the-properties-editor),
  and the buttons of that editor give them to the commands they run.
- **A change is one `command::weight::Change`**, made by a function in `src/command/weight/` and
  done by `Document::weigh()`. It holds the geometry's groups and attributes from before the change
  and from after it. No part is renumbered, so the component selection is kept.

Background:
[ADR-0335](../adr/editor/0335-editor-weights-are-an-attribute-listing-each-points-groups.md)

## Modelling operations

The Modify menu's modelling items, which the tool shelf repeats, act on the selection. Each
records one `command::Topology`. On a selection it cannot use, it does nothing and shows a notice
saying why. An operation on a mesh that several items share changes each of them, as
[Shared geometry](#shared-geometry) describes.

- **Split Edge** (`transform::poly::split_edge`) works under the edge mask. It splits every
  selected edge of every selected mesh at its middle, and selects the two parts of each, so it
  can be repeated.
- **Split Face** (`transform::poly::split_face`) works under the vertex mask. Exactly two vertices
  must be selected, in one mesh, on one face and not next to each other on it. It joins them with
  a new edge, and the two vertices stay selected.
- **Extrude Face** (`transform::poly::extrude_face`) works under the face mask. It extrudes the
  selected faces of every selected mesh, and faces that share an edge extrude as one region. The
  faces stay selected and have not moved, so the translate manipulator pulls them out. Moving
  them gives the ring its normals, as any component move does.
- **Inset Face** (`transform::poly::inset_face`, the I key) works under the face mask. It insets
  each selected face on its own, moving its corners a quarter of the way to its centre. The
  smaller faces stay selected. The handles pivot at a face's centre, so the scale manipulator
  changes how far it is inset.
- **Merge Vertices** (`transform::poly::merge_vertices`, the J key) works under the vertex mask.
  At least two vertices must be selected, in one mesh. They become one at their centre, which
  stays selected. A merge that would leave an edge shared by more than two faces, or a face that
  meets itself, is refused. Merging the two corners across a face would do both, and the notice
  gives the shared edge as the reason.

Each operation gives its new parts attributes by the rules for changing topology in
[Meshes](#meshes), and its undo and redo put back the attributes with the shape. A
component move changes points alone, so every attribute keeps its values, and the normals the
views derive follow the new shape. A script moves parts by an offset with
`transform::poly::move`, as [Scripting.md](Scripting.md#setting-values-by-name) describes.

The functions that do the work are in `src/command/Modelling.h`, apart from the controller, so they
can be tested without it.

## Setting attributes

The attribute items, which follow the modelling operations on the Modify menu, set the
attributes of the selected parts and leave the parts alone. Each records one
`command::Attribute`, which holds the attributes of each mesh it changed from before and after.
Undo and redo put them back whole. No part is renumbered, so the component selection is kept.
Parts that hold the value already change nothing, nothing is recorded, and the notice says so.
A mesh that several items share changes once, with the first item's selection. When one mesh
refuses, the meshes changed before it are put back.

- **Shade Smooth** (`transform::poly::shade_smooth`) and **Shade Flat**
  (`transform::poly::shade_flat`) work under the face mask. They make the selected faces smooth
  or flat.
- **Mark Sharp** (`transform::poly::mark_sharp`) and **Clear Sharp**
  (`transform::poly::clear_sharp`) work under the edge mask. They make the selected edges sharp
  or smooth. An edge is selected when either half of it is.
- **Crease** (`transform::poly::crease`) works under the edge or the vertex mask, and gives the
  selected edges or vertices a sharpness from 0 to 10, clamped. It is a script's alone, since a
  menu has no sharpness to give. **Clear Crease** (`transform::poly::clear_crease`) sets the
  sharpness to 0, and is on the menu.
- **Color** (`transform::poly::color`) works under the vertex or the face mask, and paints the
  selected vertices or faces an opaque, linear colour. It is a script's alone.
- **Project UVs** (`transform::poly::project_uvs`) works under the face mask, and lays each mesh's
  selected faces flat in a rectangle of the texture, from its `min` corner to its `max`. It is a
  script's alone.
  - The faces are seen along the average of their normals, from outside, so a texture is not
    mirrored. The mesh's y axis runs up the texture. Seen from straight above its z axis does, and
    from straight below its -z axis.
  - What is seen is stretched to fill the rectangle. Faces that hide one another overlap, and a face
    seen edge on has no area, so each side of an extrude is projected on its own.
  - The coordinates go into `uv`, which is made, with every other corner at (0, 0), when the mesh
    has none.
  - A rectangle with no area is refused, and so are faces whose normals cancel out.

The rules the others follow are those of [Setting attributes](#meshes) in `api/brep`. The properties
editor's Mesh tab sets a crease and a colour, as [Panels](#panels) describes. The functions that
do the work are in `src/command/Attribute.h`, and the projection is in `src/command/Uvs.h`.

## The scene

`v3d::editor::scene::Scene` is the document being edited. It belongs to the editor, not to the api.
It holds scene items of every kind in one list, finds them by id, and keeps them in insertion
order. `Scene::add` appends. It also holds the hierarchy, which [Hierarchy](#hierarchy) describes,
and the [constraints](#constraints).

**Items.** A scene item is a `v3d::editor::scene::item::Item`. It has an id unique within one run
of the editor, a placement that is a `type::Transform`, and the object selection flag. There are
nine kinds:

| Kind | Class | Holds |
|---|---|---|
| Mesh | `Mesh` | A shared `brep::BRep`, which its transform places. Two mesh items may share one `BRep`, as [Shared geometry](#shared-geometry) describes. It also holds the material of each of the `BRep`'s slots, as [Materials](#materials) describes, and a stack of [deformers](#deformers) |
| Camera | `Camera` | A `Lens`: perspective or orthographic, the angle of view in degrees, the orthographic half height, and the clipping distances. It looks along its own +z axis with +y up, as a camera profile with no rotation does |
| Light | `Light` | An `Emission`: a point, distant or spot light, its colour and intensity, and a spot light's cone and soft edge in radians, with RI's standard shaders' defaults. A distant or spot light shines along its own +z axis |
| Group | `Group` | Nothing of its own. It is a parent where no other item is to be one, and is drawn and picked as a box `GROUP_REACH` from its origin along each axis |
| Curve | `Curve` | A shared `curve::Curves`, any number of curves each of its own type, which its transform places, and a `Style`: whether a render draws it, off by default, and the width it is rendered at. It is drawn and picked through its evaluated points. [Curves.md](../api/Curves.md) describes the types |
| Joint | `Joint` | A rest pose, and a bone's length and axis, as [Joints](#joints) describes. It is drawn and picked as [a bone](#joints) |
| 2D Joint | `flat::Joint` | A joint of a cut-out figure, which lies in a plane. It holds numbers, a rest and an inheritance of its own, a bone's length and a name in its rig, as [2D joints](#2d-joints) describes. It is drawn and picked as [a bone](#joints) |
| Figure | `flat::Figure` | The slots, attachments and skins of a cut-out figure, as [Figures](#figures) describes. Its joints are the 2D joints beneath it. Its own mark is the box a group is, and the views draw [its parts](#figures-in-a-view) |
| Lattice | `lattice::Lattice` | A box of control points that meshes bend by, as [Lattices](#lattices) describes. It is drawn and picked as the lines between its points, and a render leaves it out |

- **Identity.** Each item has two ids.
  - `Node` gives each item an id from a process-wide counter. It is unique within one run, is
    never reused, and means nothing in another run. A selection names an item by it.
  - The document id, `Item::documentId()`, is unique within one document and is saved with it.
    `Scene::add` gives an item without one the scene's next document id. An item keeps its id
    after a removal, so an undone creation comes back with it. Ids are never reused within a
    document, so the scene keeps the next one to give, and the document stores it. Anything
    saved that refers to an item names it by its document id.

  An item cannot be copied, because a copy would share both ids.
- **Name.** `Item::name()` is what the item is called, and a script names the item by it. No
  two items in a scene share a name. `Scene::add()` keeps an item's name when it is free. A taken
  name loses any number of three or more digits after its last dot, and gains the lowest free
  one from `.001`, so `Cube.001` follows `Cube`. An item added with no name is called by its
  kind, such as `Mesh`. `Scene::available()` makes a name by that rule, and `Scene::named()`
  finds an item by its name.
  - A new item is named for its kind, with each word begun in capitals, such as `Cube`,
    `Point Light` or `Group`. An imported item takes its node's name, and a document saved with
    two items of one name reads with a suffix on the later one. The next save writes that name.
  - A name typed into the properties editor may match another item's while it is typed, and is
    made unique when the edit ends. The rename and the suffix are one change in the history.
  - The document saves the name, so a rename moves the revision.

  Background: [ADR-0157](../adr/editor/0157-editor-item-names-are-unique-in-their-scene.md)
- **Placement.** `placement()` is a translation, a rotation and a scale, measured in the space of
  the item's parent. A command undoes a gesture by setting all three at once. `matrix()` composes
  them as translation × rotation × scale, which is the item's local matrix. Where the item is in
  the world comes from the scene's evaluation. `translation(v)` sets the position, and
  `translate(v)` adds an offset to it. A camera and a light ignore their scale.
  A joint's placement is measured from its rest, as [Joints](#joints) describes. A 2D joint does not
  use its placement, and has [numbers of its own](#2d-joints).
  - **A placement is set to values by one command.** `transform::place` takes `items`, the
    selection by default, and `translation`, `rotation` and `scale`, each three numbers. Each value
    left out keeps what the current frame shows of each item. The rotation is three angles in
    degrees, turned in each item's own order. `command::place()` sets them, as one change named
    `place`, and auto key keys what it set, as [Animation.md](Animation.md#auto-key) describes.
    The space the values are in, and when an item cannot take them, are in
    [Scripting.md](Scripting.md#placing-an-item-by-value).
- **Rotation order.** `order()` is one of the six orders of x, y and z, `Item::Order::XYZ` to
  `ZYX`, read from the axis turned first to the one turned last. The rotation itself is a
  quaternion, so the order changes only how it reads as three angles, which
  [Animation.md](Animation.md#what-is-keyed) describes. Setting it does not turn the item, and
  moves the revision. A new item and an imported one turn in `XYZ`. A document saves the order,
  and an item read from one turns in the order it was saved in.
  - **A change of order is one command.** `edit::rotation_order` takes `items`, the selection by
    default, `order`, the order's name such as `"ZXY"`, and `keep_pose`, false by default. It
    keeps the angles, so each item turns, or with `keep_pose` keeps each item where it is and
    keys its rotation again, as [Animation.md](Animation.md#what-is-keyed) describes. A name
    that is not one of the six, in capitals, is refused, and so is a change with no item, or
    with every item given in the order already. An item given in the order is left alone. It
    is one change, `command::Reorder`, named `rotation order`, and `Scene::order()` sets each
    item's order and rotation in it. The properties editor's Order list, under the rotation,
    runs it on the item shown, keeping the angles.
- **Where it is shown.** `Item::shown()` is two flags of the item's own: `views`, whether the
  views show it, and `renders`, whether a render does. Both are on for a new item, and the
  document saves both. An item is shown only where it and every item above it are, which
  `Scene::shown(id)` works out, so hiding a group hides what is beneath it.
  - The views neither draw nor pick an item they do not show. `Scene::accept()` takes
    `Showing::Views`, `Showing::Renders` or `Showing::Every`, and a walk of the views or of
    renders leaves out an item it does not show, with everything beneath it.
  - A render, RIB export included, leaves out an item not shown in renders. A curve item is
    rendered only when its style asks for ribbons as well.
  - Edit > Hide (`edit::hide`, Ctrl+H) hides the selection from the views. Edit > Show All
    (`edit::show_all`, Ctrl+Shift+H) shows every item in the views. Edit > Isolate
    (`edit::isolate`, Alt+H) shows the selection and every item above it, leaves what is beneath
    it as it is, and hides every other item. Each is one change, named `hide`, `show all` or
    `isolate`, and none of them changes where an item is rendered.
  - A change that hides an item from the views deselects it, and anything selected beneath it.
    Undo selects them again.
  - An imported node that is not seen is hidden in both, and one that is seen and not rendered,
    a guide or a proxy, is hidden in renders.

  Background: [ADR-0168](../adr/editor/0168-editor-an-item-is-shown-in-views-and-renders-by-two-flags.md)
- **Revision.** `Item::revision()` moves whenever anything a document saves of the item changes: its
  name, its placement and what its kind holds. That is a camera's lens, a light's emission, a
  curve's style, a joint's rest, length and axis, a mesh's or a curve's geometry, and the materials
  and the deformers a mesh has. For a 2D joint it is all of its pose, its length and its name in the
  rig, and for a figure its slots, attachments and skins. The revision is the item's own count of
  changes, which the name's setter, every placement setter and every setter of what its kind holds
  adds one to. A mesh adds `BRep::changes()` to it, and a curve `Curves::changes()`. A setter that
  writes what is already there counts too. Each count only goes up, so the sum moves exactly when
  one of them does. A change of selection does not move it. A save writes an item again only when
  its revision has moved.
- **The scene's revision.** `Scene::revision()` moves whenever anything the scene shows changes. It
  is two counts. The first is the scene's own. An item added or removed, a link, a curve, a material
  and an image file each move it. The frame, the timeline, the render settings, the unit and the
  next document id do too. It is taken from one count every scene shares, so no two scenes have the
  same revision. The second is the sum of its items' revisions. Between two of the scene's own
  changes it holds the same items, and each of their counts only goes up, so the sum moves with
  every change to one. A reader that keeps what it made from the scene compares revisions to know
  whether to make it again.
- **Kinds.** `Item::kind()` names an item's class, and `as<T>(item)` casts to that class, or
  gives an empty pointer for any other kind. `Scene::mesh(id)` is the typed lookup for a mesh,
  and `Scene::item(id)` finds any kind.
- **Selection.** `Scene::selection()` returns every selected item of every kind in insertion
  order, as `Items`. `Scene::selected<T>()` returns the selected items of one kind, so
  `selected<Mesh>()` gives the `Meshes` an operation on components works through. The scene
  keeps each mesh item's component selection, which may span several of them. A modelling
  operation runs once on a `BRep` that two selected items share.
- **Shared geometry.** Several mesh items can show one `BRep`, which
  [Shared geometry](#shared-geometry) describes.
- **Visitors.** Code that reads the whole scene implements `scene::Visitor` and is passed to
  `Scene::accept()`, which calls the `visit` for each item's kind with where one evaluation of the
  scene puts it. Every `visit` is pure, so a new kind does not compile until each visitor handles
  it. The walk is depth first: an item, then everything beneath it, then `leave()` for it.
  `WireframeVisitor`, `RIBExportVisitor` and `Picker` work this way. The wireframe draws a camera, a
  light, a group or a figure as its glyph and a joint of either kind as a bone. The picker picks it
  by those lines, and the export writes each light. A curve is drawn and picked as lines between its
  evaluated points, through its world matrix, and always drawn, whichever kinds a view hides.
- **Not the views' cameras.** Each viewport owns its camera. `engine::CameraProfiles` holds the
  camera profiles read from `data/cameras.json`, and the layout names one profile per view. A
  camera item is part of the document.
- **Making a camera or a light.** The Create menu's Camera and Light items make one at the
  active view's eye, facing the way the view looks, through a `command::Create`, so the new item
  is the selection and one undo removes it. `create_camera()` and `create_light()` in
  `src/scene/item/CreateItem.h` do the placing. A camera takes the view's lens, and the default lens
  when the view's would not be valid. A light takes RI's default emission for its type.
- **Making a curve.** The Create menu's Curve items make one curve of a type, poly, Bezier,
  Catmull-Rom or NURBS, at the origin through a `command::Create`, as a primitive is made.
  `create_curve()` in `src/scene/item/CreateItem.h` makes an S on the ground through four points
  from -1.5 to 1.5 along x. A Bezier curve's handles are automatic, and a NURBS curve is cubic over
  clamped knots.

Background: [ADR-0099](../adr/editor/0099-editor-scene-items-own-identity-and-placement.md),
[ADR-0103](../adr/editor/0103-editor-items-have-persistent-document-ids.md)

### Materials

A scene holds a list of materials apart from its items. A material is a `material::Material`, which
[Materials.md](../api/Materials.md) describes. It has no placement and no parent. The scene keeps
every material, whether an item wears it or not, and the document saves it. A shaded view shows a
material's base colour, as [Shaded views](#shaded-views) says. A render shows the whole of it, as
[Rendering.md](Rendering.md#materials) describes.

- **Id.** A material is named by its `material::Id`, a UUID, which a save, a rename and an undo each
  keep. No two materials in a scene share one. `Scene::material(id)` finds a material by it.
- **Name.** No two materials in a scene share a name. A taken name is given a number by the rule
  for an item's, so `Gold.001` follows `Gold`, and one added with no name is `Material`. An item and
  a material may share a name. `Scene::materialNamed()` finds a material by its name.
- **Order.** `Scene::materials()` lists the materials in the order of their names, compared byte by
  byte.
- **An edit replaces the material.** A material the scene holds never changes, so a pointer to it
  still shows what it was after an edit. `Scene::replace()` puts another in the place of the one
  with its id. `Scene::add()` and `Scene::remove()` add and remove one. Each moves the scene's
  revision.
- **Changes are commands.** `command::Material` creates, duplicates, renames and deletes a
  material, and sets its inputs, and `command::Pattern` changes its pattern nodes, as
  [CommandsAndUndo.md](CommandsAndUndo.md#undo) describes. A
  duplicate has an id of its own. `Document::createMaterial()`, `duplicateMaterial()`,
  `renameMaterial()`, `deleteMaterial()` and `setMaterialInput()` run them, and so do
  `addPatternNode()`, `removePatternNodes()`, `renamePatternNode()`, `movePatternNodes()` and
  `linkPatterns()`, each as one change in the history.

**What an item wears.** A geometry holds named slots and the slot each face is in, as
[Meshes](#meshes) describes. Each mesh item holds the material of each slot, by the slot's name, in
`Mesh::materials()`. Items that share a geometry can therefore wear different materials.

- **Reading it.** `Mesh::material(slot)` gives the id of a slot's material, and `Mesh::worn(face)`
  that of the material a face wears. Both give the nil id for none.
- **None.** A face has no material when it is in no slot, or when the item gives its slot none.
- **Removing a material takes it off every slot that has it.** `Scene::wearing(id)` lists those
  slots, each with its item. Undoing the deletion gives the material back to them.
- **Make Unique** copies the slots with the geometry, so the item wears what it did.

`Document::assignMaterial()` gives items a material on every face, and
`Document::assignMaterialToFaces()` gives one to the selected faces of each selected mesh. The nil
id takes the material off. The [materials panel](#panels) runs both, and so do the script commands
`material::assign` and `material::assign_faces`. A [texture set](Files.md#texture-sets) read in
gives its material to items as the first does. An [import](Files.md#imported-materials) brings a
file's materials, its meshes' slots and what each wears. An assignment follows these rules:

- **It changes no other item.** An item that shares the geometry wears what it did on every face.
- **On an item**, every slot of the geometry has the material and each face stays in its slot. The
  faces in no slot go into a new one.
- **On faces**, those that shared a slot move together. They go into the first slot that has the
  material on this item and, on each other item, what the faces wore. With no such slot, a slot
  whose faces are all selected stays and has the material. Otherwise the faces go into a new slot.
- **A new slot is named after the material**, with a number after it when the name is taken. The
  other items give it the material the faces wore on them.
- **Taking the material off faces** leaves them in no slot when no other item gives theirs a
  material.

`Document::renameSlot()` and `Document::removeSlot()` change a slot on the geometry, for every item
that shares it. A renamed slot keeps its material on each item, and is given a number when its new
name is taken. A removed slot leaves its faces with no material on each.

[Scripting.md](Scripting.md#materials) lists the command a script runs for each of these.

Background: [ADR-0321](../adr/scene/0321-materials-openpbr-inputs-fed-by-textures-and-patterns.md),
[ADR-0323](../adr/editor/0323-editor-items-map-a-geometrys-slots-to-materials.md)

### Hierarchy

Any item may be the parent of others, and each item has at most one parent, so the items form a
set of trees. One item can only appear in one place. Geometry appears twice when two mesh items
share one `BRep`.

- **The links.** The scene holds each link, naming both ends by document id. Every link has both
  ends in the scene. `Scene::parent(child, parent)` sets one, and a parent of 0 clears it. It
  refuses an item that is not in the scene, an item as its own parent, and a parent that is
  beneath the child. The graph finds the last two, as links that would make a cycle. It also
  refuses a move that takes a joint from [a figure](#figures) whose slots stand on it, so
  `command::Parent` moves the slots first.
  `Scene::parent(id)`, `children(id)` and `ancestors(id)` read the links. `children(0)` gives the
  items with no parent. Siblings come in the scene's order.
- **The evaluation.** `Scene::evaluate()` finds where every item is. An item's local matrix is its
  placement, after any curve on it, which [Animation.md](Animation.md#evaluating-a-frame) describes.
  A joint's is that placement measured from its rest, which `Pose::stands()` gives. A 2D joint's
  comes from what it inherits, as [2D joints](#2d-joints) describes. Its world matrix is its
  parent's world matrix times its local matrix, and an item with no parent has the identity as its
  parent's. An item that [a constraint](#constraints) poses stands where the constraint puts it
  instead. The result is an `Evaluation`, which gives each item's `Placed`: the parent's world
  matrix, the local matrix and the world matrix. It also gives each item's `Pose`: its placement, a
  joint's rest, a 2D joint's numbers, a camera's lens, a light's emission and the numbers of a
  mesh's deformers and constraints. For a mesh it gives the `Shape` too, as
  [Deformers](#deformers) describes. It is a copy, so an edit made after it shows only in a later
  evaluation.
- **The scene keeps its latest evaluation.** It is kept with its frame, whether it shows the
  pending edits, and the revision it was made at. An evaluation of the same frame, the same way,
  at the same revision is that one again, so the views, the passes and the tools of one frame
  evaluate the scene once. The scene is read and changed on one thread.
- **Only what a change reaches is computed again.** The scene's `Evaluator` keeps two results for
  each item in [a graph](#the-graph): its pose, made from the values it holds and its curves, and
  its `Placed`, made from its pose and its parent's `Placed`. Moving an item computes that item
  and everything beneath it. A new frame computes the keyed items and everything beneath them. A
  rename computes nothing, and neither does an edit of the geometry of a mesh with no deformers.
- **A group of constraints has one result more**, the places of the items they pose. The `Placed` of
  each of those items is made from it, as [Constraints](#constraints) describes.
- **A mesh with deformers has two results more**: its stack at the frame, and its shape. A change to
  its deformers places nothing again. The shape is computed again when the geometry, the stack or
  [anything a deformer reads](#deformers) changes. Moving a mesh that only blend shapes bend
  therefore leaves its shape as it is. Moving one that a skin, a lattice or a wrap bends computes it
  again, since each reads where the mesh is.
- **The results of many frames are kept**, so playing a range again computes nothing.
  [Animation.md](Animation.md#kept-frames) says what an edit drops and how much is kept.
- **The scene tells the evaluator of each item added or removed, each link, each curve and the list
  of constraints.** An item changes without the scene being told, so every evaluation at a new
  revision compares each item's values with those the evaluator last took. `Evaluator::computed()`
  names what the last evaluation computed.
- **The scene finds an item by its id or its document id in a table.** `item(id)` and
  `parent(id)` each look up a table rather than search the items.
- **Every reader takes placement from an evaluation.** The wireframe, the shaded pass, the
  picker, the manipulators, the RIB export and `profile_of()` all do. None of them reads an
  item's own matrix as where it is, or a camera's or a light's own lens or emission. A visitor
  is handed the lens, the emission and a mesh's shape with the placement. A glyph is drawn
  through its world matrix without the scale, through `glyphPlacement()`, so it keeps its size.
- **Composition is the whole matrix.** A child takes its parent's scale as well as its rotation,
  as glTF, USD and RI do. Under a parent that is rotated and scaled unevenly, a child can be
  sheared. `orientation()` takes the rotation out of such a matrix, keeping the x axis.
- **Moving.** A manipulator measures a drag in world space and writes it back into the
  item's parent's space, so an item beneath another moves as the drag says.
  `Scene::uppermost()` leaves out every selected item that is beneath another selected item, so
  an item selected with its parent moves once, with the parent.
- **Removing.** `Scene::remove` takes the item and everything beneath it, at every depth. The
  links among them go too, so adding the items back does not restore the hierarchy.
  `command::Remove` keeps what an undo needs, as [Copying and deleting](#copying-and-deleting) says.
- **Grouping.** Create > Group (`create::group`) gathers the uppermost of the selection beneath
  a new group, through a `command::Group`, and the group becomes the selection. The group goes at
  the mean of the items' origins, with no rotation or scale. When the items all have the same
  parent the group goes beneath it, and has no parent otherwise. Each item's placement changes so
  that it stays where it was in the world. That is exact for an item that keeps its parent's
  space. An item taken from beneath a sheared parent loses the shear. A joint keeps its
  placement and its keys, and its rest changes instead. Undo moves the items back
  to their parents and placements, removes the group, and leaves the items selected.
- **Reparenting.** The properties editor's Parent combo moves one item beneath another, or out
  from under its parent, through `Document::reparent()` and a `command::Parent`. The item's
  placement changes so that it stays where it was in the world, and loses any shear its world
  matrix holds. A joint keeps its placement and its keys, and its rest changes instead. An item
  cannot go beneath itself or anything beneath it. Undo gives it back its
  parent and its placement.

Background: [ADR-0104](../adr/editor/0104-editor-the-scene-evaluates-a-hierarchy-of-items.md)

The four primitives in `api/brep/Primitives.h`, `brep::cube()`, `plane()`, `cylinder()` and
`cone()`, are each one unit across and centred on the origin. Each is geometry, and the mesh
item that holds it places it. The cylinder and the cone are open: they have no cap faces.

Each has a `uv` layer on its corners and no `flat` layer, so every face is flat. The texture
coordinates are laid out as Blender lays out its own primitives, and each face's run the way its
loop does, so a texture is not mirrored seen from outside:

- the cube unfolds into a cross of quarter-unit squares: a column of back, bottom, front and top
  up the middle, with the two sides either side of the front. Squares that touch in the cross
  share an edge of the cube.
- the plane covers the unit square, with u along x and v along -z.
- the cylinder's side is a strip across the top half of the square, where Blender's caps take
  the bottom half. u falls from 1 to 0 as the angle round y rises, so the seam is at angle zero.
- the cone's side is a disc of radius a quarter about (0.25, 0.75), with the apex at its centre,
  where Blender puts the base beside it.

### Joints

A `Joint` places and turns whatever is beneath it. A skeleton is not an item. It is a topmost joint
and every joint beneath it. Any item may be a joint's parent, and a joint may be any item's.

- **The rest.** `rest()` is a `type::Transform` measured in the parent's space: where the joint
  stands when nothing poses it. The joint's placement, and every key of it, is measured from the
  rest, part by part. The translation is added to the rest's along the parent's axes. The rotation
  turns the joint about the axes the rest gives it. The scale multiplies the rest's. A joint whose
  translation and angles are 0 and whose scale is 1 stands at its rest, and a change of the rest
  carries its keys with it. A rest with a scale of zero on an axis is refused, since no placement
  can be measured from it. No curve drives the rest.
- **The bone.** `length()` is how far the bone runs from the joint, zero or more, and `axis()` which
  of the joint's own axes it runs along: x, y or z, either way. A new joint's runs 1 along +x.
  `tip()` is where it ends. A change of either turns nothing.
- **How it is drawn.** A joint is a ball, and a bone from it to each joint beneath it. The bone runs
  past an item of another kind that stands between the two joints. A joint with no shown joint
  beneath it has one bone, to its own `tip()`. The ball is three rings about the joint's own axes,
  and a bone is a thin octahedron. Their sizes follow the bones' lengths in the world. A bone
  belongs to the joint it starts at, which is the one that turns it: it takes that joint's colour,
  and a click on it selects that joint.
- **In front.** A view draws joints over its meshes, on the canvas its handles are on, so a joint
  inside a mesh is seen and picked through it. `view::show::joint_in_front` turns that off, and the
  joints are then drawn and picked by depth, as other items are.
- **The code that draws it.** `view::bone::Figures` makes each joint's `Figure` as a walk passes the
  joints, and `view::bone::draw()` draws one. Both are given a joint's world matrix and tip rather
  than a `Joint`, so any kind of bone can use them. The wireframe and the picker both do.
- **Posing one.** A manipulator moves, turns and scales a joint from where its rest and its pose
  put it. It writes the joint's own numbers, and never the rest.
- **Setting the rest.** [The properties editor](#a-joint-in-the-properties-editor) shows the rest,
  the length and the axis as values that are dragged, typed and chosen.
- **Selecting a skeleton.** Select > Whole Skeleton (`select::skeleton`) selects every joint of the
  skeletons that the selected joints, or the `items` given, are in, and nothing else. A click on a
  joint's icon in [the outliner](#panels) selects it and all beneath it.
- **The base class.** `Bone` holds the length and gives the `tip()`, and is what each kind of joint
  has in common. A visitor is handed either kind as a `Bone`. `Joint` adds the rest and the axis.
  `posed()`, `fromRest()` and `restFor()` in `scene/item/Joint.h` go between a rest, a placement and
  where a joint stands.
- **Reading where a joint is.** A reader takes a joint's world matrix from an evaluation, as it does
  any item's. In the parent's space, `Pose::stands()` is where any item stands and
  `Pose::placement` holds its own numbers. The two differ only for a joint.
- **Making one.** Create > Joint (`create::joint`) makes a joint beneath the one selected joint, at
  the end of its bone, and selects it, so running it again grows a chain. With no one joint selected
  the new one has no parent. A script gives the `parent` by name, an item of any kind or `""` for
  none, and the `translation` of the rest in the parent's space. Left out, that is the end of the
  bone when the parent is a joint, and zeros otherwise. Beneath a [2D joint](#2d-joints) it makes a
  2D joint.
- **Taking the pose as the rest.** `joint::rest` makes the pose that joints show at the current
  frame their rest, through a `command::Rest`. It takes `items`, the selection by default. Each
  joint's own numbers are then those of a joint at rest, and one with no keys stays where it is. An
  edit pending on a keyed number goes into the rest too. `keep_motion` says what a joint with keys
  keeps:
  - false, the default, leaves its keys as they are. They are measured from the new rest, so the
    whole animation is moved, turned and scaled by what the rest took.
  - true measures its keys again, so the joint stands where it stood at each of them. Its
    translation and scale keep their curves' shape. Its three angles are each keyed on every frame
    any of them had a key on, so its rotation can differ between keys.

  It is one change, named `rest`. An item that is not a joint is refused, and so is a joint scaled
  to zero on an axis. Joints that stand at their rest already change nothing.
- **Building a skeleton.** [Chains of joints](#chains-of-joints) has the tool that draws one and the
  commands that change one.
- **Import.** A node of a glTF or USD file that a skin names is read as a joint that rests where the
  file places it, as [Files.md](Files.md) describes.
- **Export.** A joint is written to glTF and USD as a node that names nothing, where its rest and
  its pose put it, with its keys measured in its parent's space. RIB holds its matrix in a block.

Background: [ADR-0334](../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md)

### 2D joints

A `flat::Joint` is a joint of a cut-out figure. It is placed as the engine places a
[rig's joints](../api/Animation.md#cut-out-rigs), and its bone runs along its own +x.

- **Its plane.** A 2D joint lies in the plane z = 0 of a space, which is that of the nearest item
  above it that is not a 2D joint, or the world's. An item of another kind beneath a 2D joint is
  placed as beneath any other, and a 2D joint beneath that item lies in that item's plane.
- **Its figure.** When the item whose plane it lies in is a [figure](#figures), the joint is one of
  that figure's. A 2D joint beneath a group, or beneath nothing, is in no figure. It is placed,
  posed and keyed the same way.
- **Its numbers.** `pose()` is a `flat::Pose`: the joint's own numbers, its rest, and what it
  inherits. Each of the first two is a `flat::Placement`: a translation along x and y, one angle, a
  scale along x and y, and a shear, which is an angle for each axis. Angles are in degrees,
  counter-clockwise with y up. The shear turns the x and y axes on their own, after the angle. An
  angle past half a turn is kept as it is, so one keyed from 0 to 720 turns twice.
- **The rest** applies to each number on its own. Translations add along the parent's axes, angles
  and shears add, and scales multiply. A rest with a scale of zero is refused, and no curve drives
  the rest. `posed()`, `fromRest()` and `restFor()` in `scene/item/flat/Placement.h` go between a
  rest, a joint's own numbers and where it stands.
- **What it inherits** from a 2D joint above it is one of five choices. A joint with no 2D joint
  above it takes the whole of its space, whatever its choice. The translation is always measured in
  the parent's axes.

  | Choice | Taken from the parent |
  |---|---|
  | `normal`, the default | The whole of its transform |
  | `only_translation` | Its place alone |
  | `no_rotation_or_reflection` | All but its turn and any mirroring |
  | `no_scale` | All but its scale |
  | `no_scale_or_reflection` | All but its scale and any mirroring |

  `joint::inherit` sets the choice, named `inherit`, on `items`, the selection by default. A joint
  can move when its choice changes. With `keep_place` true, its rest changes so that it stands where
  it did at the current frame. That is refused beneath a parent scaled to nothing. A choice left out
  is `normal`.
- **Its length** is how far its bone runs. `joint::length` sets the `length` of `items`, the
  selection by default, for joints of either kind. It is one change named `length`, and nothing
  moves. A length below 0 is refused.
- **Its name in the rig.** A file and a clip name a joint by its `rigName()`, which no other joint
  of its figure has. Joints in no figure can share one. It is the item's name, unless the joint has
  a `givenName()`. An item's name is unique in the whole scene, so two figures can each have a
  `root` only by names given for the rig. `joint::rig_name` gives the 2D joint `item` the name
  `name`, and an empty one takes it away. A name another joint of the figure has gains a number, as
  an item's does. A new parent or a document can put a joint into a figure that has its name, and
  its name then gains a number too. An item that names its joint in the rig is not renamed to a name
  the rig has.
- **Placed by an evaluation.** `Placed::flat` holds the world matrix of the figure's space and the
  joint's matrix in it. `flat::compose()` makes that matrix from the parent's, through
  `rig::compose()`, and `flat::localise()` takes it apart again. Many placements give one matrix, so
  `localise()` is given the placement the joint had. It returns the nearest angle, with the same
  axis mirrored and the same shear of x.
- **Making one.** Create > 2D Joint (`create::joint_2d`) makes one as `create::joint` makes a joint.
  It is how the first of a chain is made. What either command makes beneath a 2D joint is a 2D
  joint. A `translation` whose z is not 0 is refused.
- **Moving one to another parent**, or into a group, changes its rest and leaves its own numbers and
  its keys. It stays exactly where it was, whatever its new parent's shear, when it lies in the same
  plane as before. In another plane it keeps what lies in that plane. Beneath a parent scaled to
  nothing it keeps its rest. A group made of items of one parent with a 2D joint among them is
  placed at z = 0, so the joint stays in its plane. A joint that a figure's slots stand on, or that
  is above one, cannot leave for a group or for no figure, and the refusal names the slots. To
  another figure it takes [its slots](#figures) along.
- **Taking the pose as the rest.** `joint::rest` takes 2D joints as it takes others. With
  `keep_motion` a 2D joint moves as it did at every frame, between its keys too.
- **Posing one in a view.** A manipulator moves, turns and scales a 2D joint in its figure's plane,
  and offers no handle that would take it out, as
  [Picking and manipulators](PickingAndManipulators.md#a-2d-joint) describes. It writes the joint's
  own numbers, and never the rest.
- **What does not act on one.** A rotation order is refused, since it has one angle. A render draws
  nothing for one.
- **Export.** A joint of a figure is part of [its rig](Files.md#figures-in-an-export) in glTF. Any
  other 2D joint, and each one in USD, is written as a node in the plane z = 0, and to RIB as a
  block. A node holds no shear and inherits the whole of its parent, so a joint that is sheared or
  that inherits less is noted and can stand elsewhere in the file.

Background: [ADR-0332](../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md)

### Chains of joints

A chain is drawn with [a tool](PickingAndManipulators.md#drawing-joints), and changed by the
commands below. Each acts on joints of both kinds, is one change, and is named by what it does. The
functions are in `src/command/chain/`.

**What follows a joint stays.** A command that moves a joint changes its rest, and leaves its own
numbers and its keys. Everything that follows the joint is given a new bind, measured from where the
joint now stands. That is each skin of a mesh, and each slot and each mesh bound to a 2D joint. A
bound mesh is shown exactly where it was, in whatever pose the skeleton is, and the joint moves it
from there. `command::chain::Stay` does this for every command here.

At another frame, a mesh whose joint is keyed can be shown elsewhere than before, since the joint
now turns it about another place.

| Command | What it does |
|---|---|
| `joint::insert` | Puts a joint between `item` and the joint above it, `at` a share of the way down, a half when left out. The bones meet at it. |
| `joint::remove` | Takes `items` away. What was beneath one goes beneath its parent and stays, and what followed it follows the nearest joint above. A constraint that poses one goes with it. |
| `joint::connect` | Puts `item` beneath the joint `to`, where it stands. With `to_tip`, it moves to the end of that joint's bone, with what is beneath it. |
| `joint::orient` | Turns each of `items` so that its bone runs to the joint beneath it, and is as long. |
| `joint::mirror` | Makes the other side of `items` and all beneath them, `across` x, y or z. |
| `joint::move` | Moves `items` by a `translation` and a `rotation` in the world. What is beneath them stays, unless `beneath` is true. |
| `joint::to_rest` | Returns `items` to their rest pose. |
| `joint::to_bind` | Returns `items` to where they stood when a mesh was bound to them. |

The `items` left out are the selected joints. The `item` left out of `joint::insert` is the one
selected joint, or the lower of two. Of the two joints selected for `joint::connect`, the later in
the scene goes beneath the earlier. With `whole`, a command that takes it acts on each joint's whole
skeleton.

- **Inserting** leaves the motion as it was. The new joint has the turn of the one above it, and the
  lower one is measured from it with its own numbers unchanged.
- **Removing** a topmost joint that a skin follows leaves its group following nothing. When a mesh
  of a figure is bound to both joints, the one that stays has the weights of both.
- **Connecting** a joint beneath itself or one of its own is refused.
- **Turning along the bone** takes the smallest turn that does it, so the other two axes stay as
  near as they can. A joint with several joints beneath it aims at the first. A joint with none runs
  the way the joint above it does, and keeps its length. `axis` chooses which axis runs along the
  bone, and each joint keeps its own when it is left out.
- **Mirroring** is across the plane through the middle of the skeleton's space, which is that of the
  item the topmost joint is beneath, or the world's.
  - The names are turned from one side to the other, as `L` and `R` or `left` and `right` in them
    say. A name that is taken gains a number.
  - The new joints are at their rest and have no keys, whatever pose the others are in. The same
    turns of a joint and of its image pose the two as images of each other.
  - An image goes beneath the image of its parent where there is one, and otherwise beneath the
    parent itself. Items that are not joints are not copied, and no skin follows the new joints.
- **Moving joints with a manipulator** does what `joint::move` does while `joint::move_alone` is on
  and only joints are selected. Such a drag sets no key.
- **Returning to a pose** changes the joints' own numbers and no rest. It is keyed while auto key is
  on, as a drag of a manipulator is. `joint::to_bind` reads where each joint stood from the skins
  that follow it. When two of them differ, the command asks for a `mesh`, whose skin it then reads.
  A joint that no skin follows is refused by name. With `whole`, it is passed over.

**A 2D joint** stays in its figure's plane.

- `joint::move` takes the part of a translation in the plane, and the turn about its z.
- `joint::orient` aims its +x, and refuses any other axis.
- `joint::mirror` is across x or y of the figure. Every bone still runs along +x, so the opposite
  turn poses the image. The slots are not copied.
- `joint::connect` keeps a joint that slots stand on in its figure.
- `joint::to_bind` is refused, since the bind pose of a figure is its rest.

Background: [ADR-0334](../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md)

### Constraints

A constraint poses items from where other items are, such as a leg from where its foot is to stand.
The scene holds its constraints in one ordered list, a `constraint::List`, whatever kinds of item
they pose. The list's order is the order they are to be solved in, so a later one starts from what
an earlier one left.

- **A constraint** is a `constraint::Constraint`: an id, a name no other constraint of the scene
  has, a kind, a switch, and a number for each setting of its kind. It names by document id the
  items it poses, its target and its pole. Its id comes from the scene's next document id, so it is
  never reused. One that is off keeps its place, its numbers and its curves.
- **A kind** is a class derived from `constraint::Kind`. It names itself and its settings, each with
  an initial value and a range, and says what a constraint of it can pose. `constraint::kinds()`
  lists the three:

  | Kind | Poses | Pole | Settings |
  |---|---|---|---|
  | `ik` | Joints that are a chain, each beneath the one before | Yes | `weight` and `softness`, from 0 to 1 |
  | `aim` | One item | Yes | `weight`, and the directions `axis` and `up`, each of `.x`, `.y` and `.z` |
  | `parent` | One item or more | No | `weight`, `weight.rotation`, and `weight.translation` and `weight.scale` for each axis, from 0 to 1. `offset.translation`, `offset.rotation` in degrees and `offset.scale`, for each axis |

- **The numbers are properties of the first item it poses.** Each has a path there, as
  [Animation.md](Animation.md#what-is-keyed) gives, so a curve, a pending edit and auto key work on
  it as on any number of the item. `Item::constraints()` holds them with their ranges, and an
  evaluation holds each within its range. When another item becomes the first, the numbers go to it
  with their curves and the edits pending on them.
- **`Scene::constraints(list)` gives the scene its constraints.** It refuses a list that breaks a
  rule and leaves the scene as it was. `Scene::constrainable()` gives the reason, which names the
  items. The rules are in `constraint::Rules`:
  - Each item it poses is in the scene, and is there once.
  - It does not follow an item it poses, nor one beneath it. That is so of its target and its pole.
  - The joints of a chain are in order, each beneath the one before. Other items can be between
    them.
  - Where an item it follows is does not depend on an item it poses, through any number of parents
    and other constraints. One that is off counts, since it can be turned on. No deformer can be in
    such a circle, since nothing is placed from a mesh's shape.
  - It neither poses nor follows a 2D joint.
  - Each number is there, and within its range.
- **`constraint::Order` finds what is solved too early**: a constraint that reads what a later one
  writes. It also gives an order that has none, and leaves the constraints with no order between
  them as they are listed. One that is off counts.
- **A target or a pole that is not in the scene is allowed.** The constraint is then idle. It
  follows the item again when an undo puts the item back.
- **A parent that would break a rule is refused**, with the same reason. `Scene::parentable()` asks
  first. A group is refused when it would take a joint out of a chain.
- **An item that goes takes the constraints that pose it**, as
  [Copying and deleting](#copying-and-deleting) describes.
- **A change is a command**, which [CommandsAndUndo.md](CommandsAndUndo.md) describes. The commands
  a script runs are in [Scripting.md](Scripting.md#constraints).

**Where the items are.** `Scene::evaluate()` solves the constraints, so the views, the picker, a
render and the preview of a game all show the solved places.

- **`Evaluation::placed()` is the solved place, and `pose()` is the item's own values.** A
  constraint changes no value of an item. `Placed::solved` holds where constraints made the item
  stand in its parent's space, and nothing when none poses it. `Evaluation::stands()` gives that, or
  `Pose::stands()` for an item with none. A reader that asks where an item is takes one of these,
  and never `Pose::stands()`.
- **A constraint that is off, idle or of no weight changes nothing**, to the bit.
- **A group is solved at once.** Two constraints are in one group when one poses an item that the
  other poses or reads, or an item above such a one. `evaluation::groupsOf()` finds the groups when
  the list, a parent or an item changes. Two that only read the same item are in two groups. A
  change to an item computes its own group again, and no other. Groups are solved on threads, as any
  other node is.
- **`node::SolveNode` solves one.** It makes an `animation::Skeleton` of the items the group moves,
  with what stands between them, and of those it reads. An item that nothing in the group moves is
  a joint with no parent, at its world matrix. The engine's constraints then run on it in order.
  `constraint::Kind::solver()` makes each one, with its numbers at the frame. An `ik` of one joint
  or two is the engine's `Ik`, and a longer one its `ChainIk`. An `aim` is its `Ik` on one joint,
  and a `parent` its `Transform`. A chain's tip is the end of its last joint's bone.
- **A parent's shear is kept**, since an item the group only reads is put at its matrix. What each
  constraint does is the engine's, as [Animation.md](../api/Animation.md) describes.

**Editing a posed item changes its own values.** They show as far as the weight lets them.

- **A manipulator's handles are where the item is shown.** A drag adds to the item's own values what
  it would add with no constraint. The status bar says `Posed by` and the names of the constraints,
  when the item alone is selected.
- **An item placed in the scene's space** beneath a posed one ends where the values say.
- **Parenting and grouping** keep an item's own place in the world rather than the one shown, so the
  constraint gives what it gave.
- **A change to a rig works on the items' own places**, which `evaluation::unsolved()` gives. A
  joint moved alone, oriented or connected therefore changes its rest whatever poses it.
- **An export writes the items' own values and keys**, and no constraint. A mesh it bakes has the
  shape that is shown.

**A mirrored chain takes its constraints along.** `joint::mirror` makes the mirror image of each
constraint that poses only joints it mirrors. The image comes straight after its original, and the
side in its name is turned.

- It poses the images of the joints. It follows the image of what the original follows, when that
  was mirrored too. Otherwise it follows the item of the same kind whose name has the other side,
  such as `Goal.R` for `Goal.L`, and the same item as the original when there is none.
- It has the numbers of the original and no keys. An aim's directions and a parent's offset are
  mirrored, so the images are posed as the mirror image.

Background: [ADR-0361](../adr/editor/0361-editor-constraints-are-one-ordered-list-in-the-scene.md)

### Figures

A `flat::Figure` is a cut-out figure. Its joints are the 2D joints beneath it with nothing but 2D
joints between, and they lie in its plane. A rig has them in the scene's order, but each after its
parent. `scene::figureWith()` finds the figure an item is in. The
rest of it is a `flat::Setup`: its slots, their attachments and its skins. `Figure::setup()` gives
it, and `Scene::setup()` puts another in its place.

- **Every record has a document id and a name.** The scene gives the ids from the same count as an
  item's, and never gives one twice. `Figure::revisionOf(id)` moves when that record changes, and
  any change moves the figure's own revision.
- **A slot** stands on one joint and shows one attachment, or none. It holds what it shows at rest,
  its colour, an optional dark colour and a blend mode: `normal`, `additive`, `multiply` or
  `screen`. Slot names are unique in the figure.
- **The setup draw order** is the order of the slots in the list, the back first.
- **An attachment** belongs to one slot. A `flat::Region` is a rectangle that shows an image. It has
  a translation, an angle, a scale and a size in its joint's space, and a colour. It can hold a
  sequence of images, of which it shows one at rest. The others are
  [meshes](#meshes-of-a-figure) and [what has no image](#clips-boxes-points-and-paths).
- **A skin** is a set of the figure's attachments. The first is the default skin, which every figure
  has. A slot shows an attachment by name, and the skin says which attachment has the name. Two
  attachments of a slot can share a name when no skin holds both.
  [Skins of a figure](#skins-of-a-figure) has the rest.
- **The light switch**, `Figure::lit()`, is whether the scene's lights light the figure in a render.
  It is off for a new figure. The properties editor's Lit by the Scene and the command
  `figure::lit` change it, as one step of the history. An import sets it as the file has it.
- **A setup that does not agree is refused**, and the reason names the record. A slot's joint has to
  be one of the figure's, an image has to be in the scene, and the name a slot shows has to be one
  that some skin gives it. `Setup::check()` holds every rule.
- **A joint keeps its slots.** Removing a joint from the scene takes out the slots on it, their
  attachments and what the skins hold of them. A joint that slots stand on, that a mesh is bound to,
  that a skin owns, or that is above such a joint, can go to another figure, and nowhere else. The
  slots on it and beneath it go along, to the front of that figure's draw order and into its default
  skin, with new names where theirs are taken. One whose attachments another skin of the old figure
  holds stays, and so does one that such a skin owns. The refusal names the skin. `scene::cutOff()`
  names the slots and the skins that a move would cut off.
- **`scene/Slots.h` moves slots about.** `slotsOf()` takes some of a setup's slots with their
  attachments, and `slotsOn()` those on some joints with what the skins own of these. `renumbered()`
  gives them new ids, and `join()` puts them into another setup.
- **Export.** A figure is written to glTF as a cut-out rig, as
  [Files.md](Files.md#figures-in-an-export) describes. USD has [a mesh for each part it
  shows](Files.md#figures-as-meshes), beside the nodes of its joints. RIB has [a mesh for each
  part](Files.md#rib-export) too, as it stands at the frame written.

#### A figure from a painted file

`create::figure_from_psd` makes a figure from a layered PSD or PSB. `scene::exchange::painted` takes
the layers from what the reader gives, `Document::createFigureFrom()` puts their pixels in the
project, and a `command::Import` adds the figure and the file's record as one step of the history.

- **One joint, `root`, carries every slot.** The middle of the canvas is at the joint.
- **Each layer has a slot and a region**, named after it. A name that is taken gets a number. The
  slots are in the painting's order. The region is at the layer's place on the canvas, and as large
  as the layer at the file's pixels to a unit. [Tags](#tags-in-a-layers-name) in the layer's name
  change this.
- **A hidden layer has a slot that shows nothing**, and a layer in a hidden group is hidden.
- **The opacity goes to the region's colour**, as its alpha. It is the layer's times that of each
  group it is in. The slot's colour stays white.
- **The masks are part of the image.** The alpha of the layer's PNG has the layer's mask and those
  of its groups. A mask that is turned off in the file does nothing.
- **The blend mode is the slot's.** Linear Dodge (Add) is `additive`. A mode that no slot has
  becomes `normal`.
- **What the figure does not show is in the console** and the log, by the name of the layer or the
  group. It can be a blend mode that no slot has, a clipping group, layer effects, or a group that
  blends as a whole. A layer without pixels, such as an adjustment layer, is left out, and is named
  too. The command's message counts these.
- **The file has one record**, with a part for each layer. While a figure shows any of them, the
  command refuses the file. Once none does, the command puts the new layers in place of the old ones
  in the record. The record keeps its name and its other parts.
- **A view shows what Photoshop and Krita do**, because all blend displayed values. moya blends
  linear light, so a layer that is partly clear, multiplied or screened looks different in a render.
  GIMP blends the layers of its own documents in linear light too. A layer of one that is partly
  clear therefore looks different in a view from what GIMP shows.

[Files.md](Files.md#layers-of-painted-files) describes the PNGs.

##### Tags in a layer's name

A tag is a word in square brackets in the name of a layer or a group, as in `hand [slot:left arm]`.
It can be anywhere in the name, in upper or lower case. A tag on a group applies to every layer in
the group. When two slot tags or two skin tags apply to a layer, the nearest one counts, and the
layer's own is the nearest.

| Tag | What it does |
|---|---|
| `[slot:name]` | Puts the layers in the slot of that name |
| `[skin:name]` | Puts the layers in the skin of that name. `default` is the default skin |
| `[mesh]` | Makes each layer a mesh |
| `[ignore]` | Leaves the layers out, and says nothing of them |

`[slot]` and `[skin]` without a name take the name of the layer or the group they are on. The
attachment, the slot and the image's part have the layer's name without its tags. The part's layer
keeps the whole name. Brackets with any other word in them are part of the name, and that includes
Spine's other tags.

- **Attachments.** A slot has an attachment for each layer in it, named after the layer.
- **What a slot shows.** It shows its frontmost layer that is visible in the file, or nothing. The
  slot has that layer's place in the draw order and its blend mode.
- **Which layers replace each other.** Layers of one name in different skins share a slot, and so do
  a layer in a skin and one of the same name in none. With a slot tag, the layers of two skins
  replace each other when they have the same name as well as the same slot.
- **The skin worn.** The figure wears the skin of the rearmost visible layer that is in a skin, or
  the default one. An artist therefore hides the group of every skin but one, and the figure looks
  as the file does.
- **A skin that was hidden.** Its layers show once it is worn, except those that are hidden within
  its group.
- **The mesh** follows the outline of the layer's paint, as
  [`outline::trace()`](../api/Images.md#outlines) gives it with its own settings, and has no points
  inside. An island of fewer than 16 pixels is left out. A layer that cannot be traced has a region.
  `[mesh:name]` makes a mesh too, and does not link it to another.

The console names each visible layer that the figure does not show, and each skin with visible
layers that is not worn. It also names a layer whose blend mode is not its slot's, and a tag that
could not be followed.

`painted::Tags` reads a name, `painted::layersOf()` applies the tags of the groups, and
`painted::Arrangement` chooses the slots and the skins.

##### Reading a painted file again

`image::read_again` reads the painted file of an image's record again, as one step of the history.
The poses, the keys and what the artist moved stay. `Document::readAgain()` joins the steps, which
are in `scene::exchange::painted::again`, and a `command::image::Reread` holds the result. While the
editor is open, the console says when a painted file changes on disk.

**How a layer finds its part.** Four passes run in this order. Each looks only at the layers and the
parts that the ones before it left. Names are compared whole, with their tags.

1. A layer takes the part with its id and its name.
2. It takes the part with its name, where only one layer and one part have it.
3. It takes the part with the same paint, where only one layer and one part have it. The clear
   pixels around the paint do not count, so a layer that moved is still found.
4. It takes the part with its id. One layer and one part have to be left. No layer matched by its
   name alone may have another id than its part had.

A layer that finds no part is new. The console names each layer matched by its paint or by its id
alone. A program can give a deleted layer's id to a new layer, so a match by the id alone can be
wrong.

**What a matched layer changes.** The part takes the layer's pixels, its name and its id. It keeps
its own id and its own name. The attachments, the slots and the skins that show it stay as the
artist left them. The layer's tags, opacity, blend mode and visibility are not read again, and
neither is its place in the order.

**The frame** is the rectangle of the painting that a part's image covers. A read makes it larger
where the layer reaches past it, and never smaller. When it grows, `again::follow()` keeps the paint
in place on the figure:

- A region is made larger and is moved, by its own angle and scale.
- A mesh gets other UVs, and its points stay.
- An attachment follows the image it shows at rest, and a linked mesh follows its source. Another
  image on the same shape is stretched if it did not grow alike, and the console names the
  attachment.
- A layer that moved in the painting gets a frame that covers both places, and the figure shows the
  move.
- Places are measured from the top left corner of the canvas. A canvas that grew to the left or at
  the top therefore moves every layer. The console says when the canvas has another size.

**A new layer** gets a part. The figure that shows the most of the file's layers shows it too, and
each other figure that shows as many. `again::Newcomers` gives it a place there:

- Its [tags](#tags-in-a-layers-name) choose its slot and its skin. Without a slot tag it goes in the
  slot of its name, when its skin has nothing of that name there. It can thus replace a layer of
  another skin.
- Any other new layer gets a slot of its own, directly in front of the slot of the nearest layer
  behind it in the painting. With none behind, the slot goes directly behind that of the nearest
  layer in front.
- The new slot stands on that layer's joint. The new layer lies beside that layer as it does in the
  painting, wherever the artist has moved or turned it.
- A new slot shows the layer when the painting does. A slot that the figure had shows what it did,
  and the console names the new layer that does not show.

**A layer that is gone** leaves its part marked as missing, with its last picture and what shows it.
A later read can match the part again when the layer is back. A layer that is now tagged `[ignore]`
counts as gone.

A file that cannot be read, or that has no layer with pixels, is refused and changes nothing. A
layer that moved so far that its frame would have more than 268 million pixels is refused too.

**Matching a layer by hand.** `Document::matchLayer()` and `Document::splitLayer()` read the file
again with one match corrected, and `again::ByHand` corrects it. A layer is named by the part that
has it, because two layers can share a name and no two parts do. A layer that no part has gets one
when the file is read again.

- **A part takes the layer of another part.** It keeps its id, its name and what shows it, and its
  frame grows as at any read. When the file has a layer for it already, the two parts trade theirs.
- **The other part is left without a layer** when there is none to trade. It is taken out when an
  earlier read added it after the figures showed the first part, and each figure that shows it shows
  the first part too. Each region of it goes, and its slot if nothing else is in it. The console
  names them. Otherwise the part is marked missing, and stays as the artist left it.
- **A layer can also be split from its part.** It is then new, and the part is marked missing with
  the picture it has. To keep the picture from before a wrong match, undo the read and split the
  layer then.
- **A later read keeps the choice.** The part left without a layer has no id, and no name that a
  layer of the file has. Where its layer had its name, the name is followed by "(replaced)".

#### Skins of a figure

A figure has any number of skins and wears one, `Setup::worn`. The document saves the choice, so two
figures of one rig can wear different skins. The default skin is worn when no other is.

- **What a slot shows.** The skin worn gives the attachment of the name the slot shows. Where it has
  none of that name, the default skin gives its own. This is the engine's rule. A skin can thus
  replace one sleeve and leave the rest of the figure as it is.
- **An attachment can be in several skins**, and a change to it shows in each. A skin that needs an
  image of its own on a shared mesh holds a [linked mesh](#meshes-of-a-figure).
- **A skin can own joints.** A joint that some skin owns is there only while the figure wears one
  that does. While it is left out, so is all beneath it: its bones, its parts and any item that
  hangs from it. `Setup::leftOut()` gives the joints, and `Scene::shown()` and a walk of what is
  shown leave them out of the views and the renders. A joint no skin owns is always there.
- **Which region a name means.** A command takes the one the figure shows, and then the one of the
  earliest skin. It can name the skin to look in. A new attachment goes into the default skin unless
  another is named. Its name is made unique among those it shares a skin with, so another skin can
  have the same name.

`command/figure/Skins.h` holds the functions that change them.

- **The default skin stays first.** It can be renamed, and is not removed or moved. `reorderSkin()`
  orders the others.
- **`duplicateSkin()`** gives the copy the same attachments and joints, and not copies of them.
- **`putInSkin()`** is refused when the skin has another attachment of that name in the slot.
  **`takeFromSkin()`** is refused for the last skin that holds an attachment, since nothing could
  show it then.
- **`removeSkin()`** takes out the attachments no other skin holds, with the meshes linked to them.
  The joints it alone owned are there with every skin. A figure that wore it wears the default one.
  The message names what went.
- **`ownJoints()`** and **`disownJoints()`** change which joints a skin owns.

A figure's copy wears the copy of its skin. A copied joint is owned as its original is.

#### Chosen slots

A slot of a figure is no item, so it is chosen apart from the scene's selection.
`selection::ChosenSlots` holds the chosen slots, and `app::Tools` has the one that the outliner, the
select tool and the commands share. It is not saved, and it is no part of the history.

- A chosen slot goes with its joint. Choosing one selects the joint, and a slot whose joint is no
  longer selected is let go.
- A click on a part in a view chooses the part's slot, as a click on its row does. A click on
  anything else chooses none.
- While Shift is held, a click adds a slot or lets it go. The joint stays selected while another
  chosen slot stands on it.
- An attachment can be chosen with its slot, by a click on its row.
- A command left without a `slot` acts on the chosen one, and one left without a `region` on the
  attachment chosen with it. With several slots chosen, such a command is refused. The commands
  that [move slots in the draw order](#the-draw-order-view) take every chosen slot.
- Edit > Delete and Edit > Duplicate act on the chosen slots, and not on their joints, as
  [Copying and deleting](#copying-and-deleting) says. Every other command of items acts on the
  joint. Edit > Hide and Edit > Isolate set what the views show and change no figure. A slot is
  hidden by showing nothing, which is part of the figure and is exported.
- A deleted slot is no longer chosen, and its joint stays selected. An undo of the deletion brings
  the slot back chosen, unless its joint was deselected in between.
- The Delete key alone deletes the chosen slots too. Over a timeline editor that has chosen keys, it
  deletes those. A field that is being typed in keeps the key. With no slot chosen, the key deletes
  no item. `PanelSet::slotKey()` decides this.

#### Meshes of a figure

An attachment can be a mesh that bends with the figure's joints. A `flat::Mesh` holds a
`brep::BRep`, the same geometry a mesh item has, with its images, its colour and its binds.

- **The geometry** gives the points, the UVs and the weights, each where [Meshes](#meshes) has it.
  Every point lies in the plane z = 0, in the space of the slot's joint. The edges the artist
  set are marked by the attribute `fixed_edge`. Points can lie in one place and stay apart, as the
  lips of a closed mouth do. `Meshes.h` makes the geometry with `brep::build::Options::weld` off.
- **A bind** ties one of the geometry's weight groups to a joint of the figure. Its matrix takes a
  point to that joint's space as the joint stood when it was bound. A point goes where the joints
  it is weighed to take it, and its weights are scaled to sum to one. A point in no bound group
  follows the slot's joint, and so does the whole of a mesh with no binds.
- **A linked mesh**, a `flat::LinkedMesh`, takes the geometry, the weights and the binds of another
  mesh of the figure, its source. It has images and a colour of its own. A change to the source
  shows in it at once. One whose source has no binds starts where the source rests and moves with
  its own slot. The source is a mesh and never a linked one.
- **A weld** makes two meshes bend as one where they meet, as [Welds](#welds) describes. One of the
  two holds it, with the id of the other, its source.
- **Its points and edges** are parts of the figure, which the views show, pick and move, as
  [Component selection](PickingAndManipulators.md#component-selection) describes. A linked mesh has
  none of its own and shows its source's.
- **A mesh is refused** without geometry, faces, UVs or an image, with a point outside the plane or
  with more than 65536 points, which is all the engine's indices reach. A bind has to name a group
  the geometry has and a joint of the figure, each once.
- **A source that goes takes its linked meshes along**, whether its attachment, its slot or its
  joint is removed, and the message names them. An undo brings all of them back.
- **A joint that goes is unbound.** The meshes bound to it lose that bind and keep their weights,
  and the message names them. The points weighed to it alone then follow the slot's joint.
- **A joint does not leave a mesh behind.** A move to another figure is refused when a mesh would be
  bound to the joints of two figures, or linked or welded to a mesh of another. `scene::parted()`
  finds one.
- **A command changes a copy of the geometry**, so an undo puts back the one from before.

**Binding.** `command/figure/Meshes.h` makes and changes the meshes.

- **A region becomes a mesh** with `makeMesh()`. With nothing given it is the region's rectangle in
  two triangles, and looks as the region did. Points given without UVs show what the region shows
  there, and UVs given without points lie where the region shows them.
- **`bindRegion()` binds at the pose shown**, and no point moves. Each point of a mesh that no bound
  group weighs yet is weighed by the joints, as below. Bound again, a mesh keeps its weights and
  takes the new pose. The meshes that [welds](#welds) join to it are bound at the same pose.
- **The joints weigh a point by the mesh's shape.** `mesh::weighByJoints()` does it as a skin does,
  with the distances, the bones and the locked groups that [Automatic weights](#automatic-weights)
  describes. A flat mesh is one layer of cells. The joints are where they stood at the bind, so
  neither the pose shown nor the place of the figure changes the weights.
- **A point that no joint reaches goes to the nearest joint**, and the message counts such points. A
  hat above the joint that moves it is a mesh of them. The nearest is measured in a straight line to
  each joint's own bone, from the joint to its tip, in the space of the points. The joint takes what
  the locked groups leave.
- **`mesh::automatic()` weighs points again** in the same way, and replaces the weights they had. It
  takes the resolution, the falloff and the locked groups. The message names the joints outside the
  mesh too. It is refused for a linked mesh, and for one that is bound to no joint.
- **Meshes that welds join are weighed as one.** A joint reaches the points of each through the
  others, so the halves of a sleeve have the weights the whole sleeve would. A bind weighs the
  points of all of them that no joint weighs. `mesh::automatic()` changes only the mesh it is given,
  and leaves out the points a weld holds. Each mesh keeps to the joints it is bound to.
- **`weighRegion()` sets the weight** of points for one joint. The other joints of each point share
  what is left, unless it is told not to normalize.
- **A slot that moves to another joint in place** keeps its meshes where they are, whatever shear
  that needs. It is refused when a linked mesh with no binds has its source on another slot, since
  one of the two would move.

**Tracing and editing.** `command/figure/mesh/` traces a mesh and changes its points and edges, and
the [commands](Scripting.md#meshes-of-a-figure) call it.

- **`mesh::trace()` follows the paint** of the image shown at rest.
  `scene::figure::mesh::retrace()` does it, and makes the mesh of a layer tagged `[mesh]` too. A
  region becomes a mesh that shows each part of the image where the region did. A mesh traced again
  keeps its binds and takes its weights and blend shapes from the nearest places on the old one. It
  loses its fixed edges. The message says so, and says when specks of paint are left out.
- **The edits** are those of `flat/Edit.h`. A point that stays keeps its weights and blend shapes.
  `mesh::movePoints()` takes the image along with the points, or moves them over it.
  `mesh::drawEdge()` adds a point and fixes an edge to it in one change.
  [A tool](PickingAndManipulators.md#editing-a-figures-mesh) makes these edits in the views.
- **A linked mesh is refused**, and the message names its source. It follows every edit of the
  source.
- **The points an edit adds are selected** after it. After a trace or a removal nothing is. An undo
  selects what was selected before.
- **`scene::figure::pixelsOf()`** reads the pixels of one part of an image file, for a trace.

**The engine's copy of a mesh.** `scene/figure/Shape.h` gives the engine a mesh as vertices,
triangles and influences. A point with several UVs is several vertices to it. A UV's v runs up from
the bottom of an image in the geometry, and down from the top in the engine. A
[target](#blend-shapes) of the geometry is a target of the engine's mesh, under its name.

##### Welds

A `flat::Mesh::Weld` names a source, which is another mesh of the figure, and a distance. Every
point of the mesh that lies on the source, or within the distance of it, is held. It has the weights
of the nearest place on the source. Both meshes keep ordinary weights, so a weld makes no difference
to what draws or exports a mesh.

- **`mesh::weld()` adds a weld or changes its distance**, and `mesh::unweld()` takes one away and
  leaves the weights. Both are in `command/figure/mesh/Weld.h`. The distance is in the space of
  the mesh's points. A new weld's is a hundredth of the mesh's longest side when none is given.
- **Groups are matched by the joints they follow.** The mesh is bound to a joint of the source that
  weighs a held point, as the joint stood at the source's bind. It gets a weight group of its own
  for it. A held point keeps its weights in a group that follows no joint.
- **The meshes meet where they were at the bind**, by the joints both are bound to. A weld is
  refused when they have no joint in common, and when those joints put them in different places.
  Bind both at one pose to weld them.
- **Welds make no loop.** A mesh can have several sources, and a source can have sources too. The
  first weld that reaches a point has it. A linked mesh has no weld. As a source, it stands for its
  own source.
- **Every change applies the welds again.** `figure::Change::make()` does it after the change, the
  sources first, for each mesh that the change reaches. A trace, an added point and a new weight on
  either mesh therefore leave the seam closed. A change made in another way has to call
  `mesh::applyWelds()` itself. A drag of points does at each of its moves, from the weights at its
  start. The commands that move, remove and connect joints do, and so does a painted file that is
  read again.
- **`mesh::joined()` finds the meshes that are treated as one.** They are those joined by welds that
  hold a point, directly or through others. It gives the matrix that takes the points of each to
  those of the mesh asked about.
- **A bind of one binds them all at the same pose**, by `mesh::rebindWelded()`. Each keeps the
  joints it has, and a mesh with none stays unbound. A mesh the weld holds points of is bound where
  the two meet, so the seam is closed though the joints are posed. Where the welds would hold more
  points with every mesh where its slot stands, they are all bound there. The message names the
  others whose binds changed.
- **A joint that goes** gives its weights to the joint above it. A mesh bound to the first alone is
  bound to the other as the mesh it is joined to is, so the two stay together at any pose.
- **A command that weighs points changes the mesh it names.** It leaves the held points out, and its
  message names the source. Given held points alone, it is refused. `mesh::freeOf()` tells them
  apart. Only [a stroke of the brush](#changing-weights-in-the-editor) paints every mesh it reaches.
- **A weld whose meshes are no longer bound at one pose** holds no point, and the message says so.
  It holds them again once both are bound at one pose, which a bind of either does. Bind where they
  meet, since a pose that parts them leaves no point within the distance. The message says that too.
- **A source that goes takes its weld along.** The mesh keeps its weights, and the message names it.
- **A weld never adds a point.** Its message counts the points on a shared edge that have no partner
  on the other mesh. A bend can leave a thin gap there, which a point added to the other mesh
  closes.
- **A point of the source that no joint weighs** follows the joint of the source's slot. A point it
  gives its weights to follows the joint of its own slot. Weigh the source's points to close the
  seam there.

Background: [ADR-0360](../adr/editor/0360-editor-a-weld-is-a-record-on-the-mesh-that-follows.md)

#### Clips, boxes, points and paths

An attachment can also be one of four kinds that show no image. Their types are in
`scene/item/flat/outline/`, and their points lie in the space of the slot's joint. A slot shows one
as it shows a region, by its name.

- **A clip**, a `Clipping`, is a polygon that shows the parts drawn after it on one side alone,
  inside it or `outside` it. It runs from its own slot to its end slot in the draw order, both
  included, or to the front with no end. Its end is never its own slot. A clip whose end slot is
  removed runs to the front, and the message names it.
- **A bounding box**, a `BoundingBox`, is a polygon that a game tests for a hit.
- **A point**, a `Point`, has a place and an angle, where a game puts something.
- **A path**, a `Path`, is a Bezier curve that joints can be placed along. It is open or closed.
  With `constantSpeed` a distance along it is a true one as the path stands, and otherwise it is
  measured by the lengths in the setup pose.

**Their geometry.** A clip and a box hold a `brep::BRep` of one face with at least three points,
all in the plane, and the face's loop is the order of the points. A path holds an `api/curve` curve.

**Bound to joints.** A clip, a box and a path are bound, weighed and unbound as
[a mesh](#meshes-of-a-figure) is, by the same functions. A clip and a box hold their weights in
their geometry. A path has a list of influences for each control, which is a left handle, a point or
a right handle. A bind and a weight give a point and its two handles the same joints. A bind gives
each point that has no weight yet wholly to the joint whose own bone is nearest it in the figure's
plane. A point attachment is not bound. What the rules above say of a mesh and a joint that goes
holds for these too, and so do a move to another figure and a slot that moves in place. A slot does
not go to another figure without the end slot of a clip it has.

**Making and changing them.** `command/figure/Outlines.h` holds the functions.

- `addClip()`, `addBox()`, `addPoint()` and `addPath()` put one into a slot. A path's handles are
  automatic unless they are given.
- `drawRegion()` gives a clip, a box or a path other points. As many as it has keep the weights of
  the ones in their places. Another number of them unbinds it, and the message says so.
- `endClip()` and `changePath()` set the rest. `placeRegion()` moves and turns a point.

**Numbered across the figure.** `outline/Parts.h` numbers the points of these attachments from zero
across the figure, in the order of the attachments, as a curve item numbers its own. A clip and a
box number theirs as their geometry's vertices. A change that gives a number to another point clears
the figure's component selection.

**Image files.** The scene holds one `image::File` for each image its figures show, in a list of
their own as materials are. It has a UUID, a name no other has, the file's path, its size in pixels
and how many pixels make a unit. It holds no pixels.

- **Its parts** are what an attachment shows. An `image::Part` is the whole image, a rectangle of
  it in pixels from the top left corner, or a layer of a painted file. It has a document id and a
  name. A region names the part by its id, so a file that moves is changed in one place.
- **The path** is relative to the project's directory for a file inside it, and whole for any other.
  `store::entryOf()` makes it and `store::fileOf()` finds the file again. Save As changes the paths
  so that they name the same files from the new project.
- **A layer** is an `image::Layer`: its id and its name in the painted file, its frame, its PNG and
  whether the painted file no longer had it. The frame is the rectangle of the painting the PNG
  covers, and can reach past the canvas. The PNG is
  [a file of the project](Files.md#layers-of-painted-files), and shows the part. A layer that is
  missing keeps its PNG, and what shows it. A region of a layer takes its size from the frame.
- **`Scene::layersNamed()`** is the PNG of every layer the scene has had since it was last cleared.
  Saving and Save As keep all of them for the history.
- **A command that shows an image reads its size.** Each file has one record, however often it is
  shown. The record of an image that nothing shows any more stays in the scene, until
  `image::remove` takes it out.
- **An edit replaces the file's record**, as a material's does. `Scene::add()`, `Scene::replace()`
  and `Scene::removeImage()` change the list, and each moves the scene's revision. A part that a
  region shows cannot be taken out, and `Scene::showing(part)` lists what shows it. The functions of
  `src/command/image/` make each edit as [one undo](CommandsAndUndo.md#undo), and
  [commands](Scripting.md#image-files) run them.

**The engine's rig.** `src/scene/figure/` turns a figure into the `animation::rig::Rig` and
`Pose` that a game plays, as [Animation.md](../api/Animation.md#cut-out-rigs) describes them. It is
the only translation there is. Whatever draws, solves or exports a figure starts from it. It needs
no device.

- **`figure::Source` is all that a rig is made from**: the figure's name and light switch, each
  joint's rest, name, parent, length and inheritance, the setup, and where each image part lies on
  its file. Two equal sources make the same rig. A new field of a figure that its rig holds goes
  into the source.
- **`Translation::of(source)` makes the rig.** The setup pose is the rest of the joints and what the
  slots show at rest. Angles become radians. An image's texture is its file's path as the scene
  holds it, or the path of a layer's PNG, all of which the layer fills. `store::fileOf()` finds
  either. It fails when a record names what is not there, which
  `Scene::setup()` never lets into a scene, or when a figure has more than 65536 joints, slots or
  names of one slot.
- **A `figure::Places` for each kind of record** gives a record's place in the rig from its id, and
  the id from the place. A part the engine draws names its slot by place, for example.
- **`Translation::skin(setup)` is the skin worn**, as an index into the rig's skins. Whatever asks
  the engine for a figure's parts gives it.
- **`Translation::pose(scene, evaluation)` poses it** as an evaluation of any frame has it. The
  joints are where the evaluation puts them, to the last bit. The slots are in their setup state.
  The rig is in the figure's space, and the evaluation's `placed()` of the figure item puts that in
  the world.
- **`figure::Rigs` keeps the rig of each figure**, and makes one again only when its source has
  changed. A new frame, a pose, a key, a move of the figure and another skin worn keep it. A change
  to a rest, a slot, an attachment or an image it shows makes a new one. A new one takes the
  attachments that are as they were from the one before, so a stroke of the brush translates one
  mesh. A reader can keep what it made from a rig while it is given the same pointer.
- **It is not a node of [the graph](#the-graph)**, because no item's place depends on a figure's
  rig. A reader asks for a rig after an evaluation, and an evaluation costs no more for the figures
  in the scene.

#### A figure as surfaces

`figure::Surfaces` in `src/scene/figure/` makes meshes and materials of the parts the engine gives,
for whatever does not draw with the engine's canvas. The renders and the exports all start from it,
so that they show the same thing. It needs no device.

- **It is given each figure as a `figure::Shown`**: the rig, the pose's draw order, the parts of
  `rig::parts()` and the figure's matrix. A part that is hidden is taken out first. All the figures
  are given at each call.
- **A `figure::Surface` is one drawn part.** Its points are in the world and lie in the figure's
  plane. Its UVs are on the whole image, with v running up, and its triangles are in the order the
  engine draws them. It names its figure and its slot.
- **Its `order` is the slot's place in the draw order**, from 0 at the back. The highest number is
  in front from either side, whatever the distances are. Two slots never have one number, and hiding
  one does not change another's.
- **A clip cuts the triangles**, by [the engine's own cut](../api/Animation.md#drawing-a-rig). A
  part it leaves nothing of has no surface, and a polygon the cut refuses leaves the parts whole.
- **`lightless` marks a surface that is seen and lights nothing.** It is set on every part of a
  figure that shows its own colours, and on the additive and screen parts of a lit one. `Rig::lit`
  says which a figure is.
- **A `figure::Look` is the material of a `figure::Paint`**: the image, the colours, the blend mode
  and whether the scene lights it. Parts with equal paints share one look, and so do two figures.
  Its name is made from the paint alone, so it is the same in every run and in every frame of a
  batch.
- **What does not change is the same pointer again.** A joint that turns makes the parts it moves
  again and no material. A reader keeps what it made from a surface or a look while it is given the
  same pointer.

A look is a `material::Material`, so it is written as any other material is.

| Part | In its own colours | Lit by the scene |
|---|---|---|
| Normal | OpenPBR that only emits, cut out by its alpha | OpenPBR that is matte, cut out by its alpha |
| Additive | A thin OpenPBR sheet that emits and passes all | The same |
| Multiply | A thin OpenPBR sheet that passes a tint and emits nothing | The same |
| Screen | A thin OpenPBR sheet that emits and passes a tint | The sum of a matte node and a clear thin one |

- **`Look::blended` is set for every mode but normal.** moya needs [its
  mark](../offline/Materials.md#a-blended-material) on such a material, or the sheet is glass.
- **Colours are mixed as a view mixes them**, from the values an image stores: the two-colour tint
  first, then the slot's colour. The nodes then take the result to linear light. An image that no
  colour tints is read as any sRGB texture.
- **An image's alpha is read as a view reads it.** `Surfaces` is given a function that finds an
  image's file and says whether it is premultiplied. A premultiplied colour is divided by its alpha
  before it becomes light, so a soft edge has no dark fringe. An image the function does not find
  shows as white.
- **What is behind a part is blended with it in linear light**, where a view blends displayed
  values. A glow is therefore weaker in a render, and a soft light edge looks wider.

Background: [ADR-0342](../adr/offline/0342-offline-a-figures-parts-are-ordered-by-number.md),
[ADR-0343](../adr/editor/0343-editor-a-figure-shows-its-own-colours-unless-lit.md),
[ADR-0344](../adr/offline/0344-offline-a-blend-mode-adds-light-and-passes-each-colour.md)

#### Figures in a view

`src/view/figure/` shows the figures. `figure::Figures` holds each figure of the scene as the
engine's parts for its rig and its pose, with the pixels of its images. The drawing, the picker and
the outline of the selection all read it, so a click finds what is drawn. It works the figures out
again only when the scene's revision moves. A figure or a joint hidden from the views is left out.
Each figure is shown in the skin it wears, without the joints that skin leaves out.
A figure with no rig is left out too, and the console says why.

- **The engine draws the parts.** `figure::Pass` gives them to `canvas::Figure`, and the world quads
  draw them where the figure stands. Blend modes, colours, dark colours and clips are therefore a
  game's.
- **One group in depth.** What stands before the figure's plane hides it. It covers what is behind
  its plane, and a mesh or a grid line lying in it. Inside the figure its draw order alone says what
  covers what. Several figures are drawn by how far away their origins are, the farthest first, and
  in the scene's order when that is equal.
- **After the lines.** The parts test depth and do not write it, so they are drawn after the shaded
  surfaces and the scene canvas. A line before the figure stays, and one behind it is covered.
- **What is drawn over them.** The figure's glyph, its bones and the outline of what is selected are
  moved a little toward the eye, by `figure::toward()`. That changes their depth and not their place
  on the screen. The outline is round the parts of a selected joint, and round every part of a
  selected figure. With joints in front the bones are on the handle canvas, as every joint's are.
- **What has no image is traced.** `figure::trace()` draws each clip, box, point and path that a
  slot shows, over the parts, where `rig::outline()` places it. A clip and a box are their polygon,
  a path is its curve, and a point is a cross with an arrow the way it points. One on a selected
  joint or in a selected figure is amber, and shows its points under the Vertex and Handle masks as
  [a curve does](PickingAndManipulators.md). `view::show::figure_outline` leaves them out of a view.
- **`view::show::figure`** leaves the parts out of a view. The bones stay, since they follow
  `view::show::joint`. A rendered view draws the parts under its picture, for
  [their depth](Rendering.md#a-rendered-view), so they are clicked and outlined there too.

**The images** are read as a game reads them, and one marked premultiplied is drawn so.
`figure::Images` reads each file once, and the pass uploads it once for every view.

- **An image that changes is read again.** The renderer looks at each file's time and size twice a
  second. A changed file is read once two looks find it the same, so one still being written is left
  until it is whole. A changed file that cannot be read keeps the picture it had.
- **An image that is missing** leaves its part plain, in the colour of its slot and region. The
  console names the file, once for each version of it.

**Facing a figure.** View > Camera > Face Figure (`view::camera::figure`) looks straight at the
selected figure, or the one a selected joint is in, through an orthographic camera. The figure's y
is up, and its parts fill the view. With nothing of a figure selected it is the only one shown. A
figure that faces +z with its y up is seen in the Front view, and any other in the Perspective view
made orthographic. A saved layout keeps the name of the view and not its place, as for any view.

[Scripting.md](Scripting.md#figures) lists the commands that build a figure.

Background: [ADR-0332](../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md),
[ADR-0338](../adr/editor/0338-editor-a-cut-out-figure-is-an-item-that-holds-its-rig.md),
[ADR-0340](../adr/editor/0340-editor-a-figures-mesh-is-a-geometry-as-a-mesh-items-is.md),
[ADR-0339](../adr/editor/0339-editor-one-record-for-each-image-file-holds-its-parts.md),
[ADR-0355](../adr/editor/0355-editor-each-layer-is-kept-as-a-png-of-the-project.md)

### Copying and deleting

Edit > Duplicate (`edit::duplicate`) and Edit > Delete (`edit::remove`) take the selected items, or
the `items` a script names, with everything beneath them. Each is one step of the history. A script
cannot call a function named `delete`, so the command is `remove`.

- **Chosen slots** are taken in place of their joints. The other selected items are taken with
  them, in the same step: with a cube also selected, the slot and the cube go, and the slot's joint
  stays. To delete the joint, select it with no slot of it chosen, by its own row or its bone.
- **`slots`** names slots in a script, each as its figure's name, a slash and its own, such as
  `"Puppet/arm"`. A line that gives `items`, `slots` or both takes those alone, whatever is chosen.
- **A slot on a joint that is taken**, or beneath an item that is, goes with that item.
- **Copied slots** stand on the joints of their originals, in front of the frontmost of them, and
  become the chosen ones.
- **A copy** goes beneath its original's parent, where the original is, and becomes the selection.
  It holds what the original holds, its curves too. Its geometry is its own, and its deformers have
  ids of their own. Its materials and the image files are the scene's, which it shares.
- **A copied skin** follows the copies of the joints that were copied with its mesh, and the
  originals of the others. A mesh copied with its whole skeleton is then a character of its own.
- **A copied figure** has slots, attachments and skins of its own, and its joints keep their names
  in the rig.
- **A copied joint** takes copies of the slots on it and beneath it, to the front of the figure's
  draw order. A name that is taken gains a number, for a slot and for a joint in the rig.
- **A copied mesh of a figure** has geometry of its own. It is bound to the copies of the joints
  that were copied with it, and to the originals of the others. A linked one is linked to the copy
  of its source, or to the source itself when that was not copied. A welded one is welded in the
  same way. When its source was not copied and it is bound to other joints than the source, it
  loses its weld and keeps its weights.
- **A copied mesh that bends by a lattice** bends by the copy of the lattice when that was copied
  with it, and by the original when it was not. A copied mesh that [wraps](#wraps) another follows
  the copy or the original in the same way.
- **A copied item that a constraint poses** has a copy of the constraint when every item it poses
  was copied. The copy comes straight after its original, with its numbers and its curves. It
  follows the copy of what the original follows, or the original's own target when that was not
  copied.
- **A deleted joint** takes the slots on it and beneath it out of its figure, with their attachments
  and what the skins hold of them. The message counts them, and names
  [the meshes that were linked or bound](#meshes-of-a-figure) to what went.
- **A deleted joint that a skin follows** leaves its weight group with no joint. The weights stay,
  and the message names the skins.
- **A deleted lattice that a mesh bends by** leaves the deformer with none. The deformer stays, and
  bends nothing. The message names it. A deleted mesh that another wraps does the same.
- **A deleted item that a [constraint](#constraints) poses** takes the constraint with it. A
  constraint that only follows the item stays, and is idle. The message names both.
- **An undo of a deletion** puts every item back in its place in the scene's order, with its parent,
  its curves, its slots, what its skins follow and what its deformers bend by. The constraints come
  back in their order, with their curves. Materials and image files stay in the scene all along.

### Deformers

A mesh item holds a `deform::Stack`, an ordered list of deformers. Each moves the points of the
mesh, starting from where the one before it left them. The geometry the item holds keeps the points
the artist gave it, so taking a deformer out loses nothing. `Mesh::deformers()` gives the stack, and
two items that share one geometry each bend it by their own.

- **A deformer** is a `deform::Deformer`: an id, a name no other in its stack has, a kind, a switch,
  and a number for each setting of its kind. One that is off moves nothing, and keeps its place and
  its numbers. Its id comes from the scene's next document id, so it is never reused.
- **A kind** is a class derived from `deform::Kind`. It names itself and its settings, each with an
  initial value and a range. Its `apply()` is given the geometry the item holds, the deformer with
  its numbers at the frame, what the deformer refers to, and the points. It can only change where a
  point is, so a deformer never adds a part or takes one away. What it does depends on nothing else.
- **A deformer can read other items.** `Kind::references()` lists what one reads, each as an item's
  document id and one of its results. A result is the item's world matrix, the shape a mesh shows
  after its own deformers, or the control points of a lattice at the frame. A document id of 0 is
  the deformer's own item. `apply()` is given each result in that order, and nothing for an item the
  scene does not have or whose kind has no such result. The shape is computed again when one of them
  changes. A deformer that is off still refers to what it does when it is on.
- **A kind says what else a deformer of it holds.** The commands, the panels, the document and the
  exports ask it these:

  | Function | Says that a deformer of the kind | Which is in |
  |---|---|---|
  | `binds()` | follows joints | `Deformer::skinning` |
  | `blends()` | adds a target of the geometry | `Deformer::target` |
  | `refers()` | bends by another item, and of which kind | `Deformer::item` |
  | `wraps()` | is bound to the surface of the mesh it names | `Deformer::binding` |

- **`apply()` runs on several threads at once**, for different items and for one item at different
  frames. A kind therefore holds nothing that a call changes.
- **`Scene::kinds()` holds the kinds there are**, by name. `Scene::clear()` keeps them. A new scene
  has four, the [skin](#skins), the [blend shape](#blend-shapes), the [lattice](#lattices) and the
  [wrap](#wraps). A document that holds a deformer of a kind the scene does not have is refused.
- **`Scene::deformers(id, stack)` gives an item its stack.** It takes out the curves of a deformer
  the item no longer has. It refuses a stack that would make the item's shape from itself, through
  any number of other items. `Scene::bendable()` gives the reason, which names those items.
- **Each number can be keyed**, by the path [Animation.md](Animation.md#what-is-keyed) gives. A
  curve can pass its keys between them, so an evaluation holds the number within its setting's
  range.
- **A change is a command**, as [CommandsAndUndo.md](CommandsAndUndo.md) and
  [Scripting.md](Scripting.md#deformers) describe.

**The shape.** `Evaluation::shape(mesh)` is the geometry a mesh item shows, after its deformers,
as an `evaluation::Shape`:

- **With no deformer on, it is the geometry the item holds**, and nothing is copied. An edit made in
  place after the evaluation then shows in it.
- **Otherwise it is a copy with the points moved**, which never changes. Its parts have the same
  numbers, so UVs, colours, creases, slots and a selection stay where they are. It has none of the
  geometry's blend shape targets, and no held shape.
- **Normals follow the points.** Each face with a moved point takes the normal its points give. A
  corner's custom normal is held relative to the faces round it, so it turns with them. A face
  squashed flat keeps the normal it had.
- **It says whose it is and when it changed.** `Shape::source` is the same for the same item's shape
  at every frame, and for every item that shows one geometry as it is. `Shape::revision` differs
  between two shapes of one source that are not the same. What a reader made from a shape is good
  for any other of the same source and revision. A frame that moves no point keeps the revision, and
  a frame shown again has the revision it had.
  A shape [as a game shows it](#skins-as-a-game-shows-them) has a source of its own.

**What reads the shape.** The views, a pick of a whole mesh, the interactive render, the RIB
export and a batch show each mesh's shape. What they keep from one frame to the next, they key by
its source and its revision. The glTF and USD exports write the shape at every frame the deformers
are keyed over, as [Files.md](Files.md#deformed-meshes) describes. Two kinds of code read the
geometry the item holds:

- **An edit.** The commands and the manipulators change the points the artist gave. While a deformed
  mesh's parts are picked, a view draws them where that geometry has them, as
  [Component selection](PickingAndManipulators.md#component-selection) describes.
- **What describes or saves the item.** The panels count its parts and name its slots, and the
  document writes it.

Background: [ADR-0331](../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md)

### Blend shapes

A blend shape is a deformer of the kind `blendshape`, `deform::Blend`. It adds one **target** to the
mesh's points: an offset for each point, times the blend shape's `weight`. The weights of several
blend shapes therefore add. A weight is from -10 to 10, starts at 0, and can be keyed like any
deformer's number.

- **A target belongs to the geometry, and its weight to the item.** Every item that shows the
  geometry can blend with its targets, each by its own weights. `Deformer::target` names the target
  a blend shape adds. One that names none moves nothing.
- **A target is an attribute** on the geometry's points, of the type `Float3`, whose name is
  `target.` and the target's own. The functions in `src/scene/deform/Targets.h` read and change
  them. A document saves targets with the geometry's other attributes.
- **An offset is measured from the points the item holds**, in its own space. Moving a point of the
  geometry moves it in every blended shape too.
- **An edit of the parts carries every target.** A [modelling operation](#modelling-operations)
  gives a new point an offset by the rules it gives any attribute, so the wall of an extruded face
  moves with the face. What the operation says includes how many targets it carried. No operation
  drops one.

Each change below is one `command::blend::Change`, done by `Document::deform()`.
[Scripting.md](Scripting.md#blend-shapes) has the commands, and Modify > Blend Shape the first
three:

- **`hold()` holds the shape** of a geometry before an edit. It is where every point is, kept as the
  attribute `held shape`, so a document saves it and an edit of the parts carries it. A geometry
  holds one shape, and holding again replaces it. `release()` lets go of it, and the points stay
  where they are.
- **`add()` makes a target of the edit** since the shape was held. The points go back to the held
  shape, and the item is given a blend shape with a weight of 1. It therefore looks as it did. Any
  other item that shows the geometry loses the edit until it blends with the target.
- **`from()` makes a target of another mesh item**, from the shape that item shows at the current
  frame. The two must have the same faces, of the same points under the same numbers, as a duplicate
  has. Where the items stand does not matter. The weight is 0, so the item looks as it did.
- **`use()` has an item's blend shape add another target** of its geometry, or gives the item a new
  blend shape for one, with a weight of 0.
- **`rename()` renames a target**, and every blend shape that adds it follows.
- **`remove()` takes a target out**, with every blend shape that adds it in every item that shows
  the geometry, and their curves. `command::Deform::remove()` takes one blend shape out and leaves
  its target.

A new blend shape runs after the item's other blend shapes and before its first deformer of another
kind. A skin or a lattice then bends the blended points. One moved to run after a skin corrects the
shape a pose gives.

An import makes a blend shape of each target a [file](Files.md#importing) gives a mesh, and an
[export](Files.md#deformed-meshes) writes each as a target with its weight.

Background: [ADR-0331](../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md)

### Lattices

A lattice is an item of its own, `item::lattice::Lattice`: a box of control points. A mesh bends by
it through a deformer of the kind `lattice`, `deform::Lattice`, whose `Deformer::item` is the
lattice's document id. One lattice can bend any number of meshes, and one mesh can bend by several.

- **The points** are an `item::lattice::Cage`. There are from 2 to 16 along each axis, 3 on a new
  lattice. At rest they stand evenly through a box of size 1 round the item's origin, and the item's
  placement gives the box its place, its turn and its size. They are numbered along x first, then y,
  then z.
- **Each point has an offset** from its rest place, in the lattice's own space. The lattice holds
  the offsets and not the places, so a lattice whose offsets are all 0 moves nothing, to the last
  bit.
- **A mesh's point inside the box moves** by a blend of the offsets of the points round it. One
  outside the box stays where it is. A point on a side counts as inside.
- **`interpolation()` says how the offsets are blended.** `Trilinear` blends the eight points round
  a place, and follows each point exactly, with a crease at it. `BSpline`, which a new lattice has,
  blends the four nearest along each axis by a uniform cubic B-spline. It is smooth, and follows a
  point only in part. The points at a side stand in for those the spline needs past it, so moving
  every point moves the whole box by as much.
- **Moving the lattice or the mesh changes the bend**, since the box is then round another part of
  the mesh. Moving what holds them both changes nothing. A lattice scaled to nothing on an axis
  bends nothing.
- **Each number of an offset can be keyed**, as [Animation.md](Animation.md#what-is-keyed) says. Set
  Key on a lattice keys them all, and auto key those a change moved.
- **The points are picked and moved** as a curve's are, as
  [PickingAndManipulators.md](PickingAndManipulators.md#manipulators) describes.

Each change below is one step of the history. The functions are in `src/command/lattice/Change.h`,
and [Scripting.md](Scripting.md#lattices) has the commands:

- **`fit()` puts a new lattice round some meshes** as they show, and gives each a deformer that
  bends by it, after its others. One mesh gives the lattice its own axes and its parent, so
  what moves the parent moves both. Several give it the world's axes and no parent. Along an axis
  the meshes have no size on, the box is a tenth of its greatest size.
- **`use()` has a deformer bend by another lattice**, or gives a mesh a new one that does.
- **`resize()` gives a lattice other counts.** The new points take up the shape the old ones make.
  It is exact for a trilinear lattice when each old point has a new one in its place, and close
  otherwise. It is refused while a point has keys, because a curve names its point by number. The
  points are deselected for the same reason.
- **`interpolate()` sets how the offsets are blended.**

No file format holds a lattice, so an [export](Files.md#deformed-meshes) bakes what it does.

Background: [ADR-0331](../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md)

### Wraps

A wrap has a mesh follow the surface of another, such as a coat on a body. It is a deformer of the
kind `wrap`, `deform::wrap::Wrap`, whose `Deformer::item` is the document id of the mesh it follows.

- **A bind gives each point of the mesh a place on the surface**, the nearest one. The place is on a
  triangle of the surface, with a share of each of its corners. `Deformer::binding` holds the places
  and where the surface's vertices were, as a `deform::wrap::Binding`.
- **The surface is the other mesh as it shows**, after its own deformers. A mesh can so follow one
  that a skin, a lattice or another wrap bends.
- **A point keeps its place and its offset from there.** The offset turns and stretches with the
  surface round the place. How the surface turns is found at each vertex, from the corners of the
  faces round it, and blended between vertices. Points side by side so move alike across an edge.
- **Nothing moves at the bind.** A bind is made in the pose shown, with the points as the deformers
  before the wrap leave them. What those deformers do later is added to what the wrap does.
- **The points stay on the surface in the world.** Moving the mesh's item alone leaves them where
  they are, and moving the surface's item takes them with it. Moving what holds both changes no
  shape.
- **A bind fits the vertices and faces both meshes had.** `Binding` keeps a hash of how each was
  numbered. When either is numbered in another way, the wrap moves nothing until it is bound again.
  A moved vertex does not matter. `deform::wrap::fitting()` gives the reason, and a
  [modelling operation](#modelling-operations) names each wrap that does not fit after it.
- **A wrap moves nothing** too when it is not bound, when the scene does not have the other mesh, or
  while its own mesh is scaled to nothing on an axis.

`command::Deform::bind()` binds a mesh, as one step of the history, and
[Scripting.md](Scripting.md#wraps) has the command. A mesh that wraps the surface already is bound
again, and another is given a new wrap after its other deformers. It is refused when the surface
follows the mesh in turn, so two meshes cannot wrap each other. It is also refused for a surface
with no faces, a mesh with no points, and one of the two scaled to nothing.

No file format holds a wrap, so an [export](Files.md#deformed-meshes) bakes what it does.

Background: [ADR-0331](../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md)

### Skins

A skin is a deformer of the kind `skin`, `deform::Skin`, and moves a mesh's points with
[joints](#joints). It is in the stack like any other deformer, so it takes the points the one before
it left. What it follows is in `Deformer::skinning`, a `deform::Skinning`, so two items that share
one geometry can follow two skeletons.

- **The binds.** Each `Skinning::Bind` names one of the geometry's
  [weight groups](#weights), the joint the group follows, by its document id, and a matrix. The
  matrix takes a point from the mesh item's own space to the joint's, as both stood when the mesh
  was bound. A group has one bind at most, and several groups can follow one joint.
- **The weights.** A point follows the joints of its groups, each by its weight over their sum. A
  group with no bind takes no part in the sum, and neither does one whose joint the scene does not
  have. Such a joint leaves its share to the point's other joints, and has it again when an undo
  puts it back. A point with no group left is not moved.
- **The points stay in the mesh item's own space.** Moving a mesh and its joints together changes
  nothing. Moving the mesh alone leaves its points where they are in the world, since they follow
  the joints. A joint may be beneath the mesh it bends.
- **The pose.** A mesh in the pose it was bound in is as it was modelled. That need not be the
  joints' rest.
- **From a file.** An import gives a skinned mesh its groups, its binds and its method, as
  [Files.md](Files.md) describes.
- **Into a file.** An export writes a skin that runs last, or with only blend shapes after it, as a
  skin, and bakes [any other](Files.md#skins-in-an-export).

**The method.** `Skinning::method` says how a skin blends its joints, for all its points:

- **Linear**, which a new skin has, averages the points that each joint would give. Games and glTF
  do the same, so the points are those `animation::palette()` gives for the same pose. A point that
  follows two joints comes nearer the bone when one twists far from the other: halfway between two
  joints a quarter turn apart, a tube has half its cross-section.
- **Dual quaternions** average the turns and the moves instead, which keeps the volume of a twist
  and makes a bend bulge. The turns are blended the short way round from that of the joint with the
  most weight. Only a turn and a move can be blended so. Each joint's matrix is therefore split into
  the two and a stretch before them, which holds its scale and shear, and the stretches are blended
  linearly. OpenUSD's `BakeSkinning` splits it the same way, and gives the same points.

The split depends on the space it is made in. It is made in the mesh's space at the scale the mesh
was bound at, which the first bind's matrix gives. A mesh scaled along one axis is then twisted
without a shear, and a scale on what holds both the mesh and its joints changes nothing. Where
joints are scaled apart, the split also depends on the origin, which is the mesh item's. OpenUSD
takes its skeleton's, so the two agree there only when the origins do.

#### Binding a skin

Modify > Skin > Bind to Joints and the commands in [Scripting.md](Scripting.md#skins) change what a
skin follows. Each is one `command::skin::Change`, made by one of its functions and done by
`Document::deform()`.

- **`bind()` binds at the pose shown.** The mesh is then as it was modelled, wherever its joints
  stand. An item with no skin is given one after its other deformers. The skin follows the joints it
  is given and no other.
- **Each joint has a weight group.** One the skin follows already keeps its groups. Any other takes
  the group of its own name, which is added when the geometry does not have it.
- **A point in none of these groups is weighed by the joints**, as [Automatic
  weights](#automatic-weights) describes. A point that no joint reaches stays in none of the groups,
  and does not move.
- **Weights are kept.** A point that is in one of the skin's groups keeps its weights, so a mesh
  that is bound again, or bound after an unbind, keeps what was painted. The weights in every other
  group stay too, because another item that shows the geometry may follow them. Such a point's
  weights can then sum to more than one, which moves nothing, since a skin reads only its own
  groups.
- **`unbind()` takes every joint from a skin.** The skin moves nothing, and keeps its place in the
  stack and its method. The geometry keeps its groups and weights. `command::Deform::remove()` takes
  the skin itself out.
- **`map()` gives one group a joint, or none.** A joint the skin follows already is bound where it
  stood at the bind. Any other is bound as it stands, so map one while the skeleton is in the pose
  the mesh was bound in.
- **What is refused.** A skin follows the [joints](#joints) of the scene, and not [2D
  joints](#2d-joints), which bend the meshes of their own figure. A mesh or a joint that is scaled
  to nothing cannot be bound. Neither can a mesh with a point to weigh and no face to weigh it
  through.

#### Automatic weights

`command/skin/Automatic.h` weighs a mesh's points by the joints its skin follows, with
`brep::weight::automatic()`. A bind does it for the points it finds in none of the skin's groups.
`skin::automatic()`, which the command `weight::automatic` runs, does it again for the points it is
given. It is one `command::weight::Change`.

- **The distance is measured inside the mesh** as it was modelled, on a grid of cells, so a finger
  is not weighed by the joints of the finger beside it. The resolution of the grid and the falloff
  with distance are settings of both commands. Two parts closer together than about two cells share
  weights until the resolution is raised.
- **The bones are those a view draws**, from a joint to each joint beneath it, or to its own tip
  when there is none. Each joint is where it stood at the bind, so the pose shown does not change
  the weights. A joint beneath that the skin does not follow is where it now stands from its parent
  joint.
- **The distances are in the mesh item's own space.** A scale on the item that differs from axis to
  axis does not count.
- **Only the skin's groups change.** A locked group keeps its weights, and the joints share what it
  leaves. The groups the skin does not bind keep theirs. Several groups that follow one joint share
  its weight equally.
- **Some of the groups can be weighed alone.** Each takes the weight it would have if every group
  were weighed. The skin's other groups share the rest in the proportions they had. A point in none
  of those has them weighed too.
- **What cannot be weighed is reported.** The message names each joint that has no part of a bone
  in the mesh, and counts the points no joint reaches, such as those of a piece that floats apart.
  Those points keep the weights they had. Select > Unweighted Points finds the ones in no group.
  When no point can be weighed again, the command is refused.

#### Skins as a game shows them

A game moves each point by four joints at most, and blends them linearly. A skin with more joints to
a point, or one that blends by dual quaternions, looks different there. `src/scene/game/` works out
what a game shows, with the engine's own records and functions.

**The translation.** `game::Translation` is some joints of the scene as an `animation::Skeleton`:

- **It is whole skeletons.** `game::Source::of()` takes any joints and reads the topmost joint above
  each, with every joint beneath that. Each joint comes after its parent, under its item's name.
  `Translation::items` gives the document id of the item each one came from.
- **Items between two joints are folded** into the joint below them. The skeleton's root is the
  world matrix of what is above the first joint, where the items hold it.
- **The rest pose** is the joints' [rests](#joints). `pose()` gives the pose an evaluation found, at
  any frame, and a palette of it is in the scene's world space. An engine's root does not move, so
  what moves the items above a topmost joint moves that joint in the pose.
- **An engine's joint has no shear.** A shear that an item between two joints gives is left out.
- **For a mesh's skin**, the source has the binds as well. A joint bound at two poses is there
  twice, as an export has it. `influences()` gives each point its four greatest influences, scaled
  to sum to one. A point with no joint follows one made of the mesh item, so it stays with the mesh.
- **A `Source` is what the skeleton is made from**, and two equal ones make the same. Posing or
  keying a joint leaves it equal. A change to a rest, a name, the hierarchy or the binds does not,
  and neither does a move of an item that is folded in.

**The shapes.** `game::Shapes::of()` gives the scene's evaluation of its frame, with the shape a
game shows in place of each skinned mesh's own. It keeps each skeleton until its source changes, and
changes nothing in the scene.

- **A game plays the skin that runs last**, over what the deformers before it make, as [an export
  writes it](Files.md#skins-in-an-export). An export bakes a mesh whose last deformer is not a skin,
  so that mesh is as the editor shows it.
- **`Shape::source` says that a shape is a game's**, so a reader keeps it apart from the editor's
  shape of the same mesh.
- **`difference()` says how far the two are apart**: the greatest distance between a point's two
  places, in the scene's unit, and the item it is on. A distance that rounding makes counts as none.
- **It counts the meshes bound apart.** An engine's joint has one bind. A mesh that follows a joint
  by another matrix than a mesh before it is counted, because a file of both plays only the first.
  Each is still shown by its own bind.

**In a view.** `view::show::game_skins` has the active view draw these shapes, on its surfaces, in
its wireframe and under the marks of its weights. `game::draw()` in `src/view/game/` writes the
difference in the view's top left corner. No document holds the switch. A render, an export and a
rendered view never read these shapes. A click and the weight brush use the editor's shape in such a
view too.

Background: [ADR-0332](../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md),
[ADR-0336](../adr/editor/0336-editor-a-skin-blends-linearly-or-by-dual-quaternions.md),
[ADR-0337](../adr/editor/0337-editor-automatic-weights-measure-distance-inside-the-mesh.md),
[ADR-0334](../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md)

### The graph

`src/scene/graph/` holds `graph::Graph`, which computes values from other values and computes one
again only when something it was made from changes. It holds no kind of item. The scene's
`Evaluator` puts the items' poses and placements in one, with what the constraints solve and the
shapes of the meshes, and `Scene::evaluate()` reads them from it.

- **Values.** A `graph::Name` names a value by an item's id and a word, such as its pose. A value
  is of any type and never changes. `Graph::set()` gives the graph a value from outside, such as
  one an artist authored, and a node makes any other.
- **Nodes.** A kind of node is a class derived from `graph::Node`, and a new kind needs no change to
  the graph. A node makes one value. Its `Declaration` names that value and each input, and says
  whether the node reads the frame. `compute()` is given a `Reads`, which holds the declared
  inputs by their place in the declaration. Reading anything else throws. A node holds no pointer
  to the scene or to an item.
- **Order.** The nodes a value needs are computed in the order their declarations give, whatever
  order they were put in. A value two nodes read is computed once.
- **Changes.** Setting a value, or putting or removing a node, drops every result made from it, at
  every frame. Nothing is computed until `Graph::evaluate()` asks for it.
- **Frames.** A result depends on the frame when its node reads the frame or an earlier time, or
  reads a value that depends on it. Any other result is the same at every frame, and is kept once.
- **What is kept.** A `graph::Cache` holds the results that depend on the frame, for each frame they
  were computed at. `Graph::bound()` says how many bytes they may take, a gigabyte unless it is set.
  Past it, the results used longest ago are dropped. What the last evaluation used at its own frame
  stays, whatever it takes. `Value::of()` is told what a value holds outside itself, such as a
  shape's points, so that it is counted.
- **Who keeps a result.** Only the thread that owns the graph does. `Graph::evaluate()` keeps what
  it computed once every node it needs has run. A node that throws therefore leaves the graph as it
  was.
- **Threads.** Nodes that do not read each other run at once, on the caller's thread and on those of
  a `graph::Pool`. The pool has a thread for each of the machine's but one, and starts them when
  there is first work for them. A node that takes long says so in `Node::heavy()`, as one that
  deforms a mesh does. Other nodes are shared out only when hundreds are ready. What a node makes
  does not depend on how many threads there are. Neither does the exception passed on when several
  nodes throw, or what `Graph::computed()` names.
- **A plan holds what it needs.** Before anything runs, the graph hands a `graph::Work` the nodes in
  their order and the values they start from. A thread reads that and never the graph.
- **Frames ahead.** `Graph::ahead()` has frames computed on the pool's threads and returns at once.
  The owner can change the graph meanwhile, without waiting. `Graph::collect()` keeps the results of
  each frame that has ended, but for those a change has reached since it began. A frame with no
  result left to keep is given up. An evaluation of a frame that has begun waits for it.
- **A value that changes in place** is given to the graph with `Value::live()`, which says how to
  copy it. The geometry a mesh item holds is one. A frame ahead is computed from the copy.
- **The threads end with the graph.** Its destructor drops the frames that have begun, waits for the
  nodes that are running and joins the threads. A pool is never a static object. A static destructor
  that waits for a thread can hang on Windows, which ends the other threads first.
- **Overlays.** `Graph::overlay()` lays a value over one that was set, for the evaluations that ask
  for overlays. What they make from it is kept apart, so an overlay drops no result of the others. A
  pending edit is one.
- **What was computed.** `Graph::computed()` names what the last evaluation computed, in order.
- **An earlier time.** An input can be read a number of frames before the one computed, from a first
  frame the input names. Before that frame the input is absent, which `Reads::has()` tells. A
  simulation reads its own earlier result this way.
- **Cycles.** `Graph::put()` refuses nodes that would make a value depend on itself at one frame,
  and changes nothing. It takes several nodes together, and checks them as they will all be.
  `Graph::cycle()` gives the values of the cycle.

Background: [ADR-0331](../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md)

### Shared geometry

A mesh item's geometry is a `brep::BRep` held by a `boost::shared_ptr`, and several mesh items
can hold the same one. The geometry is a record of its own that each item refers to. No item
owns it, and none follows another.

- **Which items share it.** `Scene::sharing(geometry)` gives every mesh item in the scene that
  shows a geometry, in the scene's order. A geometry two or more of them show is shared.
- **An import keeps its sharing.** Each glTF or USD mesh is built once, and every node that
  names it becomes an item that shows the same `BRep`.
- **An edit changes every item that shows it.** A modelling operation, a move of components and
  an undo of either act on the geometry, so each item that shows it changes. A modelling
  operation runs once on geometry that two selected items share, and one undo puts it back for
  all of them. Each such item's revision moves, since it counts its geometry's changes.
- **Selection is the item's.** Components are selected per item, so two items that share a
  geometry select its parts apart. An operation that renumbers the geometry clears the component
  selection of every item that shows it.
- **Materials are the item's.** Each item says which material each of the geometry's slots has, as
  [Materials](#materials) describes.
- **Weight groups are the geometry's.** A change to a group or a weight changes every item that
  shows it, as [Weights](#weights) describes.
- **Make Unique.** Edit > Make Unique (`edit::make_unique`) gives each item it is given a copy
  of the geometry it shares, so an edit of the copy changes no other item. It takes the
  selection, or the items a script names. When every item that shows a geometry is given, the
  first in the scene's order keeps the geometry and the others take copies. An item that is not
  a mesh, or that shares nothing, is left alone, and with nothing to change the command is
  refused. It is one change, named `make unique`, and undo gives each item the geometry it
  shared again. A copy has the same parts in the same order, so the component selection still
  holds. `Mesh::geometry(geometry)` sets an item's geometry, and its revision still moves up
  when the new geometry has changed fewer times than the old.
- **Where it is shown.** The outliner's row of a shared mesh says how many items share it, as
  `Cube (shared by 3)`, itself among them. The properties editor's Mesh tab says the same, as
  `Shared by 3 items`, with a Make Unique button for the item it shows.
- **A save keeps it.** The scene document writes each geometry once, as a record every item that
  shows it names, and a read gives those items one `BRep` again, as
  [Files.md](Files.md#scene-documents) describes.
- **A render sends it once.** The RIB export writes it as one object and the translator makes one
  prototype of it, which each item that shows it places, as
  [Rendering.md](Rendering.md#what-is-rendered) describes.

Background: [ADR-0218](../adr/editor/0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md)

## Viewports

A viewport is a camera, a rectangle of the window, and a set of display flags. It owns no
device state.

**Hand.** The editor sees its world right-handed, with y up, as glTF, USD and Maya do.

- **Every camera takes the `DirectionCrossUp` hand.** A view, a scene camera seen through and a
  render's camera all pass through `scene::item::rightHanded()`, so a view down +z shows +x on
  its left.
- **The fixed views are placed as Maya's are.** Front looks from +z, Back from -z, Right from +x
  and Left from -x, each with y up. Top looks from +y with -z up, and Bottom from -y with +z up,
  so x runs right across both. A view turned down an axis by its gizmo takes the same up.
- **moya sees through a left-handed camera.** RIB's camera space is left-handed, and so is
  moya's. The RIB export and the interactive render hand moya the view matrix, which holds the
  mirror.
- **The shaded pass culls by the hand.** A triangle that winds counter-clockwise on screen is a
  front face.
- **The rotate manipulator turns as the cursor sweeps.** A sweep clockwise on screen turns the
  negative way about an axis that points at the viewer.

Background: [ADR-0320](../adr/editor/0320-editor-the-world-is-seen-right-handed.md)

**Areas.** The window is divided into areas, and each area holds one or more editors and shows
one of them. A viewport is one kind of editor. `AreaLayout` holds the division as a tree of
vertical and horizontal splits whose leaves are areas. A layout reads like this:

```json
{
  "name": "Modelling",
  "root": {
    "split": "horizontal",
    "children": [
      { "editors": [{ "kind": "viewport", "camera": "Front" }], "share": 2 },
      { "editors": [{ "kind": "viewport", "camera": "Top" }, { "kind": "viewport", "camera": "Left" }], "chosen": 1 }
    ]
  }
}
```

- A node is a split, with `split` and `children`, or an area, with `editors`. A split is
  `vertical`, which stacks its children, unless it says `horizontal`, which puts them side by
  side.
- An area lists at least one editor. Each editor is an object that names its `kind`, and the
  whole object is the editor's state. A viewport's state names the camera profile it starts
  from, or `scene-camera` for a view that follows the scene's camera. It may name its `shading`,
  `flat`, `smooth` or `rendered`, which is flat when it is missing. It may name its
  `pixelSize`: the side of the square of the view's pixels that each pixel of a rendered picture
  covers. That is 1 to 16, and 1 when it is missing. `through` is the document id of a scene
  camera it looks through, and `locked` whether navigation moves that camera. The fixed views,
  the scene's cameras, the lock, and the shading items of the view's header write these back to
  the state. `view::AreaViews::State` is the one reader and writer of these entries. A view is
  made from it, and a change to the view writes every entry back through it.
  `chosen` is the index of the editor the area shows, and is 0 when it is missing.
- `load()` refuses a layout without a root, a split with no children, and a node that is
  neither. It refuses an area with no editors, an editor with no kind, and a chosen editor the
  area does not hold. It refuses any of these of the wrong type. A refused layout leaves the one
  held as it was.
- `save()` writes the same form, with every share and every chosen editor.

The menu bar and the tool shelf take strips along the top and the left of the window, the
status bar one along the foot, and the areas divide the rest.

**Viewports for editors.** `AreaViews` gives each viewport editor a `ViewPort`, made from the
profile its state names, and drops the viewport when its editor goes. A viewport outlasts a
change of tab, so it keeps its camera and display while its area shows another editor. Each
viewport's pass is named for its profile and its editor's id, so two views of one profile draw
apart. The views drawn are the viewports their areas show. A viewport that names no profile the
editor holds has no view. `sync()` makes the rest and returns which editor has none and why. At
startup that stops the editor with the reason, and a window that would hold one does not open.

**Shares and gaps.** A split divides its room between its children by their shares. A node's
`share` is a number above zero, a weight against the other children of its split, and a node with
none has a share of one. A share that is not a number above zero is refused. Areas are 3 pixels
apart, and the same gap runs around the edge of the region they divide. Each extent is rounded
down to a whole pixel, and the last child of a split takes what that left, so the areas and gaps
cover the region exactly. Every size in this section is at a ui scale of 1, and is multiplied by
the ui's scale. The gap is rounded to a whole pixel and is never less than one.

**The frame.** The renderer draws a frame around the areas, over the views and under the ui:

- the gaps, in the theme's `gap`
- each area's strip of tabs, in the theme's `tab`, and its header, in `panel` at 80% over what
  is beneath it, with a `border` rule along its bottom. `chrome::Area::bands()` says where each
  is
- each area's corners, rounded by 4 pixels by covering what lies outside the rounding in `gap`.
  The cover fades in across a pixel centred on the rounding
- a line just inside each area's edge, in `hairline`, or in the accent, the theme's `focus`, for
  the active area
- the lit divider, filled with the accent

The headers' and strips' bars and buttons fill nothing of their own, and sit inside the line, so
nothing in them covers it. The line is a whole number of pixels, never less than one.

The active area is the one the cursor was last in, between drags. The lit divider is the one
held, or else the one a press would take, unless the ui has the cursor or a tool is dragging.
Over a lit divider the pointer is a resize cursor, for rows or for columns.

**Dividers.** The gap between two children of a split is a divider. A press within 4 pixels of a
gap takes hold of its divider before any tool sees the press, and the drag moves it. Where two
dividers meet, the outer split's is taken.

- The two children beside the divider trade weight, so every other child stays as it was.
- Neither is made smaller than its least size: 68 pixels for an area, and for a split, room for
  what it holds. A split that runs the same way as the divider needs the sum of its children and
  their gaps, and one that runs across needs its largest child.
- Holding Ctrl snaps the divider to the nearest tenth of its split.
- Escape or a right click puts the divider back where it was taken.
- The second press of a double click on a divider gives the two children beside it the same
  room.
- A divider lit for half a second, and not held, shows a hint beside the cursor on a tooltip's
  plate: "Drag to resize", then how a double click, Escape and Ctrl act on it. It goes when the
  divider is held or no longer lit. `DividerHint` in `src/control/chrome/` times it.

The shares are saved with the rest of the layout, as [Workspaces](#workspaces) describes.

**Changing the layout.** Every area and every editor has an id that lasts while the layout does.

- **Split** divides an area in two. The new half is on the edge asked for and shows a copy of
  the editor shown. A split in a direction its parent already runs joins the parent, so the tree
  gains no level. An area with less than two least sizes and a gap is not split.
- **Join** gives an area's room to the area beside it in the same split, and closes its editors.
- **Swap** exchanges what two areas hold, and each area keeps its place.
- **Maximise** gives one area the whole region, and maximising it again gives every area its
  place back. Behind it the others have no room, and no divider can be taken.
- **Tabs.** An editor added to an area is shown. An area's only editor cannot be closed, and
  closing the editor shown shows the one before it. An editor moved to another area is shown
  there. One dropped on an area's edge makes a new area on that edge. An area that an editor
  leaves empty gives its room to the area beside it.

A split, a join, a move that empties an area and a drop renumber the areas, let go of a held
divider and give a maximised area's room back. A split left with one child becomes that child,
and a split inside one that runs the same way gives its children to that one.

**Headers and tabs.** `chrome::Area` gives each area a ui container, `area-` and the area's id,
built as the editor runs and put before the editor's own container so its menus drop over them.

- **The header** of an area showing one editor runs across the top of where the editor draws,
  as tall as a menu bar. It is a menu bar that is not docked, over the band the frame fills, and
  every menu on it has a drop mark. Its first menu, the area's menu, is named for the
  kind of editor shown as the Editor menu names it, such as Viewport or Render View, and shows
  that kind's icon. A panel's area menu also writes the name after the icon, semibold. It holds
  Editor, which offers each kind of editor and marks the one shown. Then come Split, Join and
  Swap, each with Left, Right and Top or Above and Bottom or Below, and then New Tab, Close Tab
  and Maximise. A maximise button sits at the header's right end. A key shows each kind of
  editor in the area under the cursor, as [Bindings.md](../manual/editor/Bindings.md#keys) in
  the user manual lists.

- **A viewport's header** has four more menus, drawn over the scene:
  - one named for the camera the view shows, such as Front, or the scene camera's name. It holds
    the fixed views, Front, Back, Left, Right, Top, Bottom and Perspective, then Face Figure, then
    the scene's cameras, then Orthographic, and Lock Camera to View while the view looks through a
    scene camera. While the area is active, its name is set on a pill.
  - one named for how the view shades the scene: Points or Wireframe when the front of each
    triangle is drawn as its corners or its edges, and otherwise Flat or Smooth. A rendered view
    is named Rendered whatever its fill. It holds Flat, Smooth and Rendered, then Front Facing
    and Back Facing, each with Points, Lines and Fill, and Cull, with None, Front, Back and Both.
  - one named for the select mask, such as Object, holding the nine masks. The mask is the
    editor's, not the view's, so every header names the same one.
  - Overlays, shown as its icon, which toggles the grid, the meshes, the cameras, the lights, the
    joints, whether they are in front, the figures, their outlines and the handles the view draws.

  Each item marks what its own view holds, whichever view is active. These are the View menu's
  `view::camera::`, `view::shade::`, `view::rendermode::`, `view::cull::` and `view::show::`
  commands and the Select menu's `select::mask::` commands, which `chrome::Area::marks()` reads
  for both.
- **Tabs.** An area holding two or more editors has a strip across its top, as tall as a
  header, holding what acts on the area. It is a recess, which the frame fills, holding the
  area's menu, a tab for each editor, a + and the maximise button at its right end. Each tab is
  a toggle with a strip's look, named for its editor, a viewport by its camera, and the chosen
  one is checked. The + is a menu
  of each kind of editor, which adds a tab of that kind. Under the strip only a viewport has a
  header, holding its view's menus, so a panel starts under the strip. `chrome::Area::headed()`
  says which areas have a header.
- **Maximised.** While an area is maximised its button shows the restore icon, and a note after
  its header's menus, or after its strip's +, says the key that gives every area its place back.
- The containers are built again when an area is maximised or restored, or when the areas, the
  kind of editor each shows, their editors, or what a view's menus are named for change.
  Otherwise they are moved each frame to where the areas are. A container whose area has no
  room is hidden.

The area menu's commands are in the `area` context, a viewport's camera and shading menus' in
the `view` context, and its mask menu's in the `select` context. A header's command carries its
area's id as its data, and the same command sent by a key or the View menu acts on the active
area.

| Command | Effect |
|---|---|
| `area::split::left`, `right`, `top`, `bottom` | Splits the area, putting the new half on that edge |
| `area::join::left`, `right`, `top`, `bottom` | Joins the area with its neighbour on that edge, which goes |
| `area::swap::left`, `right`, `top`, `bottom` | Swaps what the area holds with its neighbour on that edge |
| `area::editor::viewport`, `outliner`, `properties` | Puts an editor of that kind in place of the one shown, in its place among the tabs. A viewport shows Perspective |
| `area::tab::new` | Adds a viewport of the camera the area shows, or of Perspective |
| `area::tab::add::viewport`, `outliner`, `properties` and each other kind | Adds a tab of that kind, which is shown. A viewport shows Perspective |
| `area::tab::close` | Closes the editor shown, unless it is the only one |
| `area::tab::choose` | Shows the editor whose id the tab carries |
| `area::maximise` (Ctrl+Space) | Maximises the area, or gives every area its place back |

An area's neighbour on an edge is the area across the gap from the middle of that edge. A join
needs the two to be children of the same split.

**Dragging a tab.** A press on a tab that moves more than 6 pixels is a drag of that tab, and is
not a click on it. While it is dragged, the frame covers where it would land in the accent at a
quarter of its opacity.

- Let go within a quarter of an area's size from its nearest edge, the tab makes a new area on
  that edge, covering half of the area it landed on.
- Let go anywhere else in another area, the tab joins that area's tabs and is shown there.
- Let go in the middle of its own area, or on its own area's edge when it is that area's only
  editor, it stays where it was.

An area that a tab leaves with no editor gives its room to its neighbour.

### Workspaces

A workspace is a named layout. `Workspaces` holds them, and the project's arrangement of each.

**Where they come from.** `data/layout.json` holds the workspaces a new user starts with, as an
array of named layouts under `workspaces`. A layout with no name, one that cannot be read, or a
second of one name is left out, and the log says why. The editor stops at startup when none is
left, giving the reason the first was left out. `AreaLayout::load()` names the member it cannot
read by its path from the root, as `root.children[1].editors[0]`. An import that keeps no
workspace, and a save that cannot keep one, show the reason as a notice.

| Workspace | Areas |
|---|---|
| Modelling | Front, Top, Left and Perspective, with an outliner over a properties editor down the right |
| Perspective | One perspective view |
| Animation | A perspective view, the outliner over the properties down the right, and along the foot a quarter of the height holding the timeline, the graph editor and the console as tabs |
| Shading | A perspective view shaded smooth beside a rendered one, over the pattern graph, and down the right the materials over the material editor, with the outliner and the properties as a second tab of each |
| Rendering | The render view, with the render settings beside it |

A user whose settings hold a set of their own sees that set instead, so a workspace the editor
ships later reaches them through `workspace::reset` or an import, as below.

**What the user's settings hold.** The engine's settings document, under the app's identity,
holds these keys:

| Key | Holds |
|---|---|
| `workspaces` | the user's own set, once they keep or import a workspace. It replaces the shipped set from then on |
| `projects` | each project's record, keyed by the absolute path of its directory: the `workspace` it was last shown in, and under `layouts` its arrangement in each workspace it was shown in |
| `workspace` | the workspace last shown |
| `interpolation` | the interpolation of new keys, by its name, as [Animation.md](Animation.md#a-keys-interpolation) describes |

A project's arrangement is kept in the user's settings rather than in the project, so arranging
areas never marks a project unsaved, and the project's files hold only content.

**When they are read and written.**

- At startup, the record of each project whose directory no longer exists is dropped. The
  editor then shows the current project's last workspace, or else the workspace last shown, or
  else the first.
- Showing a workspace shows the project's own arrangement of it, or the workspace as it is kept
  when the project has none.
- The current project's arrangement is recorded and the settings saved when the editor closes,
  before another project is opened, and around each change of workspace. A project opened or
  saved under a new name shows its own last workspace, or keeps the arrangement it has.
- **A workspace keeps its windows.** A layout's `windows` lists each window the editor opened
  beside its own: its `width`, its `height`, and its `layout`. Showing a workspace closes the
  windows open and opens those it keeps, and a side outside 64 to 16384 opens at the first size.
  Windows a workspace keeps at startup open once the ui is built. Saving, exporting and recording
  a workspace keep the windows open with it.

**The top bar.** Beside the menus, `TopBar` puts a tab for each workspace, side by side in a
recess. A tab shows its workspace (`workspace::show`, carrying the workspace's name) and is
checked while it is shown, which raises it as a choice. After the tabs come the project's name,
with an amber dot after it while it has unsaved changes, and the search at the right end. The
search is a plate holding a magnifier, "Search commands" and the key bound to `search::open` on
a cap, under a button that opens the command search. When the bar is too short for the words
beside the tabs and the name, the search holds the magnifier and the key alone. The window's
caption marks unsaved changes with ` *`. They are a container listed after the editor's own,
over the menu bar's band, which takes a press only on a label.

**Commands**, in the Window menu:

| Command | Effect |
|---|---|
| `workspace::show` | Show the workspace whose name it carries, as a top bar tab does |
| `workspace::next`, `previous` (Ctrl+Page Down, Ctrl+Page Up) | Show the workspace after or before the one shown, wrapping at either end |
| `workspace::save` | Keep the arrangement shown as the workspace's definition |
| `workspace::reset` | Put the workspace back as the editor ships it, when it ships one of that name, and show it so |
| `workspace::export` | Write the workspace shown, as arranged, to a file in the form `data/layout.json` takes |
| `workspace::import` | Keep each workspace a file holds, replacing any of the same name, and show the first |

Background: [ADR-0134](../adr/editor/0134-editor-workspaces-and-layouts-live-in-user-settings.md)

**Drawing.** Each frame, the renderer fills two line canvases for every view:

- the scene canvas, which `ViewPort::draw()` fills with the construction grid and every mesh
  as a wireframe
- the handle canvas, which `ViewPort::draw()` gives the joints drawn in front. The active
  manipulator adds to it when something is selected and the view shows handles. The renderer hands
  the manipulator a `Screen`, the view's camera and region, so neither the view nor the
  manipulator includes the other

The renderer turns each view into two passes, then adds one more pass for the ui:

| Pass | Region | Depth | Clears |
|---|---|---|---|
| Scene pass, named after the view, which no other view shares. It draws the meshes' shaded surfaces first, then the scene canvas over them, then the figures' parts | The view's region | Tested | Its own region, colour and depth |
| Handle pass | The view's region | Not tested | Nothing; it draws over the scene pass |
| `ui` | The whole window | Not tested | Nothing; it also draws each view's overlays, the frame, a notice, the status bar and the rubber band |

All views share one depth buffer. The handle pass has no depth test so that the manipulator is
always visible, including where it lies in the same plane as the grid's axis lines.

A pass stays in the frame and clears its region every frame until it is removed. When a view is
no longer shown, its two passes are removed. When a view is shown that was not, the `ui` pass is
removed too, and is made again after the new view's, so the ui is always drawn last.

**Display flags.** `ViewPort::SHOW_GRID`, `SHOW_MESH`, `SHOW_CAMERA`, `SHOW_LIGHT`, `SHOW_JOINT`,
`JOINT_IN_FRONT`, `SHOW_FIGURE`, `SHOW_OUTLINE` and `SHOW_HANDLE` all start on. The show commands
(`view::show::grid`, `mesh`, `camera`, `light`, `joint`, `joint_in_front`, `figure`,
`figure_outline`, `handle`, `weights` and `game_skins`)
toggle them on the *active view*, which is the view under the cursor. `SHOW_FIGURE` covers the
parts of the figures and not their joints. `SHOW_OUTLINE` covers their clips, bounding boxes, points
and paths. `SHOW_HANDLE` covers the manipulator's handles and the Bezier handles of a curve and of a
figure's path. `JOINT_IN_FRONT` says whether joints are drawn over the meshes. `SHOW_WEIGHTS` starts
off, and has meshes and the meshes of figures drawn [by their weights](#shaded-views).
`SHOW_GAME_SKINS` starts off too, and has skinned meshes drawn
[as a game shows them](#skins-as-a-game-shows-them).
Groups, curves and a figure's own glyph are always drawn. `ViewPort::visible()` turns the flags
into a `ViewPort::Visible`, which says what the view draws and so what a click in it can pick.

**Glyphs.** A camera or a light is drawn in lines, in its own space, on the scene canvas. A glyph
is placed by its item's translation and rotation, and not its scale. It is `GLYPH_LENGTH` (one
unit) long along the item's +z axis, so it has a size in the scene rather than on the screen. An
unselected glyph is drawn in its own colour, and a selected one in the selection's. The shapes
are in `src/view/Glyphs.h`:

| Item | Glyph |
|---|---|
| Perspective camera | A pyramid from the eye to a picture one unit away, as tall as the angle of view and 4:3 wide, with a triangle above the picture that points up |
| Orthographic camera | A box twice the extent tall, 4:3 wide and one unit deep, with the same triangle |
| Point light | A star of three lines through the light |
| Distant light | Three parallel lines along +z, the middle one with an arrowhead |
| Spot light | A cone from the light, one unit along each side, with a ring at its edge and a ring where its soft edge begins |

A camera does not hold the shape of its picture, which a render's settings give, so its glyph
draws 4:3.

**The construction grid.** `ConstructionPlane` draws evenly spaced lines, with every nth line
in a stronger colour. An orthographic view gets a grid in the plane of the two axes it looks
across. A perspective view gets the ground plane. The renderer gives each grid its colours
every frame:

- An ordinary line is the theme's hairline laid over the view's background, and every tenth
  line is twice as strong. Lines are drawn opaque, so the blend is made before the line is.
- A line through the origin is the colour of the world axis it runs along, at 75% over the
  background.

**Selection colour.** A selected item and a selected component are drawn in one amber,
`#f2a33a`. It is a colour of the views, and not the theme's `selected` role, which tints a
chosen row.

**Active view.** The view under the cursor becomes active as the mouse moves. It does not
change while a drag is under way, so a drag that crosses a border keeps its camera. The camera,
select and transform tools all work in the active view. The cursor over the menu bar or a
toolbar does not change it, so a menu item acts on the view the cursor was last over.

**Cameras.** The View menu's Camera items, and a viewport header's camera menu, show a fixed
view: Front, Back, Left, Right, Top, Bottom and Perspective, each a profile in
`data/cameras.json`. The View menu acts on the active view and a header on its own. The view
keeps its region and its camera object, so the camera tools keep driving it. Its editor's state
names the new camera, so its tab and a saved layout show it. A menu marks the item for the
profile its view shows. A view laid out from a profile no fixed view is marks none.
`chrome::Area::fixedViews()` lists each command and its profile.

**Scene cameras.** The same menus list the scene's cameras after the fixed views, by name, in the
scene's order. Choosing one (`view::camera::scene`) has the view look through it. Its data is the
camera's document id, followed by `@` and the area's id in an area's own menu. The menu marks the
camera the view shows, and no fixed view.

- **Framing.** `view::follow()` in `src/view/Through.h` sets the view from the camera each frame,
  as an evaluation of the scene finds it, so a keyed camera plays in the view. The render's
  picture is framed by the largest box of its shape that fits the view, centred. The camera's
  lens covers the frame, so a view taller than the frame sees as much more above and below it.
  The view dims what is outside the frame in the overlay look's `passepartout`, black at 45%, and
  does not draw the glyph of the camera it looks through.
- **The scene's camera.** A layout's viewport may name `scene-camera`. The view follows the first
  selected camera, else the first camera in the scene, else stays a free perspective view until
  a camera is made. The Animation workspace shows a free perspective view beside one.
- **A camera that goes.** A view whose camera is deleted is freed where it was.
- **Navigation.** Orbiting, panning, zooming or turning a view through a camera by its gizmo
  frees it first: it keeps what it shows, as a free view named Perspective, and the camera stays
  where it is. **Lock Camera to View** (`view::camera::lock`), in the camera menu and the View
  menu's Camera submenu, makes navigation move the camera instead. `tool::CameraLock` puts the
  camera at the view's eye, facing the way it looks, beneath its parent, with the view's lens less
  the room around the frame. Each drag is one change named `move camera`, keyed while auto key is
  on.

Background: [ADR-0169](../adr/editor/0169-editor-navigating-a-camera-view-frees-it-unless-locked.md)

**Orthographic** (`view::camera::orthographic`, the P key) switches a view's camera between an
orthographic and a perspective projection, and leaves the camera where it is. The menu item is
checked while the camera is orthographic.

**Overlays.** Each view draws two things over itself, in window pixels, in the ui pass:

- **An axis marker**, 36 pixels in from its lower left corner. It is a 20 pixel line along each
  world axis as the view's camera sees it, in the axis's colour, with the axis's letter beyond
  its end. An axis seen end on, whose line is shorter than a quarter of its length, has no letter.
- **A navigation gizmo**, in a perspective view only, 8 pixels in from the upper right corner and
  below the header. A ball 9 pixels in radius sits 30 pixels from its centre at each end of each
  axis. At a positive end it is filled, with the axis's letter and a line back to the centre. At a
  negative end it is a ring. A disc of white at 5% lies behind it, at 10% while the cursor is
  over it, and a ring goes around the ball under the cursor.

The axes are drawn as an orthographic camera would show them, so perspective does not bend
them. X is `#d9595f`, Y `#72b052` and Z `#5590e8`. The sizes are multiplied by the ui's scale.

A press on a gizmo's ball is taken before the dividers and the tools. It turns the camera to look
down that axis from its end, at the point the camera looked at. That point is where its line of
sight passes nearest the origin, or a unit in front of the eye when that is behind it. The eye
keeps its distance. Looking down y has z for up, as Top and Bottom do, and any other axis y. Where
two balls overlap, the one nearer the viewer is taken. `src/view/ViewOverlay.h` holds the geometry
and the drawing.

**The status bar** runs along the foot of the window, as tall as a menu bar, from the right of
the toolbar down the left. The areas are laid out above it. It is drawn in the theme's `bar`,
with a `hairline` along its top. `StatusBar` in `src/control/chrome/` says what it shows:

- Its text is 11 pixels at a scale of one, a step below the ui's.
- On the left, what each mouse button does in the active view, each as a mouse with that button
  lit and the action. The left button names the camera move held or latched, such as Truck or
  Orbit. Without one it says Select, or Add or remove while Shift is held, and adds what the
  transform mode's handles do, as in "Select, or drag a handle to rotate". While it only
  selects, the keys held with it follow, each on a chip: Shift adds or removes, Alt dollies and
  Ctrl trucks. The middle button says Orbit in a perspective view, and is left out of an
  orthographic one, where it does nothing.
- On the right, what is selected, the frame and the frame rate. Under a mask that selects whole
  items, one item is named with a mesh's vertices and faces, as in "Cube · Vertices 8 · Faces 6".
  The constraints that pose it follow, as in "Thigh.L · Posed by Leg.L".
  Several are counted by kind, as in "2 meshes · 1 light". Under a part mask the
  count is of the parts of every item, and an edge counts once whichever of its halves are
  selected. Nothing selected says so. The frame is given of the timeline's last, as in "Frame 24
  of 120".
- The frame rate is from the engine's mean frame time. It is green at nine tenths of the
  monitor's refresh rate or more, amber below that, and red below half. A monitor whose rate is
  not known is taken to show 60 a second.
- The selection, the frame and the frame rate are set in tabular figures, so every digit is one
  width. The frame rate sits at the right of a slot as wide as a rate of three digits, so the
  text before it stays put as the rate changes. `StatusBar::rateRoom()` measures the slot.

**Notices.** What an operation says, done or refused, shows as a notice at the foot of the active
area, 16 pixels above its edge and centred. The message starts with a capital, on a plate in the
theme's `panel` and `border`, with a menu's shadow. A green check before it says the operation
was done, and a red cross that it was refused. A change undo takes back, the operation's
`Done::undoable`, ends with the undo key, as in "Ctrl+Z to undo", in secondary text. Undo and
redo say the name of what they undid or redid, and a redo can itself be undone. A notice shows
for 2.5 seconds on the ui's clock, from the first frame it is drawn, and fades in and out over
0.15 seconds of that. A new notice replaces the one showing. `Notices` in
`src/control/chrome/` times it.

A selected face is drawn as its outline and a selected vertex as a small box, on the wireframe
over the surface. The outline covers every edge of the face, including the edges it shares with
a neighbour.

Under the Edge mask, the wireframe marks what an edge holds. An unselected edge whose `crease`
is above 0 is drawn magenta, `#e64dd1`, and an unselected `sharp` edge cyan, `#33c7f2`. An edge
both creased and sharp is drawn magenta. A selected edge is drawn amber whatever it holds.
`ViewPort::Visible::marked` says whether a view marks edges, and `visible()` sets it under the
Edge mask alone.

## Other windows

The editor can open windows beside its own, each a tree of areas as the main window is. Render
opens one when no area holds a render view. Each window has its own ui, its own `AreaLayout`, its
own headers from a `chrome::Area`, and its own `chrome::Pointer`, so a divider, a tab or a menu in
it acts on its areas. It is drawn by the editor's device in the same frames as the main window,
through a screen of its own that shares the main screen's text, scale and theme. `Windows` in
`src/` opens them, keeps them with a workspace, opens them again and closes them.

- **Its areas show any kind of editor,** viewports among them. Its views are drawn into its own
  frame with a depth buffer of its own, and the tools act in them as in the main window's.
- **Ids are unique across windows.** Each window's layout starts its area and editor ids a
  million past the last, so a command carrying an id acts on the layout that holds it.
  `Places::placeOf()` finds it, and a command carrying none acts on the active area of the
  window the keyboard is in.
- **The mouse and the keyboard act on the window they are in.** Every mouse event names its
  window, and the pointer of that window takes it. A key or text goes to the ui of the window it
  was typed in, so a field there takes typing, and a binding that names no area acts on that
  window's active area.
- **Its close button closes it.** Closing the main window quits, and the windows open are kept
  with the workspace, as [Workspaces](#workspaces) describes.

Background: [ADR-0156](../adr/ui/0156-ui-each-window-has-a-retained-interface-of-its-own.md)

## Panels

An area can show an editor other than a viewport. Such an editor is a panel, drawn with the
immediate layer from the scene every frame, under the area's header, so what it shows is never
stale. The header, the tabs and a panel's menus are retained, as every area's are.
[api/ui/ImmediateMode.md](../api/ui/ImmediateMode.md) describes the layer.

- **One table holds the kinds.** `control::Panels::kinds()` lists every kind of editor an area
  can show, with what the Editor menu calls it, in the menu's order. The Editor menu, the + on a
  tabbed area's strip and the `area::editor::` and `area::tab::add::` commands all read it, so
  the commands exist before any panel is made.
- **Each panel is a `control::Panel`.** One panel draws every editor of its kind, through
  `draw()`, and keeps what it holds of each by the editor's id. The editor gives each kind but a
  viewport its panel at start, and logs a kind left without one, whose editors then draw nothing.
- **A closed editor is forgotten.** Each frame the table is given every editor the windows'
  layouts hold, and each panel's `forget()` drops what it held of one that has gone. An editor in
  a tab that is not chosen is still held, and keeps its state.
- **A new kind** is a class that implements `Panel`, a row in `kinds()`, and the line that gives
  the table its panel.

- A panel fills its area in the theme's `panel`, and the frame's corners and lines are drawn
  over it.
- A press in an area that shows a panel reaches no tool. The panels have the cursor while it is
  in such an area, unless the ui, a divider or a tool has it. They keep it while a press that
  landed on one is held.
- A panel's text fields take the keyboard as the ui's do, so typing into one fires no binding.

Background: [ADR-0136](../adr/editor/0136-editor-panels-are-drawn-in-immediate-mode.md)

**The outliner** (`outliner`) lists the scene's items as the tree their parents make. `Outliner`
in `src/control/` draws it.

- Every item sits under a Scene row at the root. Its mark folds every item, and a click on it
  selects nothing.
- A row shows an icon for its item's kind, tinted the kind's colour, then the item's name, or
  its kind when it has none, indented a line for each level. A camera is grey, a light yellow, a
  mesh orange, a curve green, a lattice teal, a figure violet, a joint of either kind blue, and a
  group a darker grey. Siblings come in the scene's order.
- A mesh's row holds its [deformers](#deformers), in the order they run, before the items beneath
  it. Each has a pink icon for its kind, and they are filtered, folded and renamed as an item's row
  is. The eye of one is open while it is on, and a click on the eye switches it as one change. One
  that is off is dimmed. A click on its row selects the mesh.
- An item that constraints pose says so after its name, as in `Cup (posed by Held)`, or by how many
  they are. One that is off, or has no target in the scene, is not counted. The filter does not read
  this.
- A row with children has a mark before its label. A click on the mark folds the row, hiding
  everything beneath it, or opens it.
- Each item's row ends in an eye, open while the item itself is shown in the views and closed
  while it is hidden. A click on the eye hides or shows the item as one change, and selects
  nothing. A row whose item the views do not show, by its own flag or a parent's, is dimmed.
- The field at the top, led by a magnifier, filters the rows. A row is kept when its label holds
  every word typed,
  in any case, and each kept row's ancestors are kept with it so it shows where it sits. A filtered
  tree folds nothing.
- A click on a row selects its item and nothing else. While Shift is held, as for the select
  tool, a click selects an item that is not selected, deselects one that is, and leaves the
  rest. The selected items' rows are drawn on the theme's `selected` tint.
- A click on the icon of a joint of either kind selects the joint and every joint beneath it, so
  the icon of the topmost one selects the whole skeleton. While Shift is held, they join the
  selection, or leave it when all of them are in it.
- A second click on a row within 0.4 seconds of the first, with Shift up, puts a field for its name
  in place of the label. The name is given as one change when the typing ends, and one that is
  taken gets a number.
- A row of a figure's joint holds the slots on it, the front of the draw order first, before the
  joints beneath it. A slot's row holds what it can show while the figure wears the skin it does:
  what that skin gives it, and what the default skin gives under any other name. The figure's
  skins are under a Skins row, after its joints. These rows are violet, with an icon for each kind
  of attachment, and they are filtered, folded and renamed as an item's are.
- A click on a slot, or on what it can show, chooses the slot and selects its joint. A click on a
  skin selects the figure. [Chosen slots](#chosen-slots) says what a chosen slot is.
- The eye of what a slot shows is open. A click on a closed one shows that in its place, and a click
  on an open one shows nothing. A slot's own eye hides what it shows, and shows it again. A slot
  hidden otherwise shows its first attachment. A click on a skin's eye wears the skin, or takes it
  off for the default one. A slot with nothing it can show has no eye. A slot is hidden by showing
  nothing, so that is saved with the scene.
- A slot dragged onto another joint of its figure goes to that joint, and its parts stay where they
  are, as `slot::move` does with `keep_place`. The row of the joint under the cursor is tinted. Let
  go anywhere else, the slot stays. A drag takes the one slot it began on.
- The scene's materials are listed under a Materials row beneath the tree, in the order of their
  names. Its mark folds them, and the filter keeps those whose name holds every word typed. A click
  on one selects nothing. A scene with no material has no Materials row.
- Each outliner keeps its own filter and folds while the editor runs. Neither is saved.

**The properties editor** (`properties`) shows the selected item's name, parent, placement and
settings, and edits them. `PropertiesEditor` in `src/control/` draws it.

- With nothing selected, it shows the scene's own settings: its unit of length, which a change
  records in the history as `unit of length`. With more than one item selected, it says how many
  are. With one, it shows that item under tabs.
- The Item tab has headings, and a click on one folds what is under it. Transform holds the
  placement. The kind's name, Camera, Light, Curve or Figure, holds what that kind has of its own.
  A group has no such heading. A mesh has the heading Deformers, and a lattice the heading Lattice,
  as [below](#deformers-in-the-properties-editor). A joint of either kind has the heading Rest. A 2D
  joint shows one angle and a shear in place of three angles, with no rotation order. Item holds the
  name and the parent. While a slot of a figure is chosen, [its
  headings](#a-figure-in-the-properties-editor) come first. Each properties editor keeps its own
  folds while the editor runs, and they are not saved.
- Each number a curve can drive is under a group's name: Translation, Rotation and Scale under
  Transform, Lens under Camera and Emission under Light. Each is shown as the current frame shows
  it, so a keyed number follows playback. A rotation is shown as Euler angles in degrees, kept
  closest to the angles last shown.
- A group of x, y and z is one row of three fields, each led by its axis's letter in the axis's
  colour and edged on its left in that colour. A distance is shown in the scene's unit, an angle
  with a degree sign, and a light's cone in radians. A value is shown to three places, without the
  zeros it does not need.
- The Mesh tab, for a mesh, counts its vertices and faces. The Keys tab lists each curve the
  item has, by the property it drives, with its count of keys. A deformer's number is listed under
  the deformer's name, and one of a lattice's point under the point's number. A
  constraint's number is listed under the constraint's name.
- Under its counts, the Mesh tab shows the mesh's selected parts, each kind under a line that
  counts them: an edge's Crease, a vertex's Crease and Colour, and a face's Colour. Each value is
  the mean of the parts, and Colour is its linear Red, Green and Blue. A drag sets every selected
  part to the value shown, by the rules of [Setting attributes](#setting-attributes). It is
  written as it happens, and is one change, named `crease` or `color`, when it ends or the mesh
  stops being shown. A crease moves a hundredth a pixel, and a channel of a colour half that.
- Below them, the Mesh tab has the mesh's weight groups, the weights of its selected points and the
  weight brush, as [below](#weights-in-the-properties-editor).
- A camera adds its projection, a light its type, and a curve item whether a render draws it
  and its width.
- The Parent combo offers None and every item but the one shown and those beneath it, by the
  names the outliner shows. A choice puts the item beneath the one chosen, or leaves it with no
  parent, as one change named `parent`. The item stays where it was in the world, so its
  placement changes to suit its new parent. A shear its world placement holds is lost, because a
  placement cannot hold one.
- The Shown in renders check, under Item, takes the item out of renders or puts it back, as one
  change named `shown in renders`.
- A number is dragged or typed into, as
  [api/ui/ImmediateMode.md](../api/ui/ImmediateMode.md) describes. A drag moves a distance a
  hundredth of a unit a pixel, and an angle half a degree.
- An edit is written into the item as it happens, so the views follow a drag. When it ends, or
  its item stops being the one shown, it is one change in the history, which
  [CommandsAndUndo.md](CommandsAndUndo.md#undo) describes. While auto key is on, the numbers it
  changed are keyed at the current frame in the same change. Otherwise an edit to a keyed number
  is pending until the frame is set, as a manipulator's is.
- A value that would make a lens, an emission or a curve item's style invalid is not written, nor is
  one outside the range of a deformer's setting.
- A change of parent, of what renders or of the unit of length is one of the document's
  operations: `Document::reparent()`, `renders()` and `units()`. The editor reports what each
  said, as it does for the timeline's and the graph's.

#### Constraints in the properties editor

`ConstraintRows` in `src/control/constraint/` draws the heading Constraints, which comes last in the
Item tab of every item but a 2D joint. Each change is the one a script's command makes, with the
same name in the history.

- **The constraints that pose the item** come first, in the order they are solved. Those whose
  target or pole it is come under Followed By, and start folded.
- **A row** has the icon of the constraint's kind, its name, and an eye that switches it on and off.
  A click on the row folds what is under it.
- **Its name** is a field. Under it is its place among all of the scene's constraints. Move Up and
  Move Down move it one place, and Remove takes it out.
- **One that is solved too early says so**, with the later constraint and the item that one poses.
  Put in Order then does what `constraint::order` does.
- **Target** and **Pole** list None and every item that the posed ones can follow, apart from the
  scene's rule on circles, which refuses a choice and says why. An ik has From as well, which
  chooses the joint its chain starts at.
- **Its numbers** are dragged, typed and keyed as the item's others are, each group with a count of
  its keys. They belong to the first item the constraint poses, whichever item is shown.
- **Add** has the lists IK to, Aim at, Parent to and Point to. A choice has the item follow the one
  chosen. It stays where it is, or goes to the target while Snap to Target is checked. IK to is
  there for a 3D joint, and bends that joint and the nearest joint above it.

#### Deformers in the properties editor

`StackRows` and `LatticeRows` in `src/control/deform/` draw what the properties editor shows of a
mesh's [deformers](#deformers) and of a [lattice](#lattices). Each change is the one a script's
command makes, with the same name in the history.

**A mesh** lists its deformers under Deformers, in the order they run:

- **A row** has the icon of the deformer's kind, its name, and an eye that switches it on and off. A
  click on the row folds what is under it.
- **Its name** is a field. The buttons Move Up and Move Down move it one place in the order, and
  Remove takes it out.
- **Its numbers** are dragged, typed and keyed as the item's others are, and are shown at the
  current frame. The count of a number's keys is under it.
- **What it refers to** depends on its kind. A blend shape has the list Target, of the geometry's
  targets, and a lattice deformer the list Lattice. A wrap has the list Surface, and a choice from
  it binds the wrap to that mesh. The button under it binds the wrap again. A wrap that no longer
  fits shows the reason that `deform::wrap::fitting()` gives.
- **What a skin follows** is under its row, drawn by `rig::SkinRows` in `src/control/rig/`:
  - Method chooses how the joints are blended, Linear or Dual Quaternion.
  - Bind to lists the scene's skeletons, each by its topmost joint. A choice binds the skin to every
    joint of that one, by the rules of [Binding a skin](#binding-a-skin).
  - Bind Again binds the skin to the joints it follows, where they now stand. Unbind takes every
    joint from it. Make Weights weighs the mesh's selected points by those joints, or every point
    with none selected, and leaves the locked groups alone. A skin that follows no joint has none of
    the three buttons.
  - Groups lists each weight group of the mesh with the joint it follows, or None. A choice maps the
    group to another joint. A click on the line folds the list.
- **Add** has lists that each add a deformer when something is chosen:

  | List | Offers | Adds |
  |---|---|---|
  | Blend Shape | The geometry's targets | A blend shape of the target, with a weight of 0 |
  | Shape of | The other meshes with as many vertices and faces | A target that is that mesh's shape, and a blend shape of it |
  | Lattice | New Lattice, and the scene's lattices | A lattice round the mesh, or a deformer that bends by the lattice chosen |
  | Wrap Round | The other meshes | A wrap bound to that mesh |
  | Skin | The scene's skeletons, each by its topmost joint, for a mesh with no skin | A skin bound to every joint of that one |

  A list with nothing to offer is not shown. A new lattice becomes the selection, so the editor then
  shows it.

**A lattice** shows its points under Lattice:

- **Points** is how many there are along each axis. They cannot be changed while a point has keys,
  and a line says so.
- **Interpolation** is Trilinear or B-Spline.
- **The selected point's offset** is three numbers, under the point's number. With several points
  selected, the editor says how many.

#### A joint in the properties editor

`rig::JointRows` in `src/control/rig/` draws what a 3D joint has beside its placement, under the
heading Rest:

- **Rest Translation, Rest Rotation and Rest Scale** are three numbers each. The angles are in the
  joint's rotation order. A drag is one change, named `edit rest`. The joint's own numbers and keys
  stay, so the joint moves with its rest, and so does a mesh that is bound to it. `joint::move`
  moves a joint and leaves the mesh where it is. A rest with a scale of zero on an axis is not
  taken.
- **Length** is the bone's, as one change named `length`.
- **Axis** is which way the bone runs: X, Y, Z, -X, -Y or -Z. A choice turns nothing, and is one
  change named `edit axis`. `joint::orient` turns the joint as well.

#### Weights in the properties editor

The Mesh tab of a mesh item has the headings Weight Groups, Point Weights and Weight Brush. A mesh
of a figure has them in the Item tab, under what [its slot](#a-figure-in-the-properties-editor)
shows. `rig::Sections` in `src/control/rig/` draws them for either, from a `weight::Target`.

**Weight Groups** lists the mesh's groups in their order:

- A click on one chooses it. The chosen group is the one the views show and the brush paints, which
  is `view::weight::Shown`'s. A mesh with a single group has it chosen.
- The lock at a row's end locks the group, or lets it go. A locked group keeps its weights from the
  brush, from the numbers under Point Weights and from Make Weights.
- Name and Remove Group are for the chosen group. A new name keeps the lock and the choice. When a
  group is removed, the one that takes its place is chosen.
- Add Group adds one, with a name that is free, and chooses it.
- A lock is on a name, and the brush holds it for the session. The choice is on a name too. An undo
  of a new name therefore leaves both on the name that is gone, and the group is not locked.
- **A figure's mesh** has the name of the joint each group follows after the group's own, or None. A
  group is chosen here only when the views colour the mesh by it, so a mesh without the chosen group
  has none.
- **Make Weights**, for a figure's mesh, weighs the selected points again as `weight::automatic`
  does, or every point when none is selected. A mesh that is bound to no joint says so in its place.
  A mesh item has the button [with its skin](#deformers-in-the-properties-editor).

**Point Weights** shows the weights of the points of the selected parts, where an edge brings its
two and a face its corners:

- There is a number for each group that any of the points is in, and for the chosen group. It is the
  mean of the points' weights.
- A drag gives every point the number shown, as `weight::set` does, and is one change named `set
  weights`. The other groups take the difference, unless they are locked or Normalize is off. A
  point with no other group to take it keeps its weight.
- The number of a locked group cannot be changed. A group whose number is dragged to 0 stays listed
  until the selection changes.
- The points that [a weld](#welds) holds are left out of the numbers and of a drag, and a line names
  the mesh that weighs them. With no others selected, the numbers are theirs and cannot be changed.

**Weight Brush** has the settings of [the brush](PickingAndManipulators.md#the-weight-brush):

- Paint Weights turns the brush on, by `brush::on`, and off, by `transform::select`.
- Brush, Weight, Radius, Strength, Falloff, Through the Mesh, Mirror, Mirror Offset, Limit Groups,
  Groups to a Point and Normalize are what `brush::set` sets by name. Weight is shown for the
  Replace brush alone.
- A setting is the brush's at once. It is no step of the history, and is not saved.

#### A figure in the properties editor

`figure::properties::Sections` in `src/control/figure/properties/` draws what the properties editor
shows of a [cut-out figure](#figures).

- **A 2D joint** shows its rest under Rest: a translation, an angle, a scale and a shear. Its Length
  and the list Inherits are there too. A new choice of what it inherits keeps its rest, so the joint
  can move, as `joint::inherit` does without `keep_place`.
- **A figure** shows under Figure the skin it wears, and the pixels to a unit of each image file it
  shows. That number is the image file's, so a change to it is a change for every figure of the
  scene that shows the file. A region keeps its size.
- **A chosen slot** is shown under Slot, above its joint's own headings. It has the slot's name, its
  joint, what it shows, its blend mode, its colour with its alpha, and a check for a two-colour tint
  with the dark colour. A slot given another joint keeps its parts where they are. A tint that is
  turned on starts with black, which changes nothing until another colour is chosen.
- **What the slot shows** is under the next heading, which is the name of its kind. It is the
  attachment chosen with the slot, or the one the slot shows, or its only one, of those the worn
  skin gives it. Every kind has a name.

  | Kind | What is set |
  |---|---|
  | Region | Its translation, angle, scale, size, colour and images |
  | Mesh | Its colour and images, and whether its image stays under the points a drag moves. Its points are counted. Link Mesh To adds a mesh linked to it in the slot picked from the list. Its [welds](#welds) are at the end, and its [weights](#weights-in-the-properties-editor) have headings of their own under it |
  | Linked mesh | Its colour and images. Its source is named, and has the weights |
  | Clip | The slot it ends at, and whether it keeps what is inside it or outside |
  | Point | Its translation and angle |
  | Path | Whether it is closed, and whether its speed is constant |
  | Bounding box | Nothing. Its points are counted |

- **Images** lists the sequence, and a click on one shows it at rest. Under it are the path, the
  size and the pixels to a unit of the file shown. A layer that its file no longer has is marked as
  missing.
- **Layer** is there for a part of a [painted file](#a-figure-from-a-painted-file). It shows the
  layer the part is, with the part's name when that differs, or Missing. Another layer picked from
  the list becomes the part's, and Not This Part [splits the
  layer](#reading-a-painted-file-again) from it. Read Again reads the file again.
- **The buttons** are under the images. Choose Images runs `region::choose_images`, which asks for
  files. Take Image Size, for a region, reads the images again and gives the region the
  size of the one it shows.
- **Trace** is there for a region and a mesh. It has the threshold, the tolerance, the padding and
  the smallest island of paint to keep, as [`region::trace`](Scripting.md#meshes-of-a-figure)
  describes them. Points Inside turns on the spacing of points inside. None of these is a change of
  the scene, and the menus' Trace uses them too. Trace Image traces the image shown at rest.
- **Welds** are the last rows of a mesh. Each names the mesh it takes weights from, and has the
  weld's Distance and an Unweld button. Weld To welds the mesh to the one picked from a list of the
  figure's other meshes, at the distance `region::weld` gives when none is named.
- With several slots of one joint chosen, the editor says how many and shows none of them.
- **Each change is the one a script's command makes**, with the same name in the history. A number,
  a colour or an alpha is written as it is dragged, and is one change when the drag ends.
  `figure::LiveChange` takes each step back before it makes the next, so the command it records
  goes from the start of the drag to its end. A value the command refuses is not written. A drag
  ends too when its widget stops being shown or its editor closes. It is dropped when the figure is
  changed by anything else.

#### The draw order view

**The draw order view** (`draw-order`) lists the slots of one [figure](#figures) in their setup draw
order, the front at the top. `figure::order::OrderPanel` in `src/control/figure/order/` draws it.

- **Which figure.** It lists the figure that is selected or has a selected joint. With several, and
  with none, it stays with the one it listed last. It starts with the first figure of the scene.
- **A row** has the slot's name, its blend mode, and an eye that hides and shows what the slot shows
  as the outliner's does. The row is dimmed while the views do not show it. A row too narrow for all
  of this leaves out the clip first and then the blend mode, and cuts its name.
- **Clips.** A slot says where a clip starts and where it ends, and the slots it clips are indented.
  The panel reads this from the parts the views draw, so it follows the engine's rules: of two clips
  that overlap, only the first counts. A figure that is hidden from the views tells of none.
- **A click** chooses the slot, as a click on its row in the outliner does.
- **A drag** takes the row's slot along, or every chosen slot of the figure when the row's is one
  of them. Those come together around the row that is held, in the order they had. The views follow
  each step. The drag is one change, named `draw order`, which `figure::LiveChange` records when the
  row is let go or the editor closes. A row brought back to where it was pressed leaves every slot
  where it was. The row that is let go is not clicked.
- **`slot::forward`, `slot::backward`, `slot::to_front` and `slot::to_back`** move the chosen slots
  the same way, of several figures too, in one change of the same name. Forward and backward are by
  one place, and no slot passes another that moves with it.
- **The order comes from a `figure::order::Source`**, which reads it and makes the change.
  `SetupOrder` is the setup order's. Nothing else in the panel depends on where the order is held.
  `command/figure/order/Order.h` has the functions that move slots in a list and give a figure the
  list.

**The timeline** (`timeline`) plays the frames and shows the selected items' keys along them.
`TimelineEditor` in `src/control/` draws it, and [Animation.md](Animation.md#the-timeline-editor)
describes what it does.

**The graph editor** (`graph`) draws the selected items' curves over frames and values, and
reshapes their keys. `GraphEditor` in `src/control/` draws it, and
[Animation.md](Animation.md#the-graph-editor) describes what it does.

**The render view** (`render-view`) and **the render settings** (`render-settings`) show the
render and edit what it is rendered with. `RenderView` and `RenderSettingsEditor` in
`src/control/` draw them, and [Rendering.md](Rendering.md#the-render-view) describes what they
do.

**The materials panel** (`materials`) lists the scene's materials in the order of their names.
`shading::MaterialsPanel` in `src/control/shading/` draws it.

- A click on a row chooses its material. The first row, No Material, chooses none. The choice is a
  `selection::ChosenMaterial`, which every materials panel and material editor shares. It is not
  saved, and undo does not change it.
- New, Duplicate and Delete run the document's operations. New and Duplicate choose what they made.
- The Name field renames the chosen material when its typing ends.
- Assign to Items gives the chosen material to the selected items, and Assign to Faces to the
  selected faces of each selected mesh. With No Material chosen, each takes the material off. A
  button with nothing to act on is disabled.

**The material editor** (`material`) shows the slots of the selected mesh item, and the inputs of
the chosen material. `shading::MaterialEditor` draws it, `shading::InputRows` the headings, and
`shading::InputWidgets` each input's row, which the pattern graph draws too.

- With one mesh item selected, each slot is a row that names the slot and its material. A click
  chooses that material and the slot, which can then be renamed or removed. When another item is
  selected, the material of its first slot that has one is chosen. An item that wears none leaves
  the choice as it was.
- The inputs are those of `material::openPbr()`, under a heading for each lobe. A row leaves its
  lobe's name out of its label. Metalness is in the Base lobe, as OpenPBR has it. Base and Specular
  start open. Each material editor keeps its own folds while the editor runs.
- A number with two ends to its range is a slider, and any other a field that is dragged or typed
  into. A colour is a swatch that opens the picker, a flag is a check box, and a normal or a tangent
  has only a texture. An input that is not set shows its default.
- A colour set on an input that had none is in `lin_rec709_scene`. One that is set keeps its space,
  which the picker names. `render::DisplayColours` turns either into the colour the display shows.
- The texture button asks for an image with the platform's dialog. An input that reads one shows
  the file's name, and a list under it: the channel for a number, the colour space for a colour, and
  which way green points for a normal map. A uniform input has no texture button.
- The clear button lets the input take its default.
- An input fed by an attribute or a pattern shows its name, and can be cleared or given a texture. A
  surface that is not OpenPBR Surface is named, and none of its inputs are shown.
- A drag is written into the material as it happens, so the views and a render follow it.
  `shading::InputEdit` records it as one `command::Material` when it ends, or when another material
  is shown. Every other edit is one operation of the document.

**The pattern graph** (`patterns`) shows the chosen material's terminals and pattern nodes as nodes
joined by links, and edits them. `shading::PatternEditor` draws it with
[`ui::graph::Graph`](../api/ui/ImmediateMode.md#a-graph-of-nodes), and `shading::PatternGraph`
makes the graph of a material. Every edit is one operation of the document, so it is one change in
the history, and a rendered view follows it.

- **The nodes.** The surface has a node, and so do the displacement and the volume when the
  material has one. A pattern node is titled by its name. Its sockets are its definition's inputs
  and outputs, each in its type's colour. The surface's node has the inputs of the Base, Specular,
  Emission and Geometry lobes, and every other input that is set. All Inputs shows the rest.
- **A link** can be made only between an output and an input of one type. The input cannot be one
  value over the surface, and the link cannot close a circle.
- **Where a node is** is the material's own, so a save and an undo keep it, and MaterialX's
  documents hold it. A node that was never moved is placed by what reads it: a column for each step
  away from the terminals. The first drag settles every node where it is shown.
- **The Node tab** beside the graph has the one selected node's name, its definition and its inputs.
  They are set as the material editor's are. An input with a list of choices is a list, a vector has
  a field for each component, and a file is chosen with the platform's dialog.
- **The Add tab** lists the nodes a material can hold from MaterialX's own definitions, under each
  of its groups. A kind of node with several definitions folds out to one for each choice of types.
  Words typed over the list search it. A click adds the node in the middle of the graph and selects
  it. A material with no displacement is offered one here.
- **Delete** deletes the selected nodes, by the button or by the key while the cursor is over the
  editor and no field is being typed in. The surface stays. Escape drops a drag under way.
- **Frame All** puts the nodes in the middle.

`scene::look::definitions()` gives the definitions, read from moya's own MaterialX libraries the
first time they are needed.

## Shaded views

A view that shows meshes draws their surfaces in its scene pass, before its wireframe.
`ShadedPass` in `src/view/ShadedPass.h` does it, with the editor's own pipelines and shaders in
`vertical3d/shaders/`.

**Triangles.** `brep::triangulate()` in `api/brep/Triangulation.h` cuts each face into
triangles by ear clipping in the face's plane, so a concave face is cut inside its outline.
`brep::triangulateFace()` cuts one face. A face ear clipping cannot cut, one whose points lie on
a line, is fanned from its first corner. Each triangle winds counter-clockwise seen from
outside, the reverse of the face's loop.

Each vertex gets one copy for each different set of values its corners carry. A corner carries
a normal, a texture coordinate from the first `Uv` layer on corners, and a colour from the first
`Color` layer on corners or points. Corners that agree share a copy. `Triangles::uvs` and
`Triangles::colors` are empty when the mesh has no such layer. Which normal a corner carries:

- **Smooth shading** asks for `brep::Normals::Stored`, which lights each corner as the mesh's
  `flat`, `sharp` and `custom_normal` layers say, by the rule under
  [Normals are derived](#meshes). A mesh with no `flat` layer is lit flat.
- **Flat shading** asks for `brep::Normals::Face`, which lights each corner by its face's normal
  whatever the mesh stores, so every face shows.
- `brep::Normals::Vertex` lights each corner by the average of the normals of the faces around
  its vertex, each weighted by its angle there. No view asks for it.
- A face whose stored normal is zero, as an extrude's ring is until it is moved, takes its
  normal from its points, and +z when those have no area.
- **A rendered view** shades its meshes smooth until it has a picture. It then draws them filled,
  with nothing culled, for their depth alone, as [Rendering.md](Rendering.md#a-rendered-view)
  says.

**Uploads.** A mesh is drawn as [its deformers](#deformers) leave it. Its shape is uploaded once for
each shading a view draws it in, and again only when the shape's revision is another. A frame that
moves none of its points uploads nothing. Neither does a move of the item, whose placement
reaches the shader as a push constant at each draw. Items that show one geometry as it is held
share an upload, and a deformed item has its own, with another for its shape as a game shows it.
An upload no view drew in a frame is let go, through the frame ring, once the frames that read it
are done.

**Colour.** A mesh with a `Color` layer is drawn in the colours `Triangles::colors` gives each
vertex, without their alpha. A mesh without one is drawn in `ShadedPass::surface`, a light grey.
The colour is a vertex attribute.

A face that wears a material is drawn in the material's base colour instead, times its base weight,
as `render::DisplayColours::baseOf()` gives it. That converts the colour to linear sRGB, clamps it
to what the display can show, and encodes it. A colour or a weight that a texture, an attribute or a
pattern feeds is drawn as its default. A face with no material keeps the mesh's own colour.

**By weight.** A view shows weights while its `SHOW_WEIGHTS` flag is on. Every view that shows
meshes shows them while [the weight brush](PickingAndManipulators.md#the-weight-brush) is on. It
draws a mesh by its points' weights in one group, in place of its colours and materials.
`view::weight::Shown` says which group, for every view, and its `in()` whether a view shows weights.
A mesh that does not have the chosen group is drawn by its only one, and one that has several is
drawn in its colours. A weight of 0 is blue, and the colour runs through cyan, green and yellow to
red at 1. A copy of the mesh carries the weights in the red of its colour layer with an alpha of 0,
and the fragment shader finds the colour at each pixel. The colour is therefore right between two
points as well. Each group shown has an upload of its own. A rendered view does not show weights.

`view::weight::mark()` draws a small box round each point that needs work, over the surfaces. A
white one is in no group. A magenta one is in more groups than the limit, which is 4 at first, and
0 marks none. The group and the limit are settings of the session, which `view::weights`
sets. No document or project holds them.

**The weights of a figure's mesh** are drawn over its image by `weight::FigurePass`, which
`figure::Pass` runs after the parts of each figure. A nearer figure therefore covers the colours of
one behind it, and a part of the same figure does not. They follow these rules:

- The colours are those of a mesh item, half transparent and with no light on them.
  `shaders/weight_ramp.glsl` holds the ramp for both shaders.
- `Shown::ofFigure()` finds the group. It is the chosen one, in every mesh that has it, or a mesh's
  only one while none is chosen. Any other mesh shows its image alone.
- A linked mesh is drawn by its source's weights, and a clip cuts the colours as it cuts the image.
- A view shows them while it shows figures, whether or not it shows meshes. `Shown::inFigures()`
  says so.
- Each figure's colours are one upload for every view. They are worked out again when the scene's
  revision moves, and uploaded again only when a weight, a bent point or the group is another.

The marks are drawn on a figure's meshes too, where the joints bend them. A white one is at a point
in no group that a joint follows, since such a point moves with the slot's joint. A mesh bound to no
joint has no marks.

An upload holds its triangles in the order of the material slots they are in. A mesh that wears a
material is drawn once for each slot, and one that wears none is drawn once. The push constant holds
the item's placement and the slot's colour, so a change to a material, or to which one a slot has,
uploads nothing.

**The light** is at the eye. A surface facing the view is drawn in its colour, and one seen edge
on keeps 30% of it. Either side of a surface is lit alike, so a back face is not black.

**Display.** Each view keeps its own `ViewPort::Display`. The View menu sets the active view's:

| Command | Sets | Default |
|---|---|---|
| `view::shade::flat`, `smooth`, `rendered` | The shading | Smooth |
| `view::cull::none`, `front`, `back`, `both` | Which side of the triangles is left out | Back |
| `view::rendermode::front::points`, `lines`, `fill` | How the front of a triangle is drawn | Fill |
| `view::rendermode::back::points`, `lines`, `fill` | How the back of a triangle is drawn | Fill |

The front is the side a face's outward normal points to. A view draws each mesh twice, once
keeping the front in the front's fill and once keeping the back in the back's, and the cull
leaves out the side it names. The default fills the front and leaves the back out. A closed
surface looks the same either way, and its back is never drawn.

**Depth.** Every surface is drawn at a depth bias that pushes it back, so the wireframe drawn
over it at the same depth stays in front. A point or line fill needs a device feature,
`fillModeNonSolid`. On a device without it a side asked for that way is drawn filled, and the
log says so once at startup.
