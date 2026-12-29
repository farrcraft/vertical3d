# M7. Joints and Skins

Milestone 7 of the [production suite roadmap](../ProductionSuite.md). The editor gains joints,
skins and weight painting, running on the evaluator of
[M6](../completed/m06-EvaluationAndDeformers.md). A character skinned in the editor reaches a game
as a glTF skin and a film as UsdSkel.

- **Plan**: [JointsAndSkins](../../plans/JointsAndSkins.md).
- **Gated by**: nothing. Where the editor's skins live is decided.
- **Needs**: [M6](../completed/m06-EvaluationAndDeformers.md).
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
- **The editor has joints and skins.** A joint is an item, drawn and picked as a bone, and keyed
  from its rest. A skin is a deformer that bends a mesh by its joints.
  [editor/Scene.md](../../editor/Scene.md#skins) describes both.
- **Weights are made and painted in the editor**: automatically from the mesh and its joints, by
  command, and with a brush in the views.
  [editor/Scene.md](../../editor/Scene.md#weights) describes them.
- **A view can show a skin as a game does**, with four influences to a point.
- **glTF skins and UsdSkel are read and written**, by the editor's import and exports.
  [editor/Files.md](../../editor/Files.md#skins-in-an-export) says what each keeps.
- **moya renders a skinned mesh deformed**, from the editor and through Hydra, whose delegate reads
  UsdSkel.

[The plan's steps](../../plans/JointsAndSkins.md#the-steps) say which of the rest is done.

[api/Animation.md](../../api/Animation.md) and [api/Models.md](../../api/Models.md) describe the
games half.

## What it needs

- **Joint tools**: a chain drawn in the views, joints inserted, removed and mirrored, and a return
  to the rest or the bind pose.
- **Joints and skins in the panels**: a joint's rest pose, a skin's groups and their joints, the
  weights of the selected points, and the brush's settings.
- **The cat**, skinned by a script, and a demo that poses it from its glTF export.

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
