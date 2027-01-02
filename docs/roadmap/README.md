# Roadmaps

This directory holds roadmaps: descriptions of what a feature area needs, and in what order.
It is for anyone deciding what to work on next.

A roadmap covers an area nobody has started. It answers "if someone picked this up tomorrow,
where would they start?", and it is written while the relevant code is still fresh in someone's
mind.

## How a roadmap relates to a plan

A [plan](../plans/) is work that has been started. It has steps, state notes kept current as
work lands, and an end, after which it moves to [plans/completed/](../plans/completed/). A
roadmap has none of these. It is not a schedule and it has no dates.

- **When a section of a roadmap is started, that section gets a plan**, and the roadmap links to
  it.
- **When the plans have done everything a roadmap asked for**, or the rest is recorded elsewhere,
  the roadmap moves to [completed/](completed/). It stays there as the reasoning the plans were
  drafted from.

## Rules

- **An open roadmap describes the tree as it is.** Update it when the code it describes changes.
  A completed roadmap is a frozen record, and is never updated.
- **A roadmap does not record decisions.** It may say that a decision is needed and what depends
  on it. The decision itself goes in an ADR in [adr/](../adr/).
- **A roadmap large enough to need it keeps each milestone in a document of its own**, in a
  directory named for the roadmap, and indexes them. Each milestone document says what exists,
  what it builds, the decisions that gate it, what it needs, and when it is done.
- **A survey beside a roadmap describes outside tools, not the tree.** Its facts are dated, and
  it is not updated when the code changes. It moves to [completed/](completed/) with its roadmap.
- **A roadmap is not [TODO.md](../TODO.md).** TODO.md lists independent loose ends. A roadmap
  exists because the order of its items matters.

[sdlc.md](../sdlc.md) describes how roadmaps fit with plans, ADRs and TODO.md.

## Open roadmaps

[ReleaseTargets.md](ReleaseTargets.md) says which plans and milestones each release aims for, across
all of these, and what 1.0.0 needs.

| Roadmap | What it covers |
|---|---|
| [CutOutAuthoring.md](CutOutAuthoring.md) | Cut-out rigs made in the editor with no other tool: rigs in the scene, layered images in, meshes traced from images, weights, the keys a rig needs with a dopesheet and onion skin, constraints solved live, a preview that plays as a game does, and rigs exported with a packed atlas. Eight milestones in order, each a document in `cutout/` |
| [GamePlay.md](GamePlay.md) | What a third-person game needs beyond drawing: collision shapes and the questions asked of them, a character that moves through a solid world, and gamepads. Three milestones, all in one document |
| [MoyaRebuild.md](MoyaRebuild.md) | moya rebuilt as a spectral path tracer: a kernel source for every device, a retained scene interface, its own BVH, a BSDF library fed by MaterialX, physically based lights, compositing output, volumes, HIP and OptiX back ends, Hydra and OSL |
| [ProductionSuite.md](ProductionSuite.md) | Vertical\|3D from storyboard to master: the editor's gaps, the tools of the suite, the libraries they share, the decisions it needs, and twenty-one milestones in order, each a document in `production/`. [ProductionSuiteSurvey.md](ProductionSuiteSurvey.md) holds the survey of established tools it is drawn from |
| [RealtimeRendering.md](RealtimeRendering.md) | A physically based scene in realtime, for the reference game: light above white with a tone map, mipmaps, physically based materials with M3, many local lights, environment light, glow, anti-aliasing, reflections, fog and culling. Ten milestones in order, each a document in `realtime/` |

## Completed roadmaps

