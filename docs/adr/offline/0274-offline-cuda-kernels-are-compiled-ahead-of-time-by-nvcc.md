# ADR-0274: Offline: CUDA kernels are compiled ahead of time by nvcc

**Status**: amended
**Date**: 2026-12-03
**Tags**: offline, build, releases
**Amended by**: ADR-0279
**Documented in**: [offline/Devices.md](../../offline/Devices.md#the-cuda-back-end)

## Context

moya's host code and the hosts that load a renderer as a plugin are built by MSVC, and nvcc on
Windows accepts only MSVC as its host compiler. Clang's CUDA cannot build a kernel that reaches
moya's functions, and makes no OptiX-IR, the form NVIDIA recommends for OptiX's programs. The
driver compiles every OptiX module on the user's machine, and OptiX's headers may be distributed
in binary form only, never under an open-source licence such as this repository's. moya's kernel
does not change with the scene. moya.exe, the editor and a Hydra host must start and render on
the CPU on a machine with no NVIDIA driver.

## Decision

The CUDA back end is a build option, off by default, whose kernels nvcc compiles ahead of time by
a custom command. OptiX's programs are compiled to OptiX-IR, and kernels that do not trace to a
cubin for each architecture in a list, with PTX for the newest. The CUDA device is a library built
by MSVC and loaded at run time, which reaches CUDA through the driver API and alone holds OptiX's
code, compiled against headers an overlay port fetches.

## Alternatives

### CMake's CUDA language, with nvcc and MSVC as its host
- **For**: CMake finds and identifies nvcc, tracks its dependencies, and compiles to OptiX-IR, PTX
  or a cubin by target property. NVIDIA's samples build this way.
- **Against**: CUDA becomes a language of the whole project, so every compile option the tree
  sets must be limited to C++ by hand. The HIP back end compiles by a custom command, so the two
  GPU back ends would build in different ways.
- **Rejected because**: It reaches every target of the tree to build one library, and a custom
  command gives the same compile with the same control.

### Clang as the CUDA compiler
- **For**: One compiler family could build both GPU back ends, and Clang runs on Windows with no
  host compiler of its own.
- **Against**: It cannot build moya's kernel against CUDA 13: its PTX calls functions it never
  defines. It makes PTX alone, and supports CUDA only up to a version behind the toolkit.
- **Rejected because**: It does not compile moya's kernel, and gives up OptiX-IR.

### Compiled at run time by NVRTC
- **For**: Runs on whatever GPU is present, and the build needs no device compiler. Arnold and
  Karma XPU compile their GPU code on first use.
- **Against**: moya ships a compiler and its kernel source, and NVRTC makes PTX alone. A function
  not marked for the device fails on a user's machine rather than in the build.
- **Rejected because**: Those renderers compile at run time because their shaders change with the
  scene, and moya's kernel does not.

### HIP RT on NVIDIA GPUs, through Orochi
- **For**: One traversal and one schedule of builds for both GPU back ends, with no OptiX.
- **Against**: HIP RT traverses in software on NVIDIA GPUs, so the RT cores go unused, and
  NVIDIA's driver updates to traversal are not gained.
- **Rejected because**: The hardware's traversal is the reason to render on an NVIDIA GPU.

### OptiX's headers committed to the tree
- **For**: Nothing to fetch, and every checkout builds the back end alike.
- **Against**: Committing them distributes NVIDIA's source under an MIT-licensed repository,
  which their licence does not allow.
- **Rejected because**: The licence allows distribution in binary form only.

## Consequences

- **Gains**:
  - A build without the option, and a machine without an NVIDIA driver, lose nothing.
  - The build compiles every kernel for the device, so a function a kernel reaches that is not
    marked for it fails the build.
  - The CUDA and HIP back ends are built the same way, with MSVC for the host and the vendor's
    compiler for the kernels.
  - No CUDA runtime ships with moya, since the driver API comes with the driver.
  - NVIDIA's code stays in one library that the MIT-licensed code never links.
- **Costs**:
  - The first render on a machine waits while the driver compiles the OptiX modules, and later
    renders wait only when OptiX's disk cache misses.
  - A build with the option needs the CUDA toolkit installed outside vcpkg, and a Visual Studio
    update can bring an MSVC that nvcc does not yet accept.
  - Whoever distributes a built CUDA library must bind its recipients to terms consistent with
    NVIDIA's licence.
  - Each architecture in the list adds a full device compile of the stages that do not trace.
- **Revisit when**: moya compiles code for each scene, Clang's CUDA builds moya's kernel and makes
  OptiX-IR, or OptiX's headers are released under an open-source licence.
