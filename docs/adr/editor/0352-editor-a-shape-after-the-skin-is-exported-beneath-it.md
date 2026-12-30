# ADR-0352: Editor: a shape after the skin is exported beneath it

**Status**: accepted
**Date**: 2026-12-27
**Tags**: editor, interchange, skinning, animation
**Amends**: [ADR-0333](0333-editor-exports-bake-only-the-deformation-a-format-lacks.md)
**Documented in**: [editor/Files.md](../../editor/Files.md#skins-in-an-export)

## Context

An artist can put a blend shape after a skin, to correct the shape a pose gives. glTF and USD both
apply blend shapes first and then the skin, so neither can hold that order. Under ADR-0333 the skin
is then baked, and a game can no longer pose the character. At one pose, a shape that runs after a
skin can be turned into one that runs before it and gives the same result. At any other pose the two
differ, because the turned shape follows the joints.

## Decision

Blend shapes that run after a mesh's last skin are exported beneath it, each target with its name
and its weight, and the skin is kept. Each target is turned back through the skin as the file holds
it, at the exported frame of its own greatest weight, without any direction the skin flattens at a
point there. A note gives the greatest distance any point then is from the editor's shape, over the
exported frames and with every blend shape together.

## Alternatives

### The blend shape kept and the skin baked
- **For**: ADR-0333's own rule. glTF shows the editor's shape to within the set distance, and the
  shape keeps its name and weight there.
- **Against**: No joint moves the mesh. USD bakes the blend shape as well, so the two formats
  differ.
- **Rejected because**: A character is exported to a game to be posed there.

### Both kept only where every point stays within the set distance
- **For**: The rule ADR-0333 has for a blend shape beneath a lattice that does not move. The file
  always shows the editor's shape.
- **Against**: A shape held while its joints turn soon passes the distance, so most characters are
  baked. A change to one key can take the skin out of the next export.
- **Rejected because**: Whether a game can pose the character would depend on how it was animated.

### Every target turned back at one frame
- **For**: The whole mesh is exact at that frame, with every blend shape at once.
- **Against**: A shape made for another pose is wrong in the pose it was made for.
- **Rejected because**: Shapes that correct different poses reach their greatest weights at
  different frames.

### The skin baked where it cannot be turned back at a point
- **For**: No part of a shape is lost.
- **Against**: One point that a far twist or a joint scaled to nothing flattens takes the skin from
  the whole mesh.
- **Rejected because**: The loss is at a few points, and the note's distance counts it.

## Consequences

- **Gains**:
  - A game can pose the character, and can set each shape by its name.
  - glTF and USD are given the same skin and the same targets.
  - A single shape is exact at the frame of its greatest weight, but for what the skin flattens
    there. A dual quaternion skin in glTF still differs by its own method.
  - The kind of a deformer and its place in the stack decide what is written, and the keys do not.
- **Costs**:
  - The file differs from the editor at other poses, by a distance with no limit. The note is the
    only warning.
  - Where several shapes act at once, each may have been turned back at another frame, so no frame
    need be exact.
  - A change to the keys can move a target's frame, and so change the target in the next export.
  - A point the skin flattens loses the part of the shape that lies in the flattened direction.
  - An import gives the blend shapes back before the skin, not after it.
  - The export evaluates the editor's shape and the file's at every frame to measure the distance.
- **Revisit when**: glTF or USD can apply a blend shape after a skin, or artists need to choose the
  frame a shape is turned back at.
