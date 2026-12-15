# Plans

This directory holds the plans for larger pieces of work, open and finished. It is for anyone
who wants to know what is being worked on, or how a past piece of work was ordered.

A plan is written when a piece of work spans several phases or several apps, and the order of
the pieces matters. The question a plan answers is "what blocks what", not "what needs doing".
Smaller, independent items go in [TODO.md](../TODO.md) instead.

- **While a plan is open**, its state notes are kept current as each step lands.
- **When every step is closed**, the plan moves to [completed/](completed/). Any item it did
  not finish moves to [TODO.md](../TODO.md).
- **A completed plan stays in the repository.** It records why the work was ordered as it was.
  Its final "Outcome" section says what was delivered, what turned out differently from the
  plan, and what was left open.
- **A completed plan is frozen.** It is not updated when the code moves, and its links and line
  numbers are not repaired. It describes the tree as it stood when the plan closed.

[sdlc.md](../sdlc.md) describes how plans fit with ADRs, roadmaps and TODO.md.

## Open plans

| Plan | Area | What it delivers |
|---|---|---|
| [CiWorkflows](CiWorkflows.md) | CI, testing, security | Workflows that fit their time limits and tell a pull request of a failure within an hour: the cache within its size, moya's suite made cheaper and split, jobs split across runners, checks chosen by event, required checks, and the workflows audited by a security linter |
| [MeshAttributesAndExport](MeshAttributesAndExport.md) | Editor, brep, interchange | Production milestone 1: UVs, normals, colours and creases on a mesh, kept by every operation, saved, imported and rendered, and the editor's scene exported as glTF and USD by commands a script can run |
| [MoyaOptix](MoyaOptix.md) | Offline rendering, build | moya on NVIDIA GPUs: the HIP back end's schedule and texture pool shared by both GPUs, OptiX's traversal with moya's own primitives, the stages in an OptiX pipeline, a choice of GPU, and the GPU held to the CPU statistically |

## Completed plans

Newest first.

