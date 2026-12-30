# ADR-0358: Editor: CDT triangulates a figure's mesh

**Status**: accepted
**Date**: 2026-12-30
**Tags**: editor, build
**Documented in**: [editor/Scene.md](../../editor/Scene.md#meshes-of-a-figure)

## Context

A figure's mesh is cut into triangles from an outline, points inside it, and edges the artist set
where the part bends. No triangle may cross one of those edges. Thin triangles bend badly, so the
cut should avoid them. An artist can place points almost in a line or almost on top of each other,
where plain floating-point tests give wrong answers. The ear clipping in `api/brep` takes neither
points inside nor fixed edges.

## Decision

The CDT library makes the triangles, by constrained Delaunay triangulation. `api/brep` links it
privately, and no public header names it. A mesh is cut again only when an edit needs it, and never
when it is opened, posed or imported.

## Alternatives

### A triangulation of our own
- **For**: No dependency, and full control of which triangles come out.
- **Against**: It needs exact geometric tests to be safe on points that are almost in a line, and
  these are easy to get subtly wrong.
- **Rejected because**: It would repeat well-tested work for no gain an artist could see.

### Earcut
- **For**: It is small and fast, and handles outlines with holes.
- **Against**: It takes no points inside the outline and no fixed edges, and makes thin triangles.
- **Rejected because**: It does what the ear clipping in the tree already does.

### CGAL
- **For**: It has constrained triangulation and also improves a mesh by adding points.
- **Against**: It is a very large dependency, and much of it is under the GPL.
- **Rejected because**: Its size and licence cost more than the added points are worth.

### Triangle
- **For**: It is the best known mesh generator of its kind, and adds points to a set quality.
- **Against**: Its licence does not allow it in a commercial product without an arrangement.
- **Rejected because**: The licence does not fit a library that others build on.

## Consequences

- **Gains**:
  - An edge the artist set is always an edge of the mesh.
  - Points in awkward places give a valid mesh or a refusal.
- **Costs**:
  - One more dependency, under the MPL, whose notice ships with the editor.
  - CDT adds no points to improve a mesh, so the tree has to place those itself.
  - A new version of CDT can cut the same points differently, so an edit after an update can change
    triangles the artist did not touch.
- **Revisit when**: meshes need a guaranteed triangle quality, or CDT is no longer maintained.
