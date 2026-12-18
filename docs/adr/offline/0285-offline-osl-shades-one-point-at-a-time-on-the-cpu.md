# ADR-0285: Offline: OSL shades one point at a time on the CPU

**Status**: accepted
**Date**: 2026-12-07
**Tags**: offline, build
**Documented in**: [offline/Osl.md](../../offline/Osl.md#making-and-running-a-group)

## Context

The CPU follows one path at a time on each thread, and its fused path is built once for each
instruction set, as libraries that link only kernel headers. OSL compiles a group of shaders at
run time through LLVM, and runs it at one point, or at a batch of 8 or 16 with a library compiled
for that width. Every instruction set has to give the same picture. Some hosts of moya, Blender
among them, already hold an OSL, an LLVM and an OpenImageIO of their own, and OpenImageIO cannot
be in a process twice. Cycles shades one point at a time, and RenderMan's RIS shades batches.

## Decision

The shade stage runs a material's OSL group at one point, through a function the CPU's library is
given by address, with OSL's JIT fusing no multiply and add. The shading system, its groups and
moya's services live in `moya_osl`, a library libmoya loads the first time a scene holds an OSL
node, so that libmoya never links OSL. `trace()` is served by the device's traversal.

## Alternatives

### Batches of points
- **For**: OSL runs 8 or 16 points at once on wide registers, and RenderMan reports large gains
  where shading is coherent.
- **Against**: Paths would wait in a queue until enough points had the same material, which
  breaks the CPU's one path per thread. The widths differ by instruction set, SSE4.2 has none,
  and the wide libraries are built without vectorising under MSVC.
- **Rejected because**: Each instruction set would give a different picture, and the gain is
  least where paths diverge, which is most of a path tracer's shading.

### OSL's C++ back end, compiled ahead of time
- **For**: No JIT while rendering, and a group compiled with the fused path's own flags.
- **Against**: A scene's shaders are not known when moya is built, so the user's machine needs a
  C++ compiler, and the back end is new in OSL 1.16.
- **Rejected because**: moya would depend on a compiler on every machine that renders.

### OSL linked into libmoya
- **For**: No library to find and load, and one fewer table of functions.
- **Against**: Every program that links libmoya loads OSL's DLLs, with LLVM inside them, whether
  its scenes use OSL or not.
- **Rejected because**: A host with its own OpenImageIO, such as Blender, would hold two copies
  of it the moment moya loads.

### `trace()` refused
- **For**: Shading never starts a traversal, and every device gives the same answer.
- **Against**: Ambient occlusion and edge shaders written for Cycles and Arnold render wrongly,
  without an error a user can act on.
- **Rejected because**: The CPU can trace from shading, and a renderer that runs OSL is expected
  to.

## Consequences

- **Gains**:
  - An OSL material renders the same bytes on every instruction set, and the fused path keeps
    its shape.
  - A program that renders no OSL loads none of it, and a host with its own OSL renders moya's
    other materials.
  - Shaders that trace render as they do in Cycles.
- **Costs**:
  - Each point pays a call through a function pointer into OSL, and no point uses OSL's wide
    libraries.
  - The services are virtual, since OSL's free-function services do not run on Windows, so OSL
    cannot inline them.
  - A shader that traces makes shading recursive, which the GPU's queued stages cannot do as
    the CPU does.
  - A host that holds its own OpenImageIO cannot load `moya_osl`, so OSL materials do not render
    in Blender's build of the delegate.
- **Revisit when**: moya's CPU path gathers points by material for another reason, OSL's
  free-function services run on Windows, or OSL's C++ back end compiles without a compiler on
  the user's machine.
