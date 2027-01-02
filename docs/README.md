# Documentation

The documents here describe the tree as it is now. Each one is written for one kind of reader,
so start from the section that matches what you are doing.

## Using the editor and moya

For anyone modelling with the editor or rendering with moya, rather than changing them. Each
manual starts with a tutorial, then has a guide for each task and a reference. Its first page
says which kind each page is.

| Document | Covers |
|---|---|
| [manual/Install.md](manual/Install.md) | Installing a release on Windows, Linux or macOS, where the apps keep your files, and building from source |
| [manual/editor/](manual/editor/README.md) | Modelling, the scene, rigging characters, cut-out figures, animating, rendering, projects, the workspace, the menus and the key bindings |
| [manual/moya/](manual/moya/README.md) | Rendering a RIB scene or a USD file by path tracing, from the command line or in Blender: materials, shaders written in OSL, lights, displacement, the camera, output and quality, the command line and RIB |

## Working in this repository

For anyone building, testing or changing the tree.

| Document | Covers |
|---|---|
| [contributing/](contributing/README.md) | Getting started, building, dependencies, testing, linting, review and conventions |
| [../CONTRIBUTING.md](../CONTRIBUTING.md) | Where engine changes are made when you found the problem from another project |

## Writing an app against the api

For anyone using the libraries under `api/`, inside this tree or from another repository.

| Document | Covers |
|---|---|
| [api/README.md](api/README.md) | What each library is for, how they depend on each other, and a glossary |
| [api/UsingTheApi.md](api/UsingTheApi.md) | Starting a project in another repository and choosing libraries |
| [API reference](https://farrcraft.github.io/vertical3d/reference/) | Every public class and function of the libraries, built from their headers |
| [api/engine/](api/engine/README.md) | The app lifecycle, the game loop, input, config files, settings, logging and audio |
| [api/rendering/](api/rendering/README.md) | Drawing: frames and passes, 2D and world primitives, meshes, lighting, capture |
| [api/ui/](api/ui/README.md) | Building a UI from documents or in immediate mode, themes, focus and input |
| [api/ECS.md](api/ECS.md) | The entity registry, shared components, interpolation, animation and particles |
| [api/Types.md](api/Types.md) | Geometry queries, random numbers, checked conversions, flags and transforms |
| [api/Cameras.md](api/Cameras.md) | The camera profile, its matrices and handedness, and the isometric orbit |
| [api/Models.md](api/Models.md) | `model::Model`, skeletons, and loading models and cut-out rigs from glTF |
| [api/Animation.md](api/Animation.md) | Clips, poses, curves, tracks, constraints, cut-out rigs and particle effects |
| [api/Curves.md](api/Curves.md) | Curves of four types, their evaluation, Bezier handles, and conversion to basis curves |
| [api/Grid.md](api/Grid.md) | Tile grids: movement, line of sight, terrain maps |
| [api/Assets.md](api/Assets.md) | The asset manager and loaders, loading on a worker, JSON documents, and writing files |
| [api/Images.md](api/Images.md) | Images, the texture atlas, and packing a sprite sheet |
| [api/Fonts.md](api/Fonts.md) | Typefaces, glyph atlases and text layout |
| [api/Database.md](api/Database.md) | SQLite connections, statements and transactions |
| [api/Interchange.md](api/Interchange.md) | Reading and writing a glTF file or a USD stage as a scene of nodes, meshes, skins, cut-out figures, cameras, lights and keys |
| [../examples/README.md](../examples/README.md) | The example projects |

## Changing the libraries themselves

For anyone working inside a library rather than using it.

| Document | Covers |
|---|---|
| [internals/](internals/README.md) | How `api/render/realtime` and `api/ui` work inside |
| [offline/](offline/README.md) | moya and `api/rib`: RIB, the scene, the path tracer, the film, materials, OSL, lights and output |

## The applications

| Document | Covers |
|---|---|
| [editor/](editor/README.md) | The `vertical3d` editor and `api/brep` |
| [Demos.md](Demos.md) | The five demos in `demos/`: pong, tetris, voxel, odyssey and diorama |
| [Imagetool.md](Imagetool.md) | `imagetool`, the command-line image tool |

## Related repositories

The documents here are the reference. These repositories use the editor and moya, or teach them.

| Repository | What it holds |
|---|---|
| [vertical3d-books](https://github.com/farrcraft/vertical3d-books) | Illustrated books that teach the editor and moya to artists, and the api libraries to game developers. They are in progress |
| [vertical3d-v1-reference-project](https://github.com/farrcraft/vertical3d-v1-reference-project) | A short animated film, in progress, made with the editor and moya. It sets the features version 1 needs and shows them working in a real production |
| [vertical3d-v1-reference-game](https://github.com/farrcraft/vertical3d-v1-reference-game) | A small game in the film's world, planned and not started. It sets the features the engine and the realtime renderer need for version 1, and is to show them working together |

## The project record

Why things are as they are, and what is planned. These are background reading, not a guide to
how the code works. They are not on the documentation site, and a link to one goes to GitHub.

| Document | Covers |
|---|---|
| [sdlc.md](sdlc.md) | How work moves through the repository: plans, decisions, verification |
| [adr/](adr/README.md) | Architecture decision records: what was decided, what was rejected, and why |
| [plans/](plans/README.md) | Work spanning several phases, open and completed |
| [roadmap/](roadmap/README.md) | What an area nobody has started would need |
| [audits/](audits/README.md) | The only record of the deleted legacy trees |
| [TODO.md](TODO.md) | Open work that has no plan |
