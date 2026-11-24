# ADR-0264: Offline: each client walks its source into shared builders

**Status**: accepted
**Date**: 2026-11-24
**Tags**: offline, editor, interchange
**Documented in**: [offline/Scene.md](../../offline/Scene.md)

## Context

moya's scene is written by several clients: the RIB client, the editor's translator, and later a
Hydra render delegate. Each walks its own source, and only the editor's walk is diffed, so that
an edit sets just what changed. For an idea they share, each writes the same thing, such as a
point light as a sphere light of no radius, or a camera from a lens. Written once in each client,
those rules agree only while a test compares the clients. Cycles, RenderMan for Maya and Arnold
each walk their host's scene in code of their own, over the renderer's own constructors.

## Decision

Each client keeps its own walk of its source. moya offers typed builders for the ideas every
client writes, such as a light from its terms, a camera from a lens and an output from a file
name. The RIB client, the editor's translator and a later Hydra delegate call them, so each rule
is written once, in moya.

## Alternatives

### The RIB client's parts take values, and the translator calls them
- **For**: each rule lives once, in code moya already has.
- **Against**: the editor's scene would pass through RI's ideas, such as the attribute state and
  RI's light shaders, which the editor does not have. A Hydra delegate would gain nothing.
- **Rejected because**: it puts the shared rules in the layer of one source rather than in moya.

### The editor replays its scene as RIB through the client
- **For**: the translator holds no rules at all.
- **Against**: every edit replays the whole scene, and the client rebuilds its world on each, so
  an edit rebuilds what it did not touch. The editor would drive moya through a stream of
  requests again.
- **Rejected because**: an interactive render needs an edit to change one object, and moya's
  interface is a retained scene for that reason.

### Separate translators, kept in step by a test
- **For**: what Cycles, RenderMan for Maya and Arnold do, and what the tree does now.
- **Against**: each shared rule is written once in each client, and a Hydra delegate would add a
  third copy. A test catches a drift only in the cases it builds.
- **Rejected because**: those tools share their renderer's constructors, and moya has none to
  share yet.

## Consequences

- **Gains**: a rule such as a point light's share of intensity changes in one place, and every
  client renders the same idea the same way. A new client writes only its walk. The editor stays
  free of RI's graphics state.
- **Costs**: moya's public surface grows by a set of builders it has to keep stable as its scene
  schema changes. Each client still needs its own walk, and a test of how each walk uses the
  builders.
- **Revisit when**: a client needs an idea the builders cannot express without bending them to
  one source, which would show the builder belongs in that client.
