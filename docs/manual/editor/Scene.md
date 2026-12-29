# Working with the scene

How to find and name items, hide them, group them, add cameras, lights and curves, and edit their
values. [Concepts.md](Concepts.md) defines items and parents, and [Materials.md](Materials.md) says
how to give a mesh a material.

## Find an item in the outliner

The outliner lists every item under a row named Scene. An item with children has a mark before
its name.

- **Click a row** to select its item and nothing else.
- **Hold Left Shift and click a row** to add its item to the selection, or take it out.
- **Click the mark** before a row to hide or show the items under it. The mark on the Scene row
  folds every item.
- **Type in the Filter field** at the top to show only the rows whose names hold every word you
  type, in any case. Each row that matches is shown with the rows above it.
- **Click the eye** at the end of a row to hide its item from the views, or show it again. The eye
  of a deformer switches that deformer off, or on again.
- **Double-click a row** to rename what it names. Type the name, and press Return or click away.

The scene's materials are listed by name under a **Materials** row beneath the items. A click on one
selects nothing.

Each row has an icon for its item's kind. A mesh is orange, a curve green, a camera grey, a light
yellow, a figure violet, a joint blue, a lattice teal and a group a darker grey. A mesh that shares
its shape with other items says how many share it, counting itself, as in `Cube (shared by 3)`.

A mesh's deformers are listed beneath it, before its child items, in the order they run. Their icons
are pink. A click on one selects the mesh.

To show an outliner in an area, move the cursor over it and press Shift+F9.

## Hide and show items

A hidden item is not drawn in the views and cannot be clicked there. It is still in the scene,
and still in the outliner, where its row is dimmed and its eye is closed. Hiding an item hides
everything under it too. Hiding deselects what it hides.

- **Edit > Hide** (Ctrl+H) hides the selected items.
- **Edit > Show All** (Ctrl+Shift+H) shows every hidden item.
- **Edit > Isolate** (Alt+H) shows the selected items and the items above them, and hides
  everything else. What is under the selected items stays as it was.

Each is one step of the history. None of them changes what a render shows.

To leave an item out of renders while still seeing it in the views, select it, and clear
**Shown in renders** under Item in the properties editor. A file you import keeps what it hid:
a hidden node comes in hidden, and a guide or a proxy comes in left out of renders.

## Rename an item

Double-click the item's row in the outliner, or:

1. Select the item, and only that item.
2. In the properties editor, click the **Item** tab.
3. Click the **Name** field, type the new name, and press Return or click away.

No two items in a scene share a name. If the name is taken, the editor adds a number such as
`.001` when you finish typing. A new item is named for its kind, such as `Cube` or
`Point Light`, numbered the same way when that name is taken.

## Edit an item's values

Select one item. The properties editor shows it under three tabs:

