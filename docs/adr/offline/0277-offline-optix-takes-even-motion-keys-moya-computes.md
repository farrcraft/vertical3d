# ADR-0277: Offline: OptiX takes even motion keys moya computes

**Status**: accepted
**Date**: 2026-12-03
**Tags**: offline
**Documented in**: [offline/Traversal.md](../../offline/Traversal.md#optixs-traversal)

## Context

Each geometry and each instance keeps its own sample times, which need not be evenly spaced, and
moya interpolates points linearly and rotations at an even speed between them. OptiX moves a
geometry by keys and an instance by SRT keys, both spaced evenly over one time range. It
interpolates every part linearly and normalises the rotation afterwards, which turns at an
uneven speed. A deforming mesh in a geometry with keys is tested by the hardware, and each key of
a custom primitive has its own box. HIP RT takes frames at any time, has no geometry that moves,
and bounds each deforming primitive by one box for each segment.

## Decision

On OptiX, a deforming geometry is a geometry with motion keys, and a moving instance holds an SRT
motion transform. Their keys are evenly spaced over the shutter and computed by moya's own
interpolation, at the samples when those are evenly spaced, and otherwise on a grid that holds
every sample time where one fits. A moving instance has enough keys that OptiX's rotation stays
close to moya's.

## Alternatives

### One box for each segment, as HIP RT bounds them
- **For**: Exact against the CPU for any sample times, and one approach on both GPUs.
- **Against**: A deforming mesh is tested in software, and each box bounds a primitive over its
  whole segment.
- **Rejected because**: It gives up the hardware for deforming triangles, which OptiX traverses
  with motion.

### A geometry with two keys for each segment, removed outside it
- **For**: Exact for any sample times, with deforming triangles in hardware.
- **Against**: An instance for each segment, each traversed by every ray, which NVIDIA's guide
  advises against.
- **Rejected because**: Samples that a grid cannot hold are rare, and the cost falls on every ray.

### Every device rotates as OptiX does
- **For**: Every device moves an instance exactly alike, with no extra keys.
- **Against**: A rotation turns at an uneven speed, CPU pictures of rotating instances change,
  and HIP RT needs extra frames to imitate OptiX.
- **Rejected because**: It bends every device's motion to one interface's shortcut.

### The samples given to OptiX as they are
- **For**: The fewest keys, and no resampling.
- **Against**: Uneven samples cannot be given at all, and a large rotation between samples
  strays from the CPU's.
- **Rejected because**: A GPU's picture is held to the CPU's, and motion should not be part of
  what differs.

## Consequences

- **Gains**:
  - Deforming triangles are traversed in hardware, and deforming custom primitives are bounded
    at each key rather than over each segment.
  - No CPU or HIP picture changes, and a GPU's keys are the CPU's motion sampled.
- **Costs**:
  - A rotation between keys strays from the CPU's by a small angle, so moving instances agree
    within a tolerance.
  - A fast rotation, or samples on a fine grid, multiply the keys, and a geometry holds its
    points once for each key.
  - Samples that fit no grid move along a resampled path, which cuts the corners at those
    samples.
  - The two GPU back ends bound deforming primitives differently.
- **Revisit when**: OptiX takes keys at uneven times or interpolates rotations at an even speed,
  or HIP RT builds geometry that moves.
