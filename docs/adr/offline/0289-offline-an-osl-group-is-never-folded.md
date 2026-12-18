# ADR-0289: Offline: an OSL group is never folded

**Status**: accepted
**Date**: 2026-12-09
**Tags**: offline, shaders
**Amends**: ADR-0286
**Documented in**: [offline/Materials.md](../../offline/Materials.md#osl-patterns)

## Context

`material::fold()` runs each instruction of a material's program whose inputs are constant on
the host, so a parameter that does not vary over the surface costs nothing per point. An OSL
group is one instruction of that program. OSL reports which globals and which attributes a group
reads. It does not report a call to `trace()`, a transformation to or from a named space, or a
`getmessage()`, and each of those reads the point or the scene while the group runs. A group
that OSL reports reads nothing can therefore still give a different value at each point.

## Decision

`fold()` never runs an OSL group on the host. An `Osl` instruction is always treated as varying
over the surface, and OSL's optimiser holds the group's constant parameters constant inside it.

## Alternatives

### Fold a group whose inputs are constant and that OSL reports reads nothing
- **For**: A group of constants costs nothing per point, as a MaterialX node of constants does.
- **Against**: A group that transforms to the camera's space under a moving camera, or that
  traces, would be folded to the value at one point and give it everywhere.
- **Rejected because**: OSL's report does not cover every way a group reads the point, so the
  rule would fold groups that vary.

### Fold after reading the group's compiled code for the calls OSL does not report
- **For**: Only groups that truly read nothing would be folded.
- **Against**: moya would keep its own list of OSL's operations that read the point, and every
  new release of OSL could add one missing from the list.
- **Rejected because**: A wrong entry renders a wrong picture without a report, and the gain is
  only in groups of constants.

## Consequences

- **Gains**:
  - A group gives the right value at every point, whatever it calls.
  - `fold()` needs to know nothing of OSL beyond the instruction's kind.
- **Costs**:
  - A group whose result is the same at every point still runs at every point.
  - A material whose parameters come from such a group keeps its program, where the same
    network in MaterialX would fold to constants.
- **Revisit when**: OSL reports every call that reads the point or the scene, or a material's
  OSL groups of constants are shown to cost a measurable share of a render.
