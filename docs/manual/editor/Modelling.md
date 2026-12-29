# Modelling

How to add meshes, select them and their parts, move them with the manipulators, change their
shape with the modelling operations, and set their shading, creases and colours.
[Concepts.md](Concepts.md) defines items, components and select masks.

## Add a primitive

Choose **Create > Poly** and then **Cube**, **Plane**, **Cylinder** or **Cone**. The keys 1, 2,
3 and 4 do the same.

- The new mesh sits at the centre of the scene and is one unit across.
- The cylinder and the cone are open at the ends. They have no cap faces.
- The new mesh is selected, and nothing else is.
- One undo removes it.

Press Ctrl+Delete, or choose **Edit > Delete**, to delete the selected items.
[Scene.md](Scene.md#copy-and-delete-items) says more.

## Choose what a click selects

Choose a mask from the **Select** menu, or from the mask menu in a viewport's header. The mask
menu is named for the mask in use, such as Object. The keys 5, 6, 7 and 8 choose Object,
Vertex, Edge and Face.

| Mask | A click selects |
|---|---|
| Object | Any item |
| Mesh, Curve, Camera, Light | An item of that kind only. A light behind a mesh can be clicked under the Light mask |
| Vertex | A vertex of a selected mesh, or a control point of a selected curve or lattice |
| Edge | An edge of a selected mesh |
| Face | A face of a selected mesh |
| Handle | A handle of a Bezier point on a selected curve |

The mask is the same in every view. Choosing a new mask clears the selected components.

## Select items

With a mask that selects items, such as Object:

- **Click** an item to select it and nothing else.
- **Click empty space** to select nothing.
- **Hold Left Shift and click** an item to add it to the selection, or to take it out if it is
  selected already.
- **Drag a rectangle** from empty space to select every item wholly inside it. Hold Left Shift
  to add to the selection instead of replacing it. A rectangle never takes anything out.
- **Click a row in the outliner** to select its item. Left Shift works there too.

A camera or a light is selected by clicking the lines it is drawn with.

## Select components

1. Select the mesh or the curve with the Object mask.
2. Choose the Vertex, Edge or Face mask, or Handle for a Bezier curve's handles.
3. Click a part to select it and no other part.

The rules for items apply to parts as well. Left Shift adds or takes away, a rectangle selects
every part inside it, and a click on empty space clears the parts but keeps the items.

You can select components of several items at once. Select all the items first.

A click, and a rectangle, also find parts that other surfaces hide. A vertex or an edge counts
as clicked when it is within 5 pixels of the cursor.

## Move, rotate and scale

Choose a manipulator from the **Modify** menu or from the tool shelf down the left of the
window:

| Item | Key | Handles |
|---|---|---|
| Select | Q | None |
| Move | W | An arrow along each axis, and a centre handle |
| Rotate | E | A ring around each axis, and a centre handle |
| Scale | R | A handle along each axis, and a centre handle |

The handles sit at the centre of what is selected. For one item, that is its origin. For
several items, or for components, it is the average of their positions. The handle under the
cursor is drawn highlighted. Drag it:

- **Move.** An axis handle moves along its axis. The centre handle moves in the plane of the
  screen.
- **Rotate.** A ring turns about its axis as the cursor sweeps around the centre. The centre
  handle tumbles freely. A ring seen edge on cannot be grabbed.
- **Scale.** An axis handle scales along that axis of the item. The centre handle scales all
  three ways, and grows as you drag right or up. A scale never goes below 0.01, so a drag
  cannot mirror an item.

Several items move together about one centre. A rotate or a scale of several items also moves
each one around the centre.

What moves follows the mask. Under Object, the selected items move. Under Light, only the
selected lights move, and a selected mesh stays where it is. Under Vertex, Edge or Face, the
selected parts move, and the item itself stays. Moving a mesh's parts reshapes the mesh.

One drag is one step of the history. A handle grabbed and let go without moving records
nothing.

## Change a mesh's shape

The modelling operations are on the **Modify** menu and on the tool shelf. Each one needs a
particular mask, and refuses with a notice under any other.

| Operation | Mask | Key | What you select | What it does |
|---|---|---|---|---|
| Extrude Face | Face | | One or more faces | Makes a copy of each face joined to its outline by a ring of new faces |
| Inset Face | Face | I | One or more faces | Makes a smaller face inside each face, a quarter of the way to its centre |
| Split Face | Vertex | | Two vertices of one face, not next to each other | Joins the two vertices with a new edge, making two faces |
| Split Edge | Edge | | One or more edges | Adds a vertex at the middle of each edge |
| Merge Vertices | Vertex | J | Two or more vertices of one mesh | Merges them into one vertex at their centre |

A mesh that shares its shape with other items changes in each of them, and so does a move of
its vertices, edges or faces. The outliner shows which meshes share. To change one alone, select
it and choose **Edit > Make Unique** first.

### Extrude a face

1. Select the mesh, then press 8 for the Face mask.
2. Click the face, or Shift-click several.
3. Choose **Modify > Extrude Face**.
4. Press W, and drag a handle to pull the faces out.

The extruded faces stay selected and have not moved yet. Faces that share an edge extrude as
one piece.

### Inset a face

1. Select the faces under the Face mask.
2. Press I, or choose **Modify > Inset Face**.
3. To change how far it is inset, press R and drag the centre handle.

Each face is inset on its own. The smaller faces stay selected.

### Split a face

1. Under the Vertex mask, select two vertices on one face that are not joined by an edge.
2. Choose **Modify > Split Face**.

The two vertices stay selected.

### Split an edge

1. Under the Edge mask, select one or more edges.
2. Choose **Modify > Split Edge**.

Both halves of each edge are selected afterwards, so you can split again.

### Merge vertices

1. Under the Vertex mask, select two or more vertices of one mesh.
2. Press J, or choose **Modify > Merge Vertices**.

The merged vertex stays selected. The merge is refused if it would leave an edge shared by more
than two faces, or a face that meets itself. Merging the two corners across a face is refused.

## Shade smooth or flat

A new mesh is shaded flat: each face is lit as one flat surface. A smooth face is lit as part of
a curved surface with the smooth faces around it. A sharp edge keeps a crisp line between the
faces either side of it, even where both are smooth.

| Item | Mask | What it does |
|---|---|---|
| Shade Smooth | Face | Shades the selected faces smooth |
| Shade Flat | Face | Shades the selected faces flat |
| Mark Sharp | Edge | Makes the selected edges sharp |
| Clear Sharp | Edge | Makes the selected edges smooth again |

1. Select the mesh, then press 8 for the Face mask, and select the faces.
2. Choose **Modify > Shade Smooth**.
3. To keep a crisp line along an edge, press 7 for the Edge mask, select the edge, and choose
   **Modify > Mark Sharp**.

The parts stay selected, and undo takes the change back without losing them.

A view shows a mesh's shading under **Shading > Smooth**. **Shading > Flat** lights every face
evenly, whatever the mesh's shading. Under the Edge mask, a sharp edge is drawn cyan.

## Crease edges and vertices

A crease says how sharp an edge or a vertex stays when a mesh is subdivided, from 0 to 10, where
10 is fully sharp. It is saved and exported with the mesh.

1. Select the edges under the Edge mask, or the vertices under the Vertex mask.
2. In the properties editor, click the **Mesh** tab.
3. Drag **Crease**, or click it and type a value.

The field shows the mean crease of the selected parts, and a drag gives every one of them the
value shown. **Modify > Clear Crease** takes the crease off them. Under the Edge mask, a creased
edge is drawn magenta, and an edge both creased and sharp is drawn as creased.

## Paint a colour

A colour is painted on vertices or faces. A face's colour is its own, so the faces beside it
keep theirs.

1. Select the vertices under the Vertex mask, or the faces under the Face mask.
2. In the properties editor, click the **Mesh** tab.
3. Drag **Red**, **Green** and **Blue** under **Colour**.

The colour is linear: 0.5 is half the light of 1, not mid grey as a picture shows it. A part that
has not been painted is white. A view draws a painted mesh in its colours, lit as any surface is,
and a mesh with no colour in grey.

A face that wears a material shows the material instead. [Materials.md](Materials.md) describes
materials.

A script names its value instead, as [Commands.md](Commands.md#name-a-command-in-a-script)
shows.

## Paint weights

A mesh that is bound to joints follows each by its weights. Paint them to change how the mesh bends:

1. Select the mesh.
2. In the properties editor, click the **Mesh** tab, and click the group to paint under **Weight
   Groups**. A mesh with one group needs no choice.
3. Choose **Modify > Paint Weights > Brush**, press B, or click the brush on the toolbar. The views
   show the weights, from blue at none to red at all.
4. Drag over the mesh. The weights change as you paint, and a posed mesh moves with them.

The two rings on the mesh are the brush. The outer one is as far as it reaches, and the inner one
grows with its strength. Press [ and ] to make the brush smaller or larger, and Shift+[ and Shift+]
to make it weaker or stronger. The status bar gives both.

| Modify > Paint Weights | What a stroke does |
|---|---|
| Add | Adds to the weight |
| Remove | Takes from the weight |
| Replace | Moves the weight toward one value, which is 1 at first |
| Smooth | Moves the weight toward that of the points around it |

A stroke counts once where it crosses itself. Paint a second stroke for more. The other groups of
each point give or take the difference. The brush paints the side of the mesh you see.

Undo takes a whole stroke back, and Escape drops the one you are drawing. Choose **Modify >
Select**, or a manipulator, to put the brush away.

**Weight Brush**, under the Mesh tab, has all the brush's settings. **Mirror** paints the other side
of the mesh too, and **Limit Groups** keeps each point in a few groups. A script sets them with
[`brush.set()`](Commands.md#bind-a-mesh-to-a-skeleton).

Under **Weight Groups** you can also:

- **Click the lock** at the end of a group's row to keep its weights as they are, and click it again
  to let them change.
- **Type in Name** to rename the chosen group.
- **Click Add Group or Remove Group** to add one, or to take out the chosen one.

To set weights as numbers, select points, edges or faces of the mesh, and drag or type a group's
number under **Point Weights**. Every selected point gets that weight, and its other groups give or
take the difference. The number shows the mean where the points differ.

## Undo and redo

| To | Choose | Or press |
|---|---|---|
| Undo the last change | **Edit > Undo** | Ctrl+Z |
| Redo it | **Edit > Redo** | Ctrl+Y or Ctrl+Shift+Z |

A notice names what was undone or redone. The history keeps the last 64 changes. Making a new
change after an undo drops the changes you could have redone. Undo does not change what is
selected. Opening a project clears the history.
