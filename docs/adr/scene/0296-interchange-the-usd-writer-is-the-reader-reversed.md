# ADR-0296: Interchange: the USD writer is the reader reversed

**Status**: amended
**Date**: 2026-12-12
**Tags**: interchange, animation, lighting, offline
**Amended by**: [ADR-0326](0326-interchange-files-carry-the-editors-openpbr-materials.md)
**Documented in**: [api/Interchange.md](../../api/Interchange.md)

## Context

The editor exports a scene as USD for other tools, and moya's Hydra delegate, Blender and the
editor's own importer read it back. The USD reader already fixes how `metersPerUnit`, a light's
intensity and exposure and a camera's apertures become the editor's units. USD holds units, the
six Euler orders, shared prims and named primvars natively, and its instanceable references
reach Hydra as instancing. OpenUSD's splines keep Bezier keys but hold only scalars and are
marked as still in development. Blender and Maya write time samples at every frame, and only
Maya is known to read splines.

## Decision

The USD writer reverses the USD reader, so a stage it writes reads back as the scene it was
given. It is in the project's unit of length and y up. Each item keeps its rotation order, and
shared geometry is written once as an instanceable prototype. Keys are written as time samples
at every frame. A polygon mesh is written with no subdivision scheme and keeps its creases.

## Alternatives

### Keys as OpenUSD splines
- **For**: Bezier, linear and step keys are kept exactly, with their tangents.
- **Against**: A spline holds a scalar, so a rotation is split into one operation per axis in
  place of the item's own rotate. The API is in development, and Blender is not known to read it.
- **Rejected because**: The other tools the export is for read time samples.

### Time samples at the keys only
- **For**: The keys are kept, and the file is small.
- **Against**: A stage interpolates all its samples one way, linear or held, so a Bezier curve
  or a mix of step and linear keys plays back wrong.
- **Rejected because**: It is exact only for curves of one interpolation, and not for Bezier.

### Shared geometry written under each item
- **For**: Every item can be overridden below its root, and no reader needs to know instancing.
- **Against**: The geometry is stored once per item, and moya receives copies, not instances.
- **Rejected because**: The editor shares geometry, and a renderer should know it is shared.

### Z up and metres, as Blender writes
- **For**: Blender's own axes, read without a turn.
- **Against**: Every length is scaled and every placement turned, and Maya and Houdini write y
  up.
- **Rejected because**: USD names its axes and units, so the stage can keep the editor's.

### A creased polygon mesh written as Catmull-Clark
- **For**: USD reads creases only on a subdivided mesh.
- **Against**: The mesh renders subdivided, which it is not in the editor.
- **Rejected because**: A mesh must render as modelled. Blender writes creases on a mesh with no
  scheme, and reads them back.

## Consequences

- **Gains**:
  - Export and import agree, and the stage keeps the editor's units, axes and rotation orders.
  - moya and other Hydra renderers receive shared geometry as instances.
- **Costs**:
  - Every keyed attribute has a sample on every frame, and the Blender round trip gives back
    samples, not the keys that were set.
  - An instance cannot be overridden below its root, by another tool's edit or a later layer.
  - Creases on a mesh with no scheme are a convention Blender reads, which other tools may drop.
- **Revisit when**: OpenUSD's splines leave development and Blender reads them.
