# M13. Particles and Rain

Milestone 13 of the [production suite roadmap](../ProductionSuite.md). The editor gains particles,
emitted and stepped at a fixed rate and cached to disk. The reference production's rain is built
from them: streaks, mist, splashes and wet surfaces.

- **Gated by**: nothing beyond [M6](../completed/m06-EvaluationAndDeformers.md)'s decision. A
  particle system is an evaluator.
- **Needs**: [M6](../completed/m06-EvaluationAndDeformers.md) and [M12](m12-Caches.md).
- **Leads to**: nothing.

## What exists

- **The games half has particles.** [api/ecs/effect/](../../../api/ecs/effect/) holds an
  `Emitter` with a rate, a cap, a shape, spread, drag and sway, and tracks of size and colour. A
  `State` seeded the same gives the same particles. `Weather` drops rain or snow over a region,
  with wind. [api/Animation.md](../../api/Animation.md) describes them.
- **The realtime renderer stretches rain.** Its particles component faces a quad along the
  velocity.
- **The loop steps at a fixed rate.** An app's `simulate()` runs on a fixed step. In the editor it
  advances the timeline and nothing else.
- **moya has a `points` kind**, drawn as spheres or flat discs, and renders curves with motion
  blur.
- **The editor has no particle, emitter or particle cache**, and nothing is wet.

[ADR-0072](../../adr/scene/0072-particles-an-emitter-component-owns-its-particles.md) and
[ADR-0032](../../adr/engine/0032-loop-fixed-step-simulation-variable-rate-rendering.md) decide the
games half.

## What it needs

- **An emitter item**: emission from a point, a shape or a surface, with rate, velocity, spread,
  drag and wind, seeded.
- **Stepping on a fixed rate**, independent of the frame rate, as an evaluator of
  [M6](../completed/m06-EvaluationAndDeformers.md).
- **Collision** with surfaces, giving each particle that hits one an event.
- **A cache on disk** of each frame's particles, in [M12](m12-Caches.md)'s format, so a frame
  renders the same on every machine.
- **Rendering**: particles as points, or as motion-blurred curves along their velocity.
- **Rain**: streaks, a mist volume, and splashes emitted where drops hit.
- **Wet surfaces**: a material input keyed over time, for darkening, gloss and puddles.

## Decisions

None beyond [M6](../completed/m06-EvaluationAndDeformers.md)'s. Whether the editor's particles share
`api/ecs/effect`'s emitter is a choice for the milestone's plan, and an ADR if it is hard to
reverse.

## Done when

The street's rain shot renders streaks, mist and splashes, with puddles that grow as their
wetness is keyed. A cached frame gives the same picture on every machine.
