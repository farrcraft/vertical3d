# ADR-0315: Rendering: world parts are clipped on the CPU

**Status**: accepted
**Date**: 2026-12-20
**Tags**: rendering, 2d
**Amends**: [ADR-0042](0042-rendering-world-space-sprites.md)
**Documented in**: [api/rendering/LinesAndWorldQuads.md](../../api/rendering/LinesAndWorldQuads.md)

## Context

A painted figure can cut the parts drawn after one slot to a polygon, up to an end slot, and
show either what is inside it or what is outside. The world canvas has no clip, and its passes
have no stencil attachment. Its quads and triangle lists are batched by texture into one stream.
Clipping polygons in figures are small, and a concave one can be split into convex pieces.

## Decision

The world canvas clips a part to a polygon on the CPU. It splits a concave polygon into convex
pieces, cuts each triangle against them, and keeps either what is inside or what is outside. A
clip opens and closes within one group, covers the entries from its start to its end, and does
not nest.

## Alternatives

### A stencil
- **For**: Clips any shape on the device, inside or outside by a compare. Unity's `SpriteMask`
  and Phaser's geometry mask work this way.
- **Against**: Every pass that clips needs a stencil attachment. The mask is drawn first, which
  cuts the batch, and its edges alias without multisampling.
- **Rejected because**: It changes the passes and the batching for polygons with a handful of
  corners.

### A mask drawn offscreen
- **For**: Soft edges, and any image as the mask, as Godot's `clip_children` gives.
- **Against**: A render target and a pass for each mask. Godot cannot clip outside or nest
  this way.
- **Rejected because**: It costs the most of the three for an effect the figures do not need.

## Consequences

- **Gains**:
  - A clipped part is ordinary triangles, batched and drawn as any other, with no change to a
    pass.
  - The edges are exact, and inside and outside are both possible, as in Spine 4.3.
- **Costs**:
  - The work grows with the polygon's corners times the clipped corners, on the CPU every frame.
  - A polygon that crosses itself cannot be clipped to.
  - There are no soft edges, and an image cannot be a mask.
  - A clip cannot reach outside its group.
- **Revisit when**: a game needs a soft mask, an image as a mask, or clips with many corners.
