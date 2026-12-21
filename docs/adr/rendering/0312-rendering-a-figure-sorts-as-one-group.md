# ADR-0312: Rendering: a figure sorts as one group

**Status**: accepted
**Date**: 2026-12-20
**Tags**: rendering, 2d
**Documented in**: [api/rendering/LinesAndWorldQuads.md](../../api/rendering/LinesAndWorldQuads.md)

## Context

`DepthOrder` sorts world quads one at a time by a key the caller gives. At equal keys it draws
distance-field effects first and then groups entries by texture, so that fewer batches are cut.
A figure made of painted parts has to draw its parts in its own order, wherever the sort puts
it. When its parts sample two textures, grouping by texture can put its far arm over its body.
Giving each part a slightly different key lets it interleave with anything else at nearly the
same depth.

## Decision

`DepthOrder` takes a group: a run of entries opened and closed under one key, which the sort
moves as one item and draws in the order its entries were added. A group can hold quads,
triangle lists, glyphs and fields, so a name tag can belong to its figure. A group's batches
merge with the batches beside it only where they meet and share a texture, and groups do not
nest.

## Alternatives

### A second key that orders entries sharing the first
- **For**: Unity's order in layer, Godot's `z_index`, Bevy's z and Defold work this way. The sort
  stays flat, and grouping by texture still applies wherever it is safe.
- **Against**: Two figures at one key interleave part by part. A figure stays whole only if its
  key differs from every other entry's, which the caller cannot promise in a crowd standing on
  one tile row.
- **Rejected because**: It does not keep a figure whole, which is the reason for the change.

### A sort on the key, then a figure, then a part
- **For**: One flat sort that behaves as a group does, with texture grouping allowed within one
  figure.
- **Against**: The caller has to choose a figure's number and each part's number, and the
  tie-breaks have to know not to cross a figure.
- **Rejected because**: It is a group hidden in the key, with a harder contract for the caller.

### A group built as a value and handed over
- **For**: A figure could be built once and added in more than one frame, as Unity's Sorting
  Group is a component in a hierarchy.
- **Against**: The canvas and the depth order are rebuilt every frame, and the world canvas
  already brackets its transforms with `push()` and `pop()`.
- **Rejected because**: It adds a type and gains nothing in a canvas rebuilt each frame.

## Consequences

- **Gains**:
  - A figure draws whole and in its order at any key and among any neighbours, as every Spine
    runtime, Unity's Sorting Group and Godot's y-sorted subtree draw one.
  - A label or an effect sorts with the figure it belongs to.
- **Costs**:
  - Inside a group nothing is grouped by texture, so a figure that alternates between two
    sheets cuts a batch at each change.
  - Inside a group the fields are not put before the glyphs, so a caller adds a label's effects
    before its glyphs.
  - Groups cannot nest, so a figure carrying another figure is one group or two side by side.
- **Revisit when**: a game needs a figure inside another figure's group, or a group's batches
  cost enough that reordering inside it is worth a rule.
