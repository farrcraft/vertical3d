# ADR-0357: Editor: a layer's frame only grows

**Status**: accepted
**Date**: 2026-12-30
**Tags**: editor, images
**Amends**: [ADR-0339](0339-editor-one-record-for-each-image-file-holds-its-parts.md)
**Documented in**: [editor/Scene.md](../../editor/Scene.md#figures)

## Context

A paint program often saves a layer as the smallest rectangle around its paint, so a repaint
usually changes the layer's size and place. A region holds its own size, and a mesh's UVs span its
image. If only the image changed, the art would be squeezed and moved on the figure. The artist
may already have moved the region, bound the mesh and keyed the joints.

## Decision

Each layer has a frame, a rectangle of the painting that its image covers. A read makes the frame
hold the layer's new paint as well as the old frame, and never makes it smaller. When it grows,
the same change resizes and moves the regions that show it, and rewrites its meshes' UVs, so that
the old paint stays where it was.

## Alternatives

### A region keeps its size until the artist takes the new one
- **For**: Nothing on the figure changes unless the artist asks.
- **Against**: Almost every repaint distorts the part until it is corrected by hand.
- **Rejected because**: Painting over a rigged figure is what reading a file again is for.

### The frame is the layer's bounds at each read
- **For**: Each image is as small as it can be.
- **Against**: Paint that is erased leaves a mesh's points outside the image, and every repaint
  changes the regions and the meshes.
- **Rejected because**: A mesh has to stay on its image.

### The frame is the whole canvas
- **For**: No repaint changes a region or a mesh.
- **Against**: Each part is as large as the painting and mostly clear, in memory and in renders. A
  new region is far larger than what it shows.
- **Rejected because**: A figure has many small parts.

## Consequences

- **Gains**:
  - Paint can be added to a layer, or erased, with no change to where the rest of it lies.
  - What the artist moved, bound and keyed is kept.
  - Most repaints that stay inside the frame change no region and no mesh.
- **Costs**:
  - A layer that is moved in the painting gets a frame that covers both places, with clear space
    between them. The figure shows the move.
  - A frame stays large after its paint is erased, until a command fits it again.
  - Reading a file again can change regions and meshes, so its undo has to restore them.
- **Revisit when**: layers moved in the painting are common enough that their frames waste memory.
