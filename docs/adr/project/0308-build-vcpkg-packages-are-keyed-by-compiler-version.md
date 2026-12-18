# ADR-0308: Build: vcpkg packages are keyed by compiler version

**Status**: accepted
**Date**: 2026-12-16
**Tags**: build, ci
**Documented in**: [Dependencies.md](../../contributing/Dependencies.md#the-triplets)

## Context

vcpkg hashes the compiler's binary into every package's ABI by default, so a package is found
only by a build whose compiler file is byte for byte the same. GitHub's runner images can replace
cl.exe while its tools version stays the same, and while an image rolls out, a job lands on either
image and cannot choose. A developer's machine almost never carries the cl.exe of a runner image.
MSVC keeps binary compatibility across every v14x toolset, except for objects built with `/GL`,
which have to match the linker's version exactly. The packages are kept in one feed that every job
and every developer reads.

## Decision

The repository's own triplets turn off vcpkg's compiler tracking and name the compiler's full
version instead, so a package's ABI changes when the version changes and not when the binary
does. On Windows that is the MSVC tools version, and on Linux the version each compiler reports.
No package in the feed is built with `/GL` or with link-time optimisation.

## Alternatives

### The hash of the compiler's binary, vcpkg's default
- **For**: nothing is assumed about compatibility, and vcpkg's documentation recommends it.
- **Against**: every rebuilt cl.exe needs every package built again. During a rollout, a job on the
  image the package workflow did not land on finds nothing. A developer's install never matches.
- **Rejected because**: it treats a guarantee MSVC documents as unknown, at the cost of the feed
  serving anyone but the runner that filled it.

### The tools version and the runner image's release
- **For**: the hash names what changed, so a package records the image it was built on.
- **Against**: the images are released about weekly, so every package is built again each week,
  the feed splits on every rollout, and a developer's install never matches.
- **Rejected because**: it rebuilds most often of the three options and adds no compatibility the
  tools version lacks.

## Consequences

- **Gains**: the feed splits only when a tools version changes, which is rarer than an image. A
  developer on the same tools version restores what CI built, so a cold install on a new machine
  takes minutes. Conan keys its packages the same way, on the compiler's version.
- **Costs**: a cl.exe that changes its code generation under one tools version is trusted rather
  than detected. A port that turns on `/GL` or link-time optimisation would break the guarantee
  silently, so the rule is held by review rather than by vcpkg. vcpkg's documentation advises
  against turning tracking off, so the repository departs from its supported default. A developer
  on a different tools version still builds everything.
- **Revisit when**: a package restored from the feed fails to link or misbehaves under a cl.exe of
  the same tools version, or vcpkg gains a way to hash the compiler's version while tracking is on.
