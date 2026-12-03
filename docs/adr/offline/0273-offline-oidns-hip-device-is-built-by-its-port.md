# ADR-0273: Offline: OIDN's HIP device is built by its port

**Status**: accepted
**Date**: 2026-12-02
**Tags**: offline, build
**Documented in**: [contributing/Dependencies.md](../../contributing/Dependencies.md#the-oidn-and-ispc-overlay-ports)

## Context

OIDN denoises on an AMD GPU through its HIP device, a module that ROCm's clang compiles and that
OIDN's core loads from beside itself. To denoise pictures in moya's device memory without copying
them, the module must reach the HIP runtime that moya's HIP library loaded. It finds that runtime
by its file name, which holds HIP's major version, so the two must be built against the same major
version of HIP. Unlike HIP RT, the module links no bitcode with moya's kernels, so nothing ties it
to the exact compiler that builds them. vcpkg gives a port no ROCm, and a triplet that names one
gives every package a new ABI.

## Decision

The OIDN overlay port gains a `hip` feature, which `V3D_MOYA_HIP` asks for. The feature compiles
the HIP device with the ROCm the build names, passed to the port untracked. The port records the
major version of HIP it was built against, and moya's configure stops when its own ROCm's differs.

## Alternatives

### moya's build compiles OIDN's HIP device
- **For**: The device and moya's kernels share one ROCm by construction, as HIP RT's device code
  does.
- **Against**: moya's CMake would run OIDN's device project, with its copy of Composable Kernel,
  and follow it on each update of OIDN. The port would install OIDN's sources as well as its
  libraries.
- **Rejected because**: The device needs only the same runtime as moya, which a version check
  gives, not the same compiler.

### ROCm named in a triplet of the HIP build
- **For**: vcpkg tracks ROCm, and rebuilds OIDN when it changes.
- **Against**: Every package the HIP build installs gets a new ABI and is built again, for one
  optional back end.
- **Rejected because**: It charges the whole install for one port's input.

### OIDN's own release binaries
- **For**: Nothing to compile, and Intel builds the HIP device for every GPU it supports.
- **Against**: The binaries carry OIDN's core as well, built apart from the tree's TBB, and their
  HIP runtime follows Intel's choice of HIP SDK rather than the build's.
- **Rejected because**: The tree builds its dependencies from source through vcpkg, and the
  runtime would no longer follow moya's.

## Consequences

- **Gains**:
  - A GPU render denoises in the GPU's memory, with no copy of its pictures through the host.
  - A build without the back end keeps OIDN static, with its CPU device alone.
  - A mismatch of HIP's major version stops the configure, rather than loading two runtimes.
- **Costs**:
  - With the feature on, OIDN's core is a shared library, and the HIP device a module that each
    executable carries beside it.
  - vcpkg does not rebuild the port when ROCm changes within a major version, and the check does
    not see such a change.
  - The port compiles the device for every GPU target OIDN lists, in both configurations, which
    takes minutes.
- **Revisit when**: vcpkg tracks a toolchain outside it, or the HIP runtime stops naming its
  library by major version.
