# ADR-0319: Animation: physics springs advance once per engine step

**Status**: accepted
**Date**: 2026-12-21
**Tags**: animation, ecs, loop
**Documented in**: [api/Animation.md](../../api/Animation.md), [api/ECS.md](../../api/ECS.md)

## Context

A physics constraint springs a joint towards where its clips and the constraints before it put it,
so hair and tails swing as a figure moves. Unlike every other constraint, it carries state from one
step to the next, and many figures share one rig. Simulation runs at a constant 60 Hz, and a frame
is drawn between two steps from interpolated playback state rather than from a stored pose. A figure
that is put somewhere, rather than moved there, must not swing as if it had crossed the distance.

## Decision

Each figure holds its springs' state apart from the shared rig, and a spring advances once for each
engine step by the closed-form solution of a damped spring, with settings in units per second. A
frame interpolates the springs' state between the last two steps and solves every constraint again
on the drawn pose, without advancing a spring. The springs follow the figure's transform, and the
game says when the figure jumped: a reset puts them at rest, and a carry forgets the movement and
keeps the swing.

## Alternatives

### A rate on each constraint
- **For**: Spine does this. A background figure can use a cheap rate, and an artist can tune the
  feel by it.
- **Against**: A rate that does not divide the engine's gives uneven steps. The time left over is
  more state to keep, and to interpolate within.
- **Rejected because**: Such a rate protects springs from a frame time that varies, and the engine's
  step does not vary.

### One finer rate for every spring
- **For**: Magica Cloth does this. Fast motion is followed more closely.
- **Against**: Every figure pays for every extra step.
- **Rejected because**: The stability it buys is what the closed form already gives.

### Blending the solved poses of the last two steps
- **For**: Constraints solve only in the simulation, so a frame costs less at a high frame rate.
- **Against**: Each figure keeps two whole poses. A foot held on a target drifts from it between
  steps, and a cut between clips becomes a blend.
- **Rejected because**: Solving again keeps the foot on its target in every frame, and copies only a
  few numbers for each spring.

### Drawing the springs as the last step left them
- **For**: Nothing more is kept or computed.
- **Against**: On a display faster than 60 Hz, hair judders on a body that moves smoothly.
- **Rejected because**: Everything else that moves is drawn between steps.

### Detecting a jump by its distance
- **For**: Magica Cloth offers this. It catches a jump the game forgot to report.
- **Against**: The distance depends on the figure's size. A fast dash is taken for a jump, and a
  short one is missed.
- **Rejected because**: The game knows when it moved a figure, and a guess is wrong without saying
  so.

### The game passes in each movement
- **For**: Spine's runtimes do this. A jump is simply not passed in, and a game can scale the
  movement on each axis.
- **Against**: Every game writes code for each step before a tail drags at all.
- **Rejected because**: The common case should need no code, and inertia already sets how much of a
  movement a spring feels.

## Consequences

- **Gains**:
  - A spring is stable at any stiffness, and the same steps give the same pose on every run.
  - Figures that share a rig swing apart.
  - The editor's preview and its bake step the springs as a game does.
- **Costs**:
  - A figure with springs is sampled and solved in every step as well as in every frame.
  - The solver has to run at draw without changing any state.
  - A force that changes within a step, such as gravity on a turning joint, is held for that step.
  - A distant figure cannot run its springs at a cheaper rate.
  - A jump the game does not report swings the figure, and only the limit on speed bounds it.
- **Revisit when**: the engine's step stops being constant, or solving figures at draw shows in a
  profile.
