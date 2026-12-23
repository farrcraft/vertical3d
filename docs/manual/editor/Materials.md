# Working with materials

How to give a mesh a material, change what the material looks like, use images on it, and build
patterns from nodes.

A **material** says how a surface looks: its colour, how rough it is, whether it is a metal, and
more. A scene keeps a list of materials, and any number of meshes can wear one. A mesh with no
material is plain in a render: white, or the colours painted on it.

## Open the Shading workspace

Choose the **Shading** tab at the top of the window. The workspace has these parts:

- **Two views**, a smooth one and one that moya renders.
- **The pattern graph**, under the views.
- **The materials panel**, at the top right, which lists the scene's materials by name.
- **The material editor**, under the list, which shows the values of the chosen material.

![The Shading workspace: a cube and a cone, the cube's pattern, and the materials](images/shading.png)

*Captured by `node scripts/pictures.ts`, which starts the editor with
[scenes/shading.ts](scenes/shading.ts) and `--capture`.*

## Give a mesh a material

1. Select the mesh.
2. Click **New** in the materials panel. A material appears in the list, chosen.
3. Type a name in the **Name** field and press Enter.
4. Click **Assign to Items**. Every face of the mesh wears the material.

To give only some faces a material:

1. Choose **Select > Face**, and select the faces.
2. Choose the material in the list.
3. Click **Assign to Faces**.

To take a material off, choose **No Material** in the list and click either button.

**Duplicate** copies the chosen material, and **Delete** deletes it. A mesh that wore a deleted
material has none.

## Change a material's values

The material editor shows the values of the chosen material under headings, such as Base, Specular
and Coat. Click a heading to fold it.

- **A number** is a slider, or a field you drag across or click to type into.
- **A colour** is a swatch. Click it to open a picker.
- **The cross** at the end of a row puts back the value a new material has.

The views follow as you drag, and one undo takes back a whole drag. A rendered view shows all of
the material. A smooth or flat view shows its base colour alone, and shows light grey where an
image or a pattern gives that colour.

## Use an image

1. Click the chequered button at the end of a value's row.
2. Choose the image.

The row then shows the file's name. Click the name to choose another image. The list under the row
says how the image is read:

| Value | What the list chooses |
|---|---|
| A number | The channel the number is read from |
| A colour | The colour space the image is in |
| A normal map | Which way the map's green points: up for OpenGL's convention, down for DirectX's |

An image lies on a mesh by the mesh's UVs. The meshes of the Create menu have them, and an imported
mesh keeps the file's own. A script can lay a mesh's faces out again, as
[Commands.md](Commands.md#lay-out-uvs) describes.

A material names each image where it is on your disk. Keep the file there, or the material loses it.

To read every image of a painted surface at once, import it as a texture set.
[Projects.md](Projects.md#import-a-texture-set) says how.

## Work with material slots

A mesh keeps the faces that share a material in a **slot**. With one mesh selected, the material
editor lists its slots, each with its material. Click a slot to see its material's values. You can
then type another name for the slot, or click the cross beside the name to remove it, which leaves
its faces with no material.

Meshes that share a shape share their slots, but each can wear materials of its own.

## Build a pattern

A **pattern** computes a value over the surface, such as noise or squares, in place of one number or
an image. It is made of **nodes**. Each node has inputs on its left and outputs on its right. The
pattern graph shows the chosen material's nodes, and a node for the material's surface.

To give a colour a pattern:

1. Choose the material in the materials panel.
2. In the pattern graph, click the **Add** tab.
3. Type part of a node's name in **Search**, such as `checkerboard`, and click the node. It appears
   in the graph, selected.
4. Drag from the node's output to an input of the surface, such as `base_color`.

An output and an input can be linked when they are of one type. Their dots then have the same
colour. The inputs a link cannot join are dimmed while you drag it. An input takes one link, so a
new one replaces the one it had. To remove a link, drag its end off the input and let go over
nothing.

**To set a node's own values**, click the node, then click the **Node** tab. It shows the node's
name and its inputs, which you set as you set a material's.

| To | Do this |
|---|---|
| Select a node | Click it. Hold Left Shift to add it to the selection, or take it out |
| Move the selected nodes | Drag one of them |
| Delete the selected nodes | Press Delete with the cursor over the graph, or click **Delete**. The surface cannot be deleted |
| Move the graph | Drag from an empty place, or turn the wheel to move it up and down |
| Bring the nodes back to the middle | Click **Frame All** |
| Show every input of the surface | Check **All Inputs** |
| Drop a drag under way | Press Escape |

Where you put a node is saved with the material. A node you never moved is placed for you. Each
change to the graph is one step of the history.

A list under **Displacement** on the Add tab gives a material with none a displacement, which moves
the surface itself in a render.

## Set materials from a script

A script can do everything this page describes. [Commands.md](Commands.md#build-a-material) lists
the commands.
