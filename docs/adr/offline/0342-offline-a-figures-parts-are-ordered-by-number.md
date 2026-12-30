# ADR-0342: Offline: a figure's parts are ordered by number

**Status**: accepted
**Date**: 2026-12-24
**Tags**: offline, editor, interchange
**Documented in**: [offline/Traversal.md](../../offline/Traversal.md)

## Context

A cut-out figure is painted parts in one plane, drawn back to front in an order the artist sets.
The editor's views and the engine draw that order from both sides of the figure. moya's nearest
hit wins, and hits at one distance have no rule: rounding decides, so the parts speckle, and each
device speckles in its own way. A figure stands among 3D items, casts shadows, shows in
reflections and moves while the shutter is open. Its parts can be additive, multiply or screen,
so what lies behind a part has to reach the eye through it.

## Decision

Each part of a figure is given to moya in the figure's plane, with the figure it belongs to and an
order number. Among one figure's parts moya ignores distance, and the highest number a ray meets
is in front, from either side. A ray that passes through a part goes on from the same place to the
next number below it, and leaves the figure after the last.

## Alternatives

### A small gap between the parts
- **For**: Every renderer and file can show it. spine-unity spaces a skeleton's attachments this
  way.
- **Against**: The gap has to exceed a ray's rounding, so it grows with the distance from the
  origin and with the number of parts. A ray passed on by a surface starts a little way off it, so
  a part closer than that is missed, and blending needs a gap many times larger. The order is
  reversed from behind, layers shadow each other, and the figure looks thick from the side.
- **Rejected because**: No one gap is right at every distance and from both sides, and a gap turned
  to face the camera is wrong in a mirror.

### One surface, whose material lays the parts over each other
- **For**: The order and the blend modes between parts are exact on every device, with no change
  to how rays are traced.
- **Against**: A joint that turns while the shutter is open does not blur, since a material does
  not move over its surface. The material grows with the slots and is made again as joints move. A
  part is not an object of its own in a mask or a light link.
- **Rejected because**: Motion blur and separate parts are why a figure is rendered in the scene.

### The engine's picture of the figure, on a card
- **For**: The nearest to the views, blend modes between parts included.
- **Against**: Its resolution is fixed, nothing blurs inside it, and each frame keeps an image. It
  needs a graphics device, which a headless batch may not have. One alpha cannot carry a glow or a
  multiply onto the scene behind.
- **Rejected because**: It gives up what a path tracer adds to a figure.

## Consequences

- **Gains**:
  - The part in front is the one the views show, at any distance, from both sides and in a
    reflection, and the rule leaves nothing to a device's rounding.
  - Parts are flat, so they do not shadow each other or shift as the camera moves.
  - Parts blur with their joints, and each stays an object with a material, a mask and light links.
  - Light passes through a figure part by part in order, so a blend mode can act on the parts
    behind and on the scene.
  - NVIDIA's Iray orders decals this way, as a list a ray steps through without leaving the surface.
- **Costs**:
  - Every device's traversal has to follow the rule, and OptiX cannot be run here to verify it.
  - A ray has to look at every part it meets of a figure before one is in front. What that costs a
    figure of 200 parts has not been measured.
  - The number means nothing to another renderer, so a file for one needs the order in another
    form.
  - Parts have to stay in one plane as they move. Placements that each turn their own way can leave
    it while the shutter is open.
  - Two figures in one plane have no order between them.
- **Revisit when**: a renderer's file format gains an order for surfaces in one plane, or the rule
  costs more than a figure can afford on a device.
