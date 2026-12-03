# ADR-0275: Offline: GPU back ends share one layer

**Status**: accepted
**Date**: 2026-12-03
**Tags**: offline, code
**Documented in**: [offline/Devices.md](../../offline/Devices.md#the-gpu-layer)

## Context

moya renders on AMD GPUs through HIP and is to render on NVIDIA GPUs through CUDA and OptiX. The
queued schedule is GPU-general in everything but its names: the waves, the arrays of paths, the
slots, the pool of texture pages, sorting by material and running a sample again. The stage code
calls only atomics that CUDA and HIP name alike. What really differs is memory, copies, loading
code, launches and the traversal each vendor's library builds and traces, and OptiX traces only
from programs its pipeline launches. Further back ends, such as oneAPI or Metal, would need the
same schedule.

## Decision

The schedule, the wave's arrays, the slots, the pool of pages and the loop of waves form one GPU
layer, named for a GPU and not for a vendor. Each back end lies beneath it. A back end gives
the layer a table of memory, copies, code, launches and its traversal's builds, and kernel code
gives it a small header naming its atomics and entry qualifiers. Each back end's entry points
come from one list of stages, with each stage's counted twin, that each back end instantiates
over its own traversal.

## Alternatives

### The CUDA device derives from the HIP device
- **For**: Least new structure. Cycles' OptiX device derives from its CUDA device, and its HIP RT
  device from its HIP device.
- **Against**: Cycles derives within one vendor's API, where the parent's calls are the child's
  too. Across vendors the parent's classes hold the other vendor's types and calls, and a third
  back end must derive from one of them or copy it.
- **Rejected because**: It shares the schedule by putting one vendor's back end inside another's.

### Each back end keeps its own copy
- **For**: Each back end changes without touching the other's code or tests.
- **Against**: Every fix to the schedule, the slots or the pages must be made twice and tested on
  two GPUs, and the two copies drift. The pictures the GPUs give must agree, so their schedules
  must too.
- **Rejected because**: The schedule is the larger part of a GPU back end, and it does not differ.

## Consequences

- **Gains**:
  - A fix or a change to the schedule reaches every GPU at once.
  - A new back end writes only what its vendor makes different: memory, launches and traversal.
  - Host code above the layer names no vendor.
- **Costs**:
  - The HIP back end is reshaped and renamed before any CUDA code exists, with no change to what
    it renders.
  - The table must suit both a traversal any kernel calls, as HIP RT's is, and one only a
    pipeline's programs call, as OptiX's is. A launch of a stage that traces therefore differs
    between back ends.
  - A change to the layer must be tested on each GPU back end, not only on the one at hand.
- **Revisit when**: A back end's schedule must differ from the layer's for speed, as it might if
  one sorted paths by reordering in hardware in place of queues.
