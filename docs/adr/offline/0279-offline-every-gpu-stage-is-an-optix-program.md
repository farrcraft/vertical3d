# ADR-0279: Offline: every GPU stage is an OptiX program

**Status**: accepted
**Date**: 2026-12-03
**Tags**: offline, build
**Amends**: ADR-0274
**Documented in**: [offline/Devices.md](../../offline/Devices.md#the-cuda-back-end)

## Context

On a GPU, moya runs each stage of a path as a launch of its own over a queue of paths, and
sorts the paths it shades by material. The schedule and the list of stages are shared by every
GPU back end. OptiX traces only from programs that `optixLaunch` starts. Most of moya's stages
trace: generate finds the media the camera starts in, intersect and shadow trace their rays, and
shading traces a trail pixel's shadow rays at once. OptiX's programs may not use shared memory or
barriers, and none of moya's stages does.

## Decision

On OptiX, every entry the CUDA device runs is a ray generation program in one pipeline compiled
to OptiX-IR, those that do not trace included, and no cubin is built. Paths waiting to be shaded
are sorted into buckets by material as on HIP, and `optixReorder` is not used.

## Alternatives

### Stages that trace are programs, the rest CUDA kernels
- **For**: The form Cycles takes without OSL, and pbrt-v4's. A kernel that does not trace keeps
  the whole of CUDA, shared memory and barriers included.
- **Against**: In moya the stages that do not trace are few: leave the scene, the sort's two
  launches and accumulate. Every stage would still need two forms of code and two ways to
  launch, and a stage that comes to trace moves from one to the other.
- **Rejected because**: It keeps a second kind of code for a handful of stages that gain nothing
  from it.

### One program runs the fused path, sorted by `optixReorder`
- **For**: No queues and no launches between stages. Reordering in hardware sorts by the hit's
  program and a key, and gains up to twice the speed on divergent shading. Dr.Jit's megakernel
  and Falcor run this way.
- **Against**: It does nothing on Turing and Ampere, so there the paths are not sorted at all.
  The schedule would differ from HIP's, and the waves that run a sample again when a tile of
  texture is missing would go.
- **Rejected because**: It splits the GPU back ends' shared schedule for a gain on Ada and newer
  alone.

### Queued stages, with `optixReorder` in place of the buckets
- **For**: Sorting in hardware, with no counting launches.
- **Against**: A queued stage stores its hit and ends, so no hit object is held where shading
  starts, and NVIDIA advises against reordering shadow and camera rays.
- **Rejected because**: There is no point in a queued schedule where reordering sorts the
  shading.

## Consequences

- **Gains**:
  - The CUDA device builds and loads one kind of code, and launches every stage alike.
  - A stage that comes to trace changes nothing in the build or the launch.
  - The CUDA device runs HIP's schedule and sorts paths on every NVIDIA GPU, Turing included.
- **Costs**:
  - Every stage is bound by OptiX's single-thread rules: no shared memory, no barriers, and no
    reliable warp votes. A stage that needs them brings back a CUDA module.
  - Every launch copies its parameters, a few microseconds each, and a launch of the same pipeline
    cannot run beside another.
  - No published renderer runs its non-tracing stages as OptiX programs, but for Cycles' shading
    with OSL.
  - The gains of reordering in hardware on Ada and newer are not taken.
- **Revisit when**: A stage needs shared memory or barriers, such as a faster sort, or
  measurement on Ada or newer shows a fused path with reordering faster than the queues.
