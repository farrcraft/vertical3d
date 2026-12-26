# RT10. Drawing Only What Is Seen

Milestone 10 of the [realtime rendering roadmap](../RealtimeRendering.md). A lit pass leaves out
what is outside the view.

- **Gated by**: nothing.
- **Needs**: nothing.
- **Leads to**: nothing. The shadows of [RT4](rt04-LocalLights.md) use its test, and
  [M20](../production/m20-BakingLodsAndCollision.md) uses its walk.

## What exists

- **`entity::meshes()` submits every entity**, in
  [api/render/realtime/entity/Meshes.h](../../../api/render/realtime/entity/Meshes.h).
- **A cascade's static casters are culled**, by a sphere around the model. A skinned caster is
  always drawn, because its pose can reach past the bind pose its sphere is taken from.
- **Each registry entry has a bound**, a sphere, and `lighting::placed()` moves it by a transform.
- **`type::geometry::Frustum` tests a box against a view**, and has no test for a sphere.
- **Entities that share a model are drawn together**, so a culled entity only makes a draw
  smaller.

## What it needs

- **Entities outside the view left out** of the lit pass, by the bound each entry has.
- **A bound that follows a skinned entity's pose**, so it is culled in the lit pass and in a
  cascade.
- **The same test for a local light's shadow**, once [RT4](rt04-LocalLights.md) draws them.
- **A count of what was drawn and left out**, for a game's statistics.

Choosing a mesh by its distance is [M20](../production/m20-BakingLodsAndCollision.md)'s, and uses
the same walk over the entities.

## Decisions

None.

## Done when

A test world of many entities draws the same picture with culling as without, from every
direction. A skinned character whose pose reaches far past its bind pose never disappears at the
edge of the view. Its plan records the CPU and GPU time saved with most of the world behind the
camera.
