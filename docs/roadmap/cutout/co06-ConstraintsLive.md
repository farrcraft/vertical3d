# CO6. Constraints, Live

Milestone 6 of the [cut-out authoring roadmap](../CutOutAuthoring.md). The artist adds constraints
to a rig and sees them solve as it plays, through the solvers a game uses.

- **Gated by**: nothing.
- **Needs**: [CO1](../completed/co01-RigsInTheScene.md), and the constraint tools of
  [M8](../production/m08-ConstraintsIkAndClips.md).
- **Leads to**: nothing.

## What exists

- **The engine solves a rig's constraints** after its clips: IK, transform, mapping, path, physics
  and sliders, in the order listed. [Animation.md](../../api/Animation.md#constraints) describes
  each. Their values can be keyed.
- **glTF carries them** in the engine's `V3D_rig` extension, as
  [Models.md](../../api/Models.md#constraints-in-gltf) states.
- **The editor makes the engine's rig from a figure**, with no constraint in it. A figure has
  paths, which a path constraint follows.
- **The editor has no constraint of any kind.** M8 brings them to its items, with their baking.

## What it needs

- **Constraints on a figure**, added, ordered, changed and removed by command, and shown in the
  panels.
- **Their targets and handles in the views**, so a hand is posed by its IK target.
- **Every solver the engine has**, run through `api/animation` and not written again.
- **Physics in the views**, on the engine's fixed step. A frame that is scrubbed to is warmed up
  from frames before it.
- **Their values keyed**, as the engine's clips key them.
- **Exported as themselves**, so a game solves them, or baked to keys, as M8 bakes.
- **Read from glTF** into a figure.

## Decisions

None. A choice that turns out to be hard to reverse, such as how the warm-up of a scrubbed frame
is bounded, gets an ADR in the milestone's plan.

## Done when

A figure walks with its feet held by IK while its hair swings by physics. Playing to a frame and
scrubbing to it show the same pose, within a tolerance the plan states. The figure exported with
its constraints is posed by the engine as the editor poses it, and the baked one matches it at
each frame.
