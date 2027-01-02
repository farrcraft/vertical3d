# ADR-0345: Offline: kernel code compiles as Metal 4.1 source

**Status**: accepted
**Date**: 2027-01-01
**Tags**: offline, build, code, volumes
**Amends**: ADR-0191, ADR-0245
**Documented in**: [offline/Kernel.md](../../offline/Kernel.md#the-rules-for-metal)

## Context

An Apple GPU is reached only through Metal, whose language is a dialect of C++17 with no standard
library. Up to Metal 4.0, each pointer and reference must name the memory it points to, and kernel
code passes nearly everything by a plain reference. Metal 4.1 accepts plain ones, and runs only from
macOS 27, which every Mac with Apple Silicon can install. Metal refuses derived classes in every
version, and NanoVDB's tree is made of them. Metal's own ray tracing, moving instances included, is
called from Metal's language.

## Decision

The one kernel source compiles for Metal as it is, as Metal 4.1, and moya renders on an Apple GPU
only from macOS 27. The source keeps to what Metal's language accepts, with glm patched and a kernel
header for the maths functions that Metal lacks. Kernel code on every device reads NanoVDB's bytes
through a short reader of moya's own in place of NanoVDB's header.

## Alternatives

### Macros that name each address space
- **For**: It runs on macOS 26, and no pointer needs a branch to find its memory. Cycles and Open
  Image Denoise do this.
- **Against**: Every pointer and reference carries a word that means nothing on other devices, and a
  forgotten one fails only in a Metal build. A function that serves two kinds of memory is written
  twice or as a template. glm cannot carry the macros, so moya would need vector types of its own.
- **Rejected because**: It is no faster than Metal 4.1 where both were measured, and every later
  feature would be written under it.

### A translation through Clang, SPIR-V and SPIRV-Cross
- **For**: The C++ is not changed, and it runs on macOS 26 with the same values.
- **Against**: The SPIR-V that SPIRV-Cross accepts holds no pointer in memory, and kernel structures
  are made of them. It reaches only Metal's ray query, which takes no moving instances. No renderer
  was found that uses this route.
- **Rejected because**: The stages that trace would be split or patched by hand.

### A Metal kernel of its own
- **For**: Each line suits Metal, and the shared source gains no rule.
- **Against**: The integrator, materials, lights and volumes are written twice.
- **Rejected because**: The two would drift apart, and the shared source compiles.

### NanoVDB's header, patched for Metal
- **For**: NanoVDB's project maintains the lookup, and the other devices keep the code they have.
- **Against**: Each level of the tree derives from the structure that holds its data, so the patch
  rewrites every node and must be made again for each release.
- **Rejected because**: The patch would be larger than the reader it avoids. Cycles reads the same
  bytes through an extract of its own on every device.

## Consequences

- **Gains**:
  - One source serves every device, and reads as it does without Metal.
  - Metal's ray tracing is called directly.
  - One grid lookup serves every device, and the CPU can check it against NanoVDB's.
- **Costs**:
  - A Mac on macOS 26 renders on the CPU alone.
  - Kernel code gives up concepts and derived structures on every device.
  - A plain pointer that a buffer holds can cost a branch, so the one in `kernel::Array` is marked.
    What the rest cost in a whole stage is not measured.
  - moya maintains a patch to glm and a reader that follows NanoVDB's layout.
  - A CI runner without Xcode 27 cannot compile the kernel for Metal.
- **Revisit when**: a whole stage is much slower for its plain pointers, or Metal accepts derived
  classes.
