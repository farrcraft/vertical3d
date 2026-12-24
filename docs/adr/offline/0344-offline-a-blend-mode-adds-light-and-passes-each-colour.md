# ADR-0344: Offline: a blend mode adds light and passes each colour

**Status**: accepted
**Date**: 2026-12-24
**Tags**: offline, materials, interchange
**Documented in**: [offline/Integrator.md](../../offline/Integrator.md#surfaces-that-are-cut-out)

## Context

A part of a cut-out figure can be additive, multiply or screen, as artists paint glows, shadows and
highlights. The editor's views blend such a part over whatever is behind it, the figure's other
parts and the 3D scene alike. Each mode adds some light and lets through a share of what is behind,
and for multiply and screen that share differs for each colour. moya's opacity is one number, so it
can fade a surface but cannot tint what is behind. A figure in a render also casts shadows, shows
in reflections, and is laid over other pictures by its alpha.

## Decision

A part gives moya two things: the light it adds, and the share of each colour it lets through. moya
treats that share as opacity and not as glass: a ray goes straight on, tinted, and the pass is not
counted as a bounce. This holds for what the camera sees, for reflections and for shadows, over the
figure's other parts and over the scene.

## Alternatives

### The thin tinted glass moya has
- **For**: Nothing is added to moya. Seen directly, a sheet with a tint and an emission gives the
  right colour.
- **Against**: Its shadow is black, even for a glow that covers nothing. Its alpha over an empty
  background is solid. Each part uses up a bounce, so a tall stack of parts turns black.
- **Rejected because**: A glow would cast a black shadow and cover the picture it is laid over.

### Blend within the figure, and lay the result over the scene
- **For**: The modes act where artists use them most, on the figure's own parts.
- **Against**: A glow brightens the body and then covers the scene past the body's outline, so a
  seam shows there. A painted shadow cannot darken the ground.
- **Rejected because**: The views blend over the scene, and the seam follows each glow's outline.

### Normal blending, with a note that names the slot
- **For**: Simple, and every renderer shows the same.
- **Against**: A glow becomes a flat patch, and a painted shadow hides what it should darken.
- **Rejected because**: It loses the look the artist chose.

### An opacity for each colour, and nothing more
- **For**: One value for each colour is a small change. Standard Surface has this form.
- **Against**: Opacity there scales the light a surface gives as well as what it hides.
- **Rejected because**: A glow hides nothing, so its light would be scaled to nothing.

## Consequences

- **Gains**:
  - A glow casts no shadow, and a multiply part casts a tinted one.
  - Any number of parts can overlap, since a pass is not a bounce.
  - A glow has no alpha and keeps its light, so it still adds when laid over another picture.
  - Standard materials can say it, so RIB and USD carry it. A part that shows its own colours is a
    thin OpenPBR sheet with a tint and an emission. One lit by the scene is MaterialX's sum of a
    matte surface and a clear one.
  - Cycles works this way, with a transparent surface that has a colour.
- **Costs**:
  - A part carries a mark that asks moya for this, since a thin tinted sheet with no mark stays
    glass, and scenes that use one render as before. Another renderer does not read the mark.
  - The opacity code changes on every device, and OptiX cannot be run here to verify it.
  - moya carries light by wavelength, so a strong tint differs a little from the view's. A grey one
    is exact.
  - A render blends linear light and the views blend display values. Glows look weaker in a render,
    and soft light edges look wider.
  - Alpha is one number. A coloured multiply over an empty background is saved as grey, so it
    darkens a picture it is laid over and does not tint it.
  - A glow hides nothing, so it has no mask or depth of its own.
  - A preview material has one opacity, so tools that read only that show multiply and screen grey.
  - A part that reflects light as well as passing it leaves a choice to chance, which adds noise.
  - **Not measured**: that noise, what the surface costs a render, the result on a GPU, and what
    other renderers show for the sheet.
- **Revisit when**: a picture needs an alpha for each colour, or the noise or the cost is more than
  a figure can afford.
