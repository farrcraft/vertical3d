# ADR-0332: Editor: rigs are scene items, translated for the engine

**Status**: accepted
**Date**: 2026-12-23
**Tags**: editor, animation, skinning, interchange
**Documented in**: [editor/Scene.md](../../editor/Scene.md#the-scene)

## Context

The editor has to author skinned characters and cut-out rigs, with undo, curves, scripts and
overrides that each name what they change. The engine's skeletons and rigs are what a game loads
whole. They name joints, slots and attachments by their place in a list, so adding or moving one
renumbers the others, and they hold keys in seconds where the editor keys frames. The engine's
mixer and constraint solvers play those records, and an artist has to see in the editor what a
game will show. Files hold more than the engine does: any number of joints may move a point in
USD.

## Decision

A joint is a scene item, 3D or 2D, and a cut-out figure's slots, attachments and skins are records
with ids of their own. A geometry holds weights in named groups with any number to a point, and
each mesh item maps its groups to joints. The editor translates these into the engine's skeleton
or rig, which its preview, constraints and glTF export all use, and back again on import.

## Alternatives

### The engine's records, held in the document
- **For**: One shape to learn, no translation, and nothing to lose between the editor and a game.
- **Against**: Every edit renumbers slots, skins and clips together. A game would load ids and
  authoring data it never uses. A joint would need its own form of naming, undo and keys, beside
  those every item has.
- **Rejected because**: A list that is read whole and a document that is edited one part at a time
  need different shapes.

### Joints as items, with the engine's slots and skins in a rig item
- **For**: Less to write, and joints still gain everything an item has.
- **Against**: Slots, skins and attachments name joints and each other by place, so each change to
  a joint has to repair them. An override cannot name one slot.
- **Rejected because**: It keeps the renumbering in the part of a rig that changes most.

### A second evaluation in the editor, with no translation until export
- **For**: The views read the editor's records directly, and nothing is made again after an edit.
- **Against**: The solvers, the mixer and the rules for what a slot shows would be written twice,
  and the two could differ.
- **Rejected because**: The preview is only worth having if it is what a game plays.

### Weights that name joints directly
- **For**: No groups to name or map.
- **Against**: The geometry is shared, so every item that shows it would follow the same joints,
  and one character could not lend its mesh to another skeleton.
- **Rejected because**: It is the reason a geometry names slots and each item gives them
  materials.

## Consequences

- **Gains**:
  - Joints take names, ids, parents, curves, undo and scripts from what every item has already.
  - The editor and a game play a rig with the same code.
  - Weights, slots and skins keep what they name through a rename, a reorder and an import.
  - The engine's records stay as small as a game needs, and can change without a change to saved
    documents.
- **Costs**:
  - A translation each way, which has to be kept in step with every field either side gains, and
    tested by round trips.
  - The engine's skeleton follows four joints a point, so a skin with more looks different in a
    game. The editor has to show that difference and not only the full skin.
  - A file imported and exported again can come out in another order, though it plays the same.
  - An edit to a rig's structure makes the engine's record again before the preview shows it.
- **Revisit when**: the engine edits rigs while a game runs, or the translation loses something an
  artist needs.
