# ADR-0268: Offline: a GPU runs a sample again when a tile is missing

**Status**: accepted
**Date**: 2026-11-30
**Tags**: offline, textures
**Amends**: [ADR-0225](0225-offline-textures-are-tiled-exr-cached-by-tile.md)
**Documented in**: [offline/Textures.md](../../offline/Textures.md)

## Context

A scene's textures do not fit in a GPU's memory, so a GPU holds some of their tiles, and a lookup
can need one it does not hold. A texel's value never depends on what is held, so a lookup cannot
read a coarser level instead. A GPU adds a wave's samples to the film only once every sample of
the wave has ended. Textures are read by the shading stages and by the opacity filter, which runs
inside the ray tracing library's traversal, where no path can wait. A sample's value depends only
on its pixel, its index and the scene.

## Decision

A lookup whose tile the device does not hold requests the tile and ends its sample, which is
marked to run again. Between kernels the host loads the requested tiles into the device's pool,
and the wave runs its marked samples again from the start. A wave is added to the film once none
of its samples missed.

## Alternatives

### The path waits at the stage that missed
- **For**: No work is repeated.
- **Against**: Every stage that reads a texture has to resume part way through. A miss inside the
  traversal cannot wait and runs the intersection again in any case. Waiting paths hold their
  slots, so fewer paths are in flight.
- **Rejected because**: It costs every stage a second entry for work that misses only while the
  pool fills.

### Every texture resident in device memory
- **For**: No miss, and one route through every lookup.
- **Against**: Memory grows with every texture in the scene.
- **Rejected because**: A production scene's textures do not fit in a GPU's memory.

### The GPU's texture units
- **For**: Filtering in hardware, and a cache the driver manages.
- **Against**: The hardware filters differently from moya's own filtering.
- **Rejected because**: A GPU's lookups would read other texels than the CPU's.

## Consequences

- **Gains**:
  - No stage needs to know about a miss beyond ending its sample, the opacity filter included.
  - A GPU's texels are the CPU's, whatever the pool holds.
- **Costs**:
  - A sample that misses repeats its work up to the miss, and a wave waits for the host to load
    its tiles.
  - The first waves of a render miss most, while the pool fills.
- **Revisit when**: Repeated work after misses is a measured share of a GPU render once the pool is
  warm.
