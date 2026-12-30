# ADR-0338: Editor: a cut-out figure is an item that holds its rig

**Status**: accepted
**Date**: 2026-12-24
**Tags**: editor, animation, interchange
**Documented in**: [editor/Scene.md](../../editor/Scene.md#the-scene)

## Context

Under [ADR-0332](0332-editor-rigs-are-scene-items-translated-for-the-engine.md) a cut-out figure's
joints are scene items, and its slots, attachments and skins are records with ids. Something has to
hold those records and the draw order, and stand for the figure as a whole. A joint can refuse its
parent's turn or scale, which is measured in the figure's own space. Every curve belongs to an
item, and later keys drive what a slot shows, its colours and the draw order. The engine's glTF
extension puts a rig's root joints, of which there can be several, under one node.

## Decision

A cut-out figure is a scene item of its own kind, and its joints are the 2D joints in an unbroken
chain up to it. The figure holds its slots, skins and draw order, and their keys belong to it. An
attachment belongs to one slot, and a skin is a set of attachments, any of which other skins may
hold too.

## Alternatives

### A record beside the items, which lists its joints
- **For**: The form of the engine's glTF extension. It adds no kind of item, and says which joints
  a figure has without reading the hierarchy.
- **Against**: It has no place, so its space is that of whatever holds its joints. Selecting,
  hiding and moving a figure need a second way, and its keys have no item to belong to. The list
  and the hierarchy can disagree.
- **Rejected because**: A file only names a figure, where an editor has to place, pose and key it.

### The topmost joint holds the records
- **For**: Nothing new is in the scene, and a 3D skeleton is already its topmost joint and all
  beneath it.
- **Against**: A figure can have only one root joint. A new root has to take over every record and
  curve, and moving the root moves the space the other joints are measured in.
- **Rejected because**: It cannot hold every rig the engine plays.

### A figure item that shows a shared rig record
- **For**: Blender shares an armature's data between objects this way. One edit to a slot or a skin
  reaches every figure of the rig.
- **Against**: Each figure's joints and their rests are items of its own, so only half of a rig is
  shared. Each figure has to map the record's joints to its own, and a joint added to one figure is
  missing from the others.
- **Rejected because**: A figure is one thing to an artist, and this keeps it in two places that
  have to agree.

## Consequences

- **Gains**:
  - A figure is placed, parented, hidden, renamed and deleted as any item is.
  - A joint's inheritance is measured in one space, wherever the figure stands in the scene.
  - A slot's colour is keyed by a path on the figure, as a deformer's number is on its mesh.
  - A figure matches the node that holds a rig in a file, so a rig of several roots reads in and
    writes out as it was.
  - Two figures of one rig can wear different skins and stand in different poses.
- **Costs**:
  - Every reader of the scene has one more kind of item to handle.
  - Two copies of a figure are edited apart, so a change to one is made again in the other.
  - The hierarchy decides which joints a figure has. Moving or grouping a joint can take it out of
    the figure, so such a change has to be refused or has to deal with the joint's slots.
  - Deleting a joint deletes the slots on it and beneath it, with their attachments.
  - Item names are unique in the scene, and two figures of one rig have joints of the same names. A
    2D joint therefore has a second name, unique in its figure, which files use.
  - A picture that two slots show is an attachment on each of them.
- **Revisit when**: a scene holds many figures of one rig that have to change together, and
  references to a published figure do not cover it.
