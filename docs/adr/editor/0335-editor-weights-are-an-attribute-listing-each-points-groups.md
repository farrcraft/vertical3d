# ADR-0335: Editor: weights are an attribute listing each point's groups

**Status**: accepted
**Date**: 2026-12-24
**Tags**: editor, skinning, files
**Documented in**: [editor/Scene.md](../../editor/Scene.md#meshes)

## Context

A geometry holds weights in named groups with any number to a point, and each mesh item maps the
groups to joints. A character has around a hundred groups, and most of its points are in a few of
them. A skin reads every point's weights at each frame, a brush changes some points' weights many
times a second, and an undo restores them all. Under
[ADR-0294](0294-editor-a-mesh-holds-named-attributes-on-its-parts.md) a mesh holds named, typed
attributes, and every modelling operation gives a new part its values by one rule for the part and
the type. This record adds a type and its rule to that one, and does not amend it.

## Decision

A mesh's weights are one attribute on its points, of a type whose value is a list of groups with a
weight for each. The groups' names are an ordered list beside the attributes, as material slots are,
and a point made from others is in every group they are in, with their weights mixed. Weights are
kept as they were set, and a skin divides them by the sum of those whose groups the item maps to a
joint in the scene.

## Alternatives

### The same lists, held beside the attributes
- **For**: Blender's form. It is as fast and as small, and code that reads attributes as plain
  numbers never meets a list.
- **Against**: Every operation, snapshot and check needs a second path for weights, and one that
  forgets it loses them.
- **Rejected because**: Attributes already carry a point's values through every operation, and
  weights need nothing more.

### One number attribute for each group
- **For**: Operations and files need nothing new, and a brush changes one plain array.
- **Against**: Each group stores a number for every point, nearly all of them zero, so a character
  takes several times the memory. A skin reads every group for each point, and is several times
  slower.
- **Rejected because**: The cost grows with the number of joints, though a point follows only a few.

### The same number of influences for every point
- **For**: The form of USD's files. It is one flat array, quick to copy for an undo.
- **Against**: One point with many influences widens every point. A fixed limit would drop
  influences instead.
- **Rejected because**: Any number of joints may move a point, and one point should not set the cost
  of the rest.

### A list of points for each group
- **For**: FBX's form. It is the smallest, the quickest to copy, and as fast to skin.
- **Against**: Finding one point's weights searches every group, so a brush stroke is many times
  slower. Each operation that renumbers points has to repair every group.
- **Rejected because**: Painting, normalising and the modelling operations all work point by point.

## Consequences

- **Gains**:
  - Every modelling operation, snapshot and undo carries weights as it carries UVs.
  - Memory and the time to skin follow the influences a mesh has, and not its number of groups.
  - Renaming a group changes no point.
  - A group whose joint is missing leaves its share to the point's other joints, and has it again
    when the joint is back.
- **Costs**:
  - Code that handles every type of attribute has to take the new type or skip it, since its value
    is not a fixed count of numbers.
  - Removing or reordering a group renumbers it in every point's list.
  - Each point's list is stored apart, so copying the weights for an undo is slower than copying one
    flat array.
  - A weight's size means nothing alone. A point in one group follows that joint wholly, however
    small its weight.
  - A skin does not move a point that is in none of the groups its item maps, so a point left out
    stays behind when the mesh is posed.
  - OpenUSD neither divides by the sum nor leaves a point with no weight in place, so an export has
    to do both for it.
- **Revisit when**: meshes grow until copying the lists for an undo is felt, or another attribute
  needs a list for each part.
