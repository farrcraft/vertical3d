# ADR-0305: Vulkan: KosmicKrisp is the driver on macOS

**Status**: accepted
**Date**: 2026-12-15
**Tags**: vulkan, releases
**Amends**: [ADR-0304](../project/0304-releases-macos-on-apple-silicon-from-the-oldest-patched-version.md)
**Documented in**: [internals/realtime/Device.md](../../internals/realtime/Device.md#macos)

## Context

macOS has no Vulkan driver of its own, so a release on macOS has to ship one layered over
Metal. Two exist. MoltenVK runs on every macOS a Mac can run, but does not conform to the
specification and is deprecated by Khronos. KosmicKrisp, in Mesa, conforms to Vulkan 1.4 and is
the driver Khronos recommends, but it is built on Metal 4 and runs only on Apple Silicon under
macOS 26 or later. The renderer checks its pictures against reference images and its use of the
API with the validation layers, and both assume a driver that follows the specification.

## Decision

The macOS release runs on KosmicKrisp alone, so it needs macOS 26 or later: the floor is the
later of the oldest version Apple still patches and macOS 26. Each app bundle carries the Khronos
Vulkan loader and KosmicKrisp, with the driver's manifest pointing into the bundle, and the app
loads Vulkan through the loader as it does on Windows and Linux.

## Alternatives

### MoltenVK
- **For**: runs on every macOS the oldest-patched rule allows, macOS 15 included.
- **Against**: it may leave out parts of the specification, so a test that passes on a
  conformant driver may not mean the same on it. GPU-assisted validation and debug printf do
  not work on it. Khronos has deprecated it, and the Vulkan SDK ships it only as an option.
- **Rejected because**: the renderer would be checked against a driver that is allowed to
  differ from the one every other platform runs, and that driver is being retired.

### KosmicKrisp, with MoltenVK under macOS 15
- **For**: reaches every macOS the oldest-patched rule allows, with the conformant driver
  wherever it runs.
- **Against**: two drivers to test, each on its own runner, and a device chooser that has to
  prefer one of two drivers reporting the same GPU. The second driver serves one version of
  macOS, which Apple stops patching within about a year.
- **Rejected because**: it keeps the costs of MoltenVK for an audience that is already shrinking
  to none.

### Linking the driver directly, without the loader
- **For**: one library fewer in each bundle, and no manifest to point at it.
- **Against**: the app loads Vulkan differently on macOS than elsewhere, and the validation
  layers, which the loader inserts, cannot be used.
- **Rejected because**: the loader costs one library and keeps every platform on one path.

## Consequences

- **Gains**: the renderer runs on a conformant driver on every platform, so the device suite, the
  reference images and the validation layers mean the same on a Mac.
- **Costs**: Macs under macOS 15 get no release until Apple stops patching 15, and Intel Macs
  never could. KosmicKrisp is younger than MoltenVK, and its bugs are found by fewer
  applications.
- **Revisit when**: KosmicKrisp needs a macOS newer than the oldest patched version again, or
  Khronos or LunarG stops maintaining it.