| Plan | Area | Closed | What it delivered |
|---|---|---|---|
| [MoyaGuiding](completed/MoyaGuiding.md) | Offline rendering | 2026-12-15 | Path guiding by a field moya trains and samples on every device, on surfaces and in media, with one picture on every run; caustics through glass marked as casters by manifold next event estimation, from every kind of light; dispersion from an index that varies with wavelength; each named in RIB and USD, edited while rendering, held to references and timed |
| [MoyaOsl](completed/MoyaOsl.md) | Offline rendering, build | 2026-12-13 | OSL in moya's materials: OSL built with LLVM from an overlay port, patterns beside MaterialX nodes in one network, closures as moya's BSDF with their light and media, textures through moya's cache, OSL named in RIB and USD and edited while rendering, the HIP device rendering without it, groups compiled for OptiX, and OSL held to MaterialX |
| [EditorScripting](completed/EditorScripting.md) | Editor, script, moya | 2026-12-09 | Scenes a script can finish: a rotation order for each item, shared geometry in the document and in renders, commands to place an item by value and set a key's interpolation, a headless run, and batches in parallel |
| [MoyaHydra](completed/MoyaHydra.md) | Offline rendering, build | 2026-12-07 | moya as a Hydra render delegate: OpenUSD's Hydra built without OpenGL, a USD stage's geometry, instances, materials, lights, volumes, cameras, motion and render settings read into moya's scene, edits taken while rendering, a USD file rendered from the command line, an add-on for Blender, and each USD scene held to its RIB file |
| [MoyaHip](completed/MoyaHip.md) | Offline rendering, build | 2026-12-03 | moya on AMD GPUs: HIP RT's traversal with moya's own primitives, the stages queued and sorted by material, textures on the device, denoising through OIDN's HIP device, a choice of device in moya.exe, RIB and the editor, one picture on every run, the GPU held to the CPU statistically, and the back end compiled in CI on Windows and Linux |
| [IterationSpeed](completed/IterationSpeed.md) | Build, tests, gates, process | 2026-12-02 | A shorter loop from an edit to a checked change: moya's suite in minutes in Debug, a fails-first build kept between runs, builds and analysis of the targets a change is tested through, the gates run together from one hook, full links in place of the incremental links that failed, and the agent's working habits written down |
| [DesignDebt](completed/DesignDebt.md) | All of the tree | 2026-11-30 | The design review's defects fixed, each with a test that failed first or a reason none can; each rule it found copied by hand given one implementation; failures reported by one rule; the editor's largest classes split by job; one text stack; and the table of dependencies checked against the manifest |
| [HeaderBoundaries](completed/HeaderBoundaries.md) | Code, moya, rib, ui | 2026-11-23 | Public headers that include no internal one, with a gate that reports one that does; moya's RIB handler split into the parts of its reader that each do one job; and the session, the caches, the assembler, the lights and RIB's reader with their internal state behind one pointer each |
| [MoyaInteractive](completed/MoyaInteractive.md) | Offline rendering, editor | 2026-11-22 | Renders that take edits while they run: a session that keeps its structures across versions, passes that stop between tiles, pictures and denoised pictures as samples arrive, a render view that shows them in a channel of its own, a 3D view that shows moya's picture, and the time from an edit to a picture measured |
| [MoyaVolumes](completed/MoyaVolumes.md) | Offline rendering | 2026-11-20 | The rebuilt moya's volumes: homogeneous media and OpenVDB grids tracked at four wavelengths, nested media, random-walk subsurface, a hair BSDF on curves, volumetric lights, volumes in the compositing outputs, and all of it named in RIB |
| [MoyaRetirement](completed/MoyaRetirement.md) | Offline rendering, editor | 2026-11-16 | moya with one renderer: RIB's built-in shaders as materials and lights, moya.exe and the editor rendering through the path tracer, RIB as a library of its own, and the reyes hider, the ray hider and the shading language deleted |
| [MoyaCompositing](completed/MoyaCompositing.md) | Offline rendering | 2026-11-15 | The rebuilt moya's outputs for compositing: the scene's outputs in the render, alpha, values at the first hit, light path expressions, light groups, Cryptomatte, deep EXR and denoising through OIDN, all named in RIB |
| [MoyaMaterials](completed/MoyaMaterials.md) | Offline rendering | 2026-11-13 | The rebuilt moya's materials: a BSDF library arranged as OpenPBR Surface, MaterialX graphs compiled into a node program every device runs, a texture cache filtered by a ray's footprint, displacement and opacity from the material, and materials named in RIB |
| [MoyaPathTracer](completed/MoyaPathTracer.md) | Offline rendering | 2026-11-11 | The rebuilt moya's path tracer: the integrator's stages over a path state, next event estimation and MIS, every UsdLux light sampled by solid angle, a dome light, a light tree, light and shadow linking, IES profiles, RenderMan's lights from RIB, adaptive sampling, checkpoints, a statistical oracle and reference renders |
| [MoyaGeometry](completed/MoyaGeometry.md) | Offline rendering | 2026-11-09 | The rebuilt moya's ray traversal: a wide hierarchy over every primitive the scene names, with motion and nested instances, SIMD on the CPU, OpenSubdiv, tessellation and displacement, rebuilding what changed, a hit view and a benchmark |
| [MoyaScene](completed/MoyaScene.md) | Offline rendering, editor | 2026-11-07 | The rebuilt moya's retained scene: objects of declared kinds by handle, with samples over the shutter and versioned commits, read from RIB by a client and kept in step with the editor's |
| [MoyaFoundation](completed/MoyaFoundation.md) | Offline rendering, build | 2026-11-07 | The rebuilt moya's foundation: kernel code on a CPU device over oneTBB, sampled spectra and a fitted RGB-to-spectrum table, a ZSobol sampler, a film of AOVs that filters by importance sampling, EXR and 8-bit output, and colour management through OpenColorIO |
| [Releases](completed/Releases.md) | Engine, apps, build, CI, documents | 2026-11-06 | Vertical3D 0.1.0: apps that run from an install with a version in each, install rules, a changelog and a release workflow, a Windows installer, the whole tree on Linux, and a Flatpak |
| [DocsSite](completed/DocsSite.md) | Documents, CI, editor, moya | 2026-11-05 | A searchable site of the documents on GitHub Pages with a reference built from the headers, user manuals for the editor and moya, and pictures of the apps made by scripts |
| [EditorDesignSync](completed/EditorDesignSync.md) | Editor, UI, design | 2026-11-04 | The editor and its mockups in agreement: chosen tabs, tab strips, Properties headings, visibility flags, the timeline's transport, views through a scene camera, and the mockups redrawn where the editor chose |
| [ScriptTooling](completed/ScriptTooling.md) | Review gates, TypeScript, CI | 2026-11-03 | TypeScript type-checked through pinned npm tools, the review gates on shared modules and split by job with every rule tested, one output format, example editor scripts that run in a test, and a reference page for the gates |
| [EditorFinish](completed/EditorFinish.md) | Editor, UI, script | 2026-11-02 | The editor's views, headers, outliner, properties, status bar and notices as designed; a timeline, graph editor, console, render view and render settings as area editors; scripts in TypeScript on QuickJS against the editor's commands; and the Animation, Shading and Rendering workspaces |
| [TextStack](completed/TextStack.md) | Text, UI, realtime rendering, editor, demos | 2026-11-02 | Text shaped by OpenType's rules, laid out in lines in any direction, rasterized at its exact size on the pixel grid or drawn from its curves elsewhere, with effects, colour glyphs and variable fonts, held by the ui and games as one text object |
| [UiPolish](completed/UiPolish.md) | UI, shell, editor, demos | 2026-10-31 | A theme derived from a few colours, Inter at two weights, display scaling, shadows, transitions and tooltips; an editor of tiled areas holding editors as tabs, with a status bar and command search; and a titled game menu with settings and HUD text in each game's accent |
| [EditorScene](completed/EditorScene.md) | Editor, brep, curve, interchange, moya | 2026-10-27 | Cameras, lights, groups and curves in the scene, a SQLite project store with autosave, shaded views, glTF and USD import, rendering with moya, keyed playback, and curve points and handles edited through the manipulators |
| [Reshaping](completed/Reshaping.md) | All of the tree, documents | 2026-10-27 | `RenderContext` as a facade, an engine without Vulkan, an editor document layer, library boundaries redrawn, the demos in `demos/` with a lit one, and each reference fact in one place |
| [ScaleAndReach](completed/ScaleAndReach.md) | Realtime rendering, offline rendering, grid, audio, imagetool | 2026-10-25 | Cascaded shadows, uploads and texture requests that do not block, routes and sight across regions, a placed voice and placed events, sprite sheet packing, and ray hits shaded in batches |
| [SettingsAndPortability](completed/SettingsAndPortability.md) | Build, realtime rendering, audio, engine, event, UI | 2026-10-25 | Settings widgets and a text field in `Immediate`, a canvas segment, key bindings an app can read, reset and save, FMOD bus volume and pause, a requested present mode, wheel zoom and edge pan, a portability driver, and the platform-free libraries built with Clang on Linux |
| [Hardening](completed/Hardening.md) | moya, shading language, image, voxel, apps | 2026-10-24 | RI's C interface and the reyes hider following RI, `output`, `faceforward` and message passing as the shading language defines them, safe image writers, a voxel camera that turns correctly, and the known review findings fixed |
| [EditorModelling](completed/EditorModelling.md) | Editor, brep, ui, engine | 2026-10-24 | A dirty flag that asks before discarding work, selection sets and a rubber band, component moves, split, extrude, inset and merge with undo, fixed views and resizable panes |
| [OfflineShading](completed/OfflineShading.md) | Offline rendering, moya | 2026-10-18 | Rotations checked against the specification, a bounding volume hierarchy, derivatives under both hiders, area lights, reyes opacity, and displacement under both hiders |
| [ToolingDebt](completed/ToolingDebt.md) | All of the tree, tests | 2026-10-18 | The thirteen disabled clang-tidy checks enabled, a stronger frame test, a pipeline cache test, the glTF generators in TypeScript, and exact grade tests |
| [ReleaseHardening](completed/ReleaseHardening.md) | Engine, input, ui, assets, rendering, moya, apps | 2026-10-17 | UTF-8 paths, a minimised window that waits, a command registry every app's bindings are checked against, and the known review findings fixed |
| [LitScenesAtScale](completed/LitScenesAtScale.md) | Realtime rendering, audio, pong | 2026-10-17 | Lit objects in a storage buffer, instanced lit and shadow draws, a grade that reads its table as shown, and a panned voice |
| [Regrouping](completed/Regrouping.md) | Realtime rendering, image, UI, moya | 2026-10-16 | `render/realtime`, `image` and `libmoya` split into directories by purpose, every namespace in `api/` following its directory, and a sweep of libmoya's comments |
| [StreamingWorlds](completed/StreamingWorlds.md) | Assets, realtime rendering, grid, voxel, odyssey | 2026-10-16 | A worker thread for loading, mesh requests under an upload budget, uploads that do not drain the queue, grids placed as regions, odyssey as a world of two regions, and a shadow map fitted to the view |
| [RetconUpstream](completed/RetconUpstream.md) | Realtime rendering, UI, ECS, engine, audio | 2026-10-08 | Frame capture on `Engine3D`, four renderer seams a game on the other camera hand or an sRGB chain needs, five small helpers, and audio events behind an interface |
| [ReviewGates](completed/ReviewGates.md) | Process, CI | 2026-10-07 | A changeset reviews clean: a finding is what the change introduced, and four classes a tool can find are gated in CI |
| [ReviewFixes](completed/ReviewFixes.md) | All of `api/`, moya, pong, voxel, docs | 2026-10-05 | Fixed the findings of a code review of `feat/motion-and-queries`, each with a test that failed first, and recorded the four that were not defects |
| [DocumentationRefresh](completed/DocumentationRefresh.md) | Documentation | 2026-10-05 | Plain-language docs split by reader, ADRs renamed and rewritten with a qualification test, and comments that state their rules without citing ADRs |
| [ApiDesignDebt](completed/ApiDesignDebt.md) | All of `api/` | 2026-10-05 | Fixed the twelve defects found by the api design review, and gave each rule that was written in several places one implementation |
| [OfflineRenderingPhases4To6](completed/OfflineRenderingPhases4To6.md) | Offline rendering | 2026-10-04 | Seeded samples in a shared film, depth of field, motion blur, recursive ray tracing, and one ray tracer for both renderers |
| [ShellAndShipping](completed/ShellAndShipping.md) | UI, engine, apps | 2026-10-04 | Game engine milestone 7: one shared screen for the UI renderers, held commands, relative mouse, document migration, a file chooser, pass timings and a slider |
| [Effects](completed/Effects.md) | Realtime rendering, ECS | 2026-10-04 | Game engine milestone 6: sprite clips, a seeded random source, particles, weather, a world tint and a colour grade |
| [SkeletalAnimation](completed/SkeletalAnimation.md) | Models, animation | 2026-10-03 | Game engine milestone 5: models in parts, skins and clips from glTF, and skinning in both lit passes |
| [LitScene](completed/LitScene.md) | Realtime rendering | 2026-10-03 | Game engine milestone 4: images and samplers, a mesh registry, a lit pass, shadows and a post-processing chain |
| [RenderableComponent](completed/RenderableComponent.md) | ECS, realtime rendering | 2026-10-03 | Game engine milestone 3: a transform component, a sprite component and a function that draws every sprite |
| [LargeWorlds](completed/LargeWorlds.md) | Realtime rendering, grid | 2026-10-03 | Game engine milestone 2: releasable textures, ordered world quads, chunk culling in voxel, and a grid built from a map picture |
| [MotionAndQueries](completed/MotionAndQueries.md) | Types, ECS | 2026-10-03 | Game engine milestone 1: `Plane` and `Frustum` in `api/type`, ray and box queries, and interpolation between steps |
| [RealtimeGoldenImage](completed/RealtimeGoldenImage.md) | Testing | 2026-09-12 | Four device-test pictures compared byte for byte against committed reference images |
| [RenderTestsInCI](completed/RenderTestsInCI.md) | Testing, CI | 2026-09-12 | A device test suite for `api/render/realtime` that runs on a software Vulkan driver in CI |
| [OfflineRenderingPhase3](completed/OfflineRenderingPhase3.md) | Offline rendering | 2026-09-10 | A shading language, with surface and light shaders |
| [ApiOrganisation](completed/ApiOrganisation.md) | `api/` layout | 2026-09-08 | Includes named from the repository root, and six libraries reorganised into subdirectories |
| [EmbeddingSeams](completed/EmbeddingSeams.md) | Engine, UI, image, rendering | 2026-09-07 | Seven changes that let an app bring its own UI, renderer and `main` |
| [GameFoundations](completed/GameFoundations.md) | Files, rendering, UI, audio | 2026-09-07 | Atomic document writes, textured quads in world space, and the missing halves of `api/ui` and `api/audio` |
| [UiConsolidation](completed/UiConsolidation.md) | UI | 2026-09-07 | A restructured `api/ui` draw path, a style resolver, and three UI defects fixed |
| [UiFoundations](completed/UiFoundations.md) | UI, text | 2026-09-06 | Signed distance field text, menu input capture, a user settings path and a window size an app can set |
| [GameLoopFoundations](completed/GameLoopFoundations.md) | Engine | 2026-09-06 | A fixed simulation step, a window focus event, and the camera profile loader in `api/config` |
| [ExternalApiConsumption](completed/ExternalApiConsumption.md) | Build | 2026-09-05 | The `api/` libraries built as source inside another repository, shown by `examples/starter` |
| [OfflineRenderingPhase2](completed/OfflineRenderingPhase2.md) | Offline rendering | 2026-09-05 | One RIB reader shared by both renderers, and RIB export from the editor |
| [OfflineRenderingPhase1](completed/OfflineRenderingPhase1.md) | Offline rendering | 2026-09-05 | The shared `api/render/offline` library, and each renderer computing pixels from geometry |
| [Modernization](completed/Modernization.md) | Whole tree | 2026-09-04 | SDL3, Vulkan, the engine consolidation, the per-app ports, and the removal of the legacy trees |
