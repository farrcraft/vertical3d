# ADR-0267: Offline: a GPU adds each sample from its own slot, in order

**Status**: accepted
**Date**: 2026-11-30
**Tags**: offline
**Documented in**: [offline/Integrator.md](../../offline/Integrator.md)

## Context

Each device gives one picture on every run, and floating-point sums depend on the order of their
terms. A GPU runs a pass as kernels over queues of paths, and a pixel's samples finish in any
order. A GPU stays busy only with many paths in flight, and coarse first pictures, crops, the
editor's view and the last pixels of an adaptive render each hold few pixels. A sample already
writes its records, such as deep samples and the denoiser's features, apart from every other
sample's.

## Decision

A GPU runs a pass in waves, each a block of pixels times the pass's samples, and each path of a
wave writes what it adds, with its records, into a slot of its own. A final kernel adds each
pixel's slots to the film in index order, so the film's sums are taken in the CPU's order. The
number of paths in flight is sized from the device's free memory.

## Alternatives

### One sample of each pixel in flight at a time
- **For**: A sample writes its pixel directly, with no slots and no final kernel. pbrt-v4's GPU
  path works this way.
- **Against**: The paths in flight are at most the pixels, which leaves a GPU idle on a coarse
  picture, a crop or the end of an adaptive render.
- **Rejected because**: Those are the renders an interactive session spends its time on.

### Floating-point atomics in any order
- **For**: The fastest and simplest accumulation, as Cycles' GPU path writes its passes.
- **Against**: The picture changes from run to run, and deep lists and Cryptomatte cannot be added
  by an atomic.
- **Rejected because**: It breaks one picture on every run of a device.

### Fixed-point integer atomics
- **For**: Integer sums do not depend on order, so the picture is the same on every run with no
  slots.
- **Against**: A fixed range bounds the brightest sample and the smallest, and records still need
  another route.
- **Rejected because**: It trades a bounded memory cost for a bound on the light a pixel holds.

## Consequences

- **Gains**:
  - A GPU's sums are the CPU's sums of the GPU's samples, so the two differ only where their
    hit points are rounded differently.
  - A GPU stays full on small work, with sixteen paths for each pixel of a wave.
  - Records keep the per-sample form the host already merges.
- **Costs**:
  - Slots for every path in flight, and a final kernel that reads them all back.
  - No sample of a wave reaches the film until the wave's last path ends, so one long path holds
    back its whole wave.
- **Revisit when**: Memory traffic through the slots is a measured share of a GPU pass, or a
  device offers order-independent floating-point sums.