- **Item** holds the item's values under headings. Click a heading to fold it.
  - **Transform** holds the translation, rotation and scale.
  - **Camera**, **Light** or **Curve** holds what that kind of item has of its own.
  - **Rest**, for a 2D joint, and **Figure**, for a cut-out figure, are described under
    [Change a figure in the properties editor](#change-a-figure-in-the-properties-editor).
  - **Deformers**, for a mesh, and **Lattice**, for a lattice, are described under
    [Change a mesh's deformers](#change-a-meshs-deformers) and
    [Change a lattice](#change-a-lattice).
  - **Item** holds its name, its parent and **Shown in renders**.
- **Mesh**, for a mesh, counts its vertices and faces. For a mesh that shares its shape with
  other items, it says how many share it and has a **Make Unique** button, which gives the mesh
  a copy of its own. Under the counts it shows the crease and the colour of the selected parts,
  as [Modelling.md](Modelling.md#crease-edges-and-vertices) describes.
- **Keys** lists each property that has keys, with how many it has.

The Item tab shows these values:

| Heading | Fields | Shown for |
|---|---|---|
| Translation | X, Y, Z, in the scene's unit of length | Every item |
| Rotation | X, Y, Z, in degrees | Every item |
| Order | The order the rotation turns in, XYZ to ZYX | Every item |
| Scale | X, Y, Z | Every item |
| Lens | Field of View in degrees, Extent, Near and Far | A camera |
| Projection | Perspective or Orthographic | A camera |
| Emission | Intensity, Red, Green, Blue, and Cone and Soft Edge in radians | A light |
| Type | Point, Distant or Spot | A light |
| Render | Ribbons, and Width | A curve |

Each X, Y and Z field is edged on its left in its axis's colour. To change a number, drag across
its field, or click it and type. A drag changes a distance by a
hundredth of a unit for each pixel, and an angle by half a degree. The views follow as you
drag. When you let go, or finish typing, the change is one step of the history.

A value that would make a camera's lens, a light or a curve invalid is not taken.

A choice from the **Order** list turns the item through the same angles in the new order, as one
step of the history. [Animation.md](Animation.md#change-the-order-an-item-turns-in) says how to
keep the item where it is instead.

A camera and a light ignore their scale.

With more than one item selected, the properties editor says how many are selected. With
nothing selected, it shows the scene's settings.

## Change a mesh's deformers

A deformer bends what a mesh shows, and leaves the mesh itself as it was. Select the mesh, click the
**Item** tab in the properties editor, and look under **Deformers**. They run from the top down.

- **Add one** by choosing from a list under Add. A list with nothing to offer is not shown.

  | List | What it adds |
  |---|---|
  | Blend Shape | A blend shape of one of the mesh's targets, with a weight of 0 |
  | Shape of | A blend shape made from another mesh with as many vertices and faces |
  | Lattice | A new lattice round the mesh, or a deformer that bends by a lattice in the scene |
  | Wrap Round | A wrap that follows the surface of another mesh |

- **Click a deformer's row** to fold what is under it. **Click its eye** to switch it off, or on.
- **Click Move Up or Move Down** to change the order, and **Remove** to take it out.
- **Type in its name** to rename it.
- **Drag or type its numbers**, and key them, as you do the item's others.
- **Choose what it refers to** from its list: Target, Lattice or Surface. A choice of surface binds
  the wrap to that mesh.

A wrap that no longer fits its mesh or its surface says why. Click **Bind Again** to bind it as both
meshes show now.

## Change a lattice

Select the lattice, click the **Item** tab in the properties editor, and look under **Lattice**.

- **Points** is how many it has along each axis, from 2 to 16. You cannot change it while a point
  has keys.
- **Interpolation** is how it bends between its points, Trilinear or B-Spline.
- **The three numbers under a point's number** are how far the selected point is moved.

## Set the unit of length

1. Click empty space in a view, so that nothing is selected.
2. In the properties editor, choose a unit from the **Unit** list under Scene.

The units are Millimetres, Centimetres, Metres, Kilometres, Inches and Feet. A new scene is in
metres. Changing the unit changes the label on each distance. Nothing in the scene moves. An
imported file is scaled into the scene's unit.

## Change an item's parent

1. Select the item, and only that item.
2. In the properties editor, under Item, choose the new parent from the **Parent** list, or
   **None** for no parent.

The item stays where it is, and from then on moves with its new parent. The list leaves out the
item itself and everything under it. One undo takes the change back.

## Copy and delete items

- **Edit > Duplicate** (Ctrl+D) copies the selected items and everything under them. Each copy is
  where its original is, and the copies become the selection. A copy has a shape of its own, and
  wears the same materials.
- **Edit > Delete** (Ctrl+Delete) deletes the selected items and everything under them. The Delete
  key alone deletes keys on the timeline, and the chosen slots of a figure.

While a slot of a figure is chosen, both act on the slot and not on its joint.
[Change a figure in the outliner](#change-a-figure-in-the-outliner) says more.

Each is one step of the history, and one undo brings back everything a delete took.

## Build a cut-out figure

A cut-out figure is a character made of flat images on 2D joints.

1. Choose **Create > Figure**. The figure has one joint, and the joint is selected.
2. Choose **Create > 2D Joint** for each further joint. It goes under the selected one.
3. Select the joint that should carry some images, and only that joint.
4. Choose **Create > Figure Images**, and choose the image files. Each becomes a part on the joint,
   named after its file and centred on the joint, 100 pixels to a unit. The parts are added in the
   order of their names, each in front of the one before.

To see the figure straight on, choose **View > Camera > Face Figure**. The views draw the parts as a
game does. When you save an image again in another program, the views show the new picture. A part
whose image is missing is a plain rectangle, and the console names the file.

To pose the figure:

1. Click a part. That chooses its slot and selects the joint it is on, and outlines the parts of
   that joint. Where a part is clear, the click goes to what is behind it.
2. Choose **Modify > Rotate**, or press E, and drag the ring. Move and Scale work the same way.
   Everything under the joint follows.

To select the whole figure, choose **Select > Whole Figure** with one of its joints selected, or
click the small box at its origin. Then you can move it.

### Change a figure in the outliner

Each image stands in a **slot** on a joint. The outliner lists a joint's slots under it, the front
one first, and under each slot what it can show. The figure's skins are under its **Skins** row.

- **Click a slot** to choose it. Its joint is selected too. Hold Left Shift to choose several.
- **Drag a slot onto a joint** to put it on that joint. Its parts stay where they are.
- **Click the eye of a part** to show that part in its slot, in place of the one there. Click an
  open eye to show nothing.
- **Click the eye of a slot** to hide what it shows, or show it again.
- **Click the eye of a skin** to put the skin on the figure, or to take it off.
- **Double-click** a slot, a part or a skin to rename it.
- **Modify > Figure Slot** adds a slot, and copies or removes the chosen one.
- **Edit > Duplicate** copies the chosen slots, and the copies are then chosen.
- **Edit > Delete** (Ctrl+Delete), or the **Delete** key, deletes the chosen slots. Their joints
  stay, and so do the other slots. Other items you selected with a slot are deleted with it.
- **To delete a joint**, click its own row or its bone, so that no slot is chosen, and choose
  **Edit > Delete**. Every slot on the joint goes with it. After you delete a slot, its joint is
  still selected, so a second **Edit > Delete** deletes the joint. The Delete key does not.
- **Modify > Figure Skin** adds a skin, and copies or removes the one the figure wears.

### Change the draw order

The slot at the front of the draw order hides what is behind it. To change the order, show the draw
order view: on an area's header, choose **Editor > Draw Order**. It lists the slots of the selected
figure, the front one at the top.

- **Drag a row** up to bring its slot forward, or down to send it back. The views follow the drag.
- **To move several slots**, hold Left Shift and click each one, then drag one of them. They come
  together where you drop them.
- **Modify > Figure Slot** has **Bring Forward** (Ctrl+]), **Send Backward** (Ctrl+[),
  **Bring to Front** (Ctrl+Shift+]) and **Send to Back** (Ctrl+Shift+[). They move the chosen slots
  whatever editor is shown.
- **Click the eye** of a row to hide what the slot shows, or show it again.

Each row names how its slot blends. The slots a clip cuts are indented, between **clip starts** and
**clip ends**.

### Change a figure in the properties editor

Click a part in a view, or a slot in the outliner. The properties editor shows the slot at the top
of its **Item** tab, and what the slot shows under it.

- **Slot** holds its name, its joint, what it **Shows**, how it blends and its colour. Drag
  **Alpha** to fade it. **Two-Colour Tint** adds a dark colour, which the darkest pixels take.
- **Region** holds where the image stands on the joint, its angle, its scale and its size.
- **Mesh**, **Linked mesh**, **Clip**, **Bounding box**, **Point** and **Path** take the place of
  Region for a part of that kind. A clip has the slot it **Ends At**, and **Keeps** what is inside
  it or outside.
- **Images** lists the images of the part. Click one to show it. **Choose Images** asks for others,
  and shows them in the order of their names. **Take Image Size** makes a region as large as its
  image at the **Pixels per Unit** under the list.

To show another part of the slot here, click that part in the outliner.

Select a joint of the figure to change its **Rest**, the pose it stands in when nothing moves it.
The **Length** of its bone and what it **Inherits** from the joint above it are there too. Select
the whole figure to choose the **Skin** it wears, and to set the pixels per unit of each of its
images.

You can also change a figure with script commands, which
[Commands.md](Commands.md#build-a-cut-out-figure) lists. A render does not show the figure yet.

A figure can have several **skins**, such as outfits, and wears one at a time.
[Commands.md](Commands.md#build-a-cut-out-figure) shows how to make one and put it on.

Copying or deleting a joint takes its parts along. A joint moved to another figure takes them there.
An image inside the project's directory is found again wherever the project goes.

## Group items

1. Select the items to group.
2. Choose **Create > Group**.

A new group is made at the average of the items' origins, and the items go under it. Each item
stays where it is. The group is selected afterwards, so moving it moves them all. Undo takes the
items back out and removes the group.

If an item and its parent are both selected, the parent goes in the group, and the item comes
with it.

## Add a camera

1. Move the cursor over the view you want to look from.
2. Choose **Create > Camera > Perspective** or **Create > Camera > Orthographic**.

The camera is placed where the view's eye is, looking the way the view looks. It takes the
view's lens. It is drawn as a pyramid for perspective or a box for orthographic, with a
triangle above the picture that points up.

A render uses a scene camera when exactly one is selected. [Rendering.md](Rendering.md) says
more.

## Add a light

1. Move the cursor over the view you want to light from.
2. Choose **Create > Light** and then **Point**, **Distant** or **Spot**.

The light is placed at the view's eye, shining the way the view looks. A point light is drawn
as a star of three lines, a distant light as three parallel lines, and a spot light as a cone.

A scene with no light is rendered with a distant light from the camera.

## Add and shape a curve

1. Choose **Create > Curve** and then **Bezier**, **NURBS**, **Catmull-Rom** or **Poly**.
2. The curve appears at the centre of the scene as an S shape, three units long along X.

To move its points:

1. With the curve selected, choose the Vertex mask (press 6). A box is drawn at each control
   point.
2. Select points, and move them with the Move, Rotate or Scale manipulator.

A Bezier point carries its two handles with it. To move a handle itself:

1. Make sure the view shows handles. Press H to turn them on or off.
2. Choose **Select > Handle**. A line is drawn from each Bezier point to each of its handles.
3. Select a handle, and move it.

A handle the editor placed for you changes type when you move it, so that it keeps where you put
it. If both handles of a point are aligned, the other handle turns to stay in line.

A curve is not rendered unless you ask for it. Select the curve, and check **Renders** on the
Item tab. **Width** sets how thick it renders.