| Roadmap | What it covered | Done by |
|---|---|---|
| [rt01-LightAboveWhite.md](completed/rt01-LightAboveWhite.md) | Milestone 1 of [RealtimeRendering.md](RealtimeRendering.md): a lit scene that keeps light above white, an exposure, and a tone map that agrees with moya's display transform | [LightAboveWhite](../plans/completed/LightAboveWhite.md), 2026-12-31 |
| [co04-Weights.md](completed/co04-Weights.md) | Milestone 4 of [CutOutAuthoring.md](CutOutAuthoring.md): a figure's mesh weighed by its shape, painted in the views over its image, and welded to the meshes it meets | [FigureWeights](../plans/completed/FigureWeights.md), 2027-01-01 |
| [co03-MeshesFromImages.md](completed/co03-MeshesFromImages.md) | Milestone 3 of [CutOutAuthoring.md](CutOutAuthoring.md): a region traced into a mesh, its points and edges edited in the views, and linked meshes | [MeshesFromImages](../plans/completed/MeshesFromImages.md), 2026-12-31 |
| [co02-ImagesIn.md](completed/co02-ImagesIn.md) | Milestone 2 of [CutOutAuthoring.md](CutOutAuthoring.md): a layered PSD made into a figure, and read again after it is painted | [ImagesIn](../plans/completed/ImagesIn.md), 2026-12-31 |
| [co01-RigsInTheScene.md](completed/co01-RigsInTheScene.md) | Milestone 1 of [CutOutAuthoring.md](CutOutAuthoring.md): cut-out figures in the editor's scene, built from images, posed and keyed, drawn as the engine draws them, rendered by moya, and read from and written to glTF | [CutOutRigs](../plans/completed/CutOutRigs.md), 2026-12-29 |
| [m07-JointsAndSkins.md](completed/m07-JointsAndSkins.md) | Milestone 7 of [ProductionSuite.md](ProductionSuite.md): joints, skins and weight painting in the editor, glTF skins and UsdSkel both ways, and UsdSkel in moya | [JointsAndSkins](../plans/completed/JointsAndSkins.md), 2026-12-29 |
| [m06-EvaluationAndDeformers.md](completed/m06-EvaluationAndDeformers.md) | Milestone 6 of [ProductionSuite.md](ProductionSuite.md): an evaluator that computes one item from others, a stack of deformers on each mesh, blend shapes, a lattice and a wrap, and deformed meshes in every view, render and export | [EvaluationAndDeformers](../plans/completed/EvaluationAndDeformers.md), 2026-12-29 |
| [m02-Materials.md](completed/m02-Materials.md) | Milestone 2 of [ProductionSuite.md](ProductionSuite.md): OpenPBR materials on items and faces, edited in the Shading workspace, read from texture sets, rendered by moya, and carried through glTF and USD | [Materials](../plans/completed/Materials.md), 2026-12-23 |
| [m01-MeshAttributesAndExport.md](completed/m01-MeshAttributesAndExport.md) | Milestone 1 of [ProductionSuite.md](ProductionSuite.md): UVs, normals, colours and creases on a mesh, kept by every operation, saved, imported and rendered, and the editor's scene exported as glTF and USD | [MeshAttributesAndExport](../plans/completed/MeshAttributesAndExport.md), 2026-12-20 |
| [EditorScripting.md](completed/EditorScripting.md) | Scenes a script can finish: a rotation order for each item, shared meshes in a scene document, commands to place an item and set a key's interpolation, a headless mode, and batches in parallel | [EditorScripting](../plans/completed/EditorScripting.md), 2026-12-09 |
| [Releases.md](completed/Releases.md) | Versioned releases of the apps: running from an install, a version in every app, install rules, a changelog and a release workflow, a Windows installer, the apps on Linux, and a Flatpak | [Releases](../plans/completed/Releases.md), 2026-11-06 |
| [EditorModelling.md](completed/EditorModelling.md) | The editor: a dirty flag, multiple selection, modelling operations, the fixed views and resizable panes. The other menu command groups are in [TODO.md](../TODO.md#editor) | [EditorModelling](../plans/completed/EditorModelling.md), 2026-10-24 |
| [OfflineShading.md](completed/OfflineShading.md) | The remaining RenderMan features: verified transformations, an acceleration structure, area lights, reyes opacity, displacement and bump mapping. | [OfflineShading](../plans/completed/OfflineShading.md), 2026-10-18 |
| [LitScenesAtScale.md](completed/LitScenesAtScale.md) | Instanced lit and shadow draws, a grade authored for display, and a panned voice. | [LitScenesAtScale](../plans/completed/LitScenesAtScale.md), 2026-10-17 |
| [StreamingWorlds.md](completed/StreamingWorlds.md) | Loading while a game runs: a worker thread, uploads that do not drain the queue, regions, the movement filter and a shadow map that follows the camera. | [StreamingWorlds](../plans/completed/StreamingWorlds.md), 2026-10-16 |
| [OfflineRendering.md](completed/OfflineRendering.md) | Offline rendering: a RIB reader, a shading language, sampling through one film, recursive ray tracing, textures, and one ray tracer. | Three phase plans and [OfflineRenderingPhases4To6](../plans/completed/OfflineRenderingPhases4To6.md), 2026-09-05 to 2026-10-04 |
| [GameEngine.md](completed/GameEngine.md) | The realtime api, made suitable for games rather than demos. It indexes the seven milestones below | The seven plans below, 2026-10-03 to 2026-10-04 |
| [m7-ShellAndShipping.md](completed/m7-ShellAndShipping.md) | Milestone 7: strips that respect `pickable()`, held commands, relative mouse mode, document migration, one shared screen for the UI renderers, a canvas with its own coordinate space, wrapping text boxes, a file chooser, pass timings and a slider. Asynchronous loading is done by [StreamingWorlds](../plans/completed/StreamingWorlds.md) | [ShellAndShipping](../plans/completed/ShellAndShipping.md), 2026-10-04 |
| [m6-Effects.md](completed/m6-Effects.md) | Milestone 6: sprite clips, a seeded random source, particles on the fixed step, weather, a world tint, and a lit scene's colour over time. | [Effects](../plans/completed/Effects.md), 2026-10-04 |
| [m5-SkeletalAnimation.md](completed/m5-SkeletalAnimation.md) | Milestone 5: models in parts, skins and clips from glTF, playback on the fixed step, and skinning in both lit passes. | [SkeletalAnimation](../plans/completed/SkeletalAnimation.md), 2026-10-03 |
| [m4-LitScene.md](completed/m4-LitScene.md) | Milestone 4: images and samplers, models on the device, a lit pass, shadows and a post-processing chain. | [LitScene](../plans/completed/LitScene.md), 2026-10-03 |
| [m3-RenderableComponent.md](completed/m3-RenderableComponent.md) | Milestone 3: a transform component, a sprite component, and the function that draws them. The mesh component was built in [m4](completed/m4-LitScene.md) | [RenderableComponent](../plans/completed/RenderableComponent.md), 2026-10-03 |
| [m2-LargeWorlds.md](completed/m2-LargeWorlds.md) | Milestone 2: releasing a resource, ordering world quads, culling, and a grid built from a map picture. | [LargeWorlds](../plans/completed/LargeWorlds.md), 2026-10-03 |
| [m1-MotionAndQueries.md](completed/m1-MotionAndQueries.md) | Milestone 1: interpolation between steps, a ground pick, overlap tests, `Plane` and `Frustum`. The sprite clip was later built in [Effects](../plans/completed/Effects.md) | [MotionAndQueries](../plans/completed/MotionAndQueries.md), 2026-10-03 |
