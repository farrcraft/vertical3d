# Figure Weights — A Cut-Out Mesh Weighed, Painted and Welded

Drafted 2026-12-31 against `7fe10413c`. This plan takes up
[CO4](../../roadmap/completed/co04-Weights.md) of [Cut-Out Authoring](../../roadmap/CutOutAuthoring.md),
for release 0.5.0. When it closes, a figure's mesh gets weights that follow its shape when it is
bound, and again on command. The artist paints them in the views, over the image, and changes them
by command and in the properties editor. Two meshes that meet are welded, and stay closed when they
bend.

The plan follows these records:

* [ADR-0335](../../adr/editor/0335-editor-weights-are-an-attribute-listing-each-points-groups.md):
  weights are an attribute on points.
* [ADR-0337](../../adr/editor/0337-editor-automatic-weights-measure-distance-inside-the-mesh.md):
  automatic weights measure distance inside the mesh, a flat one included.
* [ADR-0340](../../adr/editor/0340-editor-a-figures-mesh-is-a-geometry-as-a-mesh-items-is.md): a
  figure's mesh is a `brep::BRep`, and its weights are changed by the same functions as a mesh
  item's.

## Terms

* **Weld**: two meshes of a figure whose weights are equal where they meet.
* **Source**: the mesh of a weld that the weights come from. The other mesh **takes** them.
* **Held point**: a point of the taking mesh whose weights come from the source.

## What the survey found

The tree was read at `7fe10413c`, with the uncommitted last step of
[MeshesFromImages](MeshesFromImages.md). Nothing was built or run.

**The arithmetic is there, and takes a flat mesh.**

* `brep::weight::automatic()` weighs a flat mesh through one layer of cells, and
  `AutomaticTest.cxx` has a case for it. The functions of `weight/Edit.h` and `weight/brush/` take
  any `BRep`.
* `automatic()` takes one mesh. A joint with no part of a bone in that mesh gets no weight, and a
  point that no joint reaches keeps what it had.
* `weight::transfer()` copies weights from the nearest place on another surface. It matches groups
  by name, and has no limit on the distance.

**A figure's mesh is bound by another rule.**

* `bindRegion()` in `command/figure/Meshes.cxx` gives each unweighed point wholly to the nearest
  joint, by straight distance. It measures to a bone of the joint's own length. The views, and
  `skin::bones()`, run a bone to each joint beneath.
* A figure's bind names a group and a joint. Two meshes can name one joint's group differently, so a
  weld has to match groups by joint.
* Each bind holds a matrix from the mesh's points to the joint, as it stood at the bind. Equal
  weights therefore close a seam only when both meshes were bound at one pose.

**The weight commands, the brush and the panel each take a mesh item.**

* `weight::Change::Subject` holds a `scene::item::Mesh`. Its change writes the weights into the
  geometry in place. A figure's `Change` holds the whole setup and gives the attachment another
  geometry.
* `weight::Change` also renames and removes the groups that skins follow. A figure's binds need the
  same.
* `tool::WeightBrush::subject()` looks for one selected mesh item, and reads its shape from the
  scene's evaluation. A figure's bent points come from `view::figure::meshesOf()` instead.
* `control::rig::Sections::weights()` is given a mesh item. The headings of a figure's mesh are
  drawn by `AttachmentRows`.
* For a figure's mesh there is only `region::weigh`, which sets one joint's weight by point numbers.

**Nothing draws a figure's weights.**

* `ShadedPass` colours mesh items through `shaded.frag`, which finds the colour at each pixel. Its
  surfaces are opaque.
* `canvas::World` gives a list of triangles one colour, so the engine's own drawing cannot show a
  weight. The editor's own pass can, with no change to `api/render`.
* `weight::mark()` marks the points of mesh items alone.

**Nothing holds two meshes together.**

* A linked mesh shares one geometry. Two meshes that meet have an outline each, and two traces give
  points in different places.
* Most changes to a figure pass through `command::figure::Change::make()`. A drag of points in
  `manipulator/FigurePart.cxx`, an import, a duplicate and the joint commands do not.
* An edit of a mesh renumbers its points, so a list of point numbers does not last.
* The reader of an attachment accepts exactly the keys it expects, by version. A new one needs
  version 2 of the attachment's payload.

**The engine and the export need nothing.**

