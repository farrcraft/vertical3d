# M7. Joints and Skins

Milestone 7 of the [production suite roadmap](../ProductionSuite.md). The editor gains joints,
skins and weight painting, running on the evaluator of [M6](m06-EvaluationAndDeformers.md). A
character skinned in the editor reaches a game as a glTF skin and a film as UsdSkel.

- **Plan**: [JointsAndSkins](../../plans/JointsAndSkins.md).
- **Gated by**: nothing. Where the editor's skins live is decided.
- **Needs**: [M6](m06-EvaluationAndDeformers.md).
- **Leads to**: [M8](m08-ConstraintsIkAndClips.md), [M14](m14-Grooming.md) and
  [M20](m20-BakingLodsAndCollision.md).

## What exists

- **The games half has skeletons and skins.** `Skeleton` in
  [api/animation/Skeleton.h](../../../api/animation/Skeleton.h) holds joints, each with a name, a
  parent, a rest transform and an inverse bind matrix. `Pose` holds a pose, with `blend()` and
  `palette()`.
- **A model holds four influences per vertex.** `Model::Influence` in
  [api/model/Model.h](../../../api/model/Model.h) holds four joints and four weights that sum to
  one.
- **Games load skins from glTF.** The asset loader in
  [api/asset/media/loader/Gltf.h](../../../api/asset/media/loader/Gltf.h) keeps the first skin
  and four influences, and notes what it drops.
- **The realtime renderer skins** in its lit and shadow passes, with joint matrices in one storage
  buffer, as [api/rendering/Lighting.md](../../api/rendering/Lighting.md#skinned-models)
  describes.
- **The editor has no joint or skin.** Its importer reads glTF through `interchange::gltf::read()`,
  which reads a skinned mesh at rest and leaves the skin out. `editor::importScene()` logs the
  skin as a warning.
- **moya has no skin**, and its Hydra delegate does not read UsdSkel.

[api/Animation.md](../../api/Animation.md) and [api/Models.md](../../api/Models.md) describe the
games half.

## What it needs

- **Joints** as items in the scene's hierarchy, drawn in the views and keyable.
- **Skins**: a mesh bound to joints, with weights on its points, deformed by the evaluator.
- **Weight painting** in the views, with normalising and a limit on influences.
- **glTF skins read into the editor** rather than dropped, and UsdSkel read from USD.
- **Skins exported** as glTF at four influences per vertex, and as UsdSkel.
- **moya renders a skinned mesh deformed**, from the editor and through Hydra.

## Decisions

- **Where the editor's skins live** is decided by
  [ADR-0332](../../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md).
  Joints are scene items, weights are named groups on the geometry, and the editor translates them
  into `api/animation`'s records.
- **How a geometry holds its weights** is decided by
  [ADR-0335](../../adr/editor/0335-editor-weights-are-an-attribute-listing-each-points-groups.md).
  They are one attribute on the points, and its value is a list of groups and weights.

## Beside this milestone

[CutOutAuthoring](../CutOutAuthoring.md) builds the editor's cut-out rigs on this milestone's
joints, skins and weight painting. A 2D mesh is painted with the same tools.

## Done when

The cat, skinned and posed in the editor, exports a glTF skin that a demo poses as the editor
does, within the error of four influences. Its UsdSkel renders deformed in moya.
