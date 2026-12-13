# ADR-0294: Editor: a mesh holds named attributes on its parts

**Status**: accepted
**Date**: 2026-12-12
**Tags**: editor, files, interchange
**Documented in**: [editor/Scene.md](../../editor/Scene.md)

## Context

A mesh holds points and topology, and one normal on each face. A look needs UVs, normals,
vertex colours and creases. Later work puts more on the same mesh: a material on each face,
seams and several UV sets, blend-shape offsets, joint weights and maps painted over the surface.
glTF and USD carry each value per point, per corner, per face or per edge, and USD keeps any
named primvar. Blender, Houdini, OpenMesh, pmp and CGAL all hold named, typed layers on a mesh's
parts. Blender derives normals from sharp edges and faces and keeps custom normals only where
they are set. Maya computes them unless they are locked. Both rely on the normal following the
mesh when it moves.

## Decision

A mesh holds named, typed attributes, each on one part: its points, its edges, its faces or its
corners, where a corner is a half edge. Edges are numbered, so an attribute on an edge has one
value however many half edges it has. Every operation gives each attribute on a new part a
value by one rule for its part and its type. Normals are derived from a sharp flag on edges and
a flat flag on faces. A custom normal set on a corner is held relative to the corner's fan, so
it follows the mesh as it moves or deforms.

## Alternatives

### Fixed fields on the part records
- **For**: The compiler checks each field. Storage is compact and needs no lookup by name.
- **Against**: Every later attribute adds a field, a rule in every operation, a blob in the
  document and a path in each reader. A file's other primvars and attributes have nowhere to go.
- **Rejected because**: The roadmap adds an attribute in most milestones that touch a mesh.

### Named UV and colour sets beside fixed normals and creases
- **For**: Maya's shape. Several UV sets and colour sets with fixed, typed normals.
- **Against**: Weights, offsets, materials and seams still need a place, and operations keep
  two kinds of data by two sets of rules.
- **Rejected because**: It is half of the general form, with the costs of both.

### Values held by index, shared between corners
- **For**: Maya, FBX and USD's indexed primvars say where a seam is, and an edit of a shared UV
  moves every corner that holds it.
- **Against**: Every operation keeps the sharing right. An edit of one corner changes others
  that hold the same index, unless it splits the index first.
- **Rejected because**: Comparing values finds the same seams, as Blender's UV editor and its
  glTF exporter do, without a second topology to keep.

### Normals stored on every corner
- **For**: The form glTF and USD write, read and written unchanged.
- **Against**: Moving a point leaves every stored normal around it stale, unless each move
  recomputes them, which makes them derived after all.
- **Rejected because**: The stored state must be what was authored, and a normal is mostly a
  consequence of the shape.

### Normals derived from a smoothing angle
- **For**: One number for a whole mesh, as Houdini's cusp angle and Blender's auto smooth did.
- **Against**: The angle belongs to a procedure, not to the mesh, and an edge cannot be held
  smooth or sharp against it. Blender removed auto smooth for this reason.
- **Rejected because**: A command can set the sharp flags by angle, and the flags then hold.

### Custom normals held as free vectors
- **For**: Simple, and fast to set, as Blender's free normals are.
- **Against**: A normal stays fixed when its points move, so a deformer or a skin bends a mesh
  and leaves its custom normals pointing the old way.
- **Rejected because**: Deformers and skins are on the roadmap.

## Consequences

- **Gains**:
  - Each later attribute is a new layer, kept by every operation, undone with the snapshot and
    saved as a blob of its own, with no new code in any of them.
  - A reader keeps what a file holds, and a writer finds where corners agree by comparing values.
  - Moving a point never leaves a normal stale.
- **Costs**:
  - An attribute is found by name and checked by type when it is read, not when it is compiled.
  - Edges gain a numbering the topology must keep, and every operation must give new parts their
    values.
  - A custom normal is stored in a space each corner's fan gives it, which has to be rebuilt when
    the fan changes, and a file's normal is converted into that space when it is read.
- **Revisit when**: An attribute needs a part this record has no domain for, such as the whole
  mesh or a face's boundary loop.
