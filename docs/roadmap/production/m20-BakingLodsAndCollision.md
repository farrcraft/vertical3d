# M20. Baking, Levels of Detail and Collision

Milestone 20 of the [production suite roadmap](../ProductionSuite.md). The games half's share of the
editor's work, beyond the exports of [M1](../completed/m01-MeshAttributesAndExport.md) and
[M7](../completed/m07-JointsAndSkins.md). moya bakes detail onto a game mesh, and an asset carries
its levels of detail and its collision shapes to a game.

- **Gated by**: nothing.
- **Needs**: [M4](m04-UvsAndSubdivision.md), for UVs to bake onto, and
  [M7](../completed/m07-JointsAndSkins.md), so a skinned asset's levels keep its skin. Its collision
  shapes need [GP1](../GamePlay.md#gp1-collision-shapes).
- **Leads to**: nothing.

## What exists

- **Games load glTF models.** The asset loader in
  [api/asset/media/loader/Gltf.h](../../../api/asset/media/loader/Gltf.h) reads a `Model` of
  [api/model/Model.h](../../../api/model/Model.h). A vertex holds a position, a normal and a UV.
  A material keeps its base colour and base colour texture. The diorama demo loads its models
  this way.
- **There is no baking** in moya.
- **There are no levels of detail** in `api/model` or the realtime renderer.
- **There are no collision shapes.** `api/type`'s geometry holds boxes, frustums, planes and rays,
  and a mesh registry entry has a bound. The only collision code is in odyssey's board. The
  check of voxel's player is empty.

[api/Models.md](../../api/Models.md) and [api/Assets.md](../../api/Assets.md) describe models and
their loading.

## What it needs

- **Baking**: moya renders normal, occlusion and lighting maps from a detailed mesh onto a simpler
  mesh's UVs, with a cage or a distance, as a command and from the headless editor.
- **Levels of detail**: simpler meshes of an asset, made by decimation or by hand, previewed by
  distance in the views, and exported with the asset.
- **The games half reads them**: the loader keeps the levels, and the renderer picks one by
  distance.
- **Collision shapes**: boxes, spheres, capsules and convex hulls on an item, exported with the
  asset and read by the games half as the shapes of
  [GP1](../GamePlay.md#gp1-collision-shapes), which holds what a game does with them.
- **The full material in a game**: the loader keeps the maps a bake writes, as
  [M3](m03-OneLookInBothRenderers.md)'s evaluation reads them.

## Decisions

None. How levels of detail and collision shapes travel in glTF, which has no ratified extension
for either, gets an ADR in the milestone's plan.

## Done when

The robot's detailed mesh bakes normal and occlusion maps onto a game mesh. It exports with three
levels of detail and a collision shape, and a demo draws each level by distance and collides with
the shape.
