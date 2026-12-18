# ADR-0281: Offline: the Hydra delegate observes the scene index

**Status**: accepted
**Date**: 2026-12-05
**Tags**: offline, interchange
**Documented in**: [offline/Hydra.md](../../offline/Hydra.md)

## Context

OpenUSD feeds every render delegate through scene indices, and turns them into Hydra 1.0's
Rprims, Sprims and Bprims only for a delegate that asks for those. Blender and Houdini both give
a delegate a scene index. A Hydra 1.0 delegate does not see render products or render vars,
which are prims of the scene index only, or the light of a mesh with a light schema. moya's
scene is retained, and takes edits as committed batches, as RenderMan's Riley takes them. Hydra
2.0 has no interface yet for a render pass, its buffers or a renderer's settings, and every
shipping delegate is a Hydra 1.0 delegate.

## Decision

hdMoya observes the terminal scene index for every prim type of the scene, and makes no Rprims,
Sprims or Bprims of its own. It turns the notices it has gathered into moya's creates, sets and
removes in `Update()`, which ends in one commit. Hydra 1.0 remains only for what Hydra 2.0 has no
interface for: the render pass, the render buffers and the renderer's settings.

## Alternatives

### Hydra 1.0 prims read through the scene delegate
- **For**: The most settled interface, used by Arnold and OpenUSD's example delegate, with
  Rprims synced in parallel and dirty bits that say what changed.
- **Against**: Its getters are the path both hosts have moved away from, and it does not see
  render products, render vars or mesh lights without filters of the delegate's own.
- **Rejected because**: It reads a stage through the interface that OpenUSD is retiring.

### Hydra 1.0 prims whose data is read through the scene index's schemas
- **For**: Cycles works this way. It reads data as Hydra 2.0 gives it, keeps parallel Rprim
  sync, and runs on a settled interface.
- **Against**: Which prims the delegate is given, and when, is still decided by Hydra 1.0's prim
  types, so prims of other types still need filters. Two models of the scene stand between a
  stage and moya's: the Hydra 1.0 prims and the scene index.
- **Rejected because**: moya's scene is retained, and a notice of what was added, dirtied or
  removed maps onto its edits with no Hydra 1.0 prim in between.

### An observer for some prim types, and Hydra 1.0 prims for the rest
- **For**: hdPrman works this way, and can move one prim type at a time.
- **Against**: Two walks write one scene, each with its own rules for what changed.
- **Rejected because**: It is a stage in a migration, and moya has no Hydra 1.0 delegate to
  migrate from.

## Consequences

- **Gains**:
  - The walk reads every prim the scene index holds, render products, render vars and mesh
    lights among them, with no filter written to expose them.
  - An edit reaches moya as a notice naming the prim and the data that changed, and a sync
    becomes one batch.
  - The delegate is shaped as OpenUSD is moving delegates, so the end of Hydra 1.0 leaves only
    the render pass and its buffers to move.
- **Costs**:
  - No shipping renderer is built this way, so the delegate cannot copy a working one, and
    OpenUSD's observer interface may still change.
  - OpenUSD's helper for observers handles notices on one thread. A parallel sync is the
    delegate's own work.
  - The delegate does the scheduling that Hydra 1.0 would do: it orders creates so that a
    handle names an object that already exists, and it follows dependencies between prims.
- **Revisit when**: OpenUSD gives Hydra 2.0 an interface for render passes, buffers and settings,
  or deprecates the observer path.
