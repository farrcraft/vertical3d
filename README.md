# Vertical|3D

[![ctest](https://github.com/farrcraft/vertical3d/actions/workflows/ctest.yml/badge.svg)](https://github.com/farrcraft/vertical3d/actions/workflows/ctest.yml)
[![cpplint](https://github.com/farrcraft/vertical3d/actions/workflows/cpplint.yml/badge.svg)](https://github.com/farrcraft/vertical3d/actions/workflows/cpplint.yml)
[![docs](https://github.com/farrcraft/vertical3d/actions/workflows/docs.yml/badge.svg)](https://farrcraft.github.io/vertical3d/)

Vertical|3D is a set of C++ libraries for building 3D applications and games, together with the
applications built on them. Rendering uses Vulkan 1.3, windowing and input use SDL3, and the
whole repository builds with CMake.

It builds on Windows with MSVC, on Linux with Clang and GCC, and on macOS on Apple Silicon. Each
release ships the apps for Windows, and for Linux as a Flatpak.
[docs/contributing/Releasing.md](docs/contributing/Releasing.md) says what a release holds.

| | | |
|---|---|---|
| ![The editor's four views of a cube and a cone](docs/manual/editor/images/first-scene.png) | ![A village of houses, trees and a well, lit by the sun](docs/images/diorama.png) | ![Three spheres rendered by moya with depth of field](docs/manual/moya/images/focus.png) |
| The vertical3d editor | Diorama | moya |
| ![Block terrain under a blue sky](docs/images/voxel.png) | ![A tetrad falling on a Tetris board](docs/images/tetris.png) | ![The player on a floor of tiles](docs/images/odyssey.png) |
| Voxel | Tetris | Odyssey |

`node scripts/pictures.ts` makes each of these from a scene or a script in the tree.

## The libraries

The libraries are in [api/](api/), one CMake target per directory.
[docs/api/README.md](docs/api/README.md#the-libraries) lists them, says what each is for, and
shows how they depend on each other.

## The applications

Each application builds with the libraries. vertical3d, moya and imagetool are top-level
directories. The five demos, voxel, pong, tetris, odyssey and diorama, are under [demos/](demos/).

| Application | What it is |
|---|---|
| **vertical3d** | A 3D modelling tool: four viewports over a construction grid, with polygon modelling, curves, cameras and lights, keyframe animation, TypeScript scripts, rendering with moya, and project files. The most complete app here |
| **voxel** | A Minecraft-style voxel terrain generator, with chunked meshes over Perlin noise |
| **pong** | Pong, with sound and a computer opponent |
| **tetris** | Tetris |
| **odyssey** | A tile-based roguelike in early development: a world of regions loaded as the player moves, routes and line of sight across them, and a player sprite |
| **diorama** | A lit village of glTF models with shadows under a moving sun, an isometric camera, and a looping sound placed at its well |
| **moya** | A RenderMan-style renderer. It reads a RIB file and renders it by spectral path tracing, with MaterialX materials and UsdLux lights |
| **imagetool** | A command-line tool for images. It prints an image's size, crops it and converts it, and it packs images into a sprite sheet and unpacks one |

[examples/](examples/) is separate: each example is its own CMake project that uses the
libraries the way an app in another repository would.

## Building

On Windows you need Visual Studio 2022 or newer, the Vulkan SDK and vcpkg.
[docs/contributing/GettingStarted.md](docs/contributing/GettingStarted.md) goes from a fresh
clone to a build, the tests and a running app. For Linux and macOS, see
[docs/contributing/Build.md](docs/contributing/Build.md#building-off-msvc).

## Documentation

The documents are published at [farrcraft.github.io/vertical3d](https://farrcraft.github.io/vertical3d/),
with an [API reference](https://farrcraft.github.io/vertical3d/reference/) built from the
headers. The same documents are in [docs/](docs/), and read the same here. Start with the ones
for what you are doing:

| You are | Read |
|---|---|
| Modelling with the editor | The [editor manual](docs/manual/editor/README.md), starting with its tutorial |
| Rendering with moya | The [moya manual](docs/manual/moya/README.md), starting with its tutorial |
| Contributing to this repository | [docs/contributing/](docs/contributing/), starting with [GettingStarted.md](docs/contributing/GettingStarted.md) |
| Writing an app with the libraries | [docs/api/](docs/api/), and [UsingTheApi.md](docs/api/UsingTheApi.md) for an app in another repository |
| Changing the renderer or the UI library | [docs/internals/](docs/internals/) |
| Working on moya or the offline renderer | [docs/offline/](docs/offline/README.md) |
| Working on the vertical3d editor | [docs/editor/](docs/editor/README.md) |
| Working on a demo | [docs/Demos.md](docs/Demos.md) |
| Working on imagetool | [docs/Imagetool.md](docs/Imagetool.md) |
| Reading an example | [examples/README.md](examples/README.md) |
| Asking why something is designed as it is | [docs/adr/](docs/adr/), the architecture decision records |

[docs/README.md](docs/README.md) indexes every document. [CLAUDE.md](CLAUDE.md) is orientation
for coding agents.

## Related repositories

| Repository | What it holds |
|---|---|
| [vertical3d-books](https://github.com/farrcraft/vertical3d-books) | Illustrated books that teach the editor and moya to artists, and the api libraries to game developers. They are in progress |
| [vertical3d-v1-reference-project](https://github.com/farrcraft/vertical3d-v1-reference-project) | A short animated film, in progress, made with the editor and moya. It sets the features version 1 needs and shows them working in a real production |
| [vertical3d-v1-reference-game](https://github.com/farrcraft/vertical3d-v1-reference-game) | A small game in the film's world, planned and not started. It sets the features the engine and the realtime renderer need for version 1, and is to show them working together |

## Code signing policy

Windows releases are to be signed with free code signing provided by
[SignPath.io](https://about.signpath.io/), certificate by
[SignPath Foundation](https://signpath.org/). Until SignPath Foundation accepts the project, they
are unsigned.

Each signed release is built in this repository's GitHub Actions workflow, from the tagged
commit, and each signing request is approved by hand. The project's roles are:

| Role | What it covers | Members |
|---|---|---|
| Authors | Change the code without further review | [farrcraft](https://github.com/farrcraft) |
| Reviewers | Review each pull request from someone who is not an author | [farrcraft](https://github.com/farrcraft) |
| Approvers | Approve each signing request | [farrcraft](https://github.com/farrcraft) |

Privacy: this program will not transfer any information to other networked systems unless
specifically requested by the user or the person installing or operating it.

## License

Vertical|3D is under the MIT license, in [LICENSE](LICENSE). The third-party code it carries keeps
its own license, and LICENSE lists each one.
