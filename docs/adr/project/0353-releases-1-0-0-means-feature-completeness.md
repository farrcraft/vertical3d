# ADR-0353: Releases: 1.0.0 means feature completeness

**Status**: accepted
**Date**: 2026-12-27
**Tags**: releases
**Amends**: ADR-0175
**Documented in**: [Releasing.md](../../contributing/Releasing.md#the-version)

## Context

ADR-0175 makes 1.0.0 the decision that the api is stable. The tree is built toward something else:
making a reference film and a reference game from start to finish with its own releases. Those two
projects list the features they need, so whether the tree has them can be checked. Whether an api is
stable cannot be checked in the same way, and the features still to come will change it.

## Decision

1.0.0 is the release with which both reference projects can be made from start to finish. It makes
no promise that the api is stable. The rest of ADR-0175 stands.

## Alternatives

### 1.0.0 when the api is stable
- **For**: it is what semantic versioning says 1.0.0 means, and what a project that pins the api
  expects of it.
- **Against**: it says nothing of what the apps can do, and most users of a release want to know
  that. Nothing in the tree measures it.
- **Rejected because**: the goal of the work is what can be made with it, and 1.0.0 should mark
  that goal.

### 1.0.0 when both hold
- **For**: neither reader of the number is misled.
- **Against**: a finished set of features would wait for an api that has only just stopped growing.
- **Rejected because**: it puts off the goal for a promise nobody has asked for yet.

## Consequences

- **Gains**: 1.0.0 has a check that anyone can make, and it orders the work before it.
- **Costs**: the number departs from semantic versioning's meaning, so a project that pins the api
  may expect a stability that is not promised. The documents have to say so. What a release after
  1.0.0 may break is not decided.
- **Revisit when**: 1.0.0 is near, and what a later release may break has to be stated.
