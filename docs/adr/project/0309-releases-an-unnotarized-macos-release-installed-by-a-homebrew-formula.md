# ADR-0309: Releases: an unnotarized macOS release, installed by a Homebrew formula

**Status**: accepted
**Date**: 2026-12-17
**Tags**: releases
**Documented in**: [Releasing.md](../../contributing/Releasing.md#what-a-release-is)

## Context

macOS opens an app downloaded from the web without asking only if the app is signed with a
Developer ID and notarized by Apple, and both need a paid yearly membership. Without them, the
user has to allow each app once in System Settings. Homebrew quarantines what a cask downloads
but not what a formula downloads, and an app signed ad hoc runs on Apple Silicon when it is not
quarantined. Homebrew's own repositories take only notable projects, which this one is not yet,
and require a cask to pass Gatekeeper and a formula to build from source. A tap kept by the
maintainer has none of those rules, and one already exists whose formulae install a project's
release archives and are pushed by the project's release workflow.

## Decision

The macOS release is signed ad hoc and not notarized. A formula in the maintainer's tap installs
it from the release's archive, checked by its checksum, and links each app's command into
Homebrew's path. The release workflow pushes the formula to the tap with each release.

## Alternatives

### A notarized cask
- **For**: the apps open without a prompt whether they come from Homebrew or a direct download,
  and they install into /Applications. It is how Blender, Krita, Inkscape and Godot ship, and
  it could later move into Homebrew's own cask repository.
- **Against**: it needs Apple's developer membership every year, and macOS has no free signing
  service like the one the Windows release uses.
- **Rejected because**: the project is not paying for the membership.

### A cask that removes the quarantine after installing
- **For**: the apps install into /Applications and open without a prompt.
- **Against**: it defeats a check that Homebrew stopped offering a way around, on purpose. It
  runs in a cask hook that Homebrew has deprecated.
- **Rejected because**: it works against both macOS and Homebrew, and any Homebrew release could
  stop it working.

### A cask the user allows in System Settings
- **For**: free, honest about what the release is, and the apps go into /Applications.
- **Against**: the user allows each app by hand, and again after every upgrade, because the new
  download is quarantined too.
- **Rejected because**: every install and upgrade starts with a refusal, while a formula avoids
  it without bypassing anything.

### A formula built from source against Homebrew's packages
- **For**: the form Homebrew prefers, and the one its own formula repository accepts.
- **Against**: it builds the tree against Homebrew's OpenUSD, OSL and LLVM, not the versions
  the release pins and tests. Homebrew's own repository refuses a formula whose output is an
  app bundle, and the tap's CI would build bottles of the whole tree.
- **Rejected because**: it ships files that no release job built or tested.

## Consequences

- **Gains**: `brew install` gives apps that open without a prompt, from the same files the
  release workflow built and tested, at no cost. The formula follows the tap's existing pattern.
- **Costs**: the apps live under Homebrew's prefix, not in /Applications, and start from a
  terminal. An archive downloaded directly still meets Gatekeeper, and the user allows each app
  once. The install depends on Homebrew not quarantining what a formula downloads. A user has
  to trust the tap, and does so by installing the formula by its full name.
- **Revisit when**: the project has a Developer ID, Homebrew quarantines formula downloads or
  stops installing prebuilt formulae from a tap, or the project meets the notability bar of
  Homebrew's cask repository.
