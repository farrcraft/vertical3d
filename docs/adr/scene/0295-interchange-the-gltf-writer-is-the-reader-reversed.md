# ADR-0295: Interchange: the glTF writer is the reader reversed

**Status**: amended
**Date**: 2026-12-12
**Tags**: interchange, animation, lighting
**Amended by**: [ADR-0326](0326-interchange-files-carry-the-editors-openpbr-materials.md)
**Documented in**: [api/Interchange.md](../../api/Interchange.md)

## Context

The editor exports a scene as glTF for the games half, and a game, Blender and the editor's own
importer read it back. The glTF reader already fixes how metres, candela, a camera's turn and a
cubic spline become the editor's units, so a writer that does otherwise gives a different scene
when its file is read again. glTF holds triangles with every value on a vertex, rotations as
quaternions, cubic splines as Hermite curves, and no creases. Blender samples every animation at
each frame by default, and writes Bezier curves as cubic splines only when asked.
`KHR_animation_pointer` is ratified and keys a camera's field of view and a light's intensity
and colour, and Blender writes it as an experimental option.

## Decision

The glTF writer reverses the glTF reader, so a file it writes reads back as the scene it was
given, and it notes whatever glTF cannot hold. A curve is written as it is keyed when glTF can
hold it exactly, and sampled at every frame when it cannot, and a rotation is always sampled.
Keys on a camera's lens and a light's emission are written through `KHR_animation_pointer`.

## Alternatives

### Sample every curve at every frame
- **For**: Blender's default. One path for every curve, which every reader plays.
- **Against**: A curve of three keys becomes a key on every frame, and the Blender round trip
  gives back samples where it was given keys.
- **Rejected because**: Linear and step keys, and Bezier keys with handles at the thirds, are
  exact in glTF.

### Write every Bezier curve as a cubic spline
- **For**: Blender's form when sampling is off, which keeps every key.
- **Against**: glTF's cubic is Hermite in time. A Bezier handle off the thirds of its interval
  bends time as well as value, and the curve played back is not the curve keyed.
- **Rejected because**: A writer that changes a curve without a note loses data silently.

### Drop keys on lens and emission with a note
- **For**: Only the core channels, which every reader plays, and cgltf writes them unaided.
- **Against**: A camera's zoom and a light's fade are lost, though a ratified extension holds
  them.
- **Rejected because**: The extension keeps them, and a reader that does not know it plays the
  rest of the file.

### Write the editor's unit of length unchanged
- **For**: Blender's practice, which ignores its unit scale. No lengths are scaled.
- **Against**: glTF says lengths are metres, so a project in centimetres loads a hundred times
  too large.
- **Rejected because**: The reader scales from metres, and the writer must scale back.

## Consequences

- **Gains**:
  - Export and import agree, so a file the editor writes reads back with its keys and values.
  - A game loads the editor's scene at its true size, with its lights in the units glTF names.
- **Costs**:
  - Rotations are always sampled, so their keys are not kept through a round trip.
  - A curve held exactly must have its x, y and z keyed at the same frames by the same
    interpolation, and its Bezier handles at the thirds, so the writer checks each curve.
  - cgltf does not write `KHR_animation_pointer`, so that part of the file is written beside it
    or by another library.
  - A reader without the extension sees a camera's lens and a light's emission at rest.
- **Revisit when**: glTF holds an Euler rotation, or a cubic that is Bezier in time.
