# RT9. Fog

Milestone 9 of the [realtime rendering roadmap](../RealtimeRendering.md). The street fades into
fog with distance and height, and lanterns have halos in it.

- **Gated by**: whether fog is a formula for each pixel, or held in a grid.
- **Needs**: [RT1](../completed/rt01-LightAboveWhite.md) and [RT4](rt04-LocalLights.md).
- **Leads to**: nothing.

## What exists

- **No pass draws fog.** The tint a `canvas::World` takes changes world quads, and not a lit
  model.
- **The key light's shadow maps** can be read at any point, which shafts of light need.
- **An `Image` can be 3D**, but a pass cannot draw into one, and there are no compute passes.

## What it needs

- **Fog by distance and by height**, in the lit pass.
- **The same fog over transparent parts and particles**, which are drawn after the opaque ones.
- **Fog brightened by the lights in it**, the key light and the local ones. A lantern has a halo,
  and a dawn has shafts.
- **Settings that change over time**, as the rest of a scene's light does.

## Decisions

- **Whether the fog is a formula evaluated for each pixel, or held in a grid over the view** that
  lights are gathered into. Only the grid gives lit fog, and it needs compute passes or many
  layers drawn.

## Done when

A test street at night has a halo around each lantern, and at dawn has shafts between its
buildings. A pane of glass and a cloud of particles sit in the fog at their own depth. With no fog
asked for, the frame costs what it did.
