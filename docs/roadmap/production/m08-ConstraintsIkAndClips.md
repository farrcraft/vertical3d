# M8. Constraints, IK and Clips

Milestone 8 of the [production suite roadmap](../ProductionSuite.md). The editor gains the tools
an animator poses a rig with: IK, constraints, drivers and a switch between FK and IK. It also
gains clips, so a walk can be blended into a turn. Everything bakes to keys, so a game plays what
the editor animated.

- **Plan**: [ConstraintsAndClips](../../plans/ConstraintsAndClips.md).
- **Gated by**: nothing.
- **Needs**: [M7](../completed/m07-JointsAndSkins.md).
- **Leads to**: [CO6](../cutout/co06-ConstraintsLive.md) and
  [CO7](../cutout/co07-PlayingAsAGamePlays.md) of the cut-out authoring roadmap.

## What exists

- **The editor has skeletons to pose.** A [joint](../../editor/Scene.md#joints) is an item, keyed
  from its rest. A chain is drawn, mirrored and turned along its bones, and returns to its rest or
  its bind pose. A [skin](../../editor/Scene.md#skins) bends a mesh by the joints.
- **The editor makes the engine's skeleton and pose from its joints**, for the preview of a skin as
  a game shows it. [editor/Scene.md](../../editor/Scene.md#skins-as-a-game-shows-them) describes the
  translation, which a solver of `api/animation` can use too.
- **The example cat is posed by keys alone.** `cat.ts` works out in the script how each leg bends to
  keep its foot in place, and keys the turns. It has no walk.
- **The editor keys scalar curves.** `Curve` in
  [api/animation/Curve.h](../../../api/animation/Curve.h) holds keys with step, linear or Bezier
  interpolation and slopes. The scene names each curve by an item and a property path. A rotation
  is three Euler angles in one of six orders.
  [editor/Animation.md](../../editor/Animation.md) describes the timeline and the graph editor.
- **The games half has clips.** `Clip` in [api/animation/Clip.h](../../../api/animation/Clip.h)
  holds channels of joint transforms and event keys, and `sample()` poses a skeleton from one.
  `Mixer` in [api/animation/Mixer.h](../../../api/animation/Mixer.h) plays several clips at once on
  layers, with fades, masks and additive layers, and `ecs::component::Mixer` plays it on an entity.
- **The games half solves constraints.** A `Skeleton` lists them, and `animation::solve()` poses its
  joints by them after the clips. [Animation.md](../../api/Animation.md#constraints) describes each
  kind. Their weights can be keyed.
- **glTF carries constraints only in part.** The games' loader reads a skeleton's from the engine's
  `V3D_rig` extension, as [Models.md](../../api/Models.md#constraints-in-gltf) states. Nothing
  writes a skeleton's, and the editor's import ignores them. Only a cut-out figure's are written.
- **The neutral scene lists clips.** `interchange::Scene` holds each named animation of a glTF file
  as a clip, and the glTF writer writes each under its name. The editor does not use
  the list yet.
- **glTF's cubic splines import as Bezier keys.**
- **There is no IK, no constraint and no clip** in the editor. An export writes the whole timeline
  as one animation, which diorama plays for the cat.

[ADR-0105](../../adr/editor/0105-editor-animation-is-scalar-curves-on-item-properties.md) makes
animation scalar curves on item properties.

## What it needs

- **IK solvers**: two-bone and chain, with a pole target. The editor calls `api/animation`'s
  `constraint::Ik` for a chain of one or two joints. IK along a chain of more than two joints is
  added there as well, solved by FABRIK.
- **Constraints**: aim, parent and point, each with a weight that can be keyed. Aim is
  `constraint::Ik` on one joint. That reads no pole today, so it gains one as an up direction.
  Parent is `constraint::Transform` with an offset, and point is the same with its weights on the
  translation alone.
- **A switch between FK and IK** on a chain, keyed, with the pose matched at the switch. The keys
  are of the weight of its `constraint::Ik`.
- **Drivers**: a property driven by another property, of the same item or another, through a curve
  that maps one value to the other. An elbow's turn drives a corrective blend shape, or one value
  curls every finger. Several drivers on one property add to its own value, each with a weight that
  can be keyed. A mathematical expression over several properties is a second form.
- **Baking**: every driver, solver and constraint bakes to keys on joints, over a range.
  `animation::Solved` gives each joint relative to its parent at a frame. A rig exported for a
  game can keep its constraints instead, which gives a skeleton's constraints a place in the neutral
  scene and in the glTF writer.
- **Clips**: a range of keys on a set of items, placed on the timeline, offset, and blended with
  another clip. There are no animation layers.
- **glTF animations exported** from baked rigs and clips, so a game's `Mixer` plays them. Each clip
  goes through the neutral scene as a clip, both ways.

## Decisions

The milestone follows those of [M6](../completed/m06-EvaluationAndDeformers.md) and
[M7](../completed/m07-JointsAndSkins.md), and five of its own,
ADR-0361 to ADR-0365:

- [0361](../../adr/editor/0361-editor-constraints-are-one-ordered-list-in-the-scene.md):
  constraints are one ordered list in the scene.
- [0362](../../adr/scene/0362-animation-chains-of-three-joints-or-more-solve-by-fabrik.md): a
  chain of three joints or more is solved by FABRIK.
- [0363](../../adr/editor/0363-editor-drivers-add-to-a-propertys-own-value.md): drivers add to a
  property's own value.
- [0364](../../adr/editor/0364-editor-a-drivers-expression-is-arithmetic-in-typescripts-syntax.md):
  a driver's expression is arithmetic in TypeScript's syntax.
- [0365](../../adr/editor/0365-editor-a-clip-holds-curves-of-its-own-placed-by-strips.md): a
  clip holds curves of its own, placed by strips.

## Done when

The cat walks with its feet held by IK, and a walk clip blends into a turn. The bake exports as
glTF, and a demo plays it as the editor does.
