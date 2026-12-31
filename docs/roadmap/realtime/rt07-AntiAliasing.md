# RT7. Edges That Hold Still

Milestone 7 of the [realtime rendering roadmap](../RealtimeRendering.md). Edges, thin wires and
small highlights do not crawl or flicker as the camera moves.

- **Gated by**: multisampling, a temporal filter, or a choice of the two.
- **Needs**: [RT1](../completed/rt01-LightAboveWhite.md), and the decision of [RT4](rt04-LocalLights.md).
- **Leads to**: [RT8](rt08-ReflectionsAndContact.md), if its method reads the last frame.

## What exists

- **Everything is drawn with one sample a pixel**, by
  [vulkan/pipeline/Builder.h](../../../api/render/realtime/vulkan/pipeline/Builder.h) and `Image`.
  No other anti-aliasing is applied to a lit scene.
- **A target can keep the last frame.** A `frame::RenderTarget` with an image for each frame in
  flight gives the one before by `previous()`.
- **Nothing records motion.** An entity's transform holds its previous step, but no pass writes
  how far a pixel moved.
- **A shadow's edge holds still already**, because each cascade moves by whole texels.

## What it needs

- **Steady edges and thin shapes**, on static and on skinned meshes.
- **Steady highlights** on a bumpy or shiny surface.
- **No trails** behind a moving character, rain or a particle, if frames are blended.
- **Text and the interface left sharp**, since they are drawn after the scene.

## Decisions

- **Multisampling, a temporal filter, or a choice of the two.** A temporal filter needs how far
  each pixel moved, so the lit pass would write the motion of each object and of each skinned
  pose. Multisampling needs a forward pass to be cheap, and does not steady a highlight.

## Done when

A test flies a camera slowly past wires, railings and wet stone. The change between frames stays
under a bound its plan states. A character running across the picture leaves no trail.
