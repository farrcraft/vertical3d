# ADR-0284: Offline: OSL comes from an overlay port, off by default

**Status**: amended
**Date**: 2026-12-07
**Tags**: offline, build
**Amended by**: ADR-0293
**Documented in**: [contributing/Dependencies.md](../../contributing/Dependencies.md)

## Context

moya runs shaders written in Open Shading Language, and vcpkg has no port of OSL. OSL needs LLVM
with Clang's libraries and OpenImageIO, which vcpkg builds, and LLVM is static there, so OSL's own
DLLs hold all of it. A cold build of LLVM takes two hours on Windows, needs a 141 GB build tree,
and makes a 3.9 GB archive in a binary cache that is near its limit. OpenImageIO must be in a
program once, since a second copy keeps its own table of strings and OSL then finds none of a
group's outputs. Renderers that take OSL source compile it themselves, as Arnold and Cycles do,
and ship `oslc` for anyone who wants compiled shaders, as Arnold and RenderMan do.

## Decision

OSL 1.16 is built by an overlay port over vcpkg's LLVM and OpenImageIO, and is in a build only
when `V3D_MOYA_OSL` is on, which it is not by default. moya compiles a `.osl` it finds on the
shader search path in memory when no newer `.oso` is there, and ships `oslc`, `oslinfo` and
OSL's standard headers beside moya.exe. OpenImageIO is OSL's dependency alone, and moya's own
image readers stay.

## Alternatives

### OSL and LLVM built by moya's CMake
- **For**: No port to keep, and OSL's build options sit beside moya's.
- **Against**: Each build directory builds LLVM from nothing, and the binary cache cannot hold
  what a build directory makes.
- **Rejected because**: Every tree, and every CI job, would pay LLVM's two hours.

### A prebuilt OSL found at a path
- **For**: A machine that has OSL builds moya at once, as one with the CUDA toolkit does.
- **Against**: Each machine's OSL is built its own way, and one built elsewhere brings its own
  OpenImageIO, which a program that has vcpkg's cannot hold.
- **Rejected because**: The build would differ from machine to machine, and OpenImageIO would be
  in the program twice.

### OSL 1.15
- **For**: It is released, and the probe measured it in full.
- **Against**: It has no C++ back end, and 1.16 builds the same way with the same patch.
- **Rejected because**: 1.16 is due before the port lands, and the port would move to it soon
  after.

### OSL in every build of moya
- **For**: Every build and every suite run covers OSL.
- **Against**: Every build of moya, the HIP and CUDA jobs included, would build or restore LLVM.
- **Rejected because**: Most work on moya does not touch OSL, and LLVM's cost is the largest of
  any package in the tree.

### `.oso` files alone
- **For**: moya never compiles, as RenderMan never does, and a shader is checked once by `oslc`.
- **Against**: Every change to a shader needs a compile by hand before a render sees it, and a
  live edit of a shader's source cannot reach a running session.
- **Rejected because**: OSL's DLLs hold its compiler already, so compiling costs moya nothing to
  ship.

### OpenImageIO for every image moya reads
- **For**: moya would read TIFF, HDR, `.tx` and the other formats production uses.
- **Against**: OpenImageIO, and the packages its readers need, would be in every build of moya,
  with OSL or without it.
- **Rejected because**: Which formats moya reads is a question of its own, and OSL does not
  answer it.

## Consequences

- **Gains**:
  - A build without OSL is unchanged, and installs no LLVM.
  - OSL is pinned and built the same way here, in CI and in the portable image, and held in the
    binary cache.
  - A user writes `.osl` and renders it, and an edit of the source can reach a session.
  - One LLVM serves the CPU's JIT and OptiX's PTX.
- **Costs**:
  - A tree with OSL builds LLVM for two hours cold, and its install is 23 GB.
  - The port carries patches: each configuration's `llvm-config`, the standard shaders built in
    Release, the prefix in `OSLConfig.cmake`, the Debug texture system, and OptiX's libraries on
    Windows. Each update of OSL has to check them again.
  - The shipped program is larger by OSL's DLLs, about 70 MB, since LLVM is inside them.
  - Most builds do not build OSL, so a change to the material compiler can break the OSL path
    unseen until a tree or a job with OSL builds it.
- **Revisit when**: vcpkg gains a port of OSL, LLVM becomes a dependency of every build of moya
  for another reason, or moya needs image formats OpenImageIO reads.
