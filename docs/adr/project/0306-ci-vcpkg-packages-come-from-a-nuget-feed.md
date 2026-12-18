# ADR-0306: CI: vcpkg packages come from a NuGet feed

**Status**: accepted
**Date**: 2026-12-16
**Tags**: ci, build
**Documented in**: [CI.md](../../contributing/CI.md#the-caches), [Build.md](../../contributing/Build.md#packages-from-cis-feed), [Dependencies.md](../../contributing/Dependencies.md#packages-from-vcpkg)

## Context

Every CI job that builds the tree needs vcpkg's packages, and building them from source takes two
to four hours, longer than a test job's time limit. The Actions cache holds 10 GB, drops an entry
nobody reads for seven days, and gives a pull request's entries to that pull request alone. A job
can wait only for a job in its own workflow, so a workflow that restores another's packages cannot
wait for them to be built. vcpkg hashes the compiler into each package's ABI, so a new runner image
can leave every entry unread. While GitHub rolls an image out, runners on both images take jobs.
The repository is public and on the Free plan, so the store has to be one that plan offers.

## Decision

vcpkg's packages are kept in a NuGet feed on the repository's GitHub Packages, which vcpkg reads
and writes as a binary cache. One workflow builds and pushes the packages when the manifest, the
ports or the toolchain changes, on a schedule, and by hand. Every other job only reads the feed,
and fails at once when a package is missing.

## Alternatives

### The Actions cache, filled by a workflow of its own
- **For**: the jobs keep the restore steps they have, and no runner needs anything installed.
- **Against**: the entries still share 10 GB and are still dropped after a quiet week. A pull
  request's entries are still read by that pull request alone, so a new key still leaves the jobs
  of other workflows with nothing.
- **Rejected because**: the cache's size, lifetime and scope caused the failures, and moving the
  builds does not change them.

### Release assets, read through vcpkg's http source
- **For**: a public release asset reads without a token, and needs nothing installed on a Linux
  runner.
- **Against**: vcpkg cannot write a release asset, so a script would upload each archive and keep a
  record of which hashes exist. A binary cache provider already does both.
- **Rejected because**: it replaces a provider vcpkg maintains with one this repository would
  maintain.

## Consequences

- **Gains**: a pull request's run never builds a package, so its time no longer depends on the
  state of a cache. Packages outlive a closed branch and a quiet week, and the packages of two
  runner images sit side by side, each found by its own ABI hash. The Actions cache is left to the
  Flatpak's modules and the tools.
- **Costs**: nuget.exe runs under mono on Linux, so each Linux image or job installs it. Every
  read needs a token, even for a public feed. Each port is a package in the repository's Packages
  list, and old versions are deleted through the API rather than evicted. A single package is
  capped at about 2.1 GB, and LLVM's Release archive is 1.9 GB. A change to the manifest waits for
  the package workflow before the jobs that read it can pass.
- **Revisit when**: a package outgrows the feed's limit, GitHub Packages changes its terms for
  public repositories, or the Actions cache gains a scope shared across workflows and refs.
