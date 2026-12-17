# ADR-0307: CI: a pull request runs the long checks on a label

**Status**: accepted
**Date**: 2026-12-16
**Tags**: ci, testing, review
**Amends**: ADR-0174
**Supersedes**: ADR-0257
**Documented in**: [CI.md](../../contributing/CI.md#what-runs-when)

## Context

Every check running on every push of a pull request costs about thirty jobs, more than the twenty
GitHub runs at once on the Free plan, so a push queues behind itself. A push that supersedes an
earlier one cancels its run, so a change to the workflows can cancel the very jobs it needs to
finish. Most changes touch nothing the GPU back ends, the Blender add-on, OSL or the Flatpak read,
yet each waits for all of them. A merge queue, which would run the long checks once per merge, needs
a repository an organisation owns.

## Decision

A pull request runs the core checks on every push: the review gates, cpplint, the documentation,
CodeQL, the Windows Debug and Release builds with their suites, and the Linux sanitizer stages
with brief fuzzing. The long checks are the GPU back ends on Windows, the Blender add-on, OSL, the
Flatpak and the whole-tree Linux builds. They run on a pull request that carries a label, and
always on a push to main, on the scheduled run, which also fuzzes at length, and before a release.

## Alternatives

### Every check on every pull request
- **For**: a pull request that passes has passed everything CI checks, and no one judges which
  checks a change needs.
- **Against**: the longest job sets every wait, a push takes more runners than the plan allows at
  once, and a cold dependency in any workflow holds every pull request.
- **Rejected because**: its own revisit condition is met: a pull request waits hours, and a push
  does not fit the runners GitHub allows at once.

### The long checks only after a merge
- **For**: a pull request is as fast as with a label, and no one has to remember the label.
- **Against**: a defect only a long check finds is on main before anyone sees it, and the change
  that caused it has to be found among the merges since.
- **Rejected because**: a label lets a change that touches what a long check reads be checked in
  full before it merges, at the cost of a judgement the push to main backs up.

## Consequences

- **Gains**: a push of a pull request fits the runners GitHub allows at once, and its wait is set
  by the Windows Debug job. A change to the back ends, the add-on or the packaging can still be
  checked in full before it merges.
- **Costs**: whether a pull request needs the long checks is a judgement, and a wrong one lets a
  defect reach main, where the push's run finds it. A failure on main has to be fixed there, and
  names a merge rather than a push.
- **Revisit when**: the repository moves to an organisation, where a merge queue could run the long
  checks once per merge, or the core checks no longer fit an hour.
