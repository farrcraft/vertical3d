# ADR-0269: Offline: HIP RT bounds a deforming primitive per time segment

**Status**: accepted
**Date**: 2026-11-30
**Tags**: offline
**Documented in**: [offline/Traversal.md](../../offline/Traversal.md)

## Context

HIP RT builds triangle meshes and lists of boxes, and moves only instances, by keyed frames. A
mesh whose points move, and moving points and curves, are then lists of boxes that moya's own
tests intersect at the ray's time. A box that holds a primitive over the whole shutter is loose
wherever the primitive moves far, and the CPU's hierarchy splits motion by time to avoid that.
Each geometry keeps its own sample times, and a primitive moves linearly between them.

## Decision

On HIP RT, a primitive that deforms is one box for each segment between its geometry's samples,
each bounding it over that segment alone. The custom function refuses a ray whose time is outside
its segment, and tests the primitive at the ray's time with moya's own code.

## Alternatives

### One box for each primitive over the whole shutter
- **For**: The fewest boxes, and the simplest build.
- **Against**: A primitive that moves far is bounded by everywhere it passes, and every ray near
  its path tests it.
- **Rejected because**: Fast deformation is where motion blur matters most.

### Each deforming geometry as one primitive that runs moya's moving hierarchy
- **For**: Keeps the CPU's splits by time, which bound motion that turns back within a segment.
- **Against**: A second traversal written in kernel code, run in software on hardware built to
  traverse, for every ray that reaches the geometry.
- **Rejected because**: It gives up the hardware's traversal where bounds per segment already fit.

## Consequences

- **Gains**:
  - Bounds as tight as the samples allow, with the hardware traversing them.
  - The same primitive tests as every other device, at the ray's own time.
- **Costs**:
  - A geometry of many samples has as many boxes per primitive, less one.
  - A primitive that moves along a curve within one segment is bounded by its straight path's
    box, where the CPU's time split would halve it.
- **Revisit when**: HIP RT builds geometry that moves, or deforming scenes trace measurably slower
  on the GPU than their instanced equivalents.
