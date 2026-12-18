# ADR-0303: Offline: a guided closure mixes the field with its own lobe

**Status**: accepted
**Date**: 2026-12-14
**Tags**: offline, lighting
**Amends**: ADR-0299
**Documented in**: [offline/Integrator.md](../../offline/Integrator.md#path-guiding)

## Context

A bounce picks one closure by its albedo, and its sample carries that closure's value, kind of
bounce and label. The depth limit of each kind and the light path expressions read them, and
next event estimation weighs each closure's light against that closure's density. A density
over the whole BSDF makes a sample carry every closure's light along its direction. Handing that
light to one closure without bias takes a random number that no draw of the bounce has left. A
new draw in the bounce's block changes every render that is not guided.

## Decision

A guided closure takes the field's direction half the time and its own lobe's otherwise, by
its stretched draw. Its density is the mean of the field's and its own, times its chance of being
picked. A sample keeps its closure's value, kind and label, and next event estimation weighs each
guided closure by its mixture.

## Alternatives

### A mixture over the whole BSDF, as ADR-0299 decided
- **For**: A direction one closure finds poorly is weighed by every closure's density, so closures
  that overlap share their samples.
- **Against**: The sample's light belongs to no one closure, so the kind a depth limit refuses
  and the label an expression reads are lost, or need a draw the bounce does not have.
- **Rejected because**: The kinds and labels a sample carries are a contract of the integrator.

### A whole-BSDF mixture whose field draws pick an owner
- **For**: Keeps ADR-0299's density, and the closure's leftover draw picks the closure a field
  direction belongs to.
- **Against**: A direction a closure drew still carries every closure's light under that
  closure's label, so expressions split guided light wrongly.
- **Rejected because**: Outputs that differ with guiding on are a bias in the outputs.

### A draw past every bounce's block for the owner
- **For**: The whole-BSDF density holds, and a render that is not guided keeps its bytes.
- **Against**: Each bounce evaluates every closure twice over, and the sampler's dimensions grow
  with depth.
- **Rejected because**: The per-closure mixture keeps every density exact without it.

## Consequences

- **Gains**:
  - Depth limits, events and labels are the closure's own whether guided or not.
  - A dispersive closure's wavelengths keep their own densities, since it is not guided.
  - A render with guiding off keeps its bytes, and no draw is added.
- **Costs**:
  - A field direction weighs only the closure it was picked for, so overlapping guided closures
    do not share their samples.
  - Each guided closure evaluates the field's density once per light sample.
- **Revisit when**: a render shows overlapping guided closures whose noise a shared density
  would remove.
