# RT6. Glow

Milestone 6 of the [realtime rendering roadmap](../RealtimeRendering.md). Light from bright
surfaces spreads around them, as it does in a lens.

- **Gated by**: nothing.
- **Needs**: [RT1](../completed/rt01-LightAboveWhite.md). A neon sign also needs the emission of
  [RT3](rt03-PhysicallyBasedMaterials.md).
- **Leads to**: nothing.

## What exists

- **Nothing in the renderer blurs or spreads light.**
- **The passes have a base.** `renderer::FullScreen` runs a fragment shader over a target, and a
  `frame::RenderTarget` can be any size.
- **A material has no emission** in the realtime renderer.

## What it needs

- **A glow that follows from brightness**, with no mark on the material. A neon tube is an
  emissive material whose light passes white.
- **The glow added before the tone map**, so it is light like the rest of the scene.
- **Settings for its strength and its spread**, which a game can change over time.
- **A sign's own light.** An emissive surface lights nothing by itself, so a sign also has a light
  from [RT4](rt04-LocalLights.md). The editor's export can carry both.

## Decisions

None.

## Done when

A neon sign glows, and the glow fades as its emission is lowered to white. A small, bright light
that crosses the picture does not flicker. With no glow asked for, the frame has no pass and no
target for it.
