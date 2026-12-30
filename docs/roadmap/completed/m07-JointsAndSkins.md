# M7. Joints and Skins

Milestone 7 of the [production suite roadmap](../ProductionSuite.md). The editor gains joints,
skins and weight painting, running on the evaluator of
[M6](m06-EvaluationAndDeformers.md). A character skinned in the editor reaches a game
as a glTF skin and a film as UsdSkel.

- **Plan**: [JointsAndSkins](../../plans/completed/JointsAndSkins.md).
- **Gated by**: nothing. Where the editor's skins live is decided.
- **Needs**: [M6](m06-EvaluationAndDeformers.md).
- **Leads to**: [M8](../production/m08-ConstraintsIkAndClips.md), [M14](../production/m14-Grooming.md) and
  [M20](../production/m20-BakingLodsAndCollision.md).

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
  from its rest. A skin is a deformer that bends a mesh by its joints, linearly or by dual
  quaternions. [editor/Scene.md](../../editor/Scene.md#skins) describes both.
- **Joints are drawn as a chain in the views**, inserted, removed, connected, mirrored and turned
  along their bones. They return to their rest or their bind pose. A bound mesh stays as it shows
  while they are changed. [editor/Scene.md](../../editor/Scene.md#chains-of-joints) gives the rules.
- **Weights are made and painted in the editor**: automatically from the mesh and its joints, by
  command, and with a brush in the views.
  [editor/Scene.md](../../editor/Scene.md#weights) describes them.
- **The panels show and change it all**: a joint's rest, a skin's groups and their joints, a mesh's
  weight groups, the weights of the selected points, and the brush's settings.
- **A view can show a skin as a game does**, with four influences to a point.
- **glTF skins and UsdSkel are read and written**, by the editor's import and exports.
  [editor/Files.md](../../editor/Files.md#skins-in-an-export) says what each keeps.
- **moya renders a skinned mesh deformed**, from the editor and through Hydra, whose delegate reads
  UsdSkel.

- **The example `cat.ts` makes a cat**, bound to 24 joints and keyed over four seconds. Diorama
  plays its glTF export, as [Demos.md](../../Demos.md#diorama) describes.

The manual's page [Characters.md](../../manual/editor/Characters.md) says how to rig a character.

[api/Animation.md](../../api/Animation.md) and [api/Models.md](../../api/Models.md) describe the
games half.

## What it needs

Nothing more. What the milestone built can still be improved, and those items are in
[TODO.md](../../TODO.md).

## Decisions

- **Where the editor's skins live** is decided by
  [ADR-0332](../../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md).
  Joints are scene items, weights are named groups on the geometry, and the editor translates them
  into `api/animation`'s records.
- **How a geometry holds its weights** is decided by
  [ADR-0335](../../adr/editor/0335-editor-weights-are-an-attribute-listing-each-points-groups.md).
  They are one attribute on the points, and its value is a list of groups and weights.
- **Where a joint rests and a skin was bound** is decided by
  [ADR-0334](../../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md).
- **How a skin blends its joints** is decided by
  [ADR-0336](../../adr/editor/0336-editor-a-skin-blends-linearly-or-by-dual-quaternions.md).
- **How weights are made automatically** is decided by
  [ADR-0337](../../adr/editor/0337-editor-automatic-weights-measure-distance-inside-the-mesh.md).
- **What a blend shape after a skin is exported as** is decided by
  [ADR-0352](../../adr/editor/0352-editor-a-shape-after-the-skin-is-exported-beneath-it.md).

## Beside this milestone

[CutOutAuthoring](../CutOutAuthoring.md) builds the editor's cut-out rigs on this milestone's
joints and weights. [CO4](../cutout/co04-Weights.md) brings the automatic weights and the brush to a
figure's mesh.

## Done when

The cat, skinned and posed in the editor, exports a glTF skin that a demo poses as the editor
does, within the error of four influences. Its UsdSkel renders deformed in moya.
