# RT1. Light Above White

Milestone 1 of the [realtime rendering roadmap](../RealtimeRendering.md). A lit scene keeps light
brighter than the screen can show, and an exposure and a tone map bring it into range. Glow, fog
and materials that emit light all build on it.

- **Plan**: [LightAboveWhite](../../plans/LightAboveWhite.md).
- **Gated by**: which tone map, and how it agrees with moya's display transform.
- **Needs**: nothing.
- **Leads to**: [RT3](rt03-PhysicallyBasedMaterials.md), [RT6](rt06-Glow.md),
  [RT7](rt07-AntiAliasing.md) and [RT9](rt09-Fog.md).

## What exists

- **A lit scene is drawn into an sRGB target.** `lighting::LitScene` in
  [api/render/realtime/lighting/LitScene.h](../../../api/render/realtime/lighting/LitScene.h)
  requires one, so light above white is lost before the grade reads it.
- **A target can have any colour format.** `frame::RenderTarget` takes the format it is given, and
  a pipeline is built against it.
- **The grade reads a colour as it is shown.** `renderer::Grade` looks each pixel up in a table of
  16 steps a side, which covers black to white and nothing brighter.
- **`renderer::FullScreen` runs a fragment shader over a target**, which is all a tone map needs.
  [ColourAndPost.md](../../api/rendering/ColourAndPost.md) describes both.
- **World quads and particles can be drawn in the lit pass**, by a `renderer::World` built against
  the scene target's formats.

## What it needs

- **A floating-point scene target**, which an app asks `LitScene` for. The sRGB target stays the
  default.
- **An exposure**, set by the app, or following the scene's brightness at a rate the app gives.
- **A tone map**, between the scene and the grade, so a grade's table keeps its meaning.
- **World quads and particles as light**, so a spark can be brighter than white.

## Decisions

- **Which tone map, and how it stays in agreement with moya's display transform.** moya goes
  through OpenColorIO. The ADR amends
  [ADR-0066](../../adr/rendering/0066-lighting-light-in-linear-draw-to-srgb.md), which has a lit
  scene draw into an sRGB target.

## Done when

A test scene holds a surface many times brighter than white beside a dim one. Raising and lowering
the exposure brings out the detail of each. The tone map's output agrees with moya's display
transform within a tolerance its plan states. A scene that asks for no floating-point target draws
the same bytes as before.
