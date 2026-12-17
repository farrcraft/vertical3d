# Test Layout — Tests Held to the Tree's Size Rules

Drafted 2026-12-16 against `f190b4ad`. When this plan closes, a directory under `tests/` holds at
most 15 sources and a test file holds at most 1000 lines, as everywhere else in the tree. Each
suite's sources sit in subdirectories that mirror the directories they test, as the editor's suite
already does. Fixture directories are split by the group their files already name.
`scripts/dirsize.ts` and `scripts/filelength.ts` check tests as they check the rest of the tree.

No record governs the plan. The size rules are conventions, stated in
[Conventions.md](../../contributing/Conventions.md#directories), and this plan removes their exemption
for tests.

---

## What the survey found

The tree was read at `f190b4ad`.

**The rules exempt tests.**

* `dirsize.ts` counts headers outside `tests/`, at most 15 to a directory. A test directory holds
  few headers, so counting headers would catch none of the flat ones below.
* `filelength.ts` skips any file under `tests/`. Conventions.md gives the reason that a test's
  cases are independent of each other.
* The 100-line limit on a function already applies to tests, through clang-tidy.

**Directories over 15 sources** (`.cpp`, `.cxx`, `.h`, `.ts`):

| Directory | Sources | Lines | Mirrors |
|---|---|---|---|
| `moya/tests` | 125 | 40k | `moya/libmoya`, about 80 directories |
| `api/ui/tests` | 45 | 16k | `component`, `immediate`, `input`, `loader`, `paint`, `shell`, `style` |
| `api/render/tests/device` | 36 | 9.7k | `render/realtime` and its `vulkan/` directories |
| `scripts/tests` | 29 | | `scripts`, `failsfirst`, `lib`, `linkrule`, `prose` |
| `api/render/tests` | 24 | 4.8k | `render/realtime` |
| `moya/tests/cuda` | 21 | 1.2k | `device/cuda`, `osl/library/cuda` |
| `moya/tests/osl` | 20 | 4.9k | `osl`, `kernel/osl` |
| `vertical3d/tests/control` | 19 | 5k | `vertical3d/src/control`, `control/chrome` |
| `moya/tests/hip` | 18 | 1k | `device/hip` |

`moya/tests` also holds 20 helper headers and their sources, such as `Tracing.h`, `Sessions.h`
and `References.h`, which cases in many directories share.

**Test files over 1000 lines:**

| File | Lines |
|---|---|
| `moya/hydra/tests/DelegateTest.cxx` | 2557 |
| `moya/tests/LightsTest.cxx` | 1931 |
| `moya/tests/CommandLineTest.cxx` | 1472 |
| `api/render/tests/device/LitSceneTest.cpp` | 1306 |
| `api/rib/tests/ReaderTest.cxx` | 1266 |
| `api/engine/tests/EngineTest.cpp` | 1261 |
| `vertical3d/tests/store/SceneTest.cxx` | 1222 |
| `moya/tests/StagesTest.cxx` | 1132 |
| `api/ui/tests/MenuBarTest.cpp` | 1026 |

Another 14 are between 700 and 1000 lines, and are left alone.

**Fixture directories:**

* `moya/tests/data` holds 160 files in one directory: RIB, EXR and USD scenes and their
  references, MaterialX documents, VDB grids and Blender's generators. Their names carry their
  group as a prefix, such as `caustics-`, `compositing-` and `guiding-`. `data/scenes/` holds
  another 100.
* `api/asset/tests/data` holds 31 files: glTF fixtures and the generators that write them.
* 21 files outside the test sources name a fixture's path: the generators, `Testing.md`,
  `RunningAndTesting.md`, `Hydra.md`, `moya/hydra/tests/CMakeLists.txt` and one gate test.

**What moving a source touches.** A suite lists its sources by path in its `tests/CMakeLists.txt`.
moya's ctest parts select cases by name, not by file, so a moved case stays in its part. A helper
header that moves takes a new include guard, which cpplint checks.

---

## Decisions

The owner chose, on 2026-12-16:

* **Both size rules apply to tests, and the gates check them.**
* **A test directory counts its sources**, at most 15, with the same `COHESIVE` list for a
  directory whose files are one family.
* **A suite's subdirectories mirror the source tree**, as the editor's suite does. A case that
  renders whole scenes rather than one directory's code goes in a directory named for what it
  checks.
* **Fixture directories are split too**, though no gate counts them.

---

## The steps

| | What | Where | State |
|---|---|---|---|
| [1](#step-1--the-gates-check-tests) | The gates check tests | `scripts`, `docs/contributing` | done |
| [2](#step-2--moyas-suite-in-directories) | moya's suite in directories | `moya/tests` | done |
| [3](#step-3--moyas-long-files) | moya's long files | `moya/tests`, `moya/hydra/tests` | done |
| [4](#step-4--moyas-gpu-and-osl-suites) | moya's GPU and OSL suites | `moya/tests/cuda`, `hip`, `osl` | done |
| [5](#step-5--moyas-fixtures) | moya's fixtures | `moya/tests/data` | done |
| [6](#step-6--the-ui-suite) | The ui suite | `api/ui/tests` | done |
| [7](#step-7--the-render-suites) | The render suites | `api/render/tests` | done |
| [8](#step-8--the-other-directories-and-files) | The other directories and files | `vertical3d/tests`, `scripts/tests`, `api/*/tests` | done |
| [9](#step-9--the-asset-fixtures) | The asset fixtures | `api/asset/tests/data` | done |
| [10](#step-10--the-exemption-list-empty) | The exemption list empty | `scripts`, `docs` | done |

## What blocks what

```
1 Gates ──┬──> 2 moya dirs ──> 3 moya long files
          ├──> 4 moya GPU and OSL
          ├──> 5 moya fixtures
          ├──> 6 ui              ──> 10 List empty
          ├──> 7 render
          ├──> 8 the others
          └──> 9 asset fixtures
```

Step 1 comes first, so that no directory or file grows while the others are moved. Step 3 follows
step 2, because a long file is split into the directory step 2 gives it. Steps 2 and 4 to 9 touch
different suites and can land in any order. Step 10 closes the plan once every step has emptied
its entries.

## How every step is verified

* **The same cases run.** Before a step, each suite it touches lists its cases with
  `--list_content`. After the step, the list is the same. A split file changes where a case is
  written, never its name or its suite.
* **The suites pass.** Each suite the step touches is built by name and run through ctest, and
  then the whole tree is built.
* **The gates.** `dirsize.ts` and `filelength.ts` report nothing, and the step removes its own
  entries from the list step 1 adds. Both scripts report a listed entry that is back within its
  limit, so an entry cannot outlive its fix.
* **The analysis builds.** The verify build compiles each moved file, because a move can change
  which header a file reaches first.

---

### Step 1 — The gates check tests

* `dirsize.ts` counts the sources of a directory under `tests/`, and its headers elsewhere, at
  most 15 either way.
* `filelength.ts` checks test files.
* A list in each script names the directories and files over the limit today, each with how it
  splits. A listed entry is not reported, and one back within its limit is. Each script's
  tests cover both.
* Conventions.md states both rules with no exemption for tests, and Testing.md states where a
  suite's sources go.

**Done.** Each script holds a list named `UNSPLIT`. `dirsize.ts`'s lists the nine directories of
the survey, and `filelength.ts`'s the nine files, each with what it splits by. A later step
removes its own entries. Both gates are clean over the tree, and Gates.md states both checks.

### Step 2 — moya's suite in directories

* Each case file moves to the directory under `moya/tests` that mirrors the `moya/libmoya`
  directory it tests: `kernel/bsdf/`, `film/`, `scene/`, `accel/` and so on.
* A file that renders whole scenes through the integrator, such as `LightsTest`, `PathsTest` and
  `CausticsTest`, goes in a directory named for what it checks. A file is placed by what its
  cases check, not by the header it includes most. 44 of the case files include
  `libmoya/scene` most, because they build a scene to render, and most of them belong here.
  The directories follow the ctest parts that already group them: lights, paths, transport,
  volumes and materials.
* The helper headers and their sources move to one directory of their own, and take new include
  guards.
* `RunningAndTesting.md` says where moya's cases go.

**Done.** `TestMain.cxx` alone stays at the top of `moya/tests`. 21 directories mirror
`moya/libmoya`, the kernel's split by its own subdirectories. The files that render whole scenes
are in `renders/`, under `lights/`, `paths/`, `transport/` and `volumes/`. The two materials
files that render are in `material/` with the rest, since a `materials/` beside it would split
one subject by name alone. The cases that run moya and `moya_bench` are in `tools/`, the stages'
in `stages/` and the manual's in `manual/`. The helpers are in `support/`, those of the GPU
suites in `support/gpu/`, and the programs those launch in `support/gpu/programs/`. Each is
included by its path from the root, in the block of moya's own headers, where cpplint reads it as
in order. The helpers keep `#pragma once`, so none needed a new include guard. The suite lists
the same cases as before.

### Step 3 — moya's long files

* `LightsTest.cxx`, `CommandLineTest.cxx` and `StagesTest.cxx` split by the kind of case each
  holds, into files in the directory step 2 gave them.
* `moya/hydra/tests/DelegateTest.cxx` splits by what the delegate reads: geometry, materials,
  lights, cameras, settings and edits.
* Each case keeps its name, so it stays in its ctest part.

**Done.** `LightsTest.cxx` is six files in `renders/lights/`, by the kind of light: shaped lights,
mesh lights and emission, domes, the light tree, links, and IES profiles. What more than one of
them uses is in `Lighting.h`. `CommandLineTest.cxx` is four files in `tools/`: the options
refused, a render of RIB, a render of a USD stage, and a stage's description held to its RIB
file's, with the helpers they share in `Commands.h`. `StagesTest.cxx` is four files by the groups
of scenes they hold and one case over every group, with the comparison in `Stages.cxx`.
`DelegateTest.cxx` is nine files: geometry, motion, materials, lights, volumes, cameras,
settings, edits, and the plugin and its lifetime, with the host the cases drive in `Hosted.h`.
`Hydra.md` says which file a delegate case goes in. Both suites list the same cases as before.

### Step 4 — moya's GPU and OSL suites

* `moya/tests/cuda`, `moya/tests/hip` and `moya/tests/osl` split into subdirectories, as step 2
  does for the main suite. The HIP and CUDA builds compile each moved file, and the OSL builds run
  `moya_osl`.

**Done.** Each suite keeps `TestMain.cxx` at the top of its directory, beside the cases that
check its own part of `moya/libmoya`: `device/hip`, `device/cuda` or `osl`. The other cases
are in the directories of moya's suite that mirror what they check, such as `denoise/`,
`scene/` and `material/`. The scenes rendered are in `renders/`, the bench's cases in `tools/`
and the stage's in `stages/`. Each suite's helpers are in `support/`, and the programs
a GPU suite launches, with `Filtered.h`, in `support/programs/`. `moya_osl`'s cases that run OSL
on a GPU device are in `device/`, and its shaders in `shaders/`. Each helper is included by its
path from the root. RunningAndTesting.md says where a case of each suite goes. moya_hip and
moya_osl list the same cases as before; moya_cuda's cases are the same by their names, since the
suite skips before listing on a machine with no NVIDIA GPU.

### Step 5 — moya's fixtures

* `moya/tests/data` splits into one directory for each prefix its files carry. A file with no
  group moves into a directory named for its kind.
* Every case, generator and document that names a moved file names its new path.

**Done.** Each scene's files are in the directory of its group, its name up to the first hyphen:
`caustics/`, `compositing/`, `guiding/`, `materials/`, `osl/`, `paths/`, `raytrace/`,
`reference/`, `spec/`, `textured/` and `volumes/`. Each holds the scenes' committed descriptions
and hit views in `scenes/`. The files that scenes of more than one group read are in `images/`
and `materialx/`, and what Blender made is in `blender/` with its generators. Files keep their
names. `References.h` holds the rule, as `directoryOf()` and `fileOf()`, and `scenesWith()`
finds every scene file, so the cases that read every scene walk the group directories. The RIB
files name their documents and search paths from `moya/tests`, and the stages name theirs
relative to the stage. `moya_hip` and `moya_cuda` now depend on the copy of the fixtures, as
`moya_osl` does, so building either alone refreshes them. The suite lists the same cases as
before.

### Step 6 — The ui suite

* `api/ui/tests` mirrors `api/ui`: `component/`, `immediate/`, `input/`, `paint/`, `shell/` and
  `style/`.
* `MenuBarTest.cpp` splits by what it checks.

**Done.** `TestMain.cpp` stays at the top of `api/ui/tests`, beside the cases of `api/ui`'s own
files: the arranger, layout, transitions, images, focus, held components and keyboard driving.
The rest are in `component/`, `immediate/`, `input/`, `loader/`, `paint/`, `shell/` and
`style/`, each by what its cases check. `Typeset.h`, `Documents.h` and `Layer.h` are in
`support/`, each included by its path from the root, and the editor's suite names
`Typeset.h`'s new path. `MenuBarTest.cpp` is four files in `component/menu/`: how the bar is
drawn, the pointer, the keyboard, and the menus and items it holds, with the fixture they share in
`Bars.h`. The suite lists the same cases as before.

### Step 7 — The render suites

* `api/render/tests` and `api/render/tests/device` mirror `api/render/realtime`. The window suite
  stays as it is, at 9 sources.
* `LitSceneTest.cpp` splits by what it checks.
* The device suite's helpers, such as `Headless.cpp`, `Reference.cpp` and `Shapes.cpp`, move to a
  directory of their own. The ui and editor device suites compile `Headless.cpp` too, and name
  its new path.

**Done.** `TestMain.cpp` stays at the top of each suite. The other cases of `render` are in
`canvas/`, `entity/`, `frame/`, `lighting/`, `renderer/` and `resource/`, and in `vulkan/device/`,
`vulkan/frame/` and `vulkan/pipeline/`, each by what its cases check. `render_device`'s are in
`frame/`, `lighting/`, `renderer/`, `resource/` and four `vulkan/` directories under `device/`,
`vulkan/memory/` among them. Its helpers are in
`device/support/`, each included by its path from the root, and the ui's and the editor's device
suites name `Headless`'s new path. `LitSceneTest.cpp` is four files in `device/lighting/`: the
lit pass, its shadows, the world quads and effects drawn in it, and `LitScene`, with what they
share in `Stage.h`. Both suites list the same cases as before.

### Step 8 — The other directories and files

* `vertical3d/tests/control` mirrors `control/` and `control/chrome/`.
* `scripts/tests` mirrors `scripts/`, and `npm run typecheck` and the script tests find the moved
  files.
* `api/rib/tests/ReaderTest.cxx`, `api/engine/tests/EngineTest.cpp` and
  `vertical3d/tests/store/SceneTest.cxx` split by what they check.

**Done.** `vertical3d/tests/control` keeps the cases of `control/`, and those of
`control/chrome/` are in `control/chrome/`. `scripts/` holds 23 scripts at its top, so
`scripts/tests` cannot mirror it alone. Its tests of `lib/` and `gates.test.ts` are in
`lib/`, and those of the documentation site and its pictures in `docs/`. The gates' tests are
split by what a gate reads, as Gates.md's table says: `tree/` for the gates that read the tree,
`changes/` for those that read a change. A gate with modules of its own, such as `linkrule`,
`prose` and `failsfirst`, goes with the others that read what it reads. The tests of
`notices.ts`, `precommit.ts` and the two CI prune scripts stay at the top. `npm test` and CI
run `scripts/tests/**/*.test.ts`, and Gates.md says where a gate's test goes.
`ReaderTest.cxx` is four files: the read itself, its errors and refusals; the camera and
sampling; geometry; and shading, lights, transforms and motion. The handler more than one uses
is in `Handlers.h`. `EngineTest.cpp` is four files in `api/engine/tests/engine/`: start-up,
bindings and held keys, the events offered, and the loop with its captures. The app they drive
is in `Engines.h`. `SceneTest.cxx` is four files: round trips, writing only the changes, the
failures reported, and reading earlier versions, with what they share in `Scenes.h`. Each suite
lists the same cases as before. Both `UNSPLIT` lists are empty.

### Step 9 — The asset fixtures

* `api/asset/tests/data` splits its glTF fixtures from their generators, and groups the fixtures
  by what each checks. `asset_media`, which copies the same directory, reads the new paths.

**Done.** `data/` keeps the documents and the picture the asset suite's own cases read, with the
manifests in `manifest/`. The glTF fixtures are in `models/`, for the models the loader reads
whole, `skins/`, for the skinned and animated strips, and `flawed/`, for the files it refuses or
reads with a note. Files keep their names, and a case names a fixture by its path from `data/`.
The generators are in `api/asset/tests/generators/`, outside the copied directory, and rewrite
the committed fixtures byte for byte. `asset_media`, `render` and `render_device` name the new
paths. A model in `models/` resolves the albedo it names beside it, so the note the mesh
registry gives for `three_primitives.glb` names `models/albedo.png`. Testing.md says where the
fixtures and generators are. Each suite lists the same cases as before.

### Step 10 — The exemption list empty

* Both scripts' lists are empty, and are deleted.
* The plan moves to `completed/`.

**Done.** `UNSPLIT` is gone from both scripts. `dirsize.ts` lists only `COHESIVE`, and still
reports a listed directory back within the limit. `filelength.ts` lists nothing, so it has no
stale listing to report and its check takes no list. The scripts' tests drop the cases of the
lists. Conventions.md and Gates.md state both rules with no list of files still to be split.

---

## Outcome

Closed on 2026-12-17, with every step done.

* **Delivered.** `dirsize.ts` counts the sources of a directory under `tests/` and
  `filelength.ts` checks test files, with no exemption. Every suite's sources sit in
  subdirectories that mirror what they test, with helpers in `support/` and scenes rendered whole
  in directories named for what they check. The nine test files over 1000 lines are split by what
  their cases check. moya's and the asset suite's fixtures are split by group, and the asset
  generators sit outside the copied fixtures. Every suite lists the same cases as before.
* **What turned out differently.** `scripts/tests` cannot mirror `scripts/`, which holds 23
  scripts at its top, so the gates' tests are split by what a gate reads: the tree or a change.
  moya's two materials files that render stay in `material/` rather than a `materials/` beside
  it. The helpers kept `#pragma once`, so none needed a new include guard. `moya_hip` and
  `moya_cuda` now depend on the copy of the fixtures.
* **Left open.** Nothing. The 14 test files between 700 and 1000 lines were left alone, as the
  survey chose.
