# ADR-0346: Offline: Metal kernels are compiled ahead of time

**Status**: accepted
**Date**: 2027-01-01
**Tags**: offline, build, releases
**Amends**: [ADR-0304](../project/0304-releases-macos-on-apple-silicon-from-the-oldest-patched-version.md)
**Documented in**: [offline/Devices.md](../../offline/Devices.md#the-metal-back-end)

## Context

Kernel code is Metal 4.1 source, which loads only from macOS 27. Only the Metal compiler of Xcode 27
and macOS 27 itself compile it, and the release is built on macOS 26 and runs there. A kernel does
not change with the scene, because a material is an interpreted program. Metal's compiler gives a
library that names no GPU, and macOS compiles that for the GPU present. Every Mac that runs macOS 27
has a GPU of the M1's family, Apple7, or newer.

## Decision

The Metal back end is a build option, off by default, whose kernels Xcode's Metal compiler compiles
ahead of time into one Metal library for every GPU from the M1. The Metal device is a library loaded
at run time, written in Objective-C++ with automatic reference counting, which holds the compiled
kernels inside itself. It opens on macOS 27 or later, and a release for macOS carries it.

## Alternatives

### Kernel source, compiled on the user's machine
- **For**: The build needs no Xcode, and a release is built whole on macOS 26. Cycles does this, and
  llama.cpp can.
- **Against**: Metal compiles one text with no includes, so the build flattens the kernel first. The
  compile adds to the first render's wait. A new macOS brings a new compiler, which can refuse the
  source or round differently on a user's machine.
- **Rejected because**: Cycles compiles there because it specialises its kernels to the scene, and
  moya does not.

### Machine code for each GPU, beside the library
- **For**: The first render need not wait for macOS to compile the kernels.
- **Against**: Each GPU is named, and a newer one still waits. macOS may discard the code at an
  upgrade. Cycles reports that archives do not take functions linked as binaries.
- **Rejected because**: It is a second form of every kernel to build and test, and the library is
  needed beside it in any case.

### The compiled kernels, committed to the repository
- **For**: No build needs Xcode's Metal compiler. Dr.Jit does this for its helper kernels.
- **Against**: A binary in the repository can fall behind its source, and a review cannot read it.
- **Rejected because**: Every change to kernel code would need a Mac before it could be committed.

### The device in C++, through Apple's metal-cpp headers
- **For**: The tree keeps one language, and its gates and cpplint read the file as they do today.
  MLX does this.
- **Against**: Each object is retained and released by hand or through a pointer class. The headers
  carry no macOS version, so the compiler does not report a call that an older macOS lacks. They are
  one more package to hold to the SDK.
- **Rejected because**: Objective-C++ has the compiler check both. Cycles, Open Image Denoise,
  Dr.Jit, Mitsuba 3 and OpenUSD's Metal renderer are written in it.

### M3 and newer alone
- **For**: Apple lists 64-bit atomics and several features of ray tracing only from the M3's family.
- **Against**: The M1 and the M2 run macOS 27 and have every feature the kernel is known to need.
- **Rejected because**: It leaves out working Macs, and the only Apple GPU the project can test.

## Consequences

- **Gains**:
  - Every user runs kernels that one compiler made, and an error in one fails the build.
  - The kernels cannot be missing or of another version than the device, and the bundle's signature
    covers them.
  - A Mac on macOS 26 loads everything it did, and the log says why the GPU did not open.
- **Costs**:
  - Compiling the kernels needs all of Xcode 27 and its Metal toolchain, not the command line tools.
  - A release compiles its kernels on a runner with Xcode 27 and its apps on macOS 26, so one job
    hands the kernels to the other.
  - The first render on a machine waits while macOS compiles the kernels for its GPU. How long is
    not measured.
  - macOS still finishes the compile for the GPU, so an upgrade of macOS can change a picture's last
    bits.
  - The tree gains a second language, which its gates have to be taught to read.
  - A GPU newer than the M1 runs code written for the M1's features.
- **Revisit when**: moya compiles kernels for each scene, or the first render's wait is long enough
  to need machine code in the release.
