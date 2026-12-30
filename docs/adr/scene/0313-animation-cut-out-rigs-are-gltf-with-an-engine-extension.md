# ADR-0313: Animation: cut-out rigs are glTF with an engine extension

**Status**: amended
**Date**: 2026-12-20
**Tags**: animation, assets, skinning, interchange
**Amended by**: [ADR-0317](0317-animation-clips-key-named-events-with-default-values.md), [ADR-0318](0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md), [ADR-0341](0341-interchange-an-imported-scene-holds-the-engines-rigs.md)
**Documented in**: [api/Animation.md](../../api/Animation.md), [api/Models.md](../../api/Models.md)

## Context

A cut-out figure is painted parts on a skeleton. Each slot shows one attachment at a time, a
skin swaps the attachments, and clips key the joints, the attachments, the colours and the
draw order. Spine's model is the one artists work in, but its runtime licence forbids a product
that replaces its editor, which the engine's editor is meant to do. glTF holds joints, skinned
meshes, morph targets, visibility through `KHR_node_visibility` and keys on any property
through `KHR_animation_pointer`. It holds no slot, skin of attachments, draw order, blend mode,
dark colour, clipping polygon, shear or choice of what a joint inherits, and Blender's exporter
does not yet key node visibility.

## Decision

A rig holds what a Spine 4.3 skeleton holds, and its joints are 2D: a translation, one angle,
a 2D scale, a shear, and a keyable choice of what each inherits from its parent. A rig is read
from glTF, using a standard field wherever one holds a fact exactly, an extension of the
engine's own for the rest, and `KHR_animation_pointer` for every key that is not a joint's. The
rig and its playing are in `api/animation`, which reads no file, and the reader is in
`api/asset/media` beside the glTF loader.

## Alternatives

### Hold only what the first game asks for
- **For**: A smaller rig, read and drawn sooner.
- **Against**: Figures made as Spine's are rely on blend modes, two-colour tints, clipping, deform
  keys and linked meshes. Each added later changes the extension that two other plans add their
  fields to.
- **Rejected because**: The extension is a file format, and its shape should be fixed once.

### Joints as the `Skeleton` holds them
- **For**: One kind of joint for models and figures, with one set of solvers and one pose.
- **Against**: A transform made of a quaternion and a scale has no shear, and always inherits its
  parent's whole transform. Spine, DragonBones, Godot and Rive all model 2D joints with one
  angle, and Spine's figures use shear and joints that ignore a parent's turn or scale.
- **Rejected because**: It cannot hold what the figures are made of, except by baking it to keys.

### glTF as a container, with the whole rig in the extension
- **For**: One place for every fact, with nothing split between the standard and the extension.
- **Against**: A viewer without the extension shows every attachment at once and
  nothing keyed but the joints. The standard parts that already fit are held a second way.
- **Rejected because**: The standard holds joints, meshes, visibility and keys exactly, and a
  file other tools can open is worth keeping.

### A format of the engine's own
- **For**: A format shaped exactly like the rig, as Spine's JSON is.
- **Against**: No tool writes it but the engine, so Blender needs a full exporter, and the glTF
  loader's skins and clips are not reused.
- **Rejected because**: glTF with an extension gives the same control and keeps Blender and other
  tools as interchange partners.

### DragonBones' format
- **For**: Open, documented, with an MIT runtime and Spine's model in part.
- **Against**: It holds less than Spine's model, and its editor is reported renamed, closed and
  paid. Nothing else writes it.
- **Rejected because**: It ties the engine to a smaller model whose only editor is not open.

## Consequences

- **Gains**:
  - A figure an artist would make in Spine can be made for the engine without loss.
  - The same file opens in Blender and in any glTF viewer, standing in its setup pose with only
    the attachments it shows, because rest visibility is standard.
  - Every key outside the joints, draw order included, is played through one pointer path that
    the editor's importer already reads.
  - The editor can write the format as Blender's script does, so Blender stays a partner and not
    a requirement.
- **Costs**:
  - A rig's joints are a second kind of joint beside the `Skeleton`'s, with their own pose and
    their own form of each solver.
  - Blender's exporter does not key visibility or write the extension, so a script writes both
    until the editor makes rigs.
  - A deform key becomes a morph target, so a mesh with many deform keys carries many targets.
  - A viewer without the extension draws the parts by depth, not in the rig's draw order.
- **Revisit when**: glTF gains a standard 2D rig, or Blender's exporter keys node visibility.
