# Bending meshes with deformers

How to bend a mesh with a lattice, blend it between shapes, have it follow another mesh, and change
the deformers it has.

A **deformer** bends what a mesh shows and leaves the mesh itself as it was, so you can change it or
take it out at any time. A mesh can have several. They run in order, each from where the one before
it left the vertices. The views, renders and exports all show the bent mesh.

| Deformer | What it does |
|---|---|
| Blend Shape | Moves each vertex toward another shape of the same mesh, by a weight |
| Lattice | Bends the mesh by a box of control points round it |
| Skin | Bends the mesh by joints |
| Wrap | Has the mesh follow the surface of another mesh |

To give a mesh a skin, choose a skeleton from **Skin** under Add, as
[Change a mesh's deformers](#change-a-meshs-deformers) describes, or choose
**Modify > Skin > Bind to Joints**, as [Menus.md](Menus.md#modify) describes.
[Modelling.md](Modelling.md#paint-weights) says how to paint the skin's weights.

## Bend a mesh with a lattice

1. Select the mesh, or several to bend together.
2. Choose **Modify > Add Deformer > Lattice**. A box of control points is put round them and
   selected.
3. Press 6 for the Vertex mask, and select one or more of the lattice's points.
4. Move them with a manipulator. The mesh follows.

Only the vertices inside the lattice's box bend. If you move the mesh through the box, it bends in
another place. To move the two together, select both, or put both in a group and move the group.

To bend another mesh by the same lattice, select the mesh and the lattice, and choose
**Modify > Lattice > Bend by Lattice**.

If you delete the lattice, the mesh shows as it did without it. The deformer stays in the list, and
you can choose another lattice for it.

## Change a lattice

Select the lattice, click the **Item** tab in the properties editor, and look under **Lattice**.

- **Points** is how many it has along each axis, from 2 to 16. You cannot change it while a point
  has keys. **Modify > Lattice > Add Points** adds one along each axis.
- **Interpolation** is how it bends between its points. **B-Spline** is smooth, and the mesh follows
  each point only in part. **Trilinear** follows each point exactly, and can leave a crease there.
- **The three numbers under a point's number** are how far the selected point is moved.

## Blend a mesh between shapes

A **target** is another shape for a mesh, kept as how far each vertex moves. A blend shape adds one
target by its weight: 0 for none of it, and 1 for all of it. The weights of several blend shapes
add up.

To make a target by changing the mesh:

1. Select the mesh, and choose **Modify > Blend Shape > Hold Shape**.
2. Move the mesh's vertices, edges or faces to make the other shape.
3. Choose **Modify > Blend Shape > Add Target**. The mesh gets back the shape you held, and a blend
   shape with a weight of 1, so it looks as you left it.
4. In the properties editor, drag the blend shape's **Weight**. It goes from -10 to 10, so you can
   go past the shape or turn it round.

**Modify > Blend Shape > Release Shape** lets go of a held shape, and keeps your changes in the
mesh.

To make a target from a copy of the mesh:

1. Duplicate the mesh, and change the copy's shape. Do not add or remove vertices or faces. The
   target is the shape the copy shows, so remove any deformers the copy has.
2. Select the first mesh, and choose the copy from **Shape of** under Add. The new blend shape has a
   weight of 0.
3. Delete the copy if you do not need it. The target does not depend on it.

Meshes that share a shape share its targets. Each has blend shapes and weights of its own.
Removing a blend shape keeps its target, and you can choose the target again under Add.

## Have a mesh follow another

A wrap holds each vertex of a mesh to the nearest place on another mesh, its surface. A coat, for
example, can follow a body that bends.

1. Put the mesh where it fits the other one.
2. Select the mesh, and only that mesh.
3. In the properties editor, under **Deformers**, choose the other mesh from **Wrap Round** under
   Add. Nothing moves yet.
4. Move or bend the other mesh. The wrapped mesh follows it.

Moving the wrapped mesh does not move what it shows, because that stays on the surface. To put it
in another place, move it and click **Bind Again**.

Bind a wrap again after you add or remove vertices or faces of either mesh. Until then the wrap does
nothing, and the properties editor says why. Click **Bind Again** there, or choose
**Modify > Wrap > Bind Again**. The wrap is then bound as both meshes show now.

Two meshes cannot wrap each other.

## Change a mesh's deformers

Select the mesh, click the **Item** tab in the properties editor, and look under **Deformers**. They
run from the top down. The outliner lists them too, beneath the mesh.

- **Add one** by choosing from a list under Add. A list with nothing to offer is not shown.

  | List | What it adds |
  |---|---|
  | Blend Shape | A blend shape of one of the mesh's targets, with a weight of 0 |
  | Shape of | A blend shape made from another mesh with as many vertices and faces |
  | Lattice | A new lattice round the mesh, or a deformer that bends by a lattice in the scene |
  | Wrap Round | A wrap that follows the surface of another mesh |
  | Skin | A skin bound to every joint of a skeleton, for a mesh with no skin. The list names each skeleton by its topmost joint |

- **Click a deformer's row** to fold what is under it. **Click its eye** to switch it off, or on.
- **Click Move Up or Move Down** to change the order, and **Remove** to take it out.
- **Type in its name** to rename it.
- **Drag or type its numbers**, as you do the item's others.
- **Choose what it refers to** from its list: Target, Lattice or Surface. A choice of surface binds
  the wrap to that mesh.

A skin's row has these as well:

- **Method** is how the joints are blended, Linear or Dual Quaternion.
- **Bind to** binds the skin to every joint of another skeleton.
- **Bind Again** binds it to the same joints where they now stand, and **Unbind** takes them all
  from it.
- **Make Weights** works out the weights of the mesh's selected points, or of every point when none
  is selected. Locked weight groups keep theirs.
- **Groups** lists the mesh's weight groups. Choose the joint that each one follows, or None.

**Modify > Add Deformer** adds a deformer to every selected mesh at once. A blend shape, a skin or a
wrap it adds does nothing until you choose its target, its joints or its surface.

A new blend shape runs before the mesh's other kinds of deformer, so they bend the blended mesh. Any
other new deformer runs last. To correct the shape that joints give a mesh, move a blend shape after
the skin.

Each change is one step of the history.

## Animate a deformer

- **Key a blend shape** by its weight. Set the frame, change the weight, and choose
  **Animate > Set Key** with the mesh selected.
- **Key a lattice** by its points. Set the frame, move the points, and choose **Animate > Set Key**
  with the lattice selected. That keys every point.
- **With auto key on**, each change keys only the numbers it changed.

A wrap has no numbers to key. It follows the keys of the mesh it wraps.

[Animation.md](Animation.md) says more about keys.

## Change the shape of a bent mesh

You can go on modelling a mesh that has deformers. While you select its vertices, edges or faces,
the view draws it twice: as its deformers bend it, and over that as the mesh itself is. You select
and move the parts of the second. The bent mesh follows.

If the two are far apart and that is hard to work with, click the eyes of the deformers to switch
them off, and switch them on again afterwards.

## Export a bent mesh

[Projects.md](Projects.md#export) says what glTF and USD files keep of each deformer.

A script can do everything this page describes, as
[Commands.md](Commands.md#add-and-change-deformers) shows.
