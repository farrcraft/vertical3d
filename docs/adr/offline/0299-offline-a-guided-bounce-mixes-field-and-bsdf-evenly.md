# ADR-0299: Offline: a guided bounce mixes field and BSDF evenly

**Status**: amended
**Date**: 2026-12-13
**Tags**: offline, lighting, volumes
**Amended by**: ADR-0303
**Documented in**: [offline/Integrator.md](../../offline/Integrator.md#path-guiding)

## Context

A guided bounce can take its direction from the field or from the BSDF, and MIS against next
event estimation needs the density of whichever direction it took. A bounce samples one closure
picked by its albedo, and takes seven draws in a block whose layout every render's bytes depend
on. Müller and others choose the field or the BSDF in a one-sample mixture at one half, Hyperion
learns that chance for each region, and Cycles offers the mixture and resampled importance
sampling. A quadtree cell is wider than the lobe of a smooth closure, and a singular closure has
no lobe to guide.

## Decision

A guided bounce takes the field's direction with half the share its guided closures hold of the
BSDF's albedo, and the BSDF's otherwise. The direction's density is that mixture of the field's
and the whole BSDF's, and next event estimation and a BSDF hit weigh by it. Diffuse closures,
glossy closures rougher than 0.05 and the phase function are guided, and the draws are the
bounce's own: the closure's draw also chooses the field, and the direction's draw serves either.

## Alternatives

### A chance learned for each region of the tree
- **For**: The mixture leans on the BSDF where the field is poor and on the field where it is
  good, as Hyperion's does.
- **Against**: Its gradient descent runs over samples in order, and is the same from any order
  only as a batch fit at each update. The chance becomes one more thing the field must hold.
- **Rejected because**: An even mixture is robust where either strategy fails.

### Resampled importance sampling
- **For**: A candidate from the BSDF and one from the field, kept by their product, follow a
  glossy lobe better than either alone. Cycles uses it by default.
- **Against**: The kept direction's density is not known exactly, so MIS against next event
  estimation weighs by an estimate, and each bounce evaluates two candidates.
- **Rejected because**: Exact densities keep MIS exact with every light strategy.

### Diffuse closures alone
- **For**: Müller and others' first scope, where a quadtree's resolution is never the limit.
- **Against**: Rough metals and rough glass keep the noise of their indirect light.
- **Rejected because**: A lobe rougher than 0.05 is wide enough for the field to help, as Cycles
  found.

### A block of guiding draws
- **For**: The guided draws are independent of the BSDF's.
- **Against**: Every bounce takes more dimensions.
- **Rejected because**: Reusing the bounce's draws leaves a render with guiding off unchanged,
  and the direction keeps its stratification whichever strategy draws it.

### Guided Russian roulette
- **For**: A path that carries little of the pixel's light ends sooner, which helps most in a
  scene lit through a gap.
- **Against**: It needs an estimate of each pixel's light while the field trains, and splitting
  would need a path state to hold more than one ray.
- **Rejected because**: Roulette by throughput needs neither, and guiding helps without it.

## Consequences

- **Gains**:
  - Every density is exact, so MIS against every light strategy stays exact.
  - A render with guiding off keeps its bytes, and a guided render takes no more draws.
  - Surfaces and media are guided by one rule.
- **Costs**:
  - A guided bounce evaluates the whole BSDF's density, not one closure's.
  - Where the field is poor, half the guided directions are poor.
  - The closure's draw is rescaled after it chooses the field, which spends some of its precision.
  - Roulette does not learn from the field.
- **Revisit when**: guided renders show regions where an even mixture does worse than the BSDF
  alone.
