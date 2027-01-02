# RT1. Light Above White

Milestone 1 of the [realtime rendering roadmap](../RealtimeRendering.md). A lit scene keeps light
brighter than the screen can show, and an exposure and a tone map bring it into range. Glow, fog
and materials that emit light all build on it.

- **Status**: done 2026-12-31, by [LightAboveWhite](../../plans/completed/LightAboveWhite.md).
- **Gated by**: nothing. The tone map was decided by
  [ADR-0351](../../adr/rendering/0351-colour-a-generated-shader-fills-the-tone-table.md).
- **Needs**: nothing.
- **Leads to**: [RT3](../realtime/rt03-PhysicallyBasedMaterials.md), [RT6](../realtime/rt06-Glow.md),
  [RT7](../realtime/rt07-AntiAliasing.md) and [RT9](../realtime/rt09-Fog.md).

## What exists

- **A lit scene is drawn into an sRGB target, or into a floating-point one.** `lighting::LitScene`
  in [api/render/realtime/lighting/LitScene.h](../../../api/render/realtime/lighting/LitScene.h)
  takes either, and the sRGB one is the default. Only the floating-point one keeps light above
  white.
- **An exposure** is given with each frame, or follows the scene's brightness at rates the app
  gives.
- **The tone map is moya's display transform**, sampled into a table on the GPU. The grade applies
  the exposure and the tone map in its own pass, before its table.
- **World quads and particles are light too**, so a spark can be brighter than white.
- **Diorama draws its village either way**, and a key changes between them.

[Lighting.md](../../api/rendering/Lighting.md#light-brighter-than-white) and
[ColourAndPost.md](../../api/rendering/ColourAndPost.md) describe them, and the plan records what
they cost.

## Done when

A test scene holds a surface many times brighter than white beside a dim one. Raising and lowering
the exposure brings out the detail of each. The tone map's output agrees with moya's display
transform within 4 of 255 in each channel. A scene that asks for no floating-point target draws the
same bytes as before. The render device suite checks each of these but the last, which was checked
by comparing the suite's pictures before and after each step.
