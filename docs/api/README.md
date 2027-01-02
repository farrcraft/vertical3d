# The api libraries

This page is for someone writing an application against the libraries under
[api/](../../api/). It lists what each library is for, shows how they depend on each other,
and says where to read next. It ends with a glossary of the terms the other api documents use.

- [The libraries](#the-libraries)
- [How they depend on each other](#how-they-depend-on-each-other)
- [Where to read next](#where-to-read-next)
- [Glossary](#glossary)

## The libraries

Each directory under `api/` is one library. Its CMake target is `v3dlib_<name>`, and a project
outside the tree links it as `v3d::<name>`. Its namespace follows its path, so `api/type/camera`
is `v3d::type::camera`. Seven libraries sit inside another library's directory: `asset_media` in
`api/asset/media`, `image_production` in `api/image/production`, `interchange_gltf`,
`interchange_rig` and `interchange_usd` in `api/interchange/gltf`, `api/interchange/rig` and
`api/interchange/usd`, and `material_materialx` and `material_textures` in
`api/material/materialx` and `api/material/textures`.

| Library | What it is for |
|---|---|
| [`animation`](../../api/animation/) | Skeletons, poses, animation clips, keyframe curves and the tracks particle effects follow. |
| [`asset`](../../api/asset/) | Finds files under a data directory and loads them through registered loaders. Holds the JSON and text loaders, the manifest an app lists its documents in, atomic file writes and document migration. |
| [`asset_media`](../../api/asset/media/) | The loaders for pictures (png, jpeg, tga, bmp) and glTF models, and sprite sheets. |
| [`audio`](../../api/audio/) | Sound playback over SDL3_mixer with a listener and placed voices, the loader for wav files, and FMOD Studio events when built with FMOD. |
| [`brep`](../../api/brep/) | Boundary representation meshes with half-edge topology and named attributes on their parts, which the editor models with, and flat areas cut into triangles. |
| [`colour`](../../api/colour/) | Colour spaces through OpenColorIO: a configuration, the spaces and displays it names, and the conversions between them. It is the one api library that links OpenColorIO. See [Colour.md](Colour.md). |
| [`curve`](../../api/curve/) | Curves of four types (poly, Bezier, Catmull-Rom and NURBS), their evaluation, and their conversion to the basis curves renderers take. See [Curves.md](Curves.md). |
| [`database`](../../api/database/) | A connection to a SQLite database, its statements and its transactions. See [Database.md](Database.md). |
| [`ecs`](../../api/ecs/) | Shared components and helpers over the EnTT entity registry, and the particle effects its emitter steps. |
| [`engine`](../../api/engine/) | The game engine: the app lifecycle, the main loop, config, input and settings, and the readers for the window and camera documents. It opens the window. |
| [`event`](../../api/event/) | Event types, key bindings, and the mapping from a key to a command. |
| [`font`](../../api/font/) | Rasterizes a typeface with FreeType into a texture atlas and lays out text. |
| [`grid`](../../api/grid/) | Tile boards: pathfinding, line of sight, terrain from a picture, and overlay geometry. |
| [`image`](../../api/image/) | Image readers and writers for png, jpeg, tga and bmp, cropping, comparison, the texture atlas, sprite sheet packing and tracing outlines. |
| [`image_production`](../../api/image/production/) | Images in the formats production tools exchange, among them EXR, TIFF, HDR and PSD, read and written with the colour space each file states. It is the one api library that links OpenImageIO. See [ProductionImages.md](ProductionImages.md). |
| [`input`](../../api/input/) | Keyboard and mouse devices, and the state of what is held and what changed this frame. |
| [`interchange`](../../api/interchange/) | Scenes in no format's terms: nodes, polygon meshes, materials, cameras, lights, curves and keys. It opens every glTF file the api reads. See [Interchange.md](Interchange.md). |
| [`interchange_gltf`](../../api/interchange/gltf/) | Scenes read from and written to glTF, with the materials a file holds translated onto OpenPBR. |
| [`interchange_rig`](../../api/interchange/rig/) | The engine's glTF extension, `V3D_rig`, read into cut-out rigs with their clips, and into the events and constraints of a model. It writes rigs too. |
| [`interchange_usd`](../../api/interchange/usd/) | Scenes read from and written to USD, with the materials a stage holds translated onto OpenPBR. It is the one library that links OpenUSD. |
| [`log`](../../api/log/) | The process log, a thin wrapper over spdlog. |
| [`material`](../../api/material/) | Materials as plain data: OpenPBR Surface's inputs, each a constant, a texture, a mesh attribute or a pattern's output, and OpenPBR's table of inputs. See [Materials.md](Materials.md). |
| [`material_materialx`](../../api/material/materialx/) | Materials written to and read from MaterialX documents, checked against MaterialX's definitions, and other surfaces translated onto OpenPBR. It is the one api library that links MaterialX. |
| [`material_textures`](../../api/material/textures/) | Texture sets, the images a painter writes for one surface, read into a material and written from one by presets that say how the files are named and packed. |
| [`model`](../../api/model/) | The geometry, materials, skeleton, clips and events a model file gives. |
| [`render`](../../api/render/) | The Vulkan realtime renderer: the surface it presents to, frames, passes, draw items, canvases, sprites, meshes and lighting. |
| [`rib`](../../api/rib/) | RIB, the RenderMan Interface Bytestream: its reader, writer and recorder, and the requests a handler takes. moya reads it and the editor writes it. It uses no Vulkan and no SDL. |
| [`script`](../../api/script/) | TypeScript run on QuickJS: a runtime that strips a script's types and runs it, with the functions a host binds into it. See [Scripting.md](Scripting.md). |
| [`shell`](../../api/shell/) | What every app builds around its own code: the ui and its document, the screen, the pause menu and the statistics overlay. See [engine/Shell.md](engine/Shell.md). |
| [`type`](../../api/type/) | Value types and maths: cameras, geometry queries, transforms and random numbers. |
| [`ui`](../../api/ui/) | The user interface: components, layout, themes, an immediate-mode layer, and the shell every game shares. |
| [`version`](../../api/version/) | The tree's version: the numbers of the release it builds toward, and the text a user is shown. |
| [`window`](../../api/window/) | The OS window and its platform calls: size, focus, full screen, text input and the mouse. It uses no graphics API. See [engine/Window.md](engine/Window.md). |

## How they depend on each other

Each library links the libraries and packages it uses, so an app names only the `v3d::`
targets it calls into. The table below states the dependency manifest in
[cmake/v3dApiLibraries.cmake](../../cmake/v3dApiLibraries.cmake), and each row comes after the
rows of the libraries it links. Every library also links Boost.

| Library | Api libraries it links | Third-party packages |
|---|---|---|
| `log` | none | spdlog |
| `version` | none | (Boost only) |
| `type` | none | glm |
| `curve` | type | glm |
| `animation` | curve, type | glm |
| `grid` | type | glm |
| `image` | log, type | libpng, libjpeg, NanoSVG, glm |
| `asset` | log, type | (Boost only) |
| `event` | log, asset, type | glm, EnTT |
| `database` | none | SQLite |
| `ecs` | animation, type | glm, EnTT |
| `brep` | type | CDT, glm |
| `colour` | type | **OpenColorIO**, glm |
| `image_production` | colour, image, type | **OpenImageIO**, zlib, glm |
| `model` | animation | glm |
| `font` | log, image, type | FreeType, HarfBuzz, ICU, ThorVG, glm |
| `input` | event, type | **SDL3**, glm, EnTT |
| `material` | none | glm |
| `material_materialx` | material, type | **MaterialX**, glm |
| `interchange` | animation, asset, curve, material, type | cgltf, glm |
| `interchange_rig` | animation, interchange, type | cgltf, glm |
| `interchange_gltf` | animation, asset, brep, interchange, interchange_rig, material, material_materialx, type | cgltf, glm |
| `interchange_usd` | asset, interchange, curve, material, material_materialx, type | **OpenUSD**, glm |
| `material_textures` | asset, colour, image, image_production, material, type | glm |
| `asset_media` | log, animation, asset, image, interchange, interchange_rig, model, type | cgltf, glm |
| `audio` | log, event, asset, type | **SDL3_mixer**, EnTT, glm |
| `rib` | log, type | glm |
| `script` | type | QuickJS-ng |
| `window` | log, type | **SDL3**, glm |
| `render` | log, animation, asset, asset_media, ecs, image, model, type, version, window | **Vulkan**, VulkanMemoryAllocator, **SDL3**, glm, EnTT |
| `ui` | log, render, asset, event, font, input, type, window | **SDL3**, glm, EnTT |
| `engine` | log, asset, ecs, event, image, input, type, version, window | **SDL3**, EnTT, glm |
| `shell` | engine, event, ui, asset, render, type, window | EnTT |

The same picture as layers, lowest first. A library uses only libraries in the rows above it.

```
log   type   database   version             no device, no window
image  asset  animation  brep  curve  grid  material  rib  script
ecs  model  interchange
interchange_rig
material_materialx                         MaterialX
interchange_gltf                           MaterialX (through material_materialx)
interchange_usd                            OpenUSD, MaterialX (through material_materialx)
colour                                     OpenColorIO
image_production                           OpenImageIO, OpenColorIO
material_textures                          OpenImageIO, OpenColorIO (through image_production)
font   asset_media  event
input  window                              SDL3
audio                                      SDL3_mixer
engine                                     SDL3, no Vulkan
render                                     Vulkan, SDL3
ui                                         Vulkan, SDL3 (through render)
shell                                      joins engine and ui
```

Three consequences matter when choosing what to link:

- **Anything that links `render` needs the Vulkan SDK to configure**, because the renderer's
  shaders are compiled at build time. That includes `ui`. `engine` does not link `render`, and
  opens a window for Vulkan only when the renderer's flags are named to it, so a tool that runs
  the engine with no renderer needs no Vulkan.
- **Only `audio` needs SDL3_mixer.** The engine does not link it, so an app that plays sound
  links `v3d::audio` itself and registers its loader. [engine/Audio.md](engine/Audio.md#audio)
  shows how.
- **`type`, `animation`, `model`, `grid`, `ecs`, `image` and `asset` need no device and no
  window**, so a test of game rules built on them runs anywhere.

A project outside the tree chooses which libraries to build with the `V3D_LIBRARIES` CMake
variable. [UsingTheApi.md](UsingTheApi.md) covers that.

## Where to read next

| To do this | Read |
|---|---|
| Set up a project of your own against the api | [UsingTheApi.md](UsingTheApi.md) |
| Look up a class or a function | The [API reference](https://farrcraft.github.io/vertical3d/reference/), built from the headers |
| Write the app: lifecycle, loop, input, config, settings, logging, audio | [engine/](engine/README.md) |
| Draw: frames, passes, canvases, sprites, meshes, lighting | [rendering/](rendering/README.md) |
| Build menus and HUDs | [ui/](ui/README.md) |
| Keep game state in entities | [ECS.md](ECS.md) |
| Use geometry queries, random numbers, flags or transforms | [Types.md](Types.md) |
| Use a camera | [Cameras.md](Cameras.md) |
| Use models, or load glTF | [Models.md](Models.md) |
| Read a glTF file or a USD stage as a scene of nodes, meshes, cameras and lights | [Interchange.md](Interchange.md) |
| Describe a surface's look, or read and write it as MaterialX | [Materials.md](Materials.md) |
| Use animation or particle effects | [Animation.md](Animation.md) |
| Pose a figure with IK, physics or another constraint while it plays | [Animation.md](Animation.md#constraints) |
| Draw, evaluate, measure or convert curves: poly, Bezier, Catmull-Rom and NURBS | [Curves.md](Curves.md) |
| Run TypeScript, and let it call your own functions | [Scripting.md](Scripting.md) |
| Build a tile board with paths and sight lines | [Grid.md](Grid.md) |
| Load files and JSON documents, or write them | [Assets.md](Assets.md) |
| Read, write or pack images | [Images.md](Images.md) |
| Read or write EXR, TIFF, HDR, PSD or 16 bit images, with their colour spaces | [ProductionImages.md](ProductionImages.md) |
| Convert between colour spaces, or show a picture on a display | [Colour.md](Colour.md) |
| Lay out text with a font | [Fonts.md](Fonts.md) |
| Change the realtime renderer itself | [../internals/realtime/](../internals/realtime/README.md) |
| Change the ui library itself | [../internals/ui/](../internals/ui/README.md) |
| Work on moya or `rib` | [../offline/](../offline/README.md) |
| See a complete small app | [examples/starter](../../examples/starter/) |

## Glossary

Terms are grouped by subject. Each entry links to the document that covers it.

### The app and the loop

- **Game engine** — `v3d::engine::Engine` in `api/engine`. It runs the main loop and owns the
  window, the config, the asset manager and the input devices. Each app subclasses it.
  See [engine/](engine/README.md).
- **WindowRenderer** — `v3d::render::realtime::WindowRenderer` in `api/render`, the realtime
  renderer an app holds. It builds and presents frames into the window. See
  [rendering/](rendering/README.md).
- **Controller** — the class name tetris, voxel and the editor give their game engine subclass.
  It is a naming habit, not an api class.
- **App** — a subclass of the game engine plus a one-line `main` that calls `run<T>`. See
  [engine/Lifecycle.md](engine/Lifecycle.md#the-app-lifecycle).
- **Feature** — one part of the game engine an app opts into: `Window`, `Config`,
  `KeyboardInput` or `MouseInput`. An app lists them in `features()`, and all four is the
  default. See [engine/Lifecycle.md](engine/Lifecycle.md#the-app-lifecycle).
- **start / release** — the app's own startup and teardown hooks. The engine calls `start()`
  once every feature is up, and `release()` before it destroys the window. See
  [engine/Lifecycle.md](engine/Lifecycle.md#the-app-lifecycle).
- **quit** — `Engine::quit()`. It sets a flag that stops the loop after the current frame. A quit
  command calls it. See [engine/Lifecycle.md](engine/Lifecycle.md#the-app-lifecycle).
- **App path** — the directory the executable is in. The engine loads assets from its `data/`
  subdirectory. See [engine/Files.md](engine/Files.md#settings-and-the-players-files).
- **User path** — the per-user directory an app writes settings and saves to. See
  [engine/Files.md](engine/Files.md#settings-and-the-players-files).
- **tick** — `tick(unsigned int delta)`, called once per frame with the frame's length in
  milliseconds. It is for per-frame work that is not simulation. See [engine/Loop.md](engine/Loop.md#the-loop).
- **simulate** — `simulate(float step)`, called once for each fixed step the frame's time
  covers, with the step in seconds. Simulation goes here. See [engine/Loop.md](engine/Loop.md#the-loop).
- **Step** — one fixed slice of simulated time: 1/60 of a second. See
  [engine/Loop.md](engine/Loop.md#the-loop).
- **Alpha** — `Engine::alpha()`, the fraction of a step that has elapsed but not been simulated.
  A renderer uses it to draw between the last two simulated states. See
  [ECS.md](ECS.md#drawing-between-steps).
- **Interpolation** — drawing a value part of the way between its previous and current step, by
  alpha, so motion looks smooth above 60 Hz. See [ECS.md](ECS.md#drawing-between-steps).
- **Statistics** — what the loop measures about its own pacing: frame times and steps per frame.
  See [engine/Loop.md](engine/Loop.md#frame-statistics).

### Input and config

- **Source event** — `event::Source`, a key or mouse button going down or up as a device read
  it. See [engine/Input.md](engine/Input.md#keys-and-commands).
- **Command** — `event::Event`, a named action such as `pong::leftPaddleUp` that a binding
  makes from a source event. A command is identified as `context::name`. See
  [engine/Input.md](engine/Input.md#keys-and-commands).
- **Context** — the first half of an event's identity: a device name such as `keyboard` for a
  source, or an app-chosen group such as `pong` or `ui` for a command.
- **Binding** — one entry in the binding document that maps a source event to a command. See
  [engine/Input.md](engine/Input.md#bindings).
- **Edge** — a press or a release that happened during the current frame, as against a key that
  is held. See [engine/Input.md](engine/Input.md#polling-the-keyboard-and-mouse).
- **Held command** — a command whose bound key is down now, answered by `Engine::held()`. See
  [engine/Input.md](engine/Input.md#polling-the-keyboard-and-mouse).
- **Dispatcher** — the `entt::dispatcher` the engine creates. Devices, the event router, the ui
  and audio publish and listen on it.
- **Config document** — a JSON file listed in `data/config.json` under a type such as `window`
  or `binding`. See [engine/Config.md](engine/Config.md#config-documents).
- **Settings** — `engine::Settings`, the player's changes stored under the user path. See
  [engine/Files.md](engine/Files.md#settings-and-the-players-files).

### Assets and files

- **Asset manager** — `asset::Manager`, which resolves a name under one directory and loads it
  through a registered loader. See [Assets.md](Assets.md#the-asset-manager).
- **Asset loader** — an `asset::Loader` registered on a manager for one asset type and a set of
  file extensions. See [Assets.md](Assets.md#loaders).
- **Asset kind** — the class a loader returns, such as `asset::kind::Json` or
  `asset::media::kind::Model`. See [Assets.md](Assets.md#loaders).
- **Atomic write** — replacing a file by writing a temporary beside it and renaming it over the
  target, so a failed write leaves the old file intact. See
  [Assets.md](Assets.md#writing-documents).
- **Migration** — one step that upgrades a JSON document by one version. See
  [Assets.md](Assets.md#reading-old-documents-forward).
- **Texture atlas** — `image::TextureAtlas`, one image that many smaller images are packed into.
  See [Images.md](Images.md#texture-atlas).
- **Gutter** — the one-texel border the atlas leaves around every region it packs. See
  [Images.md](Images.md#texture-atlas).
- **Sprite sheet** — an image plus a table of named pixel rectangles in it, read by
  `asset::media::SpriteSheets`. See [engine/Config.md](engine/Config.md#sprite-sheets).
- **Manifest and closure** — the manifest is the table in `cmake/v3dApiLibraries.cmake` of
  what each api library depends on. The `V3D_LIBRARIES` CMake variable names the api libraries
  a project links. CMake builds those plus everything the manifest says they depend on (the
  closure), and looks only for the packages the closure needs. See
  [UsingTheApi.md](UsingTheApi.md).

### Entities

- **Registry** — the `entt::registry` that holds an app's entities and their components. The
  game engine holds it, and an app reaches it through `registry()`. See [ECS.md](ECS.md).
- **Component (ECS)** — a plain value attached to an entity, such as `ecs::component::Transform`.
  See [ECS.md](ECS.md).
- **System** — `ecs::System`, a class that advances some entities by one simulation step. See
  [ECS.md](ECS.md#systems).
- **Snapshot** — copying each entity's component into its `ecs::Previous<T>` at the start of a
  step, so it can be drawn between steps. See [ECS.md](ECS.md#drawing-between-steps).
- **Settle** — making an entity's previous value equal to its current one after a teleport. See
  [ECS.md](ECS.md#drawing-between-steps).

### Geometry, models and effects

- **Mesh** — four different things: a `brep::BRep` the editor models with, the
  `editor::Mesh` scene item that places one, a `model::Model` a file loads into, and a
  device-side mesh in the renderer. See [Models.md](Models.md).
- **Curve** — two different things: a `curve::Curve`, a shape in space of one of four types,
  and an `animation::Curve`, one number keyed on frames. See [Curves.md](Curves.md) and
  [Animation.md](Animation.md).
- **Basis curve** — a curve as a renderer takes it: one list of points under one basis, as
  RI's `Curves` and USD's `BasisCurves` hold it. See [Curves.md](Curves.md#basis-curves).
- **Model** — `model::Model`: one vertex array, one index list, materials and parts. See
  [Models.md](Models.md).
- **Part** — a range of a model's indices drawn with one material. See
  [Models.md](Models.md).
- **Skeleton, clip, pose, palette** — a model's joints; a named animation; every joint's local
  transform at one time; the matrices a skinned vertex is moved by. See
  [Animation.md](Animation.md#animation).
- **Constraint** — a rule that poses joints after the clips have, such as a foot held on a target. A
  **solver** is the class that works one out, and the **solved pose** is the result. See
  [Animation.md](Animation.md#constraints).
- **Cut-out rig** — painted parts on 2D joints, played by clips as a skeleton is. See
  [Animation.md](Animation.md#cut-out-rigs).
- **Emitter** — the description of what a particle effect spawns and how the particles move.
  See [Animation.md](Animation.md#particle-effects) and [ECS.md](ECS.md#emitter).
- **Hand (handedness)** — which way a camera crosses its basis vectors, and so which world
  direction is on the right of the screen. See [Cameras.md](Cameras.md#handedness).
- **Profile** — `type::camera::Profile`, a camera's settings: eye, orientation, clipping, field
  of view and projection kind. See [Cameras.md](Cameras.md).

### Drawing

- **Frame** — everything drawn for one presented image: a list of passes, built during the
  tick and recorded by `WindowRenderer::renderFrame()`. See [rendering/FramesAndTargets.md](rendering/FramesAndTargets.md).
- **Pass** — one drawing operation into one target, with its own camera, clear, depth test and
  list of draw items. See [rendering/FramesAndTargets.md](rendering/FramesAndTargets.md).
- **Draw item** — `realtime::frame::DrawItem`, a description of one draw: pipeline and material
  handles, push constants and a sort key. The renderer records it later. See
  [rendering/](rendering/README.md).
- **Sort key** — the value a pass sorts its draw items by when sorting is on: layer, then
  pipeline, then material, then depth. See [rendering/FramesAndTargets.md](rendering/FramesAndTargets.md).
- **Canvas** — a buffer of 2D quads an app fills during the tick and submits to a pass.
  `realtime::canvas::Canvas` is in screen space; `canvas::World` and `canvas::Line` are in world
  space. See [rendering/Canvas.md](rendering/Canvas.md).
- **Render target** — an offscreen image a pass draws into instead of the window. Another pass
  can then read it as a texture. See [rendering/FramesAndTargets.md](rendering/FramesAndTargets.md).
- **Handle** — a small id that names a renderer resource such as a texture or pipeline. It
  carries a generation, so a released handle never resolves again. See
  [rendering/TexturesAndMeshes.md](rendering/TexturesAndMeshes.md).
- **Frames in flight** — frames the GPU may still be working on while the CPU builds the next.
  The **in-flight ring** (`vulkan::frame::Ring`) holds each one's buffers and fences, and frees
  released resources once no frame in flight uses them. See
  [internals/realtime/](../internals/realtime/README.md).
- **Presenter** — `vulkan::frame::Presenter`, which acquires an image of each window's swapchain,
  submits the recorded frame and presents every image. See [internals/realtime/](../internals/realtime/README.md).
- **Recorder** — the code that turns a pass's draw items into Vulkan commands, binding a
  pipeline, set or buffer only when it changes. See
  [internals/realtime/](../internals/realtime/README.md).
- **Lit pass** — a pass that draws meshes with light and shadow through
  `renderer::Lit`. See [rendering/Lighting.md](rendering/Lighting.md).
- **Scene set** — descriptor set 2, which a lit pass binds once. It holds the light, the shadow
  map and the frame's joint matrices. See [rendering/Lighting.md](rendering/Lighting.md).

### User interface

- **Shell** — `ui::shell`, the pieces every game shares: `Screen`, `GameMenu`,
  `StatisticsOverlay`, the SDL keyboard adapter and a file chooser. See
  [engine/README.md](engine/README.md#the-shell-an-app-gets) and [ui/ShellComponents.md](ui/ShellComponents.md).
- **Retained UI** — a tree of components built once from a JSON document and kept in step with
  the game. See [ui/](ui/README.md).
- **Immediate UI** — `ui::Immediate`, a ui written as calls that run every frame, with no tree
  to keep in step. See [ui/ImmediateMode.md](ui/ImmediateMode.md).
- **Component (UI)** — one widget in the retained tree, such as a `Button` or a `Panel`. Not
  related to an ECS component. See [ui/Components.md](ui/Components.md).
- **Theme** — a JSON description of the colours, fonts, metrics and images the ui is drawn
  with. The app loads the images it names. See [ui/Themes.md](ui/Themes.md).

### Offline rendering

- **RIB** — the RenderMan Interface Bytestream, the scene file format moya reads. See
  [offline/](../offline/README.md).
- **Path tracing** — how moya renders: it estimates the light at each pixel by following random
  paths from the camera, each bouncing until it reaches a light or ends. See
  [offline/Integrator.md](../offline/Integrator.md).
