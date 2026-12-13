# ADR-0300: Offline: every device trains the guiding field in kernel code

**Status**: accepted
**Date**: 2026-12-13
**Tags**: offline, volumes
**Documented in**: [offline/Integrator.md](../../offline/Integrator.md#path-guiding)

## Context

moya's HIP and CUDA devices run the same kernel source as the CPU, and a GPU's paths finish in
any order across its queued stages. Cycles and Karma render unguided on a GPU, and Open PGL's
unmerged GPU branch trains on the CPU and samples a flattened field on the GPU. An SD-tree adds
each iteration's training samples to the cells of a tree whose shape is fixed for that iteration,
and changes its shape only between iterations. The tree's sums are 64-bit fixed-point integers,
which an atomic add keeps exact in any order. Millions of training samples are made in each
iteration, and a tree is a small fraction of their size.

## Decision

On every device, kernel code adds each training sample to the current tree's cells with 64-bit
integer atomics, and the CPU runs the same code. Between iterations the host reads the cell sums
back, splits and refines the tree from them, and gives each device the flattened tree for the
next iteration. A GPU samples guided directions from that tree as the CPU does.

## Alternatives

### A GPU renders unguided
- **For**: No guiding code on a GPU, as Cycles and Karma have none. The picture agrees with the
  CPU's within the tolerance, since guiding adds no bias.
- **Against**: A GPU renders the scenes guiding is for, those lit through a gap, with all their
  noise.
- **Rejected because**: moya owns its field, so nothing keeps it off a GPU.

### A GPU copies its training samples back
- **For**: The GPU only records samples, and all training is host code.
- **Against**: Every sample of an iteration crosses to the host before the next one starts, and
  the CPU and the GPUs add samples to the tree by different code.
- **Rejected because**: Adding samples in kernel code moves only the tree, and trains by one
  source on every device.

### A GPU also changes the tree's shape
- **For**: Nothing returns to the host between iterations.
- **Against**: Splitting a tree means allocating and moving nodes, which a GPU does poorly, and
  a split happens a few times in a render.
- **Rejected because**: The host splits a small tree quickly, and the copy back is the tree
  alone.

## Consequences

- **Gains**:
  - The CPU and the GPUs guide and train by one source, so a GPU's guided picture agrees with the
    CPU's within the tolerance.
  - Only the tree crosses between host and device.
  - Each device gives one guided picture on every run, since atomic integer sums are exact.
- **Costs**:
  - Every training sample is an atomic add on memory every path shares, on the CPU too.
  - A render waits at each update while the host reads the sums, refines the tree and uploads it.
  - A GPU's paths hold the vertices they pass through until they end, which grows their state.
- **Revisit when**: atomic contention on the tree's cells dominates a guided render's training.
