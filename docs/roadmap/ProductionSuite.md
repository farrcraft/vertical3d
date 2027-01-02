# Production Suite: From Script to Screen

What Vertical|3D needs to carry a short film from its first storyboard to its final master, and
in what order. It covers the editor, moya, the processes around them, the libraries they share,
and the outside tools the suite works with. It is written for whoever decides what the
production half of the tree works on next.

This roadmap is the index for that half. [MoyaRebuild.md](MoyaRebuild.md) is part of it, and
keeps its own order. The work is divided into [milestones](#the-milestones), each the size of
one plan, with the decisions that gate it and a check that says when it is done.
[ProductionSuiteSurvey.md](ProductionSuiteSurvey.md) holds the survey of established tools that
the decisions and the milestones are drawn from.

## Glossary

- **DCC**: a digital content creation application, such as the editor, in which an artist builds
  scenes.
- **Composition**: building one scene from several files, each referenced rather than copied,
  with local changes layered over what a reference holds.
- **Override**: a local change to a value that a referenced file holds. The referenced file is
  not changed.
- **Publish**: freezing a numbered version of an asset or a shot, so that other work can depend
  on it.
- **Resolver**: the code that turns a reference to an asset and a version into a file to read.
- **Lookdev**: look development, the work of giving an asset its materials and textures.
- **Layout**: placing assets, cameras and timing for each shot of a sequence.
- **Previz**: a quick realtime render of layout, used to judge cameras and timing.
- **Playblast**: a movie of a shot recorded from a viewport.
- **Filmback**: the size of a camera's sensor, which with the focal length sets the field of view.
- **UDIM**: a numbering of texture tiles, so one surface can use many texture images.
- **Deformer**: an operation that moves a mesh's points, such as a skin or a lattice.
- **Dependency graph**: a graph of nodes in which a node's output is computed from its inputs, and
  recomputed only when an input changes.
- **AOV, LPE**: as [MoyaRebuild.md](MoyaRebuild.md#glossary) defines them.
- **OTIO**: OpenTimelineIO, a file format and library for an edit: its tracks, clips and timing.
- **OpenJD**: Open Job Description, a file format for render jobs that a farm runs.
- **Flipbook**: a player for a sequence of rendered frames, at speed and through a colour
  transform.
- **Slap comp**: a quick composite of a render still in progress, used to judge the render in
  its final form.
- **Deep image**: an image that keeps every sample's depth at each pixel, so renders can be
  combined after the fact without mattes.

## Two halves that stand alone

Vertical|3D has two halves.

- **Games.** The api libraries and the realtime engine. Games outside this tree and the demos
  inside it prove them.
- **Production.** Modelling, animation, offline rendering and finishing, for pictures and video
  of cinematic quality. A reference production proves them: a short animated film in a rainy,
  neon-lit street, with a cat, a hovering service robot, and a night that turns to dawn.

The halves meet in the editor. An artist models an asset once, and it goes to a game as glTF or
to a film through moya. Each half stays usable without the other:

- moya and the production libraries need no Vulkan and no SDL.
- A game needs neither moya nor the editor at run time.
- A material, a skin and a mesh authored in the editor reach both halves in one form.

## Where the editor stands

The editor is a capable layout and keyframe tool over simple polygon modelling. It has these
parts:

| Area | Built |
|---|---|
| Modelling | Cube, plane, cylinder and cone. Extrude, inset, split face, split edge and merge. Vertex, edge and face selection with manipulators |
| Curves | Poly, Bezier, Catmull-Rom and NURBS curve items, with points and handles edited in the views |
| Scene | Meshes, curves, cameras, point, distant and spot lights, groups, lattices, joints and cut-out figures, in a hierarchy. Hide, show and isolate |
| Rigging | Joints and skins, with automatic weights and a weight brush. Blend shapes, a lattice and a wrap, in an ordered stack on each mesh |
| Animation | Scalar curves on transforms, lens, emission, deformers' numbers and lattice points. A timeline, a graph editor and auto key. Frames evaluated on several threads and kept for playback |
| Materials | OpenPBR materials with textures and MaterialX patterns, on items and faces, edited in the Shading workspace. Texture sets read by presets |
| Files | A project directory with a SQLite scene document, autosave and migration. glTF and USD import and export, with materials, skins and blend shapes. RIB export |
| Rendering | Interactive renders through moya's scene interface, and batches of frames through `moya.exe` |
| Scripting | TypeScript on QuickJS against every named command, with a console and a journal |
| Interface | Tiled areas, workspaces, command search, themes and display scaling |

The source is layered with no cycles, and every action is a named command with undo. That gives
scripting, a headless mode and pipeline tools one surface to call. The scene document migrates
between versions. moya's retained scene interface keeps interactive rendering cheap.

### What shapes the next work

Three gaps in the editor's design shape everything below. Each is structural rather than a
missing command.

1. **A project holds one scene and refers to nothing.** A film shares each asset across many
   shots, and each shot changes some of it locally. The editor can only import a copy. This
   blocks every stage after asset building.
2. **Nothing drives an item but its parent, its keys and its deformers.** The editor evaluates a
   graph between items, and rigs bend by it. It has no constraint, IK or driver, and no clip above
   its keys. `api/animation` has constraints and clips for games.
3. **The viewports draw their own shaded pass.** It shows a material's base colour and nothing else
   of it. The realtime renderer has lit, shadowed and skinned passes. A view that used them would
   show the materials a game sees, and would serve as previz.

## The pipeline, stage by stage

The reference production follows the usual order of a film. This table says what each stage
needs, where it is done, what exists, and which milestones build it. The survey's
[pipeline around the suite](ProductionSuiteSurvey.md#the-pipeline-around-the-suite) says why
each stage outside the suite stays outside.

| Stage | Needs | Done in | Exists | Milestones |
|---|---|---|---|---|
| Concept, script | Text, pictures, a beat sheet | Outside tools | Nothing needed | None |
| Storyboards | Panels with notes, numbered by shot | Outside tools, read as OTIO. Rough boards drawn over the scene in the editor | Nothing | [M19](production/m19-Boards.md) |
| Animatic | Panels timed against scratch audio, as an edit | Outside tools, read as OTIO | Nothing | [M19](production/m19-Boards.md) |
| Asset modelling | Subdivision modelling, UVs, instancing | Editor | Polygon modelling, with UVs, normals, colours and creases | [M1](completed/m01-MeshAttributesAndExport.md), [M4](production/m04-UvsAndSubdivision.md), [M11](production/m11-ScenesAtScale.md), [M21](production/m21-Generators.md) |
| Sculpting | Detail beyond what subdivision gives | Outside tools, imported. In the editor is open | glTF and USD import | [M1](completed/m01-MeshAttributesAndExport.md) carries the detail in |
| Lookdev | OpenPBR materials, textures, UDIMs, a lookdev light rig | Editor, moya | Materials with textures and patterns in the editor, and moya's OpenPBR BSDF and MaterialX graphs. No lookdev light rig | [M2](completed/m02-Materials.md), [M3](production/m03-OneLookInBothRenderers.md), [M4](production/m04-UvsAndSubdivision.md) |
| Texture painting | Painted texture sets | Outside tools, imported. In the editor is open | Texture sets read in by presets | [M2](completed/m02-Materials.md) reads them in |
| Rigging | Joints, skins, constraints, IK, deformers | Editor | Joints, skins with weight painting, blend shapes, a lattice and a wrap. No constraints or IK | [M6](completed/m06-EvaluationAndDeformers.md), [M7](completed/m07-JointsAndSkins.md), [M8](production/m08-ConstraintsIkAndClips.md) |
| Grooming | Hair curves on a surface | Outside tools first, then the editor | Curve items. moya's hair BSDF | [M12](production/m12-Caches.md), [M14](production/m14-Grooming.md) |
| Layout, previz | Shots that reference published assets, physical cameras, a realtime view | Editor | Cameras, keys | [M5](production/m05-ShotsFromSharedAssets.md), [M9](production/m09-Layout.md), [M3](production/m03-OneLookInBothRenderers.md) |
| Animation | Rigs posed and keyed, clips | Editor | Keys on joints, on every item's transform and on deformers. No clips | [M8](production/m08-ConstraintsIkAndClips.md) |
| FX | Particles, rain, volumes, caches | Editor, and outside tools for large simulations | moya's volumes | [M12](production/m12-Caches.md), [M13](production/m13-ParticlesAndRain.md), [M15](production/m15-SmokeAndSteam.md) |
| Lighting | Many lights, light linking, a dome, time of day | Editor, moya | Three light types in the editor. Every UsdLux light, linking and IES in moya | [M10](production/m10-LightsAndTimeOfDay.md) |
| Rendering | A path tracer, AOVs, a denoiser, a farm | moya, an outside farm | A spectral path tracer with AOVs and a denoiser, on one machine | [M16](production/m16-FarmJobs.md) |
| Review | Frames played at speed through a colour transform | Outside players. Snapshots compared in the render view | One picture in the render view | [M17](production/m17-Review.md) |
| Compositing | AOVs and deep images combined | Slap comps in the editor. Final comps in outside compositors, or later the suite's own | moya's AOVs, light groups, Cryptomatte and deep EXR | [M18](production/m18-SlapCompsAndExr.md) |
| Editorial, delivery | Shots conformed to the edit, encoded masters | Outside tools, through OTIO | Nothing | [M9](production/m09-Layout.md) |
| Sound | Music, effects, the mix | Outside tools | Out of scope | None |

## The tools

The suite holds two applications and the processes around them.

| Tool | What it does | State |
|---|---|---|
| **vertical3d**, the editor | The DCC: modelling, lookdev, rigging, layout and previz, animation, FX, lighting and slap comps, each a workspace | Exists |
| **moya**, the renderer | The path tracer, as a library, a command line and a Hydra delegate. It also bakes textures | Exists. [MoyaRebuild.md](MoyaRebuild.md) holds its open sections |
| **The headless editor** | The editor with no window, run by scripts and by a farm | Exists, as `vertical3d-headless` |
| **imagetool** | Image conversion, sprite sheets, and the tiled, mipmapped textures moya reads | Exists |
| **A pipeline command line** | Publishes versions, resolves references, writes OpenJD jobs, and talks to a tracker | New, in [M5](production/m05-ShotsFromSharedAssets.md) |

The survey's [pipeline around the suite](ProductionSuiteSurvey.md#the-pipeline-around-the-suite)
says which stages stay outside the suite, which tools cover them, and why.

## Shared foundations

The tools share these libraries. Each is named by what it holds; the names are not decided.

| Library | Holds | Used by | Built in |
|---|---|---|---|
| Composition | References between documents, overrides, a resolver, and USD export of published assets | Editor, pipeline command line | M5 |
| Materials | OpenPBR 1.1 parameters as the stored material, and MaterialX graphs for patterns | Editor, moya, realtime renderer | M2, M3 |
| Images | EXR with layers and deep samples, and OpenColorIO, moved down from moya to `api/image` | moya, editor, imagetool | M2, M18 |
| Mesh attributes | UVs, normals, colours and creases on `api/brep` faces and corners | Editor, glTF and USD export, moya | M1 |
| Evaluation | A graph between items and a stack of deformers on each, cached by time | Editor | M6 |
| Skins | Joints, weights, blend shapes and clips, shared with `api/animation` | Editor, games | M7 |
| Caches | Points, curves and volumes over time, read from Alembic and OpenVDB | Editor, moya | M12 |
| Pipeline | Sequences, shots, assets, versions and publishes | Every tool | M5 |
| Timeline | An OTIO edit, read and written through OTIO's C++ library | Editor, pipeline command line | M9 |

## Decisions it needs

Each of these is an ADR, written before the milestone it gates starts. The last column says where
the [survey](ProductionSuiteSurvey.md) points, where it has evidence.

| Decision | Gates | Where the survey points |
|---|---|---|
| **How a mesh stores its attributes**: fixed fields on faces and corners, or named layers of any type | M1 | Not surveyed |
| **How a scene is composed**: references and overrides in the editor's document, or USD layers as the document | M5. Drafted before M2, because a material is the first record an asset publishes | References and overrides in the editor's document. No USD editor gets undo from USD, and translating DCCs lose data on the round trip. USD stays the format a published asset is written in |
| **What a material is**: OpenPBR's parameters stored directly, or a MaterialX graph for every material | M2 | Painter's texture sets and glTF's extensions both map onto the parameters |
| **How the realtime renderer evaluates a material**: shaders generated by MaterialX through Slang or Vulkan GLSL, or a fixed lit shader that reads OpenPBR's parameters | M3 | Either way, the lobes it drops are written down and tested |
| **Where an asset's versions live**: files on disk named by convention, a tracker reached through OpenAssetIO, or both behind one resolver | M5 | Both behind one resolver shaped like OpenAssetIO's, with a manager of the suite's own over the project directory |
| **How the editor evaluates**: a full dependency graph, a stack of modifiers on each item, or a graph between items and a stack on each | M6 | Decided by [ADR-0331](../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md): the hybrid. Each evaluator declares its inputs, results are cached by time, and evaluation never writes to the document |
| **Where the editor's skins live**: `api/animation`'s skeletons and skins, extended, or records of the editor's own translated on export | M7 | Decided by [ADR-0332](../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md): the editor's own records, translated |
| **What the suite writes for outside tools**: one ADR for each interchange, fixing its formats and naming | glTF and USD: M1. OTIO: M9 and M19. OpenJD: M16. EXR channel names and Cryptomatte: M18. Alembic and OpenVDB: M12 | Each format as the open tools in the survey read it |
| **Where generators run**, before the deformers, after them or both, **and how a made part names its source** | M21 | Not surveyed |
| **How the editor simulates smoke**: PhysX Flow 2, or a solver of moya's own | M15 | Not surveyed beyond PhysX Flow 2's licence and Vulkan back end |
| **How a sequence is denoised without flicker**: a temporal denoiser of moya's own, or OIDN's once it is released | M17 | OIDN denoises one frame at a time, and RenderMan ships a temporal denoiser |
| **Whether the suite grows a final compositor** | No milestone. Deciding for it adds one | A compositor for final frames would fill the one gap no open, maintained tool covers: deep images. Slap comps in M18 are not in question |
| **Whether painting and sculpting come into the editor** | No milestone. Deciding for either adds one | Both work on the scene, and their open, portable tools are Blender's and a painter with paid binaries. Painter, Mari and ZBrush work at a scale and depth of their own |

## The milestones

Each milestone is a document of its own in `production/`, and each is one plan's worth of work.
A milestone document says what exists in the tree for it and what it builds. It names the
decisions that gate it and the milestones it needs. It ends with a check against the reference
production that says when it is done. When a milestone starts, it gets a plan in
[plans/](../plans/), and its document and this table link it.

| # | Milestone | What it builds | Gated by | Needs |
|---|---|---|---|---|
| M1 | [Mesh attributes and export](completed/m01-MeshAttributesAndExport.md), done by [MeshAttributesAndExport](../plans/completed/MeshAttributesAndExport.md) | UVs, normals, colours and creases on a mesh; glTF and USD export | How a mesh stores its attributes; glTF and USD | Nothing |
| M2 | [Materials](completed/m02-Materials.md), done by [Materials](../plans/completed/Materials.md), checked on a texture set Blender bakes in the names of Painter's OpenPBR preset | OpenPBR records, the Shading workspace, texture sets, materials in moya | What a material is; composition, drafted | M1 |
| M3 | [One look in both renderers](production/m03-OneLookInBothRenderers.md) | The viewports on the lit passes, held to moya by a test | Realtime material evaluation | M2 |
| M4 | [UVs and subdivision](production/m04-UvsAndSubdivision.md) | xatlas unwrap, a UV view, UDIMs, subdivision surfaces | Nothing | M1 |
| M5 | [Shots from shared assets](production/m05-ShotsFromSharedAssets.md) | References, overrides, publishing, a resolver, the pipeline command line | Composition; where versions live | M2 |
| M6 | [Evaluation and deformers](completed/m06-EvaluationAndDeformers.md), done by [EvaluationAndDeformers](../plans/completed/EvaluationAndDeformers.md) | An evaluator between items, a deformer stack, lattice, blend shapes, wrap | How the editor evaluates | M1 |
| M7 | [Joints and skins](completed/m07-JointsAndSkins.md), started by [JointsAndSkins](../plans/completed/JointsAndSkins.md) | Joints, skins, weight painting, glTF skins and UsdSkel | Nothing | M6 |
| M8 | [Constraints, IK and clips](production/m08-ConstraintsIkAndClips.md), started by [ConstraintsAndClips](../plans/ConstraintsAndClips.md) | IK, constraints, drivers, FK and IK, clips, baked glTF animations | Nothing | M7 |
| M9 | [Layout](production/m09-Layout.md) | Physical cameras, sequences and shots, OTIO, plates, audio, playblasts | OTIO | M5 |
| M10 | [Lights and time of day](production/m10-LightsAndTimeOfDay.md) | Area, dome and mesh lights, linking, IES, a sky and a sun | Nothing | M2 |
| M11 | [Scenes at scale](production/m11-ScenesAtScale.md) | A point instancer, scattering, 50,000 instances at interactive rates | Nothing | M5 |
| M12 | [Caches](production/m12-Caches.md) | Alembic curves and OpenVDB sequences read in, motion blur from the editor | Alembic and OpenVDB | Nothing |
| M13 | [Particles and rain](production/m13-ParticlesAndRain.md) | Emitters on a fixed step, particle caches, rain, wet surfaces | Nothing | M6, M12 |
| M14 | [Grooming](production/m14-Grooming.md) | Guides, interpolated hair, clumping and noise on a deforming surface | Nothing | M7, M12 |
| M15 | [Smoke and steam](production/m15-SmokeAndSteam.md) | A solver with colliders, cached as OpenVDB | How the editor simulates smoke | M6, M12 |
| M16 | [Farm jobs](production/m16-FarmJobs.md) | OpenJD jobs, a local runner, OpenCue, frames identical across machines | OpenJD | Nothing; M5 for the pipeline command line |
| M17 | [Review](production/m17-Review.md) | Movies and OTIO for players, snapshots, flicker-free denoising | OTIO; temporal denoising | M9 |
| M18 | [Slap comps and EXR for compositors](production/m18-SlapCompsAndExr.md) | A comp graph over the live render, every channel shown, EXR named for compositors | EXR names and Cryptomatte | Nothing |
| M19 | [Boards](production/m19-Boards.md) | An animatic's OTIO, panels as plates, drawing over the scene | OTIO | M9 |
| M20 | [Baking, levels of detail and collision](production/m20-BakingLodsAndCollision.md) | Maps baked by moya, levels of detail, collision shapes for games | Nothing | M4, M7 |
| M21 | [Generators](production/m21-Generators.md) | A mirror, an array, a boolean, a bevel and a shell held live on a mesh, with picking and materials through each part's source | Where generators run; how a made part names its source | M6 |

## The order

M1 comes first. Every later stage renders materials, and the games half needs its export. M2
follows, and M5 after it, because a production of more than one shot cannot be organised without
shared assets. M3 and M4 run beside M5.

M6 needs only M1, so the characters can run beside the look. M9 and M11 need M5. M10 needs only
M2. The effects build on M12's caches, and grooming and simulation need M6 or M7 as well. M12,
M16 and M18 need nothing, because moya already renders volumes, curves, AOVs and light groups.
M20 follows M4 and M7. M21 needs M6.

```
M1 Attributes, export ──┬──> M2 Materials ──┬──> M3 One look in both renderers
                        │                   ├──> M10 Lights, time of day
                        │                   └──> M5 Shared assets ──┬──> M11 Scale
                        │                                           └──> M9 Layout ──┬──> M17 Review
                        │                                                            └──> M19 Boards
                        ├──> M4 UVs, subdivision ─────────────────────> M20 Game assets (after M7)
                        └──> M6 Evaluation ──┬──> M7 Skins ──> M8 IK, clips
                                             └──> M21 Generators

M12 Caches ──┬──> M13 Rain (after M6)
             ├──> M15 Smoke (after M6)
             └──> M14 Grooming (after M7)

M16 Farm jobs (its pipeline jobs after M5)        M18 Slap comps, EXR
```
