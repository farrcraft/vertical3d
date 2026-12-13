# M15. Smoke and Steam

Milestone 15 of the [production suite roadmap](../ProductionSuite.md). The editor simulates smoke
and steam, with its items as colliders, and caches the result as OpenVDB for moya to render.
Large simulations still come from outside tools through [M12](m12-Caches.md).

- **Gated by**: how the editor simulates smoke.
- **Needs**: [M6](m06-EvaluationAndDeformers.md), since a solver is an evaluator, and
  [M12](m12-Caches.md), for OpenVDB sequences.
- **Leads to**: nothing.

## What exists

- **moya renders volumes.** It holds grids as NanoVDB, tracks them by null scattering, nests media
  by priority, and places emitting volumes in the light tree. A material's `volume` terminal
  shades them. [offline/Volumes.md](../../offline/Volumes.md) describes it.
- **moya reads OpenVDB and writes none.**
- **There is no solver** in the tree, and no PhysX in `vcpkg.json` or `ports/`.

## What it needs

- **A solver**: smoke and steam from sources, with buoyancy, dissipation and wind, stepped at a
  fixed rate.
- **Colliders**: items that the gas flows around, including ones that move.
- **A cache** written as an OpenVDB sequence in [M12](m12-Caches.md)'s naming, with density,
  temperature and velocity grids.
- **A preview in the views** while the solver runs.
- **Rendering** through moya's volumes, with the velocity grid for motion blur.

## Decisions

- **How the editor simulates smoke**: PhysX Flow 2, a BSD-licensed GPU solver with a Vulkan back
  end, or a solver of moya's own. The survey has no more on it than PhysX Flow 2's licence and
  back end.

## Done when

Steam from a street vent parts around the robot as it passes, caches as OpenVDB, and renders in
moya.
