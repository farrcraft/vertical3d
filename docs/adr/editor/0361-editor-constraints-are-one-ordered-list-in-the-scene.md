# ADR-0361: Editor: constraints are one ordered list in the scene

**Status**: accepted
**Date**: 2027-01-01
**Tags**: editor, animation, files
**Documented in**: [editor/Scene.md](../../editor/Scene.md#the-scene)

## Context

A constraint makes items follow others: a foot held by IK, a cup in a hand, a camera aimed at a
face. An IK constraint poses several joints at once. Two constraints can pose one joint, and one can
read what another moved, so their order changes the result. The engine solves a list, in order, for
each skeleton or rig
([ADR-0318](../scene/0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md)). The
place of a constraint is saved in every document, and cut-out figures need constraints as 3D items
do.

## Decision

The scene holds its constraints in one ordered list, for items of every kind. A constraint is a
record of the document with an id, which names the items it poses and those it reads. Each
constraint reads what the ones before it in the list left.

## Alternatives

### An ordered list on each item
- **For**: Deformers are held this way, and a constraint goes where its item goes. Blender keeps a
  stack on each object and bone, evaluated from top to bottom.
- **Against**: IK poses joints that have lists of their own, so a fixed rule has to say which runs
  first. Blender's manual says that IK ignores its place in the stack and runs after the other
  constraints on the bones it affects. To constrain a bone after IK, the artist first copies the
  result to a new chain.
- **Rejected because**: Some orders that the engine can play could not be made or imported.

### Each constraint is an item in the hierarchy
- **For**: Names, selection, keys, undo and overrides come from what items have. Maya's constraint
  nodes are a kind of transform node.
- **Against**: A constraint has no place, parent or children of its own. The outliner fills with
  them, and an order is still needed beside the hierarchy.
- **Rejected because**: What it gains from being an item is little beside what does not apply to it.

### A list on the topmost joint of each skeleton, and on each figure
- **For**: It is the closest to the engine, and each rig's list is short. Spine has one ordered list
  for each skeleton.
- **Against**: A skeleton is not an item, so the list has to move when its topmost joint gets a
  parent. A camera or a prop has no skeleton. A constraint between two characters belongs to
  neither.
- **Rejected because**: Constraints pose and join items that no one skeleton holds.

## Consequences

- **Gains**:
  - The list means what the engine's list means, so a game solves what the editor shows.
  - Any order can be made, such as a twist after IK.
  - Cameras, groups, joints and figures are treated alike, however a rig is parented.
  - MotionBuilder's artists know the form. Its constraints are listed for the whole scene and
    applied from top to bottom.
- **Costs**:
  - The list mixes constraints that have nothing to do with each other, so the panels have to show
    only those of the selected items.
  - A constraint in a bad place reads a position that a later one changes. The editor has to mark
    it.
  - When shots reference assets, a rule has to say that an asset's constraints run before the
    shot's.
- **Revisit when**: artists often have to repair the order by hand, or an asset's list and a shot's
  cannot be joined by one rule.
