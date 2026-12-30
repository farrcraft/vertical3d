# CO3. Meshes from Images

Milestone 3 of the [cut-out authoring roadmap](../CutOutAuthoring.md). A region becomes a mesh
that follows its image's outline, and the artist shapes it in the views.

- **Plan**: [MeshesFromImages](../../plans/MeshesFromImages.md).
- **Gated by**: nothing.
- **Needs**: [CO1](../completed/co01-RigsInTheScene.md).
- **Leads to**: [CO4](co04-Weights.md), and the deform keys of [CO5](co05-KeysARigNeeds.md).

## What exists

- **A region becomes a mesh by command**, of its rectangle or of points and triangles a script
  gives. A linked mesh shares another's shape and weights and shows another image.
  [editor/Scene.md](../../editor/Scene.md#meshes-of-a-figure) describes both.
- **A figure's mesh is a geometry**, as a mesh item's shape is. An attribute can mark the edges an
  artist set.
- **`api/brep` cuts a polygon into triangles**, with `triangulatePolygon()`. It adds no points
  inside.
- **Nothing traces an image's outline.**
- **No view selects a mesh's points.** The points of a clip, a box and a path are picked and moved
  in the views, and those of a figure's mesh are not.

## What it needs

- **An outline traced from an image's alpha**, with a detail and a padding.
- **Triangles inside it**, with points added where a part has to bend, that never cross an edge
  the artist set.
- **A mesh edited in the views**: points and inner edges added, moved and removed, with the image
  staying where it is or following the points, as the artist chooses.
- **Weights and deform shapes kept** where an edit leaves their points, and a message where it
  does not.
- **Linked meshes made in the views**, and not by a script alone.

## Decisions

None. A choice that turns out to be hard to reverse, such as which triangulation is used, gets an
ADR in the milestone's plan.

## Done when

A painted sleeve is traced, given an edge along its elbow and bent there with no gap at its
outline. A second sleeve is linked to it and bends the same way. Adding a point to a weighted mesh
leaves the weights of the others as they were.
