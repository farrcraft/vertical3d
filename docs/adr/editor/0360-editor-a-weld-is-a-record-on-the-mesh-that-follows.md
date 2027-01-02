# ADR-0360: Editor: a weld is a record on the mesh that follows

**Status**: accepted
**Date**: 2026-12-31
**Tags**: editor, skinning, files
**Documented in**: [editor/Scene.md](../../editor/Scene.md#meshes-of-a-figure)

## Context

An arm can be two painted parts, each a mesh of its own. Where they meet, both have to follow the
same joints by the same weights, or a gap opens when the elbow bends. The artist goes on painting
weights and editing points after the two are joined. The outlines are traced apart and usually
overlap, so they seldom have points in the same place. Each edit numbers a mesh's points again, so
a saved list of point numbers does not last.

## Decision

A weld is a record on one of the two meshes, which names the other as its source and holds a
distance. Every point that lies on the source, or within that distance of it, takes the weights of
the nearest place there. The weld is applied again after each change to either mesh, and both
meshes hold ordinary weights.

## Alternatives

What is said here of Maya, Blender and Toon Boom Harmony comes from search results. Their own pages
were not read in full.

### Weights copied once by a command
- **For**: Nothing new is saved, and each mesh is free afterwards. Spine's changelog describes its
  Weld button as copying weights from another mesh, and its guide mentions no lasting link. Maya's
  Copy Skin Weights copies from the closest place on another mesh. Blender has an operator that
  copies weights.
- **Against**: The next stroke, smooth or bind near the seam opens it again, and nothing says so.
- **Rejected because**: Painting comes after joining.

### Pairs of points joined both ways
- **For**: Neither mesh leads, and a pair in one place never parts. Live2D Cubism's Glue is a
  lasting object of this kind. Moho welds points, within one layer only.
- **Against**: Two traced outlines share no points. Each edit has to mend the pairs, and Live2D's
  manual says to remove the glue before editing a mesh.
- **Rejected because**: It fails on the outlines a trace makes.

### Points that read their weights from the source when shown
- **For**: They cannot differ from the source. Blender's Data Transfer modifier goes on reading
  weights from another mesh.
- **Against**: Every view, render, export, panel and brush has to work the weights out. The saved
  mesh is not what is seen.
- **Rejected because**: It puts the work in every reader, where a stored weight needs none.

### Only points in the same place on both meshes
- **For**: The seam closes exactly. Live2D asks for points in one place, and Spine offers
  Overlapping beside All.
- **Against**: Two traced sleeves have no such points, so nothing is welded.
- **Rejected because**: A distance includes every such point, and works on any two outlines.

### Points the artist marks
- **For**: The artist has full control.
- **Against**: Each weld is marked by hand, and points added later are not marked.
- **Rejected because**: It needs upkeep after each edit, and a distance needs none.

## Consequences

- **Gains**:
  - The seam keeps its weights through painting, tracing and edits of points.
  - Views, renders and exports read a welded mesh as they read any other.
  - The record names no point, so an edit cannot break it.
- **Costs**:
  - The file format of an attachment gains a field.
  - Each way of changing a figure has to apply its welds again.
  - The points a weld holds cannot be given weights of their own.
  - A held point partway along an edge of the source can leave a thin gap in a bend. In an overlap
    the paint covers it. On a shared edge the artist has to add a point.
- **Revisit when**: figures need seams where neither mesh can lead, or where the points have to stay
  together as well as the weights.
