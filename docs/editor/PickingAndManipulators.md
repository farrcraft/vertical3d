# Picking and manipulators

How a click finds an object or one of its parts, how a manipulator's handles move the selection,
and how a drag paints weights.

## Picking

A pick answers "what is under the cursor?" with a CPU ray cast against the meshes. No GPU work or
readback is involved, so a pick is answered inside the click's event handler. A camera or a light
is picked by its glyph, the lines it is drawn with, and a joint of either kind by its ball and its
bones. A 2D joint is also picked by the parts of its figure that are on it.

`v3d::editor::tool::Picker` builds a `v3d::type::geometry::Ray` with `Camera::ray()`, which
unprojects the cursor at the near and far depths. It returns a `Picker::Hit`: whether anything
was hit, the item's id, the kind of thing hit, the component's index, and for a part of a figure
the id of its slot.

What a click tests depends on the select mask:

| Mask | Test | Winner |
|---|---|---|
| Object, Mesh, Face, on a mesh | The ray against the triangles each face is cut into | Nearest to the camera |
| Vertex, Edge | Each vertex or edge projected to the screen; within 5 pixels of the cursor counts | Nearest to the camera |
| Vertex, Handle, on a curve | Each control point, or each Bezier handle, projected to the screen; within 5 pixels counts | Nearest to the camera |
| Vertex, Handle, on a figure | Each point of its meshes and of what its slots show without an image, or each handle of a path, projected to the screen; within 5 pixels counts | Nearest to the cursor in one figure, then nearest to the camera |
| Edge, on a figure | Each edge of its meshes projected to the screen; within 5 pixels counts | Nearest to the cursor in one figure, then nearest to the camera |
| Vertex, on a lattice | Each control point where the frame has it, projected to the screen; within 5 pixels counts | Nearest to the camera |
| Object, on a lattice | Each line between its points projected to the screen; within 5 pixels counts | Nearest to the camera |
| Object, Light, Camera, on a light or a camera | Each segment of its glyph projected to the screen; within 5 pixels counts | Nearest to the camera |
| Object, on a joint | Each segment of its ball and bones projected to the screen; within 5 pixels counts | Nearest to the camera, and over everything else while the view draws joints in front |
| Object, on a part of a figure | The ray against the figure's plane, then the parts there from the front of the draw order. A part counts where it is not clear | Nearest to the camera by the figure's plane |

Vertices, edges and glyphs are drawn one pixel wide and have no area, so they are found by
screen distance instead of by the ray. Every candidate is measured by its depth in the view, from
0 at the near plane to 1 at the far one. A mesh is measured where the ray meets it, and a segment
at its point nearest the cursor. A mesh and a glyph under one click are therefore compared
fairly, in a perspective view and an orthographic one. A joint drawn in front is the exception. It
wins over any mesh or glyph under the click, as it is drawn over them, and the nearest joint wins
among joints.

Rules the picker follows:

- The ray is moved into each mesh's own space by the inverse of the mesh's matrix. The
  geometry is not moved. `Ray::transformed()` does not renormalise the direction, so a distance
  along it is the same distance along the world ray, and gives the hit's place in the world.
- A mesh whose bounding box the ray misses is skipped.
- A face is cut into triangles by `brep::triangulateFace()`, as the shaded pass and the exports
  cut it. A concave face is hit only inside itself.
- A mask that selects whole items hits a mesh where its deformers put it. A component mask hits a
  mesh's parts where the geometry the item holds has them, since an edit works on those points.
- Picking tests geometry, not pixels. A mesh hidden behind another is still hit if the ray
  reaches it.
- **A click on a figure passes through what is clear.** A part counts where the alpha of its
  image, its slot and its region together is at least 0.05 (`figure::CLEAR`). Elsewhere the click
  goes on to the part behind it, then to what is behind the figure. A clip counts, and a part
  whose image cannot be read counts all over. The hit is the joint the part's slot stands on.
