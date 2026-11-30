# ADR-0270: Offline: a transformation decomposes into rotation and triangular scale

**Status**: accepted
**Date**: 2026-11-30
**Tags**: offline
**Documented in**: [offline/Traversal.md](../../offline/Traversal.md#motion)

## Context

A transformation is decomposed at each sample and interpolated part by part, so that a rotating
object keeps its shape. A matrix decomposes into a rotation and a scale in more than one way. A
polar decomposition gives a symmetric scale, and a QR decomposition an upper triangular one. The
two agree at every sample, and between samples they differ only where a sample holds shear, or a
scale that is not uniform along axes the rotation turns. HIP RT and OptiX each take a moving
instance as a rotation and an upper triangular scale, and interpolate it themselves.

## Decision

A transformation is decomposed into a translation, a rotation, and an upper triangular matrix that
holds its scale and shear, as HIP RT's and OptiX's frames hold them. Every device interpolates
those parts the same way, so an instance moves the same on each.

## Alternatives

### A polar decomposition on the CPU, and each GPU's own form on that GPU
- **For**: No CPU picture changes, and the polar decomposition is the one pbrt uses.
- **Against**: An instance whose samples hold shear moves differently on the CPU and on a GPU,
  and the difference grows with the angle turned between samples.
- **Rejected because**: A GPU's picture is held to the CPU's, and motion should not be part of
  what differs.

### A polar decomposition, given to a GPU as many matrix frames
- **For**: No CPU picture changes, and a GPU follows the CPU's motion closely.
- **Against**: The GPU's motion only approaches the CPU's, and the frames multiply memory and
  traversal work for every moving instance.
- **Rejected because**: It pays on every moving instance for a case that a shared decomposition
  removes.

## Consequences

- **Gains**:
  - Every device moves an instance the same way between samples.
  - A GPU's frames are the parts the CPU decomposes, with nothing resampled.
- **Costs**:
  - A CPU render of a moving instance whose samples hold shear changes between samples.
  - A reference render of such motion is made again, and its earlier pictures cannot be
    reproduced.
- **Revisit when**: A device moya targets interpolates motion in another form.
