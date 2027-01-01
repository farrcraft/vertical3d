# CO4. Weights

Milestone 4 of the [cut-out authoring roadmap](../CutOutAuthoring.md). A figure's mesh follows its
joints by weights that are made automatically and then painted, with the tools of
[M7](m07-JointsAndSkins.md).

- **Plan**: [FigureWeights](../../plans/completed/FigureWeights.md), done on 2027-01-01.
- **Gated by**: nothing.
- **Needs**: [CO3](co03-MeshesFromImages.md), and M7's automatic weights and weight brush.
- **Leads to**: nothing.

## What exists

- **A figure's mesh is weighed by its shape** when it is bound to joints, and again on command.
  Distances run inside the mesh. [editor/Scene.md](../../editor/Scene.md#meshes-of-a-figure) has the
  rules.
- **The weight brush paints a figure's mesh** where the pose bends it, through the images in front.
  [PickingAndManipulators.md](../../editor/PickingAndManipulators.md#the-weight-brush) describes it.
- **The views draw the weights** as colours over the image, half transparent.
- **The weight commands take a figure's mesh** as they take a mesh item. They set, smooth, prune,
  limit, mirror and copy weights, and change the groups.
  [Scripting.md](../../editor/Scripting.md#weights) lists them.
- **The properties editor** has a figure's weight groups, the weights of its selected points and the
  brush's settings.
- **Two meshes are welded** where they meet. The points there keep equal weights through later
  changes of either mesh, and a bind, automatic weights and the brush treat the two as one.
  [editor/Scene.md](../../editor/Scene.md#welds) has the rules.
- **An example script** welds the two halves of a sleeve, weighs them, paints the elbow and bends it:
  `vertical3d/data/scripts/examples/arm.ts`.

## What it needs

Nothing.

## Decisions

[ADR-0360](../../adr/editor/0360-editor-a-weld-is-a-record-on-the-mesh-that-follows.md) decides how
a weld is held: a record on one mesh names the other as its source, and is applied again after each
change to either. The rest follows [M7](m07-JointsAndSkins.md)'s decisions.

## Done when

An arm of two meshes, bound to three joints with automatic weights and painted at the elbow, bends
with no gap where the meshes meet. The exported figure bends the same way in the engine.
