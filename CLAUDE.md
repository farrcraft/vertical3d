# CLAUDE.md

Orientation for coding agents. It points into [docs/](docs/) rather than repeating what is
there, because a fact written in two places drifts apart. Read the document for a subject
before working on it.

## What this is

A monorepo for the Vertical|3D ecosystem: reusable C++ libraries under `api/` (targets named
`v3dlib_*`, one per subdirectory) plus the apps that consume them. vertical3d, moya and
imagetool are at the top level, and the five demos (pong, tetris, voxel, odyssey, diorama) are
under `demos/`. Every one of those directories builds with the tree. [examples/](examples/) is the
exception: it consumes the repository rather than being part of it.

Much of this code traces back to the early 2000s and is being modernised incrementally: C++17
and newer, granular namespaces, CMake replacing autotools and VS solutions. How modern a given
file is varies widely. Everyday work is on Windows with MSVC. The whole tree also builds and passes
its suites on Linux with Clang and GCC, and on macOS on Apple Silicon with Apple's Clang, and CI
checks all three. Rendering is Vulkan 1.3 and windowing is SDL3.

## Where things are written down

| Working on | Read |
|---|---|
| Anything, for the first time | [docs/api/README.md](docs/api/README.md): the libraries, how they fit, and a glossary |
| Building, CMake, linking a target | [docs/contributing/Build.md](docs/contributing/Build.md) |
| A dependency, vcpkg, the Vulkan SDK, the overlay ports in `ports/` | [docs/contributing/Dependencies.md](docs/contributing/Dependencies.md) |
| Tests, or verifying a rendering change | [docs/contributing/Testing.md](docs/contributing/Testing.md) |
| A lint or analyser finding | [docs/contributing/Linting.md](docs/contributing/Linting.md) |
| A review gate, or anything in `scripts/` | [docs/contributing/Gates.md](docs/contributing/Gates.md) |
| Orchestrating lanes, or doing a step as a lane's agent | [docs/contributing/Agents.md](docs/contributing/Agents.md) |
| CI, a workflow in `.github/`, its caches | [docs/contributing/CI.md](docs/contributing/CI.md) |
| Reviewing a change, or fixing a review finding | [docs/contributing/Review.md](docs/contributing/Review.md) |
| Style, comments and documents | [docs/contributing/Conventions.md](docs/contributing/Conventions.md) |
| The documentation site, `docs/SUMMARY.md`, the API reference | [Conventions.md](docs/contributing/Conventions.md#the-documentation-site) |
| `api/engine`, `event`, `input`, `audio`, `log`, `window`, `shell` | [docs/api/engine/](docs/api/engine/README.md) |
| `api/type`, `api/animation`, `api/model`, `api/grid`, `api/ecs`, `api/curve` | [docs/api/Types.md](docs/api/Types.md), [Cameras.md](docs/api/Cameras.md), [Models.md](docs/api/Models.md), [Animation.md](docs/api/Animation.md), [Grid.md](docs/api/Grid.md), [ECS.md](docs/api/ECS.md), [Curves.md](docs/api/Curves.md) |
| `api/asset`, `api/image`, `api/image/production`, `api/font` | [docs/api/Assets.md](docs/api/Assets.md), [Images.md](docs/api/Images.md), [ProductionImages.md](docs/api/ProductionImages.md), [Fonts.md](docs/api/Fonts.md) |
| `api/colour`, `api/material` | [docs/api/Colour.md](docs/api/Colour.md), [Materials.md](docs/api/Materials.md) |
| `api/interchange` | [docs/api/Interchange.md](docs/api/Interchange.md) |
| `api/database` | [docs/api/Database.md](docs/api/Database.md) |
| `api/script` | [docs/api/Scripting.md](docs/api/Scripting.md) |
| An app in another repository that uses the api | [docs/api/UsingTheApi.md](docs/api/UsingTheApi.md) |
| Using `api/render/realtime` | [docs/api/rendering/](docs/api/rendering/README.md) |
| Changing `api/render/realtime` | [docs/internals/realtime/](docs/internals/realtime/README.md) |
| Using `api/ui` | [docs/api/ui/](docs/api/ui/README.md) |
| Changing `api/ui` | [docs/internals/ui/](docs/internals/ui/README.md) |
| `moya`, `api/rib`, RIB | [docs/offline/](docs/offline/README.md) |
| `vertical3d/`, `api/brep` | [docs/editor/](docs/editor/README.md) |
| `demos/` (pong, tetris, voxel, odyssey, diorama) | [docs/Demos.md](docs/Demos.md) |
| imagetool | [docs/Imagetool.md](docs/Imagetool.md) |
| `examples/` | [examples/README.md](examples/README.md) |
| Why something is shaped as it is | [docs/adr/README.md](docs/adr/README.md), grouped by area |
| What is planned, and what is loose | [docs/plans/](docs/plans/README.md), [docs/TODO.md](docs/TODO.md) |

Everything under a `completed/` directory in `docs/plans`, `docs/roadmap` or `docs/audits` is a
frozen record. Never edit one or fix its links, and never take a fact about the current tree
from one. When searching for where a subject is documented, leave them out.

[docs/README.md](docs/README.md) is the full index. [docs/sdlc.md](docs/sdlc.md) describes how
work moves through the repo: where plans live, when a decision earns an ADR, and what
"verified" means.

The legacy trees — `vault/`, `rigel/`, `luxa/`, `v3dlibs/` — are deleted, and
[docs/audits/](docs/audits/) is the only account of what they held. Read
[RigelSurvey.md](docs/audits/completed/RigelSurvey.md) before writing off a rigel feature as
covered.

## The commands

```
ninja -C out/build/x64-Debug                       # build; one target by name
ctest --test-dir out/build/x64-Debug --output-on-failure
cpplint --linelength=180 --exclude=out --exclude=vendor --exclude=vcpkg_installed --recursive .
npm ci && npm run typecheck                        # type-check every TypeScript file
npm run lint && npm run format:check               # oxlint and oxfmt over the same files
node scripts/precommit.ts                          # every gate a commit runs, at once
```

Neither `ninja` nor `ctest` is on a plain shell's PATH: those two lines need a developer
environment, and `scripts\build.cmd` and `scripts\test.cmd` are the same commands with one
entered. [docs/contributing/Build.md](docs/contributing/Build.md) covers configuring from a cold
tree, the options, and what has to be installed first. While a change is in progress, build
the suite and app it is tested through by name, such as `v3dtest_image`, and build the whole
tree before a commit ([what to build](docs/contributing/Build.md#what-to-build-while-working)).
A commit runs the review gates and cpplint through pre-commit in a few seconds. Commit and fix
what the hooks report. Run a gate by hand only to check that a finding is fixed
([before a commit](docs/contributing/Gates.md#before-a-commit)).
A command stops after 10 minutes. Run in the background anything that can take longer: a whole
`verify`, `tidy` or `analyze` tree, a cold build, `failsfirst.ts --fresh` and the `asan` suites.
Wait for its notification, and never poll it with `sleep`.
The C++ is clean at cpplint, at `/W4`
with `/WX`, at `/analyze` and at the clang-tidy checks `.clang-tidy` enables. The TypeScript is
clean at oxlint and oxfmt, and the tree at every review gate in `scripts/`. **Every finding is
therefore a new one**.

## Rules that cost the most when broken

- **Never delete `out/build/<config>/vcpkg_installed/`.** That directory is the dependency
  install, and a cold reinstall takes 45 minutes.
  [docs/contributing/Build.md](docs/contributing/Build.md#traps) says what to delete instead
  when a cache has to be reset.
- **An api library carries its own dependencies, including the other api libraries it uses.** An
  app names the `v3dlib_*` targets it uses and nothing else. There is no OpenGL in the tree, and
  glm and EnTT have to be linked rather than assumed.
  [docs/contributing/Build.md](docs/contributing/Build.md#linking-rules).
- **Simulation goes in `simulate(float step)`, not `tick(unsigned int delta)`.** The loop calls
  both. Nothing enforces the split, so simulation left in `tick()` compiles and then runs at a
  speed that depends on the frame rate. `tick` takes milliseconds and `simulate` takes seconds.
  [docs/api/engine/](docs/api/engine/README.md) has the rest of the loop.
- **An app starts up in `start()` and tears down in `release()`.** The engine calls both, in an
  order it controls. Anything that presents to the window, a renderer above all, is released in
  `release()`. A quit command calls `Engine::quit()`. Only `run<T>` calls `shutdown()`, and an
  app cannot reach it.
- **The shell around a game belongs to the api.** `main`, the game menu, the text renderer and
  the minimized-window check are all provided. An app that writes its own has diverged from the
  others rather than customised them.
- **Comments and documents stand on their own.** A comment states the rule; it never cites an
  ADR, a document or a plan. A reference document states the rule in full, and may add an ADR
  only as a `Background:` link. Write plainly: short sentences, no aphorisms, no history.
  [docs/contributing/Conventions.md](docs/contributing/Conventions.md#writing) has the rules,
  and is worth re-reading against the comments a change added.

## Style in one screen

Use `boost::shared_ptr` and `boost::make_shared`, not the `std` equivalents. Headers are `.h`.
Implementations are `.cpp` **or** `.cxx`, mixed even within a directory, so match the immediate
neighbours. Namespaces mirror the directory (`api/asset` is `v3d::asset`, `vertical3d/src/scene`
is `v3d::editor::scene`), a gate checks it, and they close with `};  // namespace <full name>`,
trailing semicolon included. A namespace body is not indented, and neither is a continuation
line at namespace scope. 4-space indent, with access specifiers one space into the class body.
Log through `logger_->get()->info("... {}", value)`, never the old `LOG_*` macros. LF line
endings. [docs/contributing/Conventions.md](docs/contributing/Conventions.md) has the full set.

## When a change lands

Per [docs/sdlc.md](docs/sdlc.md): update the open plan or `docs/TODO.md`, and set an ADR's
status if one was decided. Re-read the comments the change added. Update the reference document
for whatever the change moved, so it states the new rule. Update this file only if the change moved
the routing, one of the rules above, or the shape of the tree.

When a step of a plan is committed, say that it is a good point to start a new session. The
plan holds the step's state, and a model works more slowly as its context grows.
