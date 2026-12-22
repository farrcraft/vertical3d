# Working with the scene

How to find and name items, hide them, group them, add cameras, lights and curves, edit their
values, and give meshes materials.
[Concepts.md](Concepts.md) defines items and parents.

## Find an item in the outliner

The outliner lists every item under a row named Scene. An item with children has a mark before
its name.

- **Click a row** to select its item and nothing else.
- **Hold Left Shift and click a row** to add its item to the selection, or take it out.
- **Click the mark** before a row to hide or show the items under it. The mark on the Scene row
  folds every item.
- **Type in the Filter field** at the top to show only the rows whose names hold every word you
  type, in any case. Each row that matches is shown with the rows above it.
- **Click the eye** at the end of a row to hide its item from the views, or show it again.

Each row has an icon for its item's kind. A mesh is orange, a curve green, a camera grey, a
light yellow and a group a darker grey. A mesh that shares its shape with other items says how
many share it, counting itself, as in `Cube (shared by 3)`.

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

1. Select the item, and only that item.
2. In the properties editor, click the **Item** tab.
3. Click the **Name** field, type the new name, and press Return or click away.

No two items in a scene share a name. If the name is taken, the editor adds a number such as
`.001` when you finish typing. A new item is named for its kind, such as `Cube` or
`Point Light`, numbered the same way when that name is taken.

## Edit an item's values

Select one item. The properties editor shows it under three tabs:

- **Item** holds the item's values under three headings. Click a heading to fold it.
  - **Transform** holds the translation, rotation and scale.
  - **Camera**, **Light** or **Curve** holds what that kind of item has of its own.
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

## Give a mesh a material

A **material** says how a surface looks: its colour, how rough it is, whether it is a metal, and
more. A mesh with no material is plain white in a render. Choose the **Shading** tab at the top of
the window to work on materials.

![The Shading workspace: a cube and a cone shaded and rendered, and their materials](images/shading.png)

*Captured by `node scripts/pictures.ts`, which starts the editor with
[scenes/shading.ts](scenes/shading.ts) and `--capture`.*

1. Select the mesh.
2. Click **New** in the materials panel, at the top right. A material appears in the list, chosen.
3. Type a name in the **Name** field and press Enter.
4. Click **Assign to Items**. Every face of the mesh wears the material.

To give only some faces a material, choose **Select > Face**, select the faces, choose the material
in the list and click **Assign to Faces**. To take a material off, choose **No Material** in the
list and click either button.

**Duplicate** copies the chosen material and **Delete** deletes it. A mesh that wore a deleted
material has none.

### Change a material's values

The material editor, under the list, shows the values of the chosen material. The heading of each
group, such as Base, Specular or Coat, folds it.

- **A number** is a slider, or a field you drag across or click to type into.
- **A colour** is a swatch. Click it to open a picker.
- **A texture** gives a value from an image. Click the chequered button at the end of the row and
  choose the image. A list under the row says which channel a number reads, how a colour's image is
  encoded, or which way a normal map's green points. Click the file's name to choose another image.
- **The cross** at the end of a row puts back the value a new material has.

The views follow as you drag. A smooth or flat view shows the material's base colour, and a rendered
view shows all of it. One undo takes back a whole drag.

### Work with material slots

A mesh keeps the faces that share a material in a **slot**. With one mesh selected, the material
editor lists its slots, each with its material. Click a slot to see its material's values. You can
then type another name for the slot, or click the cross beside the name to remove it, which leaves
its faces with no material.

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
