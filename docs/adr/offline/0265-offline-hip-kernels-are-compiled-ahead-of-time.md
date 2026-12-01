# ADR-0265: Offline: HIP kernels are compiled ahead of time

**Status**: amended
**Date**: 2026-11-30
**Tags**: offline, build
**Amended by**: ADR-0271
**Documented in**: [offline/Devices.md](../../offline/Devices.md)

## Context

moya's host code is built by MSVC, as are the hosts that load a renderer as a plugin, and HIP's
device code is compiled only by ROCm's clang. CMake does not build one project whose C++ and HIP
compilers are MSVC and clang, and nvcc on Windows accepts only MSVC as its host compiler. moya's
kernel does not change with the scene, because a material is an interpreted program, so nothing
in a render needs a compiler at run time. HIP RT reaches a kernel as bitcode, which links only
with code from the same ROCm's compiler. moya.exe, the editor and a Hydra host must start and
render on the CPU on a machine with no AMD GPU and no HIP runtime.

## Decision

The HIP back end is a build option, off by default, whose kernels ROCm's clang compiles ahead of
time for a list of GPU targets. Each target's kernels are linked with HIP RT's bitcode, built from
source by an overlay port against the same ROCm, into one code object. The HIP device is a library
built by MSVC and loaded at run time, which loads the code object for the GPU present.

## Alternatives

### CMake's HIP language, with the whole tree built by ROCm's clang
- **For**: One compiler, host and device code in one source, and one target for the back end.
  llama.cpp builds its Windows release this way.
- **Against**: MSVC's standard library refuses a clang older than the one it expects, so an update
  of Visual Studio could stop every target until AMD ships a newer clang. Every build would need
  ROCm. The CUDA back end needs MSVC on Windows whatever HIP does, and Houdini, RenderMan and the
  VFX Reference Platform build their plugins with MSVC. MSVC's `/analyze` would be lost.
- **Rejected because**: It ties every target to an optional vendor's compiler for one back end's
  sake, and CUDA brings the split back.

### Compiled at run time by hiprtc, and cached
- **For**: Runs on whatever GPU is present, and the build needs no device compiler. Arnold and
  Karma XPU compile their GPU code on first use.
- **Against**: The first render waits minutes, which the editor's rendered view feels most. moya
  ships a compiler and its kernel source. A device-only error is found on a user's machine unless
  the build compiles the kernels as well.
- **Rejected because**: Those renderers compile at run time because their shaders change with the
  scene, and moya's kernel does not.

### Compiled ahead of time, with hiprtc for a GPU not listed
- **For**: Every GPU renders, and a listed one never waits.
- **Against**: Two routes to test and ship, and an unlisted GPU runs code built by a route the
  tests seldom take.
- **Rejected because**: A generic target covers each RDNA generation, so the second route would
  serve few GPUs.

### HIP RT as the HIP SDK ships it
- **For**: Nothing to build, and it comes with the SDK.
- **Against**: The SDK's HIP RT trails the release, and its bitcode links only with the SDK's own
  clang, which cannot compile against the current MSVC headers.
- **Rejected because**: HIP RT and the kernel compiler must come from the same ROCm, and the SDK's
  compiler does not build here.

## Consequences

- **Gains**:
  - A build without the option, and a machine without HIP, lose nothing.
  - No render waits for a compiler, and every run of a build uses the same device code.
  - The build compiles every kernel for the device, so an unmarked function fails the build.
  - A CUDA back end can take the same shape, with nvcc for the kernels and MSVC for the host.
- **Costs**:
  - A GPU outside the target list does not render on HIP, and renders on the CPU.
  - A build with the option needs ROCm installed outside vcpkg, and the overlay port for HIP RT
    has to follow ROCm's releases.
  - moya links HIP RT's bitcode itself, so it builds the table of custom functions that
    `hiprtBuildTraceKernelsFromBitcode` would otherwise build.
  - Each target in the list adds a full device compile of the kernel to the build.
- **Revisit when**: moya compiles code for each scene, such as shaders compiled from a network, or
  CMake builds a project whose C++ and HIP compilers differ.
