# ADR-0293: Offline: OSL is built with its operations as bitcode

**Status**: accepted
**Date**: 2026-12-10
**Tags**: offline, build
**Amends**: ADR-0284
**Documented in**: [contributing/Dependencies.md](../../contributing/Dependencies.md)

## Context

OSL's OptiX support needs OSL's own operations compiled to LLVM bitcode, so that each group's PTX
holds them. A build with bitcode inlines the same operations into every group it compiles for the
CPU too, where a build without bitcode calls them in OSL's DLL. OSL builds bitcode by default on
Linux and not on Windows. With OSL 1.16 and LLVM 23 the JIT runs with bitcode on Windows, once
OSL parses its bitcode whole. Only a tree with CUDA needs the
OptiX support, and every tree with OSL renders on the CPU.

## Decision

The OSL port compiles OSL's operations to bitcode in every build, on every platform, whether or
not it builds OptiX. OptiX remains a feature of the port, which a build with both OSL and CUDA on
asks for.

## Alternatives

### Bitcode only in builds with CUDA
- **For**: A tree without CUDA keeps the OSL it has, whose groups compile faster.
- **Against**: Two OSL builds exist, whose CPU groups run operations compiled by different
  compilers and may differ in their last bits. CI caches both.
- **Rejected because**: A scene would render different bytes on the CPU depending on whether the
  build has CUDA.

### Bitcode off, and OptiX left out
- **For**: OSL builds as it does, and its CPU groups compile fastest.
- **Against**: The CUDA device cannot run OSL, which leaves every NVIDIA GPU as a device without
  OSL.
- **Rejected because**: OSL's only GPU back end is OptiX, and running it is part of moya's OSL
  support.

## Consequences

- **Gains**:
  - The CPU's OSL is one build in every tree, so a scene renders the same bytes on the CPU with
    CUDA or without it.
  - Windows builds OSL as Linux does by default.
  - The CPU's groups inline OSL's operations, which LLVM can then optimise with the group.
- **Costs**:
  - Every group takes longer to compile, since it links and optimises OSL's operations.
  - The port runs LLVM's own Clang and tools while it builds, and Python, which vcpkg fetches,
    for OSL's scripts that embed the bitcode.
  - OSL parses its bitcode whole for each group rather than lazily, to keep clear of a fault in
    LLVM 23's reader.
- **Revisit when**: LLVM's reader can be read again after an erase, or OSL builds its OptiX
  support without bitcode.
