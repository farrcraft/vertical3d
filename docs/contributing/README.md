# Contributing

These pages are for anyone building, testing or changing the tree. Start with
[GettingStarted.md](GettingStarted.md) on a fresh clone. The others are references, read when
you work on their subject.

| Document | Covers |
|---|---|
| [GettingStarted.md](GettingStarted.md) | From a fresh clone to a running app and a passing test run |
| [Build.md](Build.md) | Configuring, the CMake layout and options, shaders, linking rules, and traps |
| [Dependencies.md](Dependencies.md) | vcpkg, the Vulkan SDK, FMOD, and adding or updating a package |
| [Testing.md](Testing.md) | Running and writing tests, the GPU tests, reference images, and checking a rendering change |
| [Linting.md](Linting.md) | cpplint, warnings as errors, `/analyze` and clang-tidy |
| [Gates.md](Gates.md) | The review gates in `scripts/`: what each checks, how they run, and writing one |
| [Review.md](Review.md) | What counts as a review finding, what a reviewer reads, and what a fix has to do |
| [Releasing.md](Releasing.md) | What a release is, its version and changelog, and how one is made |
| [CI.md](CI.md) | What CI runs on each event, each job's time, the caches, and how the workflows are checked |
| [Conventions.md](Conventions.md) | Code style, and how to write comments and documents |
| [Agents.md](Agents.md) | Coding agents working the open plans at once: the orchestrator, lanes, a step, decisions, the shared tree and resuming |

[CONTRIBUTING.md](../../CONTRIBUTING.md) at the root says where an engine change is made when the
problem was found from another project. [sdlc.md](../sdlc.md) says how work moves through the
repository, and what verified means.