- A figure is one thing in depth, as it is drawn. A mesh before its plane is hit first, and the
  figure is hit before a mesh lying in its plane. Its glyph and its bones are over its parts.
- A click picks only what the view draws. `ViewPort::visible()` returns a `ViewPort::Visible` from
  the view's display flags and the camera it looks through, and drawing, the picker and the
  transform tool all ask it. A view that hides lights picks no light, one that hides joints no
  joint, and one that hides figures no part of a figure. One that hides handles picks no curve
  handle and grabs no manipulator handle. A view through a scene camera never picks that camera.
- The view's camera matrices are rebuilt before the cast, so a pick does not depend on a frame
  having been drawn since the camera moved.

**Select masks.** `SelectMask` is one of Object, Mesh, Light, Camera, Curve, Vertex, Edge, Face
or Handle, and `tool::Select` holds it. Keys 5 to 8 set Object, Vertex, Edge and Face, and the
Select menu and each viewport header's mask menu set all nine. Changing the mask
clears the component selection. `selectMasks()` lists the nine in the menus' order, those that
select whole items first, and each mask's name is in that one table. The `select::mask::`
commands, the menus and scripts all read it.

- **Object, Mesh, Light, Camera and Curve select whole items.** Object takes every kind, and each
  of the others takes only its own kind. A mask that does not take a kind never hits it, so a light
  behind a mesh can be clicked under the light mask.
