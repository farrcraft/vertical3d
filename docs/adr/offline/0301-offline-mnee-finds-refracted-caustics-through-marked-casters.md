# ADR-0301: Offline: MNEE finds refracted caustics through marked casters

**Status**: accepted
**Date**: 2026-12-13
**Tags**: offline, lighting, volumes
**Documented in**: [offline/Lights.md](../../offline/Lights.md#caustics-through-glass)

## Context

Glass stops a shadow ray, and no path can meet a point light, so a point light's caustic through
glass is missing. Manifold next event estimation (MNEE) walks a chain seeded on the line to a
light sample across the glass by Newton's method, and finds one solution. Specular manifold
sampling seeds at random to find them all, at several walks each. Cycles, RenderMan and Karma
walk only where a light, a caster and a receiver are marked, and Cycles drops the BSDF's paths
through a caster, so a caustic its walk misses is lost. The walk needs the normal's derivatives,
which a normal or bump map does not give smoothly.

## Decision

With a render's option on, a shadow ray stopped by a marked caster walks through at most four
refracting interfaces to the light sample, and adds the light it finds. MIS weighs that light
against a BSDF sample's through the same casters, and counts MNEE's density only where a walk
from that light point reaches the same chain. A rough caster is walked as smooth and weighed by
its BSDF, only for lights no path can meet, and the walk ignores normal and bump maps.

## Alternatives

### MNEE that takes every path through a caster
- **For**: No MIS between the strategies, as Cycles has it.
- **Against**: A caustic the walk does not converge to is lost, since the BSDF's paths that would
  find it are dropped.
- **Rejected because**: MIS keeps the BSDF's paths, and the walk's check keeps it unbiased.

### Specular manifold sampling
- **For**: Finds every solution, a lens's several images of a light included, without bias.
- **Against**: Each sample takes several walks to find solutions and estimate their chance, and
  the estimate adds noise.
- **Rejected because**: Its cost is several times MNEE's, for caustics MIS with the BSDF already
  finds.

### A light, a caster and a receiver each marked
- **For**: Finer control of where walks run, as Cycles, RenderMan and Karma give.
- **Against**: Three marks must be set before any caustic shows, and USD has a schema for none.
- **Rejected because**: A walk runs only where a caster stops a shadow ray, so marking the caster
  already places the cost.

### Reflected caustics too
- **For**: Light from a mirror or a polished floor reaches the walk.
- **Against**: A seed on the line to the light does not pass by a reflector, so reflection needs
  seeds placed on it, which is specular manifold sampling's cost.
- **Rejected because**: A refracted shadow caustic is the case a straight seed solves.

### Singular casters alone
- **For**: Every caustic the walk adds is exact.
- **Against**: Frosted glass and rough water cast no caustic from a point light.
- **Rejected because**: A soft caustic weighed by the rough BSDF is closer than none.

## Consequences

- **Gains**:
  - Point lights and zero-angle distant lights cast caustics through glass.
  - An area light's caustic through smooth glass converges far faster, and stays unbiased.
  - A scene with no marked caster renders the bytes it rendered.
- **Costs**:
  - A rough caster's caustic is an approximation, and only lights that cannot be hit get it.
  - A BSDF path through a caster to a light runs a walk of its own for its MIS weight.
  - The walk sees interpolated normals alone, so a caster's normal map is absent from its
    caustic, and a coarse caster's facets show in it.
  - The user marks casters, in RIB and in USD, where USD has no schema.
- **Revisit when**: scenes need reflected caustics, or caustics with several images of one light.
