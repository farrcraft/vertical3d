# ADR-0310: CI: macOS builds on the standard runner, renders on lavapipe

**Status**: accepted
**Date**: 2026-12-17
**Tags**: ci, build, testing
**Amends**: [ADR-0107](0107-build-the-api-libraries-build-with-clang-off-windows.md)
**Documented in**: [CI.md](../../contributing/CI.md#macos)

## Context

macOS is a release platform, so every app and suite has to build and pass there, with Apple's
Clang and its C++ library, which the Linux Clang job does not use. GitHub's standard macOS
runner is free to a public repository but small, with 3 cores, and the Free plan runs at most
five macOS jobs at once. Its GPU is a virtual device without Metal 4, on which the Vulkan driver
the release ships finds no device. A larger runner with a real GPU is billed by the minute, and
the project keeps CI within the Free plan. Mesa's software Vulkan driver, lavapipe, runs on
macOS, as it already does in the Windows and Linux jobs.

## Decision

CI runs macOS on GitHub's standard runner alone, and renders there on lavapipe. On every push of
a pull request, it builds and tests the api libraries that need neither a window nor a device
with Apple's Clang. The long checks build the whole tree and run every suite and device test,
install the app bundles and run each app from them, and check that the loader finds the bundled
driver.

## Alternatives

### Device tests on MoltenVK
- **For**: it finds the runner's virtual GPU, so the tests run through Metal.
- **Against**: it is not the driver the release ships, and it was rejected as one. Its
  portability subset differs from both the shipped driver and the other platforms' drivers.
- **Rejected because**: it tests a second driver no user runs, where lavapipe tests the same
  driver as the other platforms against the same references.

### The shipped driver on the larger runner
- **For**: the release's own driver on real Apple hardware, and a runner with more cores.
- **Against**: it is billed per minute even for a public repository, and whether the driver
  accepts that runner's GPU is not confirmed.
- **Rejected because**: CI stays within the Free plan.

### A self-hosted Mac
- **For**: the shipped driver on real hardware, with no minute billing.
- **Against**: the project has no Mac to give it. A self-hosted runner on a public repository
  runs code from other people's pull requests unless every job on it is limited to trusted
  events.
- **Rejected because**: there is no machine for it.

### No device tests on macOS
- **For**: no extra driver to install, and a shorter job.
- **Against**: nothing would check the window, the surface or the renderer's macOS code until a
  person runs it.
- **Rejected because**: lavapipe gives that check at no cost.

### Every macOS check on every push
- **For**: a macOS fault is found before the merge, not on main.
- **Against**: a whole-tree build on 3 cores outlasts the Windows Debug job, which sets each
  push's wait, and most changes touch no macOS code.
- **Rejected because**: the libraries with Apple's Clang catch most of what a change can break
  on macOS, in a few minutes.

## Consequences

- **Gains**: every pull request is checked against Apple's Clang and libc++, and the long checks
  build, test and run the whole tree on macOS at no cost. The macOS device tests compare against
  the same reference images as the other platforms.
- **Costs**: CI never renders through the driver the release ships, so a fault in it, or in what
  the renderer asks of it, is found only by a person on a Mac. lavapipe on macOS is newer than on
  Linux and has open bugs of its own. A macOS fault in code only the whole tree builds is found
  after the merge, on main. The macOS jobs take some of the five that run at once.
- **Revisit when**: a free runner offers a GPU the shipped driver accepts, or the project has a
  Mac to run jobs on trusted events. Also when the long checks' macOS jobs often break on main.
