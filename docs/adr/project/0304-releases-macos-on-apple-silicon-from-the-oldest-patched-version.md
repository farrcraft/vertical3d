# ADR-0304: Releases: macOS on Apple Silicon, from the oldest patched version

**Status**: amended
**Date**: 2026-12-15
**Tags**: releases, build
**Amends**: [ADR-0166](0166-releases-a-windows-installer-and-a-flatpak-on-linux.md)
**Amended by**: [ADR-0305](../rendering/0305-vulkan-kosmickrisp-is-the-driver-on-macos.md), [ADR-0346](../offline/0346-offline-metal-kernels-are-compiled-ahead-of-time.md)
**Documented in**: [Releasing.md](../../contributing/Releasing.md#what-a-release-is)

## Context

Users ask for a release on macOS, which ADR-0166 left out. Macs are built on two processors.
Apple's last release of macOS for Intel Macs is macOS 26, and Homebrew is dropping them. Apple
patches only its last few versions of macOS, and Homebrew's tiers and GitHub's runners follow
the same versions. The tree's own code needs at least macOS 13.4, where
Apple's C++ library first prints floating-point numbers with `std::to_chars`.

## Decision

macOS is a release platform, for Apple Silicon alone. A release runs on the oldest version of
macOS that Apple still patches, and the floor rises when Apple stops patching that version. moya
renders on the CPU there.

## Alternatives

### A universal binary for Apple Silicon and Intel
- **For**: one download reaches Intel Macs too, up to macOS 26.
- **Against**: CI runs only the half for the runner's processor, so the Intel half ships untested.
  The renderer would meet Intel and AMD GPUs through a portability driver, and moya's CPU device
  would carry its x86 kernels in every copy.
- **Rejected because**: Apple and Homebrew are both ending Intel, so the audience it adds
  shrinks while what it ships untested stays.

### A separate release for Intel Macs
- **For**: each file holds one processor's code, and each can be tested on a runner of its own.
- **Against**: it is a second platform to build, test and keep working, for machines that get no
  macOS after 26.
- **Rejected because**: the same as the universal binary. Testing it does not change who it
  reaches.

### A fixed floor at macOS 13.4
- **For**: the lowest version the code allows, so the most Macs.
- **Against**: Apple no longer patches it, no runner tests it, and Homebrew does not support it.
  Each dependency and the portability driver have to hold to it too.
- **Rejected because**: a floor no runner can test is a floor nobody knows the release meets.

### The newest macOS only
- **For**: the newest SDK features, and one version to test.
- **Against**: excludes everyone who has not updated, on Macs that are still patched.
- **Rejected because**: the oldest patched version is just as testable, and reaches more.

## Consequences

- **Gains**: every Mac on a supported macOS can run a release, and every file that ships runs on a
  runner like the one it ships for. The floor follows Apple's own support, so it is never one
  nobody patches.
- **Costs**: Intel Macs get no release. The floor moves each year, so a user on the oldest version
  loses new releases when Apple stops patching it, and the deployment target changes with it.
  moya has no GPU device on a Mac until one is written for Metal.
- **Revisit when**: Apple patches a version no runner offers, or a portability driver or a
  dependency needs a newer macOS than the oldest patched one.
