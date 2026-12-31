# CO3. Meshes from Images

Milestone 3 of the [cut-out authoring roadmap](../CutOutAuthoring.md). A region becomes a mesh
that follows its image's outline, and the artist shapes it in the views.

- **Plan**: [MeshesFromImages](../../plans/completed/MeshesFromImages.md), done on 2026-12-31.
- **Gated by**: nothing.
- **Needs**: [CO1](co01-RigsInTheScene.md).
- **Leads to**: [CO4](../cutout/co04-Weights.md), and the deform keys of [CO5](../cutout/co05-KeysARigNeeds.md).

## What exists

- **An image's outline is traced** from its alpha, with a threshold, a detail, a padding and a
  smallest island. [Images.md](../../api/Images.md#outlines) describes it.
- **A region becomes a mesh of that outline**, with points added inside at a spacing when the artist
  asks. Triangles never cross an edge the artist fixed.
  [editor/Scene.md](../../editor/Scene.md#meshes-of-a-figure) has the rules.
- **A mesh is edited in the views.** Two tools add and remove points and fixed edges, and the
  manipulators move the points of a posed figure. The image follows the points or stays where it is.
  [PickingAndManipulators.md](../../editor/PickingAndManipulators.md#editing-a-figures-mesh)
  describes the tools.
- **Weights and blend shapes are kept** at each point that stays. A mesh traced again takes them
  from the nearest places on the old one, and a message says so and counts the fixed edges it lost.
- **A linked mesh** shows another image on the shape and the weights of its source, and follows each
  edit of it. The properties editor and the menu make one, as a script does.
- **An example script** traces a sleeve, bends it and links a second to it:
  `vertical3d/data/scripts/examples/sleeve.ts`.

## What it needs

Nothing.

## Decisions

What makes the triangles is decided by
[ADR-0358](../../adr/editor/0358-editor-cdt-triangulates-a-figures-mesh.md): the CDT library.

## Done when

A painted sleeve is traced, given an edge along its elbow and bent there with no gap at its
outline. A second sleeve is linked to it and bends the same way. Adding a point to a weighted mesh
leaves the weights of the others as they were.
