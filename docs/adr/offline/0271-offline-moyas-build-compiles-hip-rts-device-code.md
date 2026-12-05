# ADR-0271: Offline: moya's build compiles HIP RT's device code

**Status**: accepted
**Date**: 2026-11-30
**Tags**: offline, build
**Amends**: ADR-0265
**Documented in**: [contributing/Dependencies.md](../../contributing/Dependencies.md#the-hip-rt-overlay-port)

## Context

HIP RT has a host library, device code that links into a tracing kernel as bitcode, and kernels
of its own that build its hierarchies. Its bitcode links only with code from the compiler that
made the tracing kernel. vcpkg passes a port no environment variable its triplet does not name.
Naming ROCm's path in the triplet changes the ABI of every package. A port can be given an
environment variable vcpkg does not track, but then a change of ROCm does not rebuild the port.

## Decision

HIP RT's overlay port builds its host library alone, which needs no ROCm, and installs the sources
of its device code. moya's HIP build compiles HIP RT's device code, its builders' kernels and
Orochi's sort with the ROCm that compiles moya's own kernels. It places them beside the library,
which loads them from there.

## Alternatives

### The port compiles everything, with ROCm's path passed through untracked
- **For**: The port is HIP RT's own build, scripts and all, and moya's build compiles only its own
  kernels.
- **Against**: vcpkg would not see a change of ROCm, so an updated ROCm links moya's kernels with
  HIP RT bitcode from the old one, which fails. The port runs HIP RT's Python scripts.
- **Rejected because**: One compiler for both sides is then a habit, not a property of the build.

### The port compiles everything, with ROCm's path named in the triplet
- **For**: vcpkg tracks ROCm, and rebuilds the port when it changes.
- **Against**: Every package of the tree gets a new ABI, and is built again, for one optional
  back end.
- **Rejected because**: It charges every build for the HIP back end.

## Consequences

- **Gains**:
  - HIP RT and moya's kernels share one ROCm by construction.
  - The port builds on any machine, with no ROCm and no Python.
- **Costs**:
  - moya's CMake repeats the compile commands of HIP RT's scripts, and follows them on each
    update of HIP RT.
  - A build with the back end on compiles HIP RT's builders and sort, which takes minutes.
  - The library's file names for those kernels carry a HIP version, which a port built without
    ROCm does not have.
- **Revisit when**: HIP RT ships its device code as a CMake build, or vcpkg tracks a toolchain
  outside it.
