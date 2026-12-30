# ADR-0340: Editor: a figure's mesh is a geometry, as a mesh item's is

**Status**: accepted
**Date**: 2026-12-24
**Tags**: editor, animation, skinning, files
**Documented in**: [editor/Scene.md](../../editor/Scene.md#shared-geometry)

## Context

A mesh attachment is a flat mesh that shows a painted image and bends with a figure's joints. An
artist traces it from the image, moves, adds and removes its points and inner edges, paints
weights on it and keys its shape. A linked mesh shows another image on the same shape and weights.
The editor already has a geometry record that mesh items refer to, under
[ADR-0218](0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md), whose operations keep
UVs, weights and other values right as points come and go. The engine and the rig files hold plain
lists of points, triangles and weights, whose order shows where a mesh folds over itself.

## Decision

A mesh attachment names a geometry record of the same kind a mesh item uses, kept flat in the
figure's plane. The edges an artist sets, and the offsets its deform keys use, are attributes of
that geometry. The attachment holds the joint each weight group follows and the bind, and a linked
mesh takes these and the geometry from its source attachment.

## Alternatives

### The engine's lists, held by the attachment
- **For**: Spine's files and Unity's sprites have this form. It is the nearest to a rig file, its
  order is exact, and its points cannot leave the plane. A clipping polygon or a path fits it as
  well as a mesh does.
- **Against**: Adding or removing a point has to mend the triangles, the weights and every deform
  key by rules of its own. Weights, their brush and undo exist in two forms.
- **Rejected because**: Most of the work on a figure's mesh changes its points and has to keep its
  weights and keys, and the geometry record already does that.

### A mesh item beneath the figure, which the attachment names
- **For**: Godot's form, where a skinned polygon is a node. Selecting, painting and deforming work
  on it as on any item.
- **Against**: The picture is then an item as well as a part of the figure, and can be hidden,
  moved or deleted apart from its slot. Its own skin and the figure's would both move its points.
- **Rejected because**: A figure's parts belong to its slots, and one thing should not be in the
  scene twice.

### The outline, inner points and chosen edges, with triangles worked out
- **For**: The smallest record, and the model Spine and Rive show an artist: automatic edges, and
  some set by hand.
- **Against**: A file's own triangles are lost when it is read. A change to how triangles are made
  changes figures already saved. Weights and deform keys still need a form of their own.
- **Rejected because**: A figure has to bend as it did when it was saved, and as its file says.
  Marking the chosen edges keeps the artist's model without this.

## Consequences

- **Gains**:
  - Points and edges are added, moved and removed with weights, UVs and deform keys kept.
  - Weights are set, painted, smoothed and mirrored by the same functions on a figure and on a 3D
    character.
  - A linked mesh follows its source through every edit, with nothing to keep in step.
  - A figure's shapes are saved, restored by undo and shared as any geometry is.
- **Costs**:
  - The record is made for 3D, so every command that edits a figure's mesh has to keep it flat.
  - A tool that works on a mesh item has to work on an attachment too, which is not an item.
  - A mesh whose points meet, such as closed lips, must be read without joining them. The
    code that builds a geometry joins them now.
  - A file can hold triangles this record refuses, such as a flipped one beside its neighbour. They
    are read with their points split.
  - The engine has one UV for each point, so a point where UVs differ becomes several when the
    figure is translated.
  - Each deform key's shape holds an offset for every point, so a mesh with many keys is large.
- **Revisit when**: a figure's meshes need something a flat geometry cannot hold, or the editor's
  geometry stops being a mesh of points and faces.
