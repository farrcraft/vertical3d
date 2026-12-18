# ADR-0287: Offline: OSL closures flatten into moya's closure list

**Status**: amended
**Date**: 2026-12-07
**Tags**: offline, shaders, compositing, volumes
**Amended by**: ADR-0292
**Documented in**: [offline/Materials.md](../../offline/Materials.md#the-bsdf)

## Context

An OSL surface gives a tree of closures: sums, products by a weight, `layer` nodes and leaves of
the renderer's own registered closures. moya's BSDF is a bounded list of weighted closures, each
one lobe of its library, and its layering already scales what lies below a layer by one less that
layer's albedo. OSL's standard closures follow MaterialX's, and moya has no model for three of
them. Cycles and OSL's own test renderer flatten the tree into a list, and RenderMan takes no OSL
surfaces at all. OSL's light path expressions name a closure's own label beside its kind.

## Decision

Each leaf of an OSL surface's tree becomes one closure of moya's list, weighted by the products
above it, and a `layer` scales its base by one less its top's albedo, as moya's layering does.
moya registers MaterialX's closures and OSL's older standard ones, and its library gains models
for every closure it has none for, so that a closure tree renders as authored. A `holdout`
cuts its weight's share from a pixel's colour and alpha, and a closure's label becomes its
event's label in a light path expression.

## Alternatives

### OpenPBR's shape matched, and the rest flattened
- **For**: A MaterialX OpenPBR surface written in OSL would feed moya's own OpenPBR, and render
  exactly as the MaterialX document does.
- **Against**: The match depends on the shape one version of MaterialX's OSL generator gives the
  tree, and a surface that departs from it renders another way.
- **Rejected because**: MaterialX's graph of OpenPBR computes its coat's darkening and roughening
  as patterns, so a flattened tree is already close, without depending on a generator's output.

### OSL for patterns alone
- **For**: Surfaces stay moya's own, and no closure needs mapping.
- **Against**: A surface written in OSL, as Cycles and Arnold take them, would not render.
- **Rejected because**: The scene allows a surface of language `osl`, and OSL's closures are
  MaterialX's, which moya's library already holds most of.

### The nearest model for a closure moya has none for
- **For**: The library keeps its size, and the difference is reported.
- **Against**: Burley's diffuse, translucency and Schlick's Fresnel would each render as
  something the author did not write.
- **Rejected because**: A model added to the library serves MaterialX's nodes of the same names
  as well as OSL's.

### Cycles' own closures
- **For**: Shaders written for Blender would render.
- **Against**: They are many, they follow Cycles' versions, and several are Cycles' own
  principled models.
- **Rejected because**: They are one renderer's, not OSL's or MaterialX's standard.

## Consequences

- **Gains**:
  - Any tree of standard closures renders, on every device that runs the closures' models.
  - The library's new models and the holdout serve MaterialX surfaces as well as OSL's.
  - A compositor can pick a closure out by its label, as in other renderers that run OSL.
- **Costs**:
  - A flattened OpenPBR is close to moya's own and not the same, since moya's layering takes
    its albedos at its own cosines and its energy compensation as its own.
  - The library gains three models, each with its sampling, its albedo and its tests.
  - A holdout changes what a pixel's alpha means, for every output that writes one.
  - An emission that varies over a surface gives its default, as MaterialX's does, since a
    material's light is made on the host.
  - A tree with more closures than the list holds loses its weakest.
- **Revisit when**: MaterialX defines OpenPBR as a closure of its own, or moya's lights can take
  an emission that varies over a surface.
