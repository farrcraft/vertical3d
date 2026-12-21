# ADR-0314: Rendering: the canvases blend premultiplied alpha

**Status**: accepted
**Date**: 2026-12-20
**Tags**: rendering, 2d, textures
**Documented in**: [api/rendering/LinesAndWorldQuads.md](../../api/rendering/LinesAndWorldQuads.md), [api/Images.md](../../api/Images.md)

## Context

The canvases blend with straight alpha, and the world canvas chooses alpha or additive for a
whole submission. Filtering a straight texture pulls the colour of transparent texels into a
part's edge and darkens it. Painted figures are drawn with four blend modes chosen per slot,
and with a two-colour tint whose dark colour shows where the texture is dark. Textures are
shared across the engine, and glTF requires a material's textures to be straight.

## Decision

The 2D and world canvases blend premultiplied alpha. A texture records whether it is
premultiplied, the packer premultiplies the atlases it writes, and the canvases' shared
fragment stage premultiplies a straight texture after sampling. Normal and additive share one
pipeline, multiply and screen have one each, and a part with a dark colour is drawn through a
second vertex format.

## Alternatives

### Straight alpha, as now
- **For**: Nothing changes, and every texture is drawn as it is stored.
- **Against**: A part's edge darkens where it is filtered, unless every image is bled. Additive
  needs its own pipeline, and multiply and screen are wrong for a part that is not opaque.
- **Rejected because**: Spine's packer, Unity's sprites and Skia all premultiply for these reasons.

### Premultiply every texture as it is loaded
- **For**: One rule, with no flag on a texture.
- **Against**: glTF textures, which the lit renderer samples, are straight by its specification.
- **Rejected because**: It is wrong for every renderer but the canvases.

### Premultiply only in the shader
- **For**: No texture changes, as in Unity's sprite shaders.
- **Against**: Filtering happens before the shader, so the dark edge stays.
- **Rejected because**: It gives up the main reason to premultiply.

### A dynamic blend equation in one pipeline
- **For**: No pipeline change between modes.
- **Against**: `VK_EXT_extended_dynamic_state3` blend equations are on about a third of devices,
  and are costly on some drivers.
- **Rejected because**: Three pipelines built ahead are cheap and run everywhere.

### A dark colour on every world vertex
- **For**: One vertex format and half the pipelines.
- **Against**: Every vertex, including every glyph's, grows by a colour that almost none use.
- **Rejected because**: Every Spine runtime makes the two-colour tint a format of its own.

## Consequences

- **Gains**:
  - Packed parts filter cleanly at their edges with no bleed.
  - Normal and additive parts batch together.
  - Multiply and screen are right for parts that are not opaque.
  - Straight images keep drawing as they do now, and the lit renderer is untouched.
- **Costs**:
  - A texture carries a flag that a loader or a packer must set correctly. A texture premultiplied
    twice, or marked wrongly, draws too dark or too bright.
  - The tint is applied premultiplied, so every canvas shader changes, and a straight texture
    still darkens at its edge.
  - A change of mode or of vertex format cuts a batch.
  - Pictures of straight textures may move by a rounding step, and their references are
    committed again.
- **Revisit when**: dynamic blend equations are on nearly every device the engine supports.
