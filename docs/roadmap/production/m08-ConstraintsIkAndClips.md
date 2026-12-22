# M8. Constraints, IK and Clips

Milestone 8 of the [production suite roadmap](../ProductionSuite.md). The editor gains the tools
an animator poses a rig with: IK, constraints and a switch between FK and IK. It also gains clips,
so a walk can be blended into a turn. Everything bakes to keys, so a game plays what the editor
animated.

- **Gated by**: nothing.
- **Needs**: [M7](m07-JointsAndSkins.md).
- **Leads to**: nothing.

## What exists

- **The editor keys scalar curves.** `Curve` in
  [api/animation/Curve.h](../../../api/animation/Curve.h) holds keys with step, linear or Bezier
  interpolation and slopes. The scene names each curve by an item and a property path. A rotation
  is three Euler angles in one of six orders.
  [editor/Animation.md](../../editor/Animation.md) describes the timeline and the graph editor.
- **The games half has clips.** `Clip` in [api/animation/Clip.h](../../../api/animation/Clip.h)
  holds channels of joint transforms and event keys, and `sample()` poses a skeleton from one.
  `Mixer` in [api/animation/Mixer.h](../../../api/animation/Mixer.h) plays several clips at once on
  layers, with fades, masks and additive layers, and `ecs::component::Mixer` plays it on an entity.
- **glTF's cubic splines import as Bezier keys.**
- **There is no IK, no constraint and no clip** in the editor.

[ADR-0105](../../adr/editor/0105-editor-animation-is-scalar-curves-on-item-properties.md) makes
animation scalar curves on item properties.

## What it needs

- **IK solvers**: two-bone and chain, with a pole target. One- and two-bone IK, transform
  constraints and physics are solved by `api/animation`, as
  [AnimationConstraints](../../plans/AnimationConstraints.md) builds them, and the editor calls the
  same solvers. IK along a chain of more than two joints is added there as well.
- **Constraints**: aim, parent and point, each with a weight that can be keyed.
- **A switch between FK and IK** on a chain, keyed, with the pose matched at the switch.
- **Baking**: every solver and constraint bakes to keys on joints, over a range.
- **Clips**: a range of keys on a set of items, placed on the timeline, offset, and blended with
  another clip. There are no animation layers.
- **glTF animations exported** from baked rigs and clips, so a game's `Mixer` plays them.

## Decisions

None beyond [M6](m06-EvaluationAndDeformers.md)'s and [M7](m07-JointsAndSkins.md)'s. A choice
that turns out to be hard to reverse, such as how a clip stores its keys, gets an ADR in the
milestone's plan.

## Done when

The cat walks with its feet held by IK, and a walk clip blends into a turn. The bake exports as
glTF, and a demo plays it as the editor does.
