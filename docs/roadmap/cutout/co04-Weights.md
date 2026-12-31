# CO4. Weights

Milestone 4 of the [cut-out authoring roadmap](../CutOutAuthoring.md). A figure's mesh follows its
joints by weights that are made automatically and then painted, with the tools of
[M7](../completed/m07-JointsAndSkins.md).

- **Plan**: [FigureWeights](../../plans/FigureWeights.md).
- **Gated by**: nothing.
- **Needs**: [CO3](../completed/co03-MeshesFromImages.md), and M7's automatic weights and weight
  brush, which are done.
- **Leads to**: nothing.

## What exists

- **A figure's mesh binds to joints by command**, at the pose shown. Each point goes to its
  nearest joint, and a script sets the weights. It keeps where its joints stood, as a mesh bound
  away from the setup pose needs.
- **Automatic weights measure distance inside a mesh**, by `brep::weight::automatic()`. A flat
  mesh is one layer of its cells. A figure's meshes do not use it.
- **The weight brush paints a mesh item**: it adds, removes, replaces and smooths, with locked
  groups and a limit on influences, as
  [PickingAndManipulators.md](../../editor/PickingAndManipulators.md#the-weight-brush) describes.
  It takes its mesh from the selected mesh items, so it cannot paint a figure's mesh.
- **The properties editor lists a mesh item's weight groups**, sets the selected points' weights as
  numbers and has the brush's settings. It shows none of these for a figure's mesh.
- **`api/brep/weight` prunes, limits, normalizes, smooths and mirrors weights**, and copies them
  from one surface to another. [editor/Scene.md](../../editor/Scene.md#weights) lists the
  functions.

## What it needs

- **Automatic weights for a figure's mesh**, at a bind and again on command, that follow the
  mesh's shape and not straight distance.
- **The brush on a figure's mesh**, with its weights shown as colours over the image.
- **Smoothing, pruning and the limit** by command on a figure's mesh.
- **The properties editor's weight groups and point weights** for a figure's mesh.
- **Two meshes welded**: where they meet, the points along their edge get the same weights, so no
  gap opens between them.

## Decisions

[ADR-0360](../../adr/editor/0360-editor-a-weld-is-a-record-on-the-mesh-that-follows.md) decides how
a weld is held: a record on one mesh names the other as its source, and is applied again after each
change to either. The rest follows [M7](../completed/m07-JointsAndSkins.md)'s decisions.

## Done when

An arm of two meshes, bound to three joints with automatic weights and painted at the elbow, bends
with no gap where the meshes meet. The exported figure bends the same way in the engine.
