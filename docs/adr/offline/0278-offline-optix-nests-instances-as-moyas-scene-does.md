# ADR-0278: Offline: OptiX nests instances as moya's scene does

**Status**: accepted
**Date**: 2026-12-03
**Tags**: offline
**Documented in**: [offline/Traversal.md](../../offline/Traversal.md#optixs-traversal)

## Context

moya's groups place instances of other groups, to a depth of `kInstanceDepth`, and a hit names
the whole chain of instances that placed its primitive. OptiX nests instance acceleration
structures up to a depth each pipeline sets, and a hit can read every instance on its path.
Flattening every chain into one level multiplies instances by the counts of each level above
them, as a forest of trees of leaves does.

## Decision

On OptiX, a group is an instance acceleration structure for each depth a chain places it at, as
on HIP RT, and the world's is the one a ray starts from. Each instance carries its index in the
scene as its ID, and a hit reads its chain from the instances on its path.

## Alternatives

### Every chain flattened into one level
- **For**: Two levels everywhere, the fewest a ray crosses, and the form Cycles, Mitsuba and
  pbrt-v4 build.
- **Against**: Memory and build time grow with the product of the counts at each level. A moving
  chain needs its motion composed into one transform, and a table maps each flat instance back
  to its chain.
- **Rejected because**: Nested instancing is where a production scene's size comes from, and a
  flat level loses the sharing it gives.

### Flattened where the product is small, nested elsewhere
- **For**: Two levels for most scenes, without the blow-up on deep ones.
- **Against**: Two ways to build a group and read a hit, chosen by a threshold, and composed
  motion where it flattens.
- **Rejected because**: It carries both costs to save one level on scenes that already trace
  quickly.

## Consequences

- **Gains**:
  - Memory and build time grow with the scene's own instances.
  - Both GPU back ends build the same graph.
  - A hit names moya's instances directly, where HIP RT maps its own indices through a table.
  - A moved instance rebuilds the structures that hold it, and nothing below them.
- **Costs**:
  - A ray through nested groups crosses more levels than it would in a flattened scene.
  - A group placed at several depths is built once for each.
  - The pipeline's depth counts each level and motion transform, so it grows with
    `kInstanceDepth`.
- **Revisit when**: Measurement shows nested scenes trace much slower on OptiX than flattened
  ones, or `kInstanceDepth` grows past what OptiX's depth allows.
