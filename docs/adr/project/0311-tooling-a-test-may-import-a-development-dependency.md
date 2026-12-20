# ADR-0311: Tooling: a test may import a development dependency

**Status**: accepted
**Date**: 2026-12-20
**Tags**: tooling, testing, interchange
**Amends**: ADR-0158
**Documented in**: [contributing/Dependencies.md](../../contributing/Dependencies.md#typescript-tooling-from-npm)

## Context

No TypeScript that runs imports a package, so a gate or a generator runs with Node alone. The
glTF writer's files must be checked against the glTF specification, and the reference checker
is the Khronos glTF validator. Its npm package is a library with no command line. A test runs
where the tree is built and its suites run, which is a heavier setting than running a gate.

## Decision

A TypeScript test may import a development dependency at run time. Gates and generators still
may not, and `scripts/npm.ts` allows an import only in a test file. A test that needs
`node_modules` is registered only where it is installed, and configure says when it is not.

## Alternatives

### The validator's standalone executable
- **For**: no package is imported, so ADR-0158 stands unchanged.
- **Against**: a binary fetched from a release page, outside both vcpkg and npm, with no lockfile
  or integrity hash, and a setup step of its own on every machine.
- **Rejected because**: npm already pins and hashes the same validator.

### No validator
- **For**: nothing new to install or run.
- **Against**: the writer is checked only by the tree's own reader, which accepts what it
  writes whether or not the file is valid glTF.
- **Rejected because**: a file a game or Blender refuses is a failure the round trip cannot see.

## Consequences

- **Gains**: the writer's output is checked by the specification's own validator, locally and in
  CI, at a pinned version.
- **Costs**: a test run needs `npm ci` as well as a build, and a build without `node_modules`
  skips the check. A test file's imports are a second kind of file that `npm.ts` has to tell
  apart.
- **Revisit when**: a gate needs a package at run time, or the validator ships a command line
  with a pinned release.