* `rig::attachment::Vertices` holds any number of influences for a point, with binds.
* The glTF writer keeps the four largest. Two points with equal lists keep the same four, so a
  welded seam stays closed in the file.
* `V3D_rig` has no field for a weld, as it has none for fixed edges.

**The roadmap page was wrong on one point.** It said no decision is needed beyond M7's. No record of
M7 covers two meshes, and how a weld is held changes the file and every later edit.

## Decisions

| ADR | Decides | Step |
|---|---|---|
| [0360](../../adr/editor/0360-editor-a-weld-is-a-record-on-the-mesh-that-follows.md) | How a weld between two meshes of a figure is held | [1](#step-1--the-record) |

The owner chose these on 2026-12-31. ADR-0360 records the first two, with the options they were
weighed against:

* **A weld is a record on the taking mesh**, which names its source. It is applied again after each
  change to either mesh.
* **A weld holds every point that lies on the source, or within a distance of it.** The distance is
  a setting of each weld. At first it is a hundredth of the taking mesh's longest side.
* **A brush stroke paints both meshes of a weld.** Commands, and the numbers in the panel, change
  only the mesh they name. They leave held points out, and name the source. A weld is there so that
  two meshes bend as one, so they are painted as one. Locked groups stay locked on both.
* **The `weight.*` commands take a figure's mesh too**, by `figure`, `slot`, `region` and
  `points`. ADR-0340 chose one kind of geometry so that weights have one set of tools, and a second
  family of commands could drift from the first. With nothing named, a command takes the chosen
  slot's mesh or the selected mesh item. `region.weigh()` stays, since it names a joint and takes
  clips and paths.

These smaller choices follow from rules the editor has. Each is the plan's unless the owner says
otherwise:

* **A bind weighs unweighed points automatically.** A point that has weights keeps them, as now.
* **A point no joint reaches goes to the nearest joint**, by the rule there is now, and the message
  counts them. A hat above its joint's bone is such a mesh.
* **The bones are those a view draws**, from a joint to each joint beneath it, or to its own tip.
* **Clips, bounding boxes and paths are still bound to the nearest joint.**
* **Weights are drawn half transparent over the image**, in the colours a mesh item has. Each mesh
  that has the chosen group is coloured, so both sides of a seam show at once.
* **A weld never adds a point to a mesh.** Its message counts the points that have no partner on a
  shared edge, where a bend can leave a thin gap.

## What blocks what

* **Steps 1, 2, 3 and 5 need no other step.**
* **Step 4 needs 3.**
* **Step 6 needs 4 and 5.** Step 7 needs 6, since the panel sets the brush.
* **Step 8 needs 1, 2 and 3.**
* **Step 9 needs 7 and 8.** Step 10 needs all of them.

Lane 2 can take step 2, which changes only `api/brep` and its tables in Scene.md. Lane 1 takes the
rest. No step changes `api/render`, so none meets [LightAboveWhite](LightAboveWhite.md).

## How every step is verified

* `ctest`, the changed objects in the `verify` tree and the review gates pass, as
  [Testing.md](../../contributing/Testing.md) and [Linting.md](../../contributing/Linting.md) describe.
* Each new case fails without its change.
* A command has a case for its undo, and one that runs it from a script.
* The cases of mesh items pass unchanged, since both kinds of mesh share the code.
* No case opens the editor's window. A tool is driven through its own functions, and a picture is
  drawn by the device suite.

## The steps

### Step 1 — The record

Write ADR-0360 from the owner's first two answers. Correct the Decisions section of
[CO4's page](../../roadmap/completed/co04-Weights.md), and add ADR-0360 to the ADR index. The links to
this plan go in the roadmap, CO4's page and the release targets.

**Files**: `docs/adr/editor/`, `docs/adr/README.md`, `docs/adr/tags.md` and `docs/roadmap/`.

**Done when** the record is accepted, and the link and summary gates pass.

**State: done.** ADR-0360 is written and accepted, and the index and the tags page list it. CO4's
page names the record and this plan, and the roadmap and the release targets link the plan. The
record names Scene.md, which gets the rule with the code in step 8.

### Step 2 — Weights across meshes, in the library

For lane 2. `api/brep/weight` gains two things that a weld needs, and that know nothing of figures:

* **Several meshes weighed as one.** Each is given with a matrix into one common space and with its
  own group for each joint. Distances run through all of them, so a bone in one reaches the others
  where they touch.
* **Points weighed from another surface within a distance**, with the groups matched by pairs the
  caller gives. It returns the points it changed. It also returns those on an outline of the other
  mesh with no point there.

**Files**: `api/brep/weight/`, `api/brep/tests/weight/`, and the function tables in
[Scene.md](../../editor/Scene.md#weights).

**Cases**:

* A sheet cut in two and weighed as one has the weights of the whole sheet, within a stated
  tolerance.
* Weighing one mesh gives the bytes that `automatic()` gives now.
* Two meshes whose cells do not touch are weighed apart.
* Groups in another order and with other names are matched by the pairs given.
* A point past the distance keeps its weights, and so does a locked group.
* A point in one place on both meshes gets an equal list. One halfway along an edge is returned as
  having no partner.

**Done when** the cases pass, with no change to what the existing functions give.

**State, 2026-12-31: done.** A second `automatic()` weighs several meshes, each a `Part`, on one
grid. The one for a single mesh calls it, and gives the bytes it gave before. `transferWithin()`
takes weights from a mesh within a distance, by pairs of groups. Its `Taken` holds the points held,
those that changed and those with no partner.

* **The tolerance** of a sheet cut in two is 0.01, which is `SMALLEST_SHARE`. A share that small is
  left out, and rounding can carry one past the limit in one mesh alone. A weld applied after gives
  the seam equal lists.
* **For step 8**: the distance is in the source's space. A held point leaves its groups that are in
  no pair, so a group that no joint uses has to be locked to be kept. Two groups of the source that
  follow one joint can both be paired with one group, which gets their sum. Points of the source
  halfway along an edge of the taking mesh are not returned.

### Step 3 — Automatic weights at a bind

`bindRegion()` weighs a mesh's unweighed points by `automatic()`. A function beside it weighs the
points it is given again, with a resolution, a falloff and locked groups. The bones are placed by
the binds' matrices, so the pose shown does not matter when a mesh is weighed again.

`skin::bones()` and `skin::Shares` do this for a mesh item's skin. What both need is shared, not
copied.

**Files**: `vertical3d/src/command/figure/`, `command/skin/Bones`, `command/skin/Shares`, and
`tests/command/figure/MeshesTest.cxx`.

**Cases**:

* A U-shaped mesh with a joint in each arm: a point of one arm gets nothing from the joint in the
  other, though it is nearer in a straight line.
* A mesh that no bone enters goes to the nearest joint, and the message counts its points.
* A bind keeps weights that are there. Weighing again replaces them, and leaves a locked group.
* A mesh weighed again in another pose gets the weights it had.
* A clip, a box and a path are bound as before.
* The examples `lamplighter.ts`, `sleeve.ts` and `robin.ts` make the figures they made.

**Done when** a traced sleeve bound to two joints bends smoothly with no weight set by hand.

**State, 2026-12-31: done.** `mesh::weighByJoints()` in
`command/figure/mesh/Automatic` weighs a mesh by the code a skin uses. `mesh::automatic()` weighs
points again. `skin::bones()` takes 2D joints. `skin::loose()` finds the points a bind weighs, and
`bone::nearest()` the joint for a point that none reaches. Weighing again gives such a point to the
nearest joint too, where a skin leaves it as it was. The nearest is measured in the space of the
points, so the pose shown does not count.

`sleeve.ts` now weighs its outline by hand, so the three examples export the same bytes as before.

`ExportedTest.cxx` and `DrawnTest.cxx` in `tests/scene/exchange/` compare a bound strip with a
record from Blender, in which each point follows one joint. They set those weights by hand after the
bind.

### Step 4 — The weight commands on a figure's mesh

The `weight::*` commands take a figure's mesh: `set`, `add`, `scale`,
`normalize`, `limit`, `prune`, `smooth`, `mirror`, `copy`, `automatic` and those of the groups.
`select::weight_group` and `select::unweighted` take one too. `weight::paint` is step 6's.

* **What a change of weights is made to** becomes a type of its own: a mesh item, or an attachment
  of a figure. The functions of `command/weight/` take either. An attachment's change is a
  `command::figure::Change`.
* **The points left out** are the selected ones of that mesh, or all of them.
* **A linked mesh is refused**, and the message names its source.
* **A group that is renamed or removed** takes its bind along, as a skin's does.

**Files**: `vertical3d/src/command/weight/`, `app/rig/WeightCommands`, `app/rig/FigureParts`,
`data/scripts/editor.d.ts`, `data/vgui.json`, and [Scripting.md](../../editor/Scripting.md#weights).

**Cases**:

* Each command on a figure's mesh gives the weights it gives a mesh item of the same geometry.
* Each is one undo, which puts back the setup exactly.
* A renamed group still follows its joint, and a removed one leaves no bind.
* `weight::copy` works from a mesh item to a figure's mesh and back.
* With a mesh item and a slot both selected, the command asks for one to be named.

**Done when** a script smooths, prunes and limits a sleeve's weights, and Modify > Weights does the
same for the chosen slot.

**State: done, 2026-12-31.** `weight::Target` is what a change is made to: a mesh item, or a mesh
of a figure. A change to a figure's mesh is a `figure::Change` that a `weight::Change` holds, so
`Document::weigh()`, the panel and the brush take either.

* The commands take a `skin` too, as those of a region do. `weight::copy` takes `from_slot`,
  `from_region` and `from_skin` for a mesh to copy from.
* `weight::limit` keeps 4 groups when `count` is left out, and `weight::prune` takes 0.01 for
  `below`, so that the menu can run both. A case held that `below` had to be given.
* `Target::unweighted()` gives the points no bound group has, for step 5's marks.
  `Target::selected()` gives the selected points of the mesh, for step 7's panel.
* `weight::paint()` takes a figure's mesh already. `weight::stroked()` does not, which is step 6's.
* The first case holds for points that a joint reaches. Any other goes to the nearest joint in a
  figure's mesh, and is left as it was in a mesh item's skin.

### Step 5 — Weights shown over the image

A view that shows weights draws a figure's meshes in the colours of the chosen group, half
transparent over their images and where the pose bends them. The marks at unweighted and crowded
points are drawn on them too. A point is unweighted here when no bound group has it.

* The colours are drawn by a pass of the editor's own, with the ramp `shaded.frag` has. The ramp is
  in one file that both shaders include.
* A linked mesh shows its source's weights.
* `view::weights` accepts a group that only a figure's mesh has.

**Files**: `vertical3d/src/view/weight/`, `view/figure/`, `vertical3d/shaders/`, `src/Renderer`,
`app/rig/BrushCommands` for `view::weights`, and `tests/device/FigurePassTest.cxx`.

**Cases**:

* In a picture, a point of weight 1 is red over its image, one of weight 0 is blue, and the image
  shows through both.
* The colours follow a bent mesh. A mesh without the group is drawn as it was.
* The colours are uploaded again only when the weights or the pose change.
* With weights off, a picture has the bytes it had before.

**Done when** the cases pass on a device, with no message from the validation layer.

**State, 2026-12-31: done.** `weight::FigurePass` in `view/weight/` draws the colours, and
`figure::Pass` runs it after the parts of each figure. The ramp is in `shaders/weight_ramp.glsl`.

* **The group of a figure's mesh** is found by `Shown::ofFigure()`. It is the chosen one, or the
  mesh's only one while none is chosen. A mesh item with one group is shown by it whatever is
  chosen, and a figure's mesh is not, so that every coloured mesh shows one group.
* **The colours lie over every part of their figure**, so a part in front does not hide them, as it
  will not stop a stroke. A nearer figure does. A clip cuts them.
* **The marks** work out the unweighted points from the mesh's binds, by the rule of
  `Target::unweighted()`. That function copies a figure's setup at each call and refuses a linked
  mesh, and the marks are drawn in every frame.
* **For step 6**: `figure::bentOf()` gives any part's mesh where the joints bend it, whether or not
  it can be picked. `Shown::inFigures()` says whether a view shows the weights of figures, and a
  brush that is on is enough.

### Step 6 — The brush on a figure's mesh

`tool::WeightBrush` paints the mesh of the chosen slot, or the only mesh on the selected joint.
It paints that mesh as it does a selected mesh item. `weight::paint` does the same from a script.

* The stroke lies on the mesh as the pose bends it, and reaches it from both sides. A part in front
  does not stop it.
* A linked mesh paints its source. With several meshes to choose from, the press is left to the
  tools behind, and the status bar says to choose a slot.
* The settings, locks, limit and mirror are those the brush has.

**Files**: `vertical3d/src/tool/WeightBrush`, `command/weight/Paint`, `app/rig/BrushCommands`,
`tests/tool/WeightBrushTest.cxx`, and
[PickingAndManipulators.md](../../editor/PickingAndManipulators.md#the-weight-brush).

**Cases**:

* A drag over a bent sleeve is one undo, and gives what `weight::paint` gives for the same places.
* Escape during a drag puts the weights back.
* An undo during a drag drops the stroke.
* Each kind of brush works, and a locked group and a limit are kept.
* The brush on a mesh item does as it did.

**Done when** the cases pass, and a stroke on a figure of 200 slots costs no more a frame than
drawing it does. The measurement goes in this step's state note.

**State, 2026-12-31: done.** `tool::paintable()` finds the one mesh to paint, or says what to
select, which the status bar shows. `scene::figure::mesh::bent()` bends a mesh for a script, whether
or not its slot shows it. `weight::Target::painted()` gives a linked mesh's source.

- `weight::paint()` leaves out the points a weld holds. A drag over held points alone goes on, and
  its release says which mesh weighs them. Step 9 paints both meshes of a weld, so it changes this.
- `weight::paint` has the parameters `figure`, `slot`, `region` and `skin`. With nothing named it
  takes the mesh a drag would paint. `actsOnFigure()` in `app/rig/FigureParts.h` tells an item from
  a figure's mesh, for it and for the other weight commands.
- The cases are in `tests/tool/FigureBrushTest.cxx`, `tests/app/rig/BrushCommandsTest.cxx` and
  `tests/scene/figure/RigsTest.cxx`.

**The measurement** is of a figure of 200 slots, each with a bound mesh of 8 points, in a Debug
build. The numbers are medians of 40 frames, in milliseconds on the CPU.

| A frame | Cost |
|---|---|
| The brush's part of a frame that paints | 9.3 |
| Drawing the figure after the brush painted it | 36.9 |
| Drawing the figure after a joint was posed | 33.6 |
| Drawing the figure when nothing has changed | 0.2 |
| The brush over the mesh, with no button down | 0.02 |

The brush's part costs about a quarter of what drawing a moving figure does. A still figure is kept
between frames, so a stroke does cost more than drawing that. Drawing the painted figure took 55.3
at first, since a change to one mesh made the engine's form of all 200 again. `Rigs` now keeps the
forms that are as they were.

### Step 7 — The properties editor

A figure's mesh has the headings Weight Groups, Point Weights and Weight Brush under what the slot
shows. They are the rows a mesh item has, given what step 4 made.

* Weight Groups names the joint each group follows, or None.
* Make Weights weighs the selected points again, or all of them, and leaves locked groups.
* A linked mesh names its source and has none of the rows.

**Files**: `vertical3d/src/control/rig/`, `control/figure/properties/`, `control/PropertiesEditor`,
`tests/control/rig/SectionsTest.cxx`, and
[Scene.md](../../editor/Scene.md#weights-in-the-properties-editor).

**Cases**:

* A drag of a point's weight is one undo, with the name the command gives it.
* A lock set here holds for the brush and for Make Weights.
* A choice of a group changes what the views show.
* A mesh item's rows are as they were.

**Done when** the elbow of a sleeve can be weighed with the panel alone, in a test that drives its
rows.

**State, 2027-01-01: done.** `rig::Sections::weights()` draws the headings for a `weight::Target`,
which is a mesh item or a figure's mesh. `figure::properties::Sections::mesh()` finds the mesh that
the chosen slot's rows are of.

- **The rows are in the Item tab**, since a figure's mesh has no tab of its own. Make Weights is
  under Weight Groups.
- **Held points** are left out of the numbers by `Target::freeOf()`, and a line names their source.
  Make Weights does as `weight::automatic` does: it takes every point given, and the weld then gives
  the held ones back their source's weights.
- **For step 9**: the list of welds can go in `AttachmentRows::shape()` for a mesh, beside Link Mesh
  To.
- The cases are in `tests/control/rig/FigureSectionsTest.cxx`.

### Step 8 — The weld

A `flat::Mesh` holds its welds: the id of each source, and the
distance. `region::weld` adds one or changes its distance, and `region::unweld` takes it away and
leaves the weights.

* **A held point has the weights of the nearest place on the source**, by step 2's function, with
  the groups matched by joint. The taking mesh is bound to any joint of the source it needs, as that
  joint stood at the source's bind.
* **Where the meshes meet is measured at the bind**, by the joints both are bound to. A weld is
  refused when they share none, or when those joints put the meshes in different places. The message
  says to bind both at one pose.
* **Welds make no loop.** A mesh can take from several sources, and a source can take from another.
  A linked mesh is refused as the taking mesh, and stands for its source as the other.
* **Every change applies the welds again**, in `command::figure::Change::make()`, the sources first.
  A trace, an added point and `region::weigh` therefore keep the seam closed.
* **A source that is removed** takes its welds along. The weights stay, and the message names the
  mesh.
* **The file** gets version 2 of an attachment's payload. Version 1 reads as a mesh with no weld.

**Files**: `vertical3d/src/scene/item/flat/Mesh` and `Setup`, `scene/Slots.cxx`,
`command/figure/`, `command/Import.cxx`, `command/Duplicate.cxx`, `store/internal/Figures`,
`app/rig/MeshCommands`, `data/vgui.json`, and [Files.md](../../editor/Files.md) with
[Scene.md](../../editor/Scene.md#meshes-of-a-figure).

**Cases**:

* Two meshes that share an edge and its points are welded. At every angle of the elbow, each pair is
  in one place within rounding.
* Two that overlap have equal weights at each held point, and the message counts points with no
  partner on a shared edge.
* The seam holds after each of these, on either mesh: `weight::set`, `weight::smooth`, a trace, an
  added point and a removed one.
* A loop, meshes with no joint in common, and binds at two poses are each refused with a reason.
* A figure that is duplicated, copied within one scene, or saved and read, keeps its welds, with the
  ids of its own meshes.
* An undo of a weld puts back the weights from before it.

**Done when** the cases pass, and a file from before the step reads as it did.

**State, 2026-12-31: done.** The record is `flat::Mesh::Weld`. `command/figure/mesh/Weld` has the
two commands. `mesh::applyWelds()` in `mesh/Seams` applies the welds of each mesh a change
reaches, and `figure::Change::make()` calls it. `mesh::freeOf()` leaves held points out of
`region::weigh` and the weight commands. The cases are in `figure_weld_test`, with more in the
tests of the store, the setup and the commands. Step 9 still has to apply the welds where a mesh
changes without `Change::make()`. These are a drag of points, the commands that move, remove and
connect joints, and Read Painted File Again, in `command/image/Reread`. A seam can open there
until the next change.

### Step 9 — A weld treated as one mesh

What an artist does to one mesh of a weld is done to the whole of it.

* **A bind of either binds each at the same pose**, and keeps the joints each has.
* **Automatic weights weigh them together**, by step 2's function, at a bind and on command.
* **A stroke paints each mesh of the weld it reaches**, and is one change.
* **A drag of points** in the views applies the welds as it goes.
* **The commands that move, remove and connect joints** leave the seam closed.
* **Read Painted File Again** leaves it closed too.
* **The properties editor** lists a mesh's welds with their distances. Weld To adds one from a list
  of the figure's meshes, and Unweld takes one away.

**Files**: `vertical3d/src/command/figure/`, `command/image/Reread`, `tool/WeightBrush`,
`manipulator/FigurePart.cxx`, `control/figure/properties/`, and their tests.

**Cases**:

* Two halves of a sleeve, welded and weighed, have the weights of the whole sleeve within step 2's
  tolerance.
* A stroke across the seam gives the same weights whichever mesh is chosen. One undo takes it back
  from both.
* The seam is closed at each update of a drag, after a joint is inserted, removed and mirrored, and
  after a painted file is read again.
* A bind of one mesh in another pose leaves the seam closed.

**Done when** the arm of the roadmap's check can be made with the brush and the panel alone.

**State, 2027-01-01: done.** `mesh::joined()`, in `command/figure/mesh/Joined`, finds the meshes
that welds join. `mesh::rebindWelded()`, in `mesh/Rebind`, binds them at one pose.
`mesh::weighLoose()` and `mesh::automatic()` weigh them as one. `weight::Canvas` makes them
one surface for a stroke, which `weight::paint()` and the brush share, and `weight/Crossing` paints
it. `FigurePart`, `chain::Stay` and `image::Reread` apply the welds. When a joint goes,
`bone::carry()` binds a mesh as the one it is joined to is. The properties editor has the rows. Most
of the cases are in `figure_whole_test`, on the sleeve in `tests/support/figure/Halves.h`.

* `mesh::automatic()` on command changes only the mesh it is given. The others take part in its
  distances alone.
* A mesh that the figure does not show takes no part in a stroke, unless it is the one named.
* A brush that smooths averages each mesh's points by themselves, so it does not blend over a seam.

### Step 10 — The documents and the check

* **The example**, `data/scripts/examples/arm.ts`, makes an arm of two meshes on three joints. It
  welds them, weighs them automatically, paints the elbow, keys a bend and exports the figure. Its
  images are in a folder beside it, or are those the lamplighter has.
* **The manual.** [CutOutFigures.md](../../manual/editor/CutOutFigures.md) says how to weigh, paint and
  weld, in place of setting an elbow's weights from the console. Menus.md, Bindings.md and
  Commands.md have the new entries.
* **The reference documents** are read once more against the code: Scene.md, Scripting.md,
  PickingAndManipulators.md and Files.md. [Animation.md](../../api/Animation.md) needs no change unless
  the check finds one.
* **The changelog** names the features, and that a bind now weighs a mesh by its shape.
* **The roadmap.** CO4's page moves to `docs/roadmap/completed/`, and the pages that name it are
  brought up to date.

**The roadmap's check**, in a headless test that runs the example:

* On every frame, no place along the seam is open, in a view and in a render by moya. The arm is one
  piece with no hole, as `tests/support/figure/Sleeve.h` tests a sleeve.
* The glTF file is read by the engine's own loader. On each frame its points are where the editor
  puts them, within a tolerance the step states.
* A stroke at the elbow after the weld changes both meshes, and the seam stays closed.

**Done when** the check passes and the example's script is in the manual.

**State, 2027-01-01: done.** `arm.ts` welds a teal half of a sleeve and a
plum one at the elbow, with the lamplighter's images. Its cases are in
`tests/document/ArmFilesTest.cxx` and `tests/device/ArmPictureTest.cxx`.
`tests/support/figure/Example.h` has what they share with the sleeve's.

* **The check passes.** On all 25 frames the seam is closed within 1e-5 units, and both a view and
  a render by moya show nothing through it. The glTF file puts each point within 2e-5 units of the
  editor. The stroke changes both meshes.
* **The arm bends 60 degrees.** At 70 a triangle inside the elbow turns over.
* **Animation.md needed no change**, and neither did Scene.md, PickingAndManipulators.md and
  Files.md. Scripting.md describes the example and its check.
* **The manual has no picture of the arm.**

## What this plan leaves out

* **Keys of a mesh's shape.** They are [CO5](../../roadmap/cutout/co05-KeysARigNeeds.md). A shape keyed
  on one mesh of a weld moves its points apart from the other's, since a weld holds weights alone.
* **Welds of clips, bounding boxes and paths**, which Spine allows. `region::weigh` still sets their
  weights.
* **A weld between two figures.** Their joints are not the same ones.
* **A weld in glTF.** The weights are written, so the file bends as the editor does. A figure
  exported and read back has no weld, as it has no fixed edges.
* **Moving the points of both meshes together.** A drag of a point on a seam moves the mesh it is
  of.

## Outcome

Closed on 2027-01-01, with every step done. A figure's mesh is weighed by its shape when it is bound,
and again on command. The artist paints it in the views over its image, and changes its weights by
command and in the properties editor. Two meshes that are welded are bound, weighed and painted as
one.

* **How it was held.** The example `arm.ts` welds two halves of a sleeve at the elbow, weighs them,
  paints the elbow and bends it. On all 25 frames the seam is closed within 1e-5 units, and nothing
  shows through it in a view or in a render by moya. The glTF file puts each point within 2e-5 units
  of the editor.
* **What differs from the plan.** The example uses the lamplighter's sleeve images, and its meshes
  are given by their points.
* **What was left open**, in [TODO.md](../../TODO.md). A brush that smooths averages each mesh of a
  weld by itself, so it does not blend across the seam. The manual has no picture of the arm.
* **What nobody has looked at.** The brush and the colours on a figure were tested without the
  editor's window, and no person has tried them in it.