- **Vertex, Edge and Face select the parts of meshes.** Vertex also selects the control points of
  curves, of every type, those of [lattices](Scene.md#lattices), and the points of a figure's
  meshes and of its [clips, boxes, points and paths](Scene.md#clips-boxes-points-and-paths). Edge
  also selects the edges of a figure's meshes, and nothing on a curve or a lattice. Face selects
  nothing on any of the three.
- **Handle selects the handles of Bezier curves** and of a figure's paths, and nothing else. A
  Bezier point's left and right handles are selected apart from each other and from the point.

**What a curve shows.** While the mask is Vertex or Handle, a selected curve item draws a small
box at each control point, and the lines between a NURBS curve's points. While the view also
shows handles, it draws a line from each Bezier point to each of its handles, with a box at the
handle's end. `view::show::handle` therefore shows a curve's handles and a manipulator's together.
A selected point or handle is drawn in the selection's amber. A figure's clips, boxes, points and
paths show their points and handles in the same way, while the figure or the joint they stand on is
selected. A selected lattice shows a box at each of its points.

**What a figure's mesh shows.** Under the Vertex and Edge masks, a view that shows figures draws
the edges of each mesh on a selected joint, or of every mesh of a selected figure, where the joints
bend them. Under Vertex it draws a box at each point too. An edge the artist fixed has a colour of
its own, and a selected point or edge is amber. The amber outline round the mesh is left out
meanwhile, since it would look like selected edges. A linked mesh shows the points and edges of its
source, where the linked mesh is, so selecting one there selects it on the source.

**What a click does.** `tool::Select` picks on the press, not the release.

- An object must be selected before any of its parts can be. Component masks test every selected
  mesh, curve and lattice, so a component selection can span several objects. The points of a figure
  can be selected while the joint they stand on is selected, or the whole figure. They belong to the
  figure, so `Picker::Hit::item` names it and not the joint.
- Under a mask that selects whole items, a click on an item it takes selects that item and
  nothing else. A click on nothing clears the whole selection.
- A click on a part of a figure [chooses its slot](Scene.md#chosen-slots) and selects the joint it
  is on, so the manipulator is on that joint at once. Select > Whole Figure (`select::figure`) goes
  from there to the figure, or a click on the figure's own box does. `Picker::Hit::slot` names the
  slot.
- In a component mode, a click on a part selects it and clears every other part of every mesh.
  A click on a part that is already selected clears it along with the rest. A click on nothing
  clears the components and keeps the objects selected.
- While Left Shift is held (`select::add`, which `tool::Select::adding()` follows), a click
  toggles the object or part under the cursor and leaves the rest of the selection alone. A
  click on nothing changes nothing.

**A rubber band.** A press on nothing is applied as a click at once, and then held. If the
cursor moves more than 4 pixels along either axis before the release, the drag is a rubber band,
and the release selects everything inside the rectangle under the select mask. A smaller
movement is a click. A band adds to what the click left, so it replaces the selection, or adds
to it while Left Shift is held. A band never deselects.

`Picker::inside()` decides what a rectangle holds, through the same screen projection a vertex
or edge pick uses:

| Mask | Inside when |
|---|---|
| Object, Mesh, on a mesh | Every corner of its bounding box projects inside |
| Object, Light, Camera, on a light or a camera | Every point of its glyph projects inside |
| Vertex | It projects inside |
| Object, on a lattice | Every one of its points projects inside |
| Vertex, Handle, on a curve, a lattice or a figure | The point or the handle projects inside |
| Edge, on a mesh or a figure | Both its ends project inside |
| Face | Every vertex of its loop projects inside |

A band takes a 2D joint by its ball and its bones, and not by its parts of a figure. A band selects
hidden parts, as a click does, because it tests geometry and not pixels. A point
behind the camera is never inside. The band is measured in the view where it started, and is
drawn in the `ui` pass as a one-pixel outline in window pixels.

**One button, three tools.** `Pointer` routes the left button in this order:

1. The ui is offered the press first. If it takes it, the matching release goes to the ui too.
2. A press on a divider between views moves the divider, and no tool sees it.
3. Otherwise `tool::Router` offers the press to the tools in turn, and the first that takes it has
   the gesture until the release:
   - `tool::CameraControl` takes it while a camera move is in force, held by a modifier (Alt or
     Ctrl) or latched from the View menu's Navigate submenu.
   - `tool::Transform` takes it when the cursor is on a manipulator handle.
   - `tool::Select` takes any press, and picks.

A press is one tool's gesture from start to end. A modifier pressed in the middle of a handle
drag or a rubber band does not start a camera move, and the release ends the gesture it began.

The middle button drives the camera alone. Holding it turns the camera with the arcball, and
letting it go ends the drag, whatever the left button is doing.

### Driving a camera

`tool::CameraControl` drives the camera of the view a drag starts in. Its move is chosen two ways:

- **Held.** `view::camera::dolly` (Left Alt), `view::camera::truck` (Left Ctrl) and
  `view::camera::pan` (the middle button) last while they are held. `view::camera::zoom` is a
  held command with no binding.
- **Latched.** The View > Navigate submenu's `camera::truck`, `dolly`, `zoom`, `pan` and `pitch`
  latch a move, which lasts until the same item is chosen again or a transform mode is chosen.
  The menu checks the latched move.

A held move wins while it is held, and the latched one comes back when it is let go. Releasing
a held move ends that move only.

| Move | Perspective view | Orthographic view |
|---|---|---|
| Zoom | A drag right narrows the angle of view, from 1 to 170 degrees | A drag right shows less |
| Dolly | A drag right moves the eye forward along the view | As zoom: the picture is the same from anywhere along the view |
| Truck | Moves the eye sideways and up or down | The same, scaled to the view |
| Pan | Turns the camera with an arcball | Nothing |
| Pitch | A drag up turns the camera to look up | Nothing |

An orthographic view is not turned, because the fixed views are orthographic and a turn would
leave them showing something else.

Background: [ADR-0014](../adr/editor/0014-editor-pick-by-cpu-ray-cast.md)

## Component selection

**An item holds whether it is selected as a whole, and the scene holds which of its parts are.**
`Scene::components()` is a `Components`. For each mesh item, by its `id()`, it holds the indices of
its selected vertices, half edges and faces in the item's geometry. For each curve item it holds the
numbers of its selected control points and handles, and for each lattice those of its selected
points. For each figure it holds those of the points and edges of its meshes, and of the points and
handles of what it holds without an image.
Neither `api/brep` nor `api/curve` holds a selection.

- **A curve's parts are numbered across all of its curves.** Control points are numbered from
  zero, the first curve's first, so a point's number is the count of points in the curves before
  it plus its place in its own curve. A point has two handle numbers, twice its own for its left
  handle and one more for its right, and only those of a Bezier point name a handle.
  `CurveParts.h` converts between a number and the curve and point it names. Adding or removing
  a curve renumbers the parts of every curve after it.
- **A figure's parts are numbered across all of its attachments**, in their order, whatever its
  slots show. `flat/outline/Parts.h` numbers the points and handles, and `flat/outline/Edges.h` the
  edges. A mesh numbers its points as its geometry does its vertices. It numbers whole edges, not
  half edges, so an edge has one number. A linked mesh has none of its own.
- **Which parts an item has is one rule**, in `scene/item/Parts.h`. A mesh has vertices, edges and
  faces. A curve has control points, and has handles only when one of its curves is a Bezier curve.
  A lattice has points. A figure has points when it has a mesh, a clip, a box, a point or a path,
  edges when it has a mesh, and handles when it has a path. `holds()` says whether a part of an
  index is there, and `hasKind()` whether the item has that kind of part at all. A click and a
  script both ask it.

- **The selection belongs to the item, not the mesh.** Two items that show one `BRep` select its
  parts apart.
- **A deformed mesh shows its parts where an edit moves them.** While one is selected under the
  Vertex, Edge or Face mask, or any of its parts is selected, a view draws two wireframes. The
  mesh as [its deformers](Scene.md#deformers) leave it is in the unselected colour. The geometry
  the item holds is over it, with the selected parts and marked edges, and nothing hides it. The
  handles pivot at the parts there, and dragging one moves the points the item holds. No move is
  carried back through the deformers.
- **An edge of a mesh item is selected when either of its halves is.** `Components::edge()` says
  so. A click selects the half edge it hit.
- **An index names whatever part holds it now.** A change to a mesh's numbering clears the
  component selection of every item that shows the mesh, through
  `Scene::deselectComponents(geometry)`, and an operation then selects what it means to leave
  selected. A topology command's undo and redo clear it the same way.
- **A figure's mesh that is cut again keeps its selected edges.** The cut numbers its edges anew,
  and each selected edge is found again by the two points it joins. One that is no longer there is
  not selected. A change to how many points a mesh has clears the figure's selected parts.
- **An operation on a mesh two items show runs once**, with the selection of the first selected
  of them in scene order. The other items lose their component selection.
- Removing an item, and clearing the scene, drop its parts. A document does not save the
  selection.

Background: [ADR-0121](../adr/editor/0121-editor-component-selection-belongs-to-the-item.md),
[ADR-0126](../adr/editor/0126-editor-the-handle-mask-selects-bezier-curve-handles.md)

## Manipulators

A manipulator is the set of handles that moves, turns or resizes the selected meshes.
`manipulator::Translate`, `manipulator::Rotate` and `manipulator::Scale` derive from `Manipulator`.
`tool::Transform` holds all three and has four modes: none (Select), translate, rotate and scale.
One mode is active at a time, and the Select mode shows no handles.

**What the handles move follows the select mask.** `Target` holds it. Under a mask that selects
whole items it is the selected items of the kinds the mask takes, and a manipulator writes their
transforms. A light mask therefore moves the selected lights and leaves a selected mesh where it
is. A camera or a light ignores its scale. A joint is moved from where its rest and its pose put
it, and what is written is its own placement, measured from the rest. A 2D joint moves in its
figure's plane alone, as [below](#a-2d-joint). In a component mode it is the distinct vertices of
the selected components: one for a vertex, two for an edge, and the loop of a face. A vertex shared
by two selected components moves once. Two meshes can share one geometry, as an import makes of two
nodes on one mesh. A vertex both of them select moves once, as the first of them places it. On a
curve it is the selected control points under Vertex, and the selected handles under Handle. On a
lattice it is the selected points under Vertex. A component target may span every selected object,
meshes, curves, lattices and figures together, and with no component selected there are no handles.

**Moving components.** Each vertex is moved in world space, through its object's matrix, and
written back in the object's own space. The object's transform does not change. Every face with a
moved corner gets its normal recomputed from its points, by Newell's method; a face squashed to no
area keeps the normal it had. A mask change ends a drag under way, and the change made so far is
recorded.

**Moving a curve's parts.** A control point moves in world space as a vertex does. A Bezier
point carries its two handles with it, through the same motion, so a turn turns them about the
pivot. The curve then places its automatic and vector handles again from the moved points. A
moved handle is retyped:

- A moved vector handle becomes free.
- A moved automatic handle becomes aligned, and so does the point's other handle if it is
  automatic.
- When the moved handle and the other are both aligned, the other turns to the far side of the
  point, in line, and keeps its length.

The undo record holds every curve of each curve item it touched, whole, so undo restores a
handle's type as well as its place. A move that would leave a curve that cannot be evaluated,
such as one with a point at infinity, leaves that curve as it was.

**Moving a lattice's points.** `LatticePart` holds the selected points of one
[lattice](Scene.md#lattices). Each moves in world space from where the frame shows it, so a keyed
point starts from where its curves put it. It is written back as an offset in the lattice's own
space. With auto key on, the numbers the gesture moved are keyed at the current frame in the same
change. The undo record holds every offset from before and after.

**Moving a figure's points.** `FigurePart` holds the selected points and handles of one figure. Each
moves from where the view draws it, in its figure's plane, so the part of a motion out of the plane
is dropped. It is written back in the space of its slot's joint, and one that joints bend is
written so that it stands where it was put with the joints as they are. A path's points and handles
do what a curve's do, and a point attachment turns with a rotation. A joint scaled to nothing leaves
its points where they are. The undo record holds the figure's setup from before and after.

**Moving a figure's mesh.** `FigurePart` moves the points of a mesh as it does the others, and an
edge moves the two points it joins. A point that joints bend goes as far as the cursor does.

- The image follows the points, since each keeps its UV.
- `brep::flat::movePoints()` makes the move, so the mesh is cut again when a triangle would turn
  over. Each step of a drag starts from the mesh as it was grabbed, so a drag that comes back leaves
  the triangles it began with.
- A mesh cannot take every move. A point may not cross an outline or a fixed edge, for example, and
  a mesh that folds over itself or has several UVs at a point takes none. The mesh then keeps the
  last shape it could take while the handles go on with the cursor, and the log says why at the
  release. `transform::poly::move` is refused with the reason and moves nothing.
- Each step applies the [welds](Scene.md#welds) of the figure's meshes, from the weights at the
  start of the drag. A point that is dragged along a seam takes the weights of each place it passes.
- The points of a linked mesh are its source's, so a drag of one changes both. The handles are where
  the source is shown when its joint is selected, and otherwise where the first linked mesh on a
  selected joint is.

**Where the handles are.** Handles are drawn at the pivot: the mean of the selected objects'
origins, or of the moved vertices, control points and curve handles in world space. For one
object that is its own origin, where its transform pivots. Their length is a fixed number of
pixels (90), converted to world units through the `Screen` a manipulator is given: a view's
camera and its region of the window. A handle therefore keeps its on-screen size at any
distance. Handles are drawn in the handle pass, which has no depth test.

**Moving a set.** Everything the target holds moves in one gesture, about the one pivot. A
manipulator measures a `Motion` (an offset, a turn and a stretch) and the target applies it:

- A translate moves every object by the same offset.
- A rotate turns each object, and carries its origin round the pivot by the same turn.
- A scale multiplies each object's own scale, and scales its distance from the pivot: along the
  handle's direction for an axis handle, and all three ways for the centre handle.

A rotate or a scale of several objects therefore changes each one's translation as well. A drag
keeps the set it grabbed, so a selection change mid-gesture does not change what moves.

**Grabbing.** A handle is picked by projecting it to the screen and measuring the cursor's
distance from its segments; within 6 pixels counts. The handle under the cursor is highlighted
before it is grabbed. `Manipulator::Axis` is X, Y, Z or None; None is the centre handle.

**Dragging.** `apply()` receives the cursor positions before and after one motion event. It
measures the change and adds it to the transform. It never writes an absolute value.

| Manipulator | Axis handle | Centre handle |
|---|---|---|
| Translate | Moves along the axis by the drag's component along the handle's projection on screen | Moves in the plane of the screen |
| Rotate | Turns by the angle the cursor swept around the pivot on screen, so the object follows the cursor; the sign depends on whether the axis points into or out of the screen, and on the view's hand | Tumbles about the camera's axes |
| Scale | Multiplies that axis's scale by the drag along the handle, relative to the handle's length | Scales all three axes; dragging right or up grows the object |

More rules:

- A handle pointing straight at the viewer projects to a point and contributes nothing.
- A rotate ring that is nearly edge-on to the view cannot be grabbed. In an axis view, only the
  ring facing the viewer can be turned.
- The scale manipulator always uses the object's own axes, whatever the coordinate space. For a
  set, the handles follow the first selected object's axes, and each object scales along its own.
  A joint's own scale is measured from its rest.
- A scale keeps its sign, so a mirrored object stays mirrored. On each axis it stretches, its size
  is kept at 0.01 or above, and so is the factor a distance from the pivot scales by. A drag
  therefore cannot turn an object or a set inside out, and cannot mirror one. A move and a turn
  leave every scale as it is.
- In local space, the handles line up with the first selected object's axes. Beneath a mirrored
  parent, the z handle runs along the object's z the other way.
- A turn turns an object in the world as the cursor goes, beneath a mirrored parent too.
- `Manipulator::Space` is Global or Local and starts as Global. No command changes it yet.
- Changing the mode ends any drag under way, and the change made so far is recorded for undo.

**What a drag changed.** Each object is compared with where the frame showed it when it was grabbed,
which a curve may put elsewhere than the object holds it:

- With auto key on, only the numbers that left where they were shown are keyed. A rotation is keyed
  whole. A drag along one axis does not key another that a curve drives.
- A drag that ends at the number the object holds is keyed too, when a curve showed another. With
  auto key off it changes nothing, and is not recorded.
- An object let go where it was shown is given back what it held. The same holds for each number a
  gesture left there, such as x after a drag that went right and back while it went up. Rounding
  alone therefore neither moves an object nor keys it.
- A number counts as where it was shown within what a drag is off by. For a translation that is a
  ten-thousandth of the way the drag took the object, or 0.000001 if that is more. For a turn it is
  about a thousandth of a degree. A whole turn of an object with a 3D rotation brings it back. A 2D
  joint counts its turns, so a whole turn changes it.

The points of a lattice follow the same rules, with one fixed distance of 0.00001.

Background: [ADR-0015](../adr/editor/0015-editor-manipulators-edit-the-object-transform.md),
[ADR-0096](../adr/editor/0096-editor-handles-pivot-at-the-mean-of-the-selection.md),
[ADR-0126](../adr/editor/0126-editor-the-handle-mask-selects-bezier-curve-handles.md)

### A 2D joint

A [2D joint](Scene.md#2d-joints) moves only in the plane of its figure. When everything the target
holds is a 2D joint, only the handles that stay in the plane are drawn and grabbed:

| Manipulator | Handles | Writes |
|---|---|---|
| Translate | x, y and the centre | The translation |
| Rotate | The ring about z, square to the plane | The angle |
| Scale | x, y and the centre | The scale |

- **The axes.** In global space the handles line up with the figure's own x and y, not the
  world's. In local space, and for scale, they follow the first joint's x, with y square to it in
  the plane.
- **The centre of translate** keeps what is under the cursor under it, on the plane. When the plane
  is nearly edge-on to the view, the drag follows the cursor along the line the plane shows as.
- **A turn aims the bone.** The joint's x axis turns in the world by the angle of the drag, whatever
  the joint inherits and however its parent is scaled or sheared. Only the angle changes, and it
  goes on past half a turn. The scale and the shear keep their numbers.
- **Several 2D joints** move about one pivot, each in its own plane. The handles lie in the first
  one's. When an item of another kind is selected with them, every handle is there, and a 2D joint
  takes only the part of the motion that lies in its plane.
- A joint whose parent or figure is scaled to nothing is left as it is.

`manipulator::FlatJoint` does this for a `Target`, through `flat::compose()` and `flat::localise()`.

## Drawing joints

`tool::JointDraw` draws a chain of joints, one with each click. `joint::draw` turns it on, through
`Tools::drawJoints()`. That puts the brush, the manipulators and a latched camera move away, and
choosing any of them turns it off. While it is on, every press in a view is its own.

- **Where a joint goes.** Over a mesh, it goes in the middle of what the cursor's ray meets first:
  half way between where the ray enters the mesh as it is shown and where it leaves. A sheet has no
  other side, so the joint goes on it. Elsewhere it goes on the view's construction plane, the one
  whose grid the view draws. A click over neither, such as one above the horizon, is refused.
- **What it goes beneath.** The one selected joint, whose bone is turned to run to it when that
  joint has no other joint beneath it. A mesh that is bound to it stays as it is. The new joint is
  then the selected one, so the next click goes on from it. With no joint selected a click begins a
  chain.
- **Going on from a joint.** A press within 7 pixels of a joint selects it and makes none, so a
  branch begins there.
- **Placing one with care.** A press shows the joint and the bone to it, a drag moves them, and the
  release makes the joint. Each joint is one change, named `draw joint`.
- **The last joint** has a bone of no length until another goes beneath it.
- **2D joints.** While a [2D joint or a figure](Scene.md#2d-joints) is selected, the joints are 2D.
  They go on the figure's plane, whatever mesh is before it.
- **Escape** goes back a step. It drops the joint that is held, or else ends the chain by selecting
  nothing, or else turns the tool off.

`command::chain::extend()` makes each joint. The status bar says what the next one goes beneath.

## Editing a figure's mesh

`tool::MeshEdit` edits the [meshes of a figure](Scene.md#meshes-of-a-figure). `mesh::draw` turns it
on to add points and edges, and `mesh::erase` to take them away, through `Tools::editMesh()`. That
chooses the Vertex mask, so the points are shown, and puts the brush, the other tools, the
manipulators and a latched camera move away. Choosing any of them turns it off, and so does a mask
other than Vertex and Edge. While it is on, every press in a view is its own.

- **Which mesh.** One whose points can be picked: it stands on a selected joint, or its figure is
  selected. With none, a press is refused and the status bar says to select one. An edit of a linked
  mesh is made to its source.
- **Drawing.** A click inside a mesh adds a point, and so does one on an outline or a fixed edge,
  which then runs through it. The point goes where the button is let go. A click on a point selects
  it.
- **Drawing an edge.** A drag from a point to another fixes the edge between them. A drag to
  anywhere else on the mesh adds a point there with a fixed edge to it, as one change.
- **Erasing.** A press on a point removes it, and one on a fixed edge releases it.
- **What is under the cursor.** `view::figure::aimedAt()` finds it. A point within 7 pixels comes
  first, then an outline or a fixed edge within 7 pixels, and then the mesh in front. Any other edge
  counts as inside, since a cut can move it. The place is found on the mesh as the joints bend it,
  and is given in the space of the mesh's own points.
- **The mark.** The views draw a box at the point or the place a press would act on, and a line to
  it from the point a drag began on.
- **Escape** drops the press that is held, or else turns the tool off.

Each edit is one change, made by a function of `command/figure/mesh/Edit.h` as a scripted one is.
`tool::Previews` holds the tools that show their next press, and draws what they show.

**Whether the image stays.** `mesh::image_stays` says whether the image of a mesh stays where it is
under the points a manipulator drags, or follows them, which it does at first. It applies from the
next drag on. `tool::MeshSettings` holds the choice with the settings of a trace. The menus, the
properties editor and the tools share one, which belongs to the session. No document holds it.

## Moving joints alone

While `joint::move_alone` is on, a drag of a manipulator on joints moves their rests. The meshes
that follow them stay, and so do the joints beneath them, as [Chains of
joints](Scene.md#chains-of-joints) describes. It applies when every selected item is a joint. A drag
is measured from where it began, so the change is one `command::chain::Stay`.

## The weight brush

`tool::WeightBrush` paints the weights of the selected mesh by a drag. The arithmetic is
`v3d::brep::weight::brush`'s, which [Scene.md](Scene.md#weights) describes. The change is made by
`command::weight::paint()`, as a scripted stroke's is. The tool turns the cursor into places on the
mesh, and shows the result as it goes.

- **Turning it on.** `brush::on` or one of `brush::add`, `remove`, `replace` and `smooth` does,
  through `Tools::paint()`. That puts the manipulators and a latched camera move away. Choosing a
  transform mode turns the brush off. While it is on, every view shows weights on the meshes and the
  figures it shows.
- **What it paints.** The mesh that `tool::paintable()` finds, in the group `view::weight::Shown`
  has the views show it by. It is the one selected mesh item, or the mesh that the one chosen slot
  shows. With neither, it is the only mesh on the selected joints or in the selected figures. With a
  mesh to paint, a press anywhere in the view is the brush's, so a stroke may begin beside the mesh
  and a miss does not clear the selection. With none, or several to choose from, the press goes on
  to the tools behind it, and a click selects. The status bar then says what to select. The router
  offers a press to the camera, the brush, the tool that draws joints, the one that edits a figure's
  meshes, the manipulator and the select tool, in that order.
- **Where a stroke goes.** `tool::Surface` holds the triangles of the mesh as it was shown at the
  press, in the world. The brush casts a ray at them every 8 pixels along the drag. Where the ray
  misses, `Stroke::lift()` ends the line, so a drag that leaves the mesh and comes back paints
  nothing between. A skin follows its new weights during the stroke, but the brush stays on the
  surface it began on.
- **What it reaches.** In a view that culls the backs of faces, the brush lies on and reaches only
  the faces that face the view. In any other view it reaches both sides.
- **A figure's mesh** is painted where the joints bend it, from both sides. The brush goes through
  the parts in front of it, as the colours do. A stroke on a linked mesh lies where that mesh is
  shown, and paints its source.
- **The meshes of a [weld](Scene.md#welds)** are one surface to the brush. A stroke goes on over the
  seam from the chosen mesh to those the figure shows beside it, and does the same whichever of them
  is chosen. The points a weld holds take the weights of their source. A stroke that reached only
  points held to a mesh that is not shown changes nothing, and its release says which mesh weighs
  them.
- **When it paints.** `motion()` and `button()` only note where the cursor went.
  `WeightBrush::update()` runs once a frame, before the frame is drawn. It takes back what the
  stroke changed, paints the stroke again as far as it has come, and keeps the change. The release
  records the last one, so the drag is one step of the history. The console lists no line for it.
- **Ending it early.** Escape calls `cancel()`, which puts the weights back. Opening another project
  does as well. A stroke whose mesh something else changes, such as an undo, is dropped and leaves
  that change. For a figure's mesh that is any change to the figure's slots and attachments.
- **The settings.** `brush::set` sets each by name, and [Scripting.md](Scripting.md#weights) lists
  them. [The properties editor](Scene.md#weights-in-the-properties-editor) shows them for a mesh.
  The radius is in the world's units. Until one is chosen, it is a tenth of the longest side of the
  first mesh the brush is used on. A step makes it 1.25 times larger, and a step of strength
  is 0.1. A stroke keeps the settings it began with. A lock on a group the mesh does not have is
  passed over. The settings belong to the session, and no document holds them.
- **How it is drawn.** `view::weight::draw()` draws a `Cursor` flat on the surface, over everything
  else, in the view the cursor is in. The outer ring is the radius, and the inner one is the
  strength's share of it.
