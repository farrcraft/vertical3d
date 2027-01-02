# Testing

This document is for contributors. It explains how to run the tests, how the suites are
organised, how to write a test, and how to check a rendering change, including the tests that
draw on a GPU.

- [Running the tests](#running-the-tests)
- [How the suites are organised](#how-the-suites-are-organised)
- [Writing a test](#writing-a-test)
- [Checking that a new test fails first](#checking-that-a-new-test-fails-first)
- [Sanitizers](#sanitizers)
- [Fuzz targets](#fuzz-targets)
- [The render device suite](#the-render-device-suite)
- [The render window suite](#the-render-window-suite)
- [Reference images](#reference-images)
- [Verifying a rendering change](#verifying-a-rendering-change)
- [Traps](#traps)

## Running the tests

The tests use Boost.Test. Each suite is one executable, registered with ctest, and they build
with everything else.

```
ninja -C out/build/x64-Debug                       # builds the tests too
ctest --test-dir out/build/x64-Debug --output-on-failure
ctest --test-dir out/build/x64-Debug -R image      # one suite, by name
ctest --test-dir out/build/x64-Debug -N            # list the suites
```

`ctest` needs a developer environment. From a plain shell, `scripts\test.cmd` runs the same
`ctest` command and passes any arguments through, so `scripts\test.cmd -R image` runs one suite.
It runs as many suites at once as the machine has cores, unless `CTEST_PARALLEL_LEVEL` is set or
a `-j` argument names another number.

**Every suite has a time limit of 30 minutes.** ctest ends a suite that runs longer, with the
programs it started, and reports it as failed. The slowest suite takes about 10 minutes in the
slowest CI job, so one that reaches the limit has hung. `cmake/v3dHelpers.cmake` sets the limit on
each test it adds, from the CMake variable `V3D_TEST_TIMEOUT`, in seconds. A build whose suites are
slower is configured with a larger one. ctest's `--timeout` option does not change the limit,
because it applies only to a test that has none.

To run one test case, run the suite's executable directly with Boost.Test's `--run_test`:

```
out/build/x64-Debug/api/image/tests/v3dtest_image.exe --run_test=compare_identical_test
```

CI runs every suite on each pull request and on each push to `main`: in a Debug and a Release
build on Windows, with Clang and with GCC on Linux, and under the sanitizers. The Debug build runs
the editor's suites in a job of their own.
[CI.md](CI.md#the-jobs) lists the jobs and how long each takes, and
[Build.md](Build.md#building-off-msvc) says how the Linux builds are made.

## How the suites are organised

- **One suite per api library**, in `api/<lib>/tests/`, built as `v3dtest_<lib>`. A library nested
  inside another one's directory has its own suite: `asset_media` is in
  `api/asset/media/tests/`, `image_production` in `api/image/production/tests/`,
  `interchange_gltf` in `api/interchange/gltf/tests/`, `interchange_rig` in
  `api/interchange/rig/tests/`, `interchange_usd` in `api/interchange/usd/tests/`, and
  `material_materialx` and `material_textures` in
  `api/material/materialx/tests/` and `api/material/textures/tests/`.
- **One extra suite for the realtime renderer on a real device**, `render_device`, from
  `api/render/tests/device/`. See [The render device suite](#the-render-device-suite).
- **One more for the frame loop on a real window**, `render_window`, from
  `api/render/tests/window/`. See [The render window suite](#the-render-window-suite).
- **One suite per app that has logic worth testing**, in the app's `tests/` directory: moya,
  vertical3d, and the five demos under `demos/`.
- **One more for moya's Hydra render delegate**, `moya_hydra`, from `moya/hydra/tests/`. It loads
  the delegate through Plug, as a host does, and needs neither a window nor a GPU.
  [Hydra.md](../offline/Hydra.md#testing) describes its cases, and the case of moya's suite that
  renders through Blender with moya's add-on.
- **One more for each of moya's optional parts**, built only with its option on: `moya_hip` with
  `V3D_MOYA_HIP`, `moya_cuda` with `V3D_MOYA_CUDA`, and `moya_osl`, from `moya/tests/osl/`, with
  `V3D_MOYA_OSL`. A GPU suite skips where no GPU of its kind is present. `moya_osl` needs no GPU,
  but its cases of groups compiled for OptiX are built only with `V3D_MOYA_CUDA` on too.
  [RunningAndTesting.md](../offline/RunningAndTesting.md) says what each holds.
- **One more for the ui on a real device**, `ui_device`, from `api/ui/tests/device/`. It draws
  text through the text renderer and its glyph pages with the render device suite's headless
  device, whose `Headless.cpp` it compiles, from the faces in the shared data. It skips where
  there is no device, and CI fails it on a skip.
- **One more for the editor on a real device**, `vertical3d_device`, from
  `vertical3d/tests/device/`. It draws the editor's shaded pass through the render device
  suite's headless device, whose `Headless.cpp` it compiles. It skips where there is no device,
as that suite does, and CI fails it on a skip, as it does that suite.
- **One more for diorama on a real device**, `diorama_device`, from
  `demos/diorama/tests/device/`. It draws the village into an sRGB scene and into a
  floating-point one, through the same headless device. It skips where there is no device, and
  CI fails it on a skip.

- **A check of the glTF files a suite writes**, `<suite>_gltf_valid`, for `interchange_gltf` and
  `vertical3d`. The suite writes each file into `written/` beside its executable, and ctest
  then runs the Khronos glTF validator over them through
  `api/interchange/tests/validate.ts`. A file passes with no error and no warning. The validator
  comes from npm, so the check is added only where `npm ci` has run, and configure says when it
  is not. `v3d_validate_gltf()` in `cmake/v3dHelpers.cmake` adds it for a suite.
- **A check of the USD stages the writer writes**, within `interchange_usd` itself. Each case
  that writes a stage opens it and runs OpenUSD's `usdValidation` over it with every validator
  of the geometry, light, shading and utility libraries, and fails on each error one reports. The
  suite links those libraries, so their plugins sit beside it.

`ctest -N` lists every suite. The test sources are the record of what each suite checks. A change
with a testable CPU-side part is expected to add test cases.

Within a suite, the sources follow the tree's size rules
([Conventions.md](Conventions.md#directories)):

- **A test file sits in the subdirectory that mirrors the directory it tests.** A case of
  `vertical3d/src/scene/` is in `vertical3d/tests/scene/`. A suite's `TestMain` stays at the top
  of its `tests/` directory.
- **A file that checks a whole program rather than one directory** goes in a subdirectory named
  for what it checks, such as the scenes a renderer draws.
- **Helpers that several directories share** go in a subdirectory of their own.
- **A directory holds at most 15 sources, and a file at most 1000 lines.** A longer test file is
  split into files by what its cases check. A case keeps its name when its file moves or splits.
- **Fixtures** are grouped into subdirectories of the suite's data directory by what they are
  for. No gate counts them.

### What has no automated test

These have no automated test:

- `Feature::Window`, which opens an app's SDL window. The render window suite opens its windows
  through `window::Window` and not through the feature.
- Whether a sound from `audio::Player` is audible. An engine with no device gives back no
  voice, so most cases run without one. `audio_engine_a_sound_plays_at_its_gain_times_its_bus_test`
  opens SDL's dummy audio driver, which plays into nothing and needs no sound card, and reads
  back the volume each track is set to. `audio_engine_lets_the_dispatcher_go_test` needs SDL's
  audio subsystem to start, and fails on a machine where it cannot.
- The upload in `ui::paint::TextRenderer`, which needs a device. Its measuring and layout are
  tested with an upload that returns a handle and draws nothing.
- The FMOD event backend, in CI. Its cases in `FmodEventsTest.cpp` build only when
  `V3D_FMOD_ROOT` names an FMOD install, and CI has none: FMOD cannot be redistributed, and its
  download needs an account. They run on a machine where FMOD is installed.

`Engine::eventLoop()` renders, so a test cannot drive it. The order in which an event reaches the
app, the bindings and the engine is in `Engine::route()`, which a test calls directly with no
window.

## Writing a test

Add the sources to the suite's `tests/CMakeLists.txt`:

```cmake
v3d_add_test(image
	"TestMain.cxx"
	"CropTest.cxx")
target_link_libraries(v3dtest_image PRIVATE v3dlib_image)
```

`v3d_add_test(<lib> <sources>)` does the following:

- Builds `v3dtest_<lib>` and links Boost.Test.
- Adds the repository root to the include path, so a test includes its subject as
  `<api/<lib>/...>` like any other file.
- Registers the ctest entry `<lib>`, or the parts `v3d_test_parts` declared for it, with the
  working directory set to the executable's directory. Fixtures copied beside the executable then
  resolve by a relative path.
- Passes `--detect_memory_leaks=0`. Without it, Boost.Test reports a false leak in every suite
  that builds a `Logger`, because spdlog's registry is destroyed after the report.

A suite too slow to run as one ctest entry is split into parts, each an entry of its own, so
ctest can run them at once and reports each one's time.
`v3d_test_parts(<lib> PART <name> [RENDERS] CASES <pattern>...)`, called before the suite's
`v3d_add_test`, declares them:

- **Each part is the entry `<lib>_<name>`**, labelled `<lib>`, and also `renders` when it is marked
  `RENDERS`. It runs the suite with one `--run_test` for each of its patterns.
- **A pattern names units at the suite's top level**: cases, and Boost.Test suites, which run
  whole. It is a name with a `*` at its start, its end or both, as `--run_test` reads it.
- **The entry `<lib>_parts` fails when a unit is in no part or in two**, and when a part
  matches nothing. A case added under a name no part matches therefore cannot go unrun. One
  pattern of a part may match nothing, since a build can leave its cases out: moya's RGB build has
  no compositing references.

moya's suite is the one split this way.
[RunningAndTesting.md](../offline/RunningAndTesting.md#building-and-testing) says how its parts
are grouped.

You link the library under test yourself, and every other library whose header the suite
includes, rather than reaching it through the library under test. Each suite's `TestMain`
defines `BOOST_TEST_MODULE` and nothing else. The exceptions are `render_device`, `ui_device`,
`vertical3d_device` and `diorama_device`, whose `main` checks for a device first, and
`render_window`, whose `main` checks for a window.

A test file puts everything after its includes in one anonymous namespace, its suites and cases
as well as its fixtures and helpers. `BOOST_AUTO_TEST_CASE` declares a struct named after the
case, so two files in one executable with the same suite and case names would otherwise define
the same struct twice. clang-tidy's `misc-use-internal-linkage` reports a case outside one.
Fixtures and helpers come before the first case, and none of them holds mutable state at
namespace scope. [Conventions.md](Conventions.md#what-a-source-file-keeps-to-itself) has the
rules a test file shares with the rest of the tree.

A suite with fixture files copies a directory of them beside the executable through
`v3d_copy_directory`, which the suite's `tests/CMakeLists.txt` calls. It is a build rule whose
inputs are the fixtures, so an edited, added or deleted fixture is mirrored at the next build
whether or not the suite relinks. [Build.md](Build.md#data-directories) has the rule. Most suites
copy their `tests/data/` to `data/`. Some copy something else:

- `engine` copies `api/engine/tests/fixtures/` to `fixtures/`.
- `asset_media` copies the asset suite's `api/asset/tests/data/` to `data/`.
- `image_production` copies `api/image/production/tests/data/` to `production/`, and the image
  suite's fixtures to `data/`. `moya` copies the first to its own `production/`, and makes a
  texture from an image of each format and depth. `make_image_fixtures.ts`, in the suite's
  `tests/generators/`, writes them by hand, so no library under test made the file it reads.
- `render_device` copies `api/render/tests/device/data/` to `data/`.
- `ui` and `vertical3d` copy `api/ui/tests/fonts/` to `fonts/`: a monospaced face at which
  `api/ui/tests/support/Typeset.h` sets every character ten pixels wide, and a face that sets
  Hebrew. The helper's renderer tells a test each line it draws, through
  `TextRenderer::trace()`.
- `font` copies `api/font/tests/fonts/` to `fonts/`, and `ui` copies it into its `fonts/` too.
- `shell` copies `api/shell/tests/fixtures/` to `fixtures/`, and the shared `data/ui/` into the
  game fixture's `data/ui/`.

Some suites take data through the helpers an app uses instead:

- `font` and `ui` take the shared font through `v3d_add_shared_data`.
- `pong`, `tetris`, `voxel`, `odyssey`, `diorama` and `vertical3d` take their app's `data/`
  through `v3d_copy_data`, to check the bindings it ships. pong's suite also checks its sounds
  document, and diorama's decodes every model it places.

See [Traps](#traps) for what the copy means when you add a fixture.

The asset suite's `data/` holds the documents and the picture its own cases read, and the
manifests in `manifest/`. Its glTF fixtures are grouped by what each checks. `models/` holds the
models the loader reads whole, `skins/` the skinned and animated ones, and `rigs/` the cut-out
rigs. `flawed/` holds the files it refuses or reads with a note. A case names a fixture by its
path from `data/`, such as `models/two_surfaces.glb`. The generators that write the glTF fixtures
are in `api/asset/tests/generators/`, outside the copied directory, and each generator's header
says why its fixture is shaped as it is. A `make_*_fixture.ts` generator writes glTF by hand
through `gltf_writer.ts`, and Node runs it from the root of the tree:
`node api/asset/tests/generators/make_skin_fixture.ts`. `make_blender_fixture.py` builds a rig in
Blender and exports it with Blender's own exporter. `make_rig_fixtures.py` builds the cut-out
rigs in Blender, exports them, and adds what Blender's exporter does not write.
`make_constraint_fixture.py` sets up constraints in Blender, exports the skeleton with them, and
writes the poses Blender solves them to. moya's `make_blender_smoke.py` simulates a puff of smoke in
Blender and keeps the grid Blender's own OpenVDB cache writes, and `make_blender_fire.py` does the
same for a small fire, whose flame grid lights it.
`make_blender_scene.py` makes a scene in Blender, saves it as `blender/scene.blend`, and writes it
with Blender's own USD exporter as `blender/scene.usda`, which moya's add-on for Blender is held to.
The editor's `vertical3d/tests/fixtures/make_blender_robot.py` imports the robot example's two
exports into Blender and exports each again with Blender's own exporters. The two exports are the
diorama's `robot.glb` and `fixtures/robot.usda`, and the editor's suite fails when either is not
what the example exports now. It compares everything but the numbers exactly. Each number must lie
within a hundred-thousandth of the larger or a millionth, whichever is more. Two compilers or maths
libraries may round a sine, a cosine or an arc tangent apart in the last bit. A failing case
leaves the export in `data_out/`. After copying a new export over either, run the generator again.
`make_robot_textures.py` beside it bakes the texture set the robot wears onto the robot's UVs, and
writes it to `vertical3d/data/scripts/examples/robot/`, where the example reads it.
`fixtures/robot_textures/` holds the same images, since `fixtures/robot.usda` names them beside it.
The suite fails when the two copies differ.
[Scripting.md](../editor/Scripting.md#running-a-script) gives the order to make them all again in.
Each generator's header gives the command line. The moya manual's data files in
`docs/manual/moya/scenes/data/` have generators of the same kind. `make_blender_sky.py` renders
Blender's sky to `sky.exr`, the image a dome light reads in the manual's pictures.
`make_blender_smoke.py` and `make_blender_fire.py` there simulate a plume of smoke and a fire
finer than the test fixtures, and keep only the grids the volumes picture reads.

**Python is allowed in two places only**, since Blender runs scripts only in Python. One is a
generator that Blender runs to make a fixture or a data file of the manual. The other is moya's
add-on for Blender, `moya/hydra/blender/__init__.py`, which Blender loads. Python appears nowhere
else in the tree, embedded in another file included. A generator that Blender does not run is
TypeScript, run by Node.

### Patterns the suites use

- **Test the decision, not the effect.** For example, the 2D clipping tests check the scissor
  rectangle that a batch carries out of `Canvas`, `canvas::Line` or a UI draw. The
  `vkCmdSetScissor` call that applies it needs a device.
- **Replace a platform dependency with a callback.** `ComponentRenderer` takes text measuring and
  text drawing as callbacks. `TextBoxTest` measures every character as ten pixels and keeps its
  clipboard in a `std::string`. Input tests hand `ui::Cursor` and `ui::Keys` a point or a key
  name rather than an SDL event.
- **Seed every random number.** `type::Random` gives the same sequence on any standard library,
  so particle and weather tests assert exact values.
- **Check an invariant, not a layout.** `textureatlas_regions_do_not_touch` fills every region
  and then checks that the texels around each one are still zero. The test passes wherever the
  packer puts the regions.
- **A round trip cannot find a symmetric fault.** A writer and a reader that both flip rows
  return the image they were given. `imagewriter_jpeg_orientation_test` calls libjpeg directly
  on one side of each check.
- **Round-trip through the file format.** `sprite_sheets_round_trip_test` serializes the
  document, parses the text again, and then loads it. This catches a key written under the wrong
  name or a number that changed type.
- **Write a picture for a person to look at** when a frame cannot be checked exactly. Write it to
  `data_out/` beside the executable, and assert what can be asserted: validation silence and a
  few properties of the picture.

## Checking that a new test fails first

A test that passes without the code it claims to test is a weak test.
[scripts/failsfirst.ts](../../scripts/failsfirst.ts) checks the cases a changeset adds. CI runs it
on every pull request that changes more than documents, and fails the pull request when a new case
passes on the base or is not run. Run it on the branch once before the branch is pushed, so that
CI does not find a weak test first. It builds in a worktree of its own, so run it in the
background beside the whole `verify` build:

```
node scripts/failsfirst.ts                  # the branch, from its merge base with main
node scripts/failsfirst.ts --commit <sha>   # one commit
node scripts/failsfirst.ts --list           # list the new cases, build nothing
node scripts/failsfirst.ts --build <dir>    # reuse a build other than out/build/x64-Debug
node scripts/failsfirst.ts --fresh          # start again from no worktree and no build
```

The worktree build reuses the packages the build `--build` names, and is configured with that
build's choice of what to build: `V3D_BUILD_APPS`, `V3D_BUILD_MOYA`, `V3D_LIBRARIES` and moya's
`V3D_MOYA_` options. A case in a suite that only an option builds, such as `moya_osl` with
`V3D_MOYA_OSL`, is checked by naming a build with that option on.

The worktree and its build stay between runs, in `v3d-failsfirst\<build name>` under the system
temporary directory, or in the directory `--scratch` names. A run resets the worktree to its head
and configures the build again from no cache. A file whose bytes are the same as on the last run
keeps its time, so the build compiles only what differs. A second run on the same commit
compiles nothing. One run at a time uses a directory: a second run stops and says which process
holds it. `--fresh` removes the directory first, and deleting it by hand does the same.

The script finds the Boost.Test cases the changeset adds and the suite each one belongs to. It
builds those suites in a separate git worktree, with every file outside a `tests/` directory at
its base version, and runs each new case there. Each case should fail or fail to build. A case
fails only when Boost.Test reports a failed check. A binary that cannot start, or that exits
with an error and reports no failure, is "not run". A case that passes is a weak test, and the
script exits with 1. A case that was not run, or was skipped, leaves it unchecked, and the script
exits with 2. A case the binary does not hold, inside a preprocessor conditional block such as
`#if defined(V3D_MOYA_BLENDER)`, is "not built here": the build leaves it out by design. It is not
checked, and does not change the exit status. Run the script on a build that meets the condition
to check it.

A case can guard against a defect that only the change itself makes possible, such as a double
release under a release rule the same change adds. That case passes on the base by design. Its
doc comment says so in a line that starts `Passes before the change:` and gives the reason:

```cpp
/**
 * A source released twice hands its set back once.
 *
 * Passes before the change: a second release can find the material only while a released one
 * goes on resolving for its queued frame, and that rule is part of the same change.
 **/
```

The script reports such a case as "passes, stated", prints the reason, and does not fail. The
reason has to name what the change adds that makes the defect possible. A reviewer reads it,
and a reason that does not name one makes the case a weak test.

A case can also be added for code that is already in the base, which the change does not touch.
That case passes on the base too. Before adding the line, break the code by hand and watch the
case fail; the script cannot do that check. Then the case's doc comment has a line that starts
`Covers the base:`. It names the commit that brought the code, and says how the code was broken:

```cpp
/**
 * Each pan command moves the target along its own direction.
 *
 * Covers the base: 5fa4cebf added the controller. Checked by swapping panUp and panDown in
 * simulate(), which fails this case.
 **/
```

The first run of seven or more hex digits in the line is the commit. When the base contains that
commit, the script reports the case as "passes, covers the base", prints the line, and does not
fail. A commit the base does not contain, including one the change made, does not count, and the
case is a weak test. A reviewer reads how the code was broken. Breaking it has to fail the case
for the reason the case is about, not by a crash.

**A file restored by copying keeps the copy's older timestamp**, so a build of hand-broken code
can test the old code. ninja sees the source as older than its object and does not rebuild it.
Restore the file by writing its text, or set its modification time to now.

The worktree build is separate from `out/build/x64-Debug`, or the build `--build` names, and
installs no packages. It reuses the packages that build installed, and its link job pool if it
has one. The script's header lists its limits. A `render_device` case needs a Vulkan device, and
a `render_window` case a window too. Without one the case is reported as skipped. A case that
fails only because it reads a fixture the change added has to be read by hand.

## Sanitizers

`-DV3D_SANITIZE=ON` builds the tree with AddressSanitizer, which reports an out of bounds
access, a use after free and a leak. With Clang or GCC it adds the undefined behaviour
sanitizer, which reports signed overflow, a misaligned access, an invalid shift and a null
dereference. Its `vptr` check is off, because thorvg is built without the type information it
reads. A report ends the program with a failure, so a suite that triggers one fails. Only the
tree is instrumented, not the vcpkg packages, so a fault inside a package goes unreported.

- **A Debug build under GCC or Clang is optimised at `-O1`.** Unoptimised code under both
  sanitizers runs about four times slower than a plain Debug build. `-O1` keeps every check, and
  the frame pointer stays, so each report's stack is whole. MSVC's build is left unoptimised.
- **A generator is not instrumented.** A generator is a program the build runs to write a source,
  such as `moya_albedo` and `moya_rgbtable`. `v3d_optimise_generator` builds one under GCC and
  Clang with `-O2` and without the sanitizers in every configuration, because the build waits on
  its output. Unoptimised under the sanitizers, one runs for most of an hour. The suites check the
  kernel code the generators run, under the sanitizers.

- **OpenUSD's own allocations are not reported as leaks on Linux.** Its registries and
  singletons are made on first use and never freed, so every program that opens a stage would
  end with a leak report. [scripts/portable/lsan.supp](../../scripts/portable/lsan.supp)
  suppresses each leak whose stack passes through one of OpenUSD's libraries, and build.sh sets
  `LSAN_OPTIONS` to read it. A sanitized build run outside build.sh sets it the same way.
- **AddressSanitizer's container-overflow check is off in build.sh and mac.sh**, through
  `detect_container_overflow=0` in `ASAN_OPTIONS`. libc++ marks a vector's unused capacity, and
  the vcpkg packages are not instrumented, so a vector that one of them changes is reported
  falsely. Boost.Filesystem's `recursive_directory_iterator` is one. The scripts also set
  `abort_on_error=0`, so that a report ends the suite on macOS. A sanitized build run on a Mac
  outside the scripts sets both the same way.
- **The editor's evaluator runs under the thread sanitizer**, which reports two threads that use
  one value with no order between them. It cannot be used with the other sanitizers, and the
  editor does not build in the portable job. The project in
  [scripts/portable/threads](../../scripts/portable/threads/CMakeLists.txt) therefore builds the
  evaluator, the api libraries it uses and the cases that need no document. A new source the
  evaluator needs is added to that project, or it does not link in CI. The gate `threads.ts`
  reports a listed source that calls into one left out. It takes a source as needed when a listed
  one includes its header and names something it defines. Where the project links without the
  source, the gate's `EXCEPTIONS` lists the two with the reason. build.sh's `threads` stage runs
  the cases ten times, or `THREADS_ROUNDS` times, and `scripts\portable.cmd threads` runs that
  stage in the image. Its container is given `--security-opt seccomp=unconfined`, since the
  sanitizer turns off the randomizing of addresses and Docker's default profile refuses that.

- **CI** builds the Linux job's libraries with both sanitizers, and every suite there runs
  under them. See [Build.md](Build.md#building-off-msvc) for which libraries those are. Of the
  renderer's suites it runs `render` alone, through build.sh's `render` stage, since the others
  need a device or a window. `scripts\portable.cmd render` runs that stage in the image.
- **On Windows**, the `asan` preset builds the whole tree with MSVC's AddressSanitizer. MSVC has
  no undefined behaviour sanitizer. Run it before a change to code that only Windows builds,
  such as the renderer, the window or an app:

  ```
  cmake --preset asan
  cmake --build --preset asan
  ctest --preset asan
  ```

  The program finds the sanitizer's runtime DLL through the developer environment's `PATH`, so
  run a sanitized executable from one. `scripts\test.cmd` does not reach this build directory.

  The build defines `_DISABLE_STRING_ANNOTATION` and `_DISABLE_VECTOR_ANNOTATION`. The vcpkg
  DLLs are not instrumented, and a string one of them grows would otherwise be reported as a
  container overflow. Its stack is laid out differently from the other builds. A suite that
  reads an uninitialised value can pass in those builds and fail in this one.

Background: [ADR-0173](../adr/project/0173-testing-the-suites-also-run-under-the-sanitizers.md)

## Fuzz targets

A fuzz target passes one input to one of the parsers this tree writes itself, through the
`LLVMFuzzerTestOneInput` entry point that libFuzzer calls. Each one checks only that no input
makes its parser misbehave. Whether the parser accepts the input does not matter.

| Target | Parser | Corpus |
|---|---|---|
| `v3dfuzz_tga` | `image::reader::Tga` | [api/image/tests/data](../../api/image/tests/data) |
| `v3dfuzz_bmp` | `image::reader::Bmp` | [api/image/tests/data](../../api/image/tests/data) |
| `v3dfuzz_psd` | `image::production::layer::decode` | [api/image/production/tests/data/layers](../../api/image/production/tests/data/layers) |
| `v3dfuzz_rib` | `rib::Reader` and its lexer | [api/rib/tests/data](../../api/rib/tests/data) |

**Every build builds the targets, and ctest runs each over its corpus once**, as the ctest entry
`fuzz_<name>`, labelled `fuzz`. Without libFuzzer, a target links a small main that passes each
file it is given to the entry point. `ctest -L fuzz` runs only these entries.

**`-DV3D_FUZZ=ON` links the targets with libFuzzer** and instruments the tree for it. It needs
Clang, so it builds only off MSVC. Given a corpus directory and no `-runs`, a target then fuzzes
until it finds a failure or is stopped. The first directory it is given is where it keeps the
inputs that reach new code.

**A pull request fuzzes each target for 60 seconds**, in the Linux job's `fuzz` stage, under both
sanitizers. [scripts/portable/build.sh](../../scripts/portable/build.sh) configures the libraries
that declare a target, image, image_production and rib, and builds the targets alone. It keeps the
inputs it finds under the job's work directory, and `FUZZ_SECONDS` changes the time.
`scripts\portable.cmd` runs the same script locally and keeps its work in a Docker volume, so each
local run carries on from the corpus of the last.

**A scheduled run fuzzes each target for 90 minutes**, twice a week, from the corpus the last one
kept. [CI.md](CI.md#the-scheduled-run) describes the run.

**A failure keeps the input that caused it**, and the other targets are still fuzzed. libFuzzer
writes the input under the work directory's `crashes/`, named for the target and `crash-<hash>`,
and prints it in the log. A scheduled run that fails puts the input in the issue it opens. Fix
the parser, then add the input to the library's suite as a test case that fails without the fix.

**A new parser of a file format gets a target.** Write `api/<lib>/tests/fuzz/<Format>Fuzzer.cxx`,
and register it in the suite's `CMakeLists.txt`:

```
v3d_add_fuzzer(<name> "fuzz/<Format>Fuzzer.cxx" LIBRARIES <target>... CORPUS <directory>...)
```

The corpus is the suite's fixtures, which hold a valid file of the format and the malformed ones its
tests already check. A target in a library other than image, image_production and rib also adds the
library to the `fuzz` stage's list in `scripts/portable/build.sh`, or CI never fuzzes it.

Background: [ADR-0174](../adr/project/0174-testing-the-hand-written-parsers-are-fuzzed.md)

## The render device suite

`v3dtest_render_device` tests the realtime renderer on a real Vulkan device. Its cases create a
device with no window surface, record frames into an offscreen render target, and read the pixels
back with `vulkan::frame::Capture`. Every case asserts two things:

- The validation layer reported nothing, neither an error nor a warning. `silent()` reads the
  counts from `vulkan::device::Instance::errors()` and `warnings()` rather than from the log, and
  reports `firstError()` and `firstWarning()` when a count is not zero. A warning is a call the
  layer accepts but expects to be a mistake, such as a vertex attribute no shader reads.
  `silent()` is false when the layer is not on, whether it is not installed or its library cannot
  be loaded, so the case fails. `Headless` counts the errors again when it is destroyed, and fails
  the case if there are any, because `silent()` runs before the case's own objects are destroyed.
- The pixels or values are what was drawn. A few cases compare against a committed reference
  image (see [Reference images](#reference-images)). The rest check chosen pixels or values by
  hand.

`InstanceTest.cpp` is the exception. It checks that the instance is made with validation off when
the layer's library cannot be loaded, so it draws nothing. It gives the loader's answers itself, and
also uses the real loader where the process is not elevated.

A case builds a `v3d::test::Headless` from `device/support/Headless.h`: an instance, a device and a
context of its own. For a frame whose every pass names its own target, `draw(frame, target,
&capture)` records the frame, copies the target's colour or depth into the capture, submits, and
waits. `picture(frame, target, path)` does the same, writes the colour to a png, and returns it
read back from the file. A case that draws into the frame's own image, records several frames,
or copies one layer still records and submits by hand.

Some cases build a pipeline rather than drawing, because only a device can reject a pipeline
shape that no renderer in the tree uses. One of them reads how much the pipeline cache holds after
each build. It shows that a pipeline asked for twice is compiled once.

Cases that cannot be checked exactly, such as a lit and shadowed scene, a skinned mesh mid-clip,
or a particle effect, assert validation silence and a few properties. They write what they drew to
`data_out/` (for example `lit_scene.png`, `skinned_bend.png`, `fire_*.png`) for a person to
inspect.

### Where it runs

- **In CI**, the runner has no GPU. CI installs lavapipe, Mesa's software Vulkan driver, and
  points the Vulkan loader at it. Every case in the suite runs there, with synchronization
  validation on (`VK_LAYER_VALIDATE_SYNC=1`).
- **Locally**, the suite runs on your GPU.

### When there is no device

`main` checks for a usable device before Boost.Test starts. With no device, the executable exits
with code 77, and ctest reports the suite as `Skipped` (set by
`set_tests_properties(render_device PROPERTIES SKIP_RETURN_CODE 77)`).

The check is in `main` rather than in each case because a suite whose every case skips exits
with zero, and ctest would report a pass.

**In CI a skip is a failure.** The suite runs in a workflow step of its own rather than through
ctest. That step fails the job on exit code 77, because lavapipe was installed and the loader
should have found it. Locally
a skip is correct, since a machine may have no Vulkan device.

This is a separate executable from `v3dtest_render`, which tests the renderer's CPU-side code,
so that `v3dtest_render` runs on any machine.

Background: [ADR-0007](../adr/project/0007-ci-render-tests-on-software-vulkan.md)

## The render window suite

`v3dtest_render_window` tests what only a window can show: `WindowRenderer` acquiring, recording and
presenting to a swapchain. Each case opens a small SDL window, builds an `WindowRenderer` on it, and
closes both when it ends. Every case asserts validation silence, as the device suite's do.

`main` opens one window before Boost.Test starts. When SDL cannot start, the window cannot be
made, or no device can present to it, the executable exits with 77 and ctest reports the suite
as `Skipped`. The reason is printed to the console.

A window appears on the screen for each case while the suite runs.

**In CI a skip is a failure here too.** The Windows runner opens a window, and lavapipe presents
to it. The suite runs in a workflow step of its own rather than through ctest, and fails the job
on exit code 77. A skip there means the window or the swapchain stopped working and no
`WindowRenderer` case was checked.

## Reference images

### Realtime references

`api/render/tests/device/data/` holds six reference images: `quad.png`, `textured_quad.png`,
`world_near_first.png`, `world_far_first.png`, `world_clip.png` and `world_paint.png`. A case
compares its capture with `checkReference()`, at a tolerance of zero.

A reference must be identical on every conformant Vulkan driver, including lavapipe in CI and
your GPU locally. A reference may therefore contain only output that the Vulkan specification
fixes exactly:

- Geometry that is axis-aligned and lies on whole-pixel boundaries, so no pixel is partly
  covered.
- Colour channels of exactly 0.0 or 1.0, or texels sampled at one texel per pixel.
- Blending only where the result equals the source, such as an opaque source, or where every
  channel blended and every factor is 0 or 1, so each sum and product is 0 or 1 again.

A reference must not contain any of these, because the specification allows drivers to differ
on them:

- A partly covered pixel.
- Partial alpha.
- A magnified or minified texture sample.
- A multisample resolve.
- An interpolated channel value that is not at 0.0 or 1.0.

A texture and a render target are read through a linear sampler, the default
`vulkan::pipeline::Sampler::Spec`. A textured reference must therefore draw its texture at
exactly one texel per pixel. Only two samplers use nearest filtering: the one `Grade` reads the
scene through, and the one a sampled `DepthBuffer` is read through. A case that draws through
those is still bound by the rules above.

A case that needs anything outside these rules checks chosen pixels by hand and has no
reference.

`checkReference()` writes what was drawn to `data_out/<name>.png` whether it matched or not. To
change a reference on purpose, copy that file over the committed one. The test never writes to
`data/`.

Background: [ADR-0054](../adr/project/0054-testing-golden-images-hold-only-spec-exact-output.md)

### moya references

The moya suite renders scenes on the CPU and compares them with committed pictures in
`moya/tests/data/`. A scene's name begins with its group, such as `caustics-` or `paths-`, and its
files are in the directory of that group, so `caustics-ball.rib` is in `data/caustics/`. A file
that scenes of more than one group read is in a directory named for its kind: `images/` holds the
pictures they show, and `materialx/` the MaterialX documents of RI's surfaces. `blender/` holds
what Blender made, and the scripts that make it. `osl/` holds the OSL shaders beside the OSL
scenes.

- `foundation-chart.png` is rendered by moya, from code alone, and only in a spectral
  build.
- `paths-*.exr` are rendered by moya's path tracer from the `.rib` file beside each, and
  only in a spectral build. They cover a furnace, a room under a dome, RenderMan's shaped lights,
  RI's standard lights, mesh lights, lights that `Illuminate` links, and a light that
  `paths.ies` shapes. Each holds the beauty as `R`, `G` and `B` floats and the standard error of
  each pixel's luminance as `error`.
- `guiding-room.exr` and `caustics-*.exr` are rendered the same way. The room is closed but for a
  gap in its ceiling, and is guided. Its render is also held to its twin that is not guided,
  within the same bounds as a committed render. The caustics scenes walk their light samples
  through marked casters. One holds a glass ball and a dispersive ball on a floor under a point,
  a rect and a distant light. One is a pool of rippled water under a sun. One is a dispersive
  prism that splits a small light seen through it.
- `materials-*.exr` are rendered the same way, from scenes whose every surface is OpenPBR's. One
  puts a sphere of each of OpenPBR's lobes in a white furnace. One holds a metal, a glass, a
  coated, a fuzzed and a thin-filmed sphere. The others hold a textured quad, a normal-mapped
  sphere, a cut-out card, and a subdivision surface its material displaces.
  `materials-patterns.mtlx` holds the materials they read from a document.
- `volumes-*.exr` are rendered the same way, from scenes of media, subsurface and hair. They
  hold a ball of fog under a spot light, two balls of a medium that scatters and absorbs each
  channel differently, and a glass ball of amber liquid. A puff of smoke and a fire are grids
  Blender simulated, `blender_smoke.vdb` and `blender_fire.vdb`. `volumes-fire.mtlx` gives the
  fire its glow. A marble ball and slab and a skin-toned figure scatter below their surfaces, and
  a lock of hair hangs under a key light and a light behind it.
- `reference-*.exr`, `raytrace-*.exr`, `spec-cube.exr` and `textured.exr` are rendered the same
  way, from scenes written for RI's own surfaces and lights. `checked.mtlx` and `bumpy.mtlx`
  define two RI surfaces of their names, which the scenes read from the shader search path, and
  `rippled.mtlx` holds a displacement.

The scenes of the moya manual are held to rendering, not to a committed picture. The
`moya_manual` part renders every RIB file under `docs/manual/moya/` small, with its shaders and
data files, and fails on a line logged as a warning or an error.
[RunningAndTesting.md](../offline/RunningAndTesting.md#building-and-testing) says how. The
manual's pictures are made by `scripts/pictures.ts`, which no test runs.

The chart is compared by `image::compare` at a tolerance of 1, which absorbs floating-point
rounding differences between compilers. It reports the worst pixel and by how much. A failing
case, or a case with no reference yet, writes what it rendered to `data_out/` beside the
executable. Copy that file over the reference to change it on purpose.

Every traversal moya has is checked against the brute-force traversal, the oracle. It
tests each ray against every placed primitive, so its nearest hit is right by construction. A
case traces a fixed set of rays through both, and each ray meets the same primitive at a
distance within a tolerance, since the two round apart.
[Traversal.md](../offline/Traversal.md#the-brute-force-traversal) states how it places the scene.

A BSDF's samples are checked against its density by chi-squared, through `densityFit()` in
`moya/tests/support/Scattering.h`, which every lobe's case calls.

- **The sphere about the shading normal is cut into bins even in the polar angle and the turn**,
  40 by 80, so a narrow lobe falls across many. Each bin expects the BSDF's density integrated
  over its solid angle on a finer grid.
- **Bins expected to hold fewer than five samples are pooled into one.**
- **A specular sample falls in no bin**, so the bins expect only what the density holds.
- **A fit passes below six deviations above its mean**, a false failure less than once in a
  billion.
- **Each sample's density is checked** against the BSDF's density for its direction.

`furnace()`, beside it, is the mean weight of a BSDF's samples, as the scatter stage weighs each:
what the BSDF returns of a white furnace's light along outgoing. A lobe's case checks it against
the energy a closed form says the lobe keeps, or against the lobe's value integrated over the
hemisphere. A dielectric's case multiplies each sample that crosses the surface by eta squared,
so it counts energy rather than radiance. A case checks a lobe's reciprocity by its value with
the two directions swapped, each divided by the square of the index on its outgoing side where a
lobe transmits.

A noisy picture is compared within its standard errors, not byte for byte. `film::furthest()`
finds the pixel whose luminance lies furthest from an expected value, or from another picture,
in standard errors. `film::mean()` gives a region's mean with its error, and `film::sigmas()`
measures an estimate against a value or another estimate. An error is never taken as less than
a ten-thousandth of the larger of 1 and the value compared. A pixel whose samples all agree has
an error of 0, as many do in an RGB build, and it is held to rounding. A case chooses how many
standard errors it allows. A picture of many pixels lies a few errors from its mean somewhere by
chance, so a case over every pixel allows more than one over a region's mean.
[Film.md](../offline/Film.md#a-pixels-noise) states how a pixel's error is estimated.

- **A path tracer's render is compared with its committed one this way**, every pixel within
  five standard errors, and the mean luminance of the whole picture within five of its error. A
  change too small to show in any one noisy pixel, such as one seen through glass, still moves
  the mean. The same samples are drawn on every run, so a render lies far less than an error
  from its reference unless its light changed. Rounding between compilers stays inside the
  bound. A second case renders each scene with every light twice as bright and checks that
  the comparison fails it. RI's `constant` surface emits its colour, so that case doubles its
  colour too, and a scene lit by it alone fails as well. A third renders each material scene
  with every surface's base at half its weight, and checks that the comparison fails it too. A
  fourth renders each scene of media or subsurface with its media changed: every VDF's
  absorption and scattering four times as large, and every subsurface colour halved. The
  comparison fails that too.
- **Every device is held to the same committed renders.** A comparison takes the device it
  renders on, and a GPU's suite runs it on the GPU. The renders are the CPU's, and a GPU's lies
  within the same bounds of them, since both draw the same samples.
- **The compositing scenes, `compositing-*.rib`, are compared the same way**, channel by channel.
  Their committed EXR holds every float of each pixel, the beauty's errors, each pixel's deep
  samples flattened with their count, and each Cryptomatte layer's manifest. The beauty and
  every channel lie within five of the beauty's errors. Each Cryptomatte ID matches bit for bit,
  each manifest exactly, and each pixel's count of deep samples exactly. A second case renders
  each with every light twice as bright, and checks that the comparison fails it.
- **A reference scene written in USD is held to its RIB file**, by one case for each group of scenes
  in `moya/tests/stages`, with the comparison in `Stages.cxx`. The `.usda` beside a `.rib` file
  makes the same scene, by moya.exe's descriptions, but for the differences its case lists with
  their reasons. A path scene's stage renders through moya.exe within the same bounds of its RIB
  file's render on the CPU, made by the case, which draws the same samples. A guided scene's stage
  gives the very floats its RIB file gives, and makes its objects in the same order, so its render
  matches the RIB render's bit for bit. One ray that goes another way changes what the field learns,
  and with it every sample after, so two renders that differ in a last bit differ across the picture
  on another compiler's mathematics. A camera and a light given as a matrix or a screen window read
  the same on both sides, where an angle or an aim is rounded differently. The committed render is
  not the bound, because moya.exe's EXR holds no errors and the reference cases already hold the RIB
  render to it. A render that differs is left in `data_out/` as `<scene>-usd.exr`. Every `.usda` in
  the directory belongs to a case. [Hydra.md](../offline/Hydra.md#testing) says how a stage says
  what a RIB file says.
- **Channels that split every path one way are checked to add up to the beauty**, in
  `LightPathsTest.cxx`. The first bounce's lobes sum to the beauty within float rounding, and
  the light groups, the lights of no group and the emitting objects sum to it too. A group's
  channel added to the beauty once more matches a render with that group's lights twice as
  bright, within the errors.
- **A render with no reference, or one that differs, is left in `data_out/`** as the EXR to
  commit and a PNG to look at. A GPU's render is named with `-gpu` after the scene, and is never
  committed. Copy the EXR over the reference to change it on purpose. When
  the Linux `whole` job fails, it uploads every suite's `data_out/` as the artifact
  `data-out-<compiler>`. whole.yml's `macos` job uploads it as `data-out-macos`.
- **The fixtures are mirrored beside the suite when it builds.** A changed `.rib` file is copied
  at the next build, and the suite tests that copy.

Each `.rib` file also has what moya makes of it committed in the `scenes/` directory beside it:

- `<scene>.txt` is the scene's description, as `moya --scene` prints it. The suite reads every
  file through the scene client and compares the two exactly.
- `<scene>.exr` is the scene's hit view, as `moya --hits` writes it. The suite traces every file
  and compares the two. Depths agree to a ten thousandth of the depth, normals to a ten
  thousandth, and what each ray met exactly. A pixel on an edge, where a neighbour's ray met
  something else, is left out, since rounding between compilers can take a ray to either side.
- **The hit view is checked against the brute-force traversal.** Each scene's hit view is traced
  through the brute-force traversal too. The hit view through the hierarchy matches it in every
  channel, in every scene, but on an edge of either view.

Write both files again with `moya --scene` and `moya --hits`, from `moya/tests/` with `--file
data/<group>/<scene>.rib`, when moya changes what a scene makes on purpose. A material scene
names its MaterialX documents and pictures from there, so read from anywhere else it loses them.
`--scene` writes to standard output, so its line endings are made LF before the file is
committed.

### moya's benchmark

`moya_bench` times moya's hierarchies over fixed scenes, as
[Traversal.md](../offline/Traversal.md#speed) describes. The suite runs one short pass of it,
`--quick` at the architecture's oldest instruction set, SSE4.2 on x86-64, in every build. It
checks that each scene and each room are timed, so it keeps working. It checks that each scene of
the table of sampling differs in error from its twin with guiding or walks off. It checks that the
Hydra delegate syncs each scene's stage, and that each edit to the painted room's stage rebuilds
what the same edit rebuilds in a session. The OSL suite runs the same pass in a build with OSL,
and checks that the OSL room and its twin in MaterialX are timed, and that each one's materials
compile in a time. Each GPU suite runs the same pass where its GPU is present, and checks that
GPU's tables, which a build with a GPU back end prints after the CPU's. It holds the rays a sample
the GPU counts to the CPU's, since a sample makes the same choices on both. The textured room is
the exception, since a path that misses a page of texture traces again. The benchmark's numbers
mean something only in a Release build, `x64-Release` or one with a GPU back end. Compare a change
against `moya/bench/Baseline.md` on the machine it names, and write that file again from a fresh
run when a change moves the numbers on purpose.

## Verifying a rendering change

CI checks the four reference images and every other device case. That does not cover anything
blended, filtered or antialiased, which is most of what the renderer draws. Check a rendering
change locally by running an app and reading its log.

1. **Run the app and read its log.** [api/engine/README.md](../api/engine/README.md#logging)
   says where it is. When the Khronos
   validation layer is installed, the renderer turns it on and sends its messages to the log
   through `vulkan::device::Instance`. A clean run has no validation messages, so a silent log
   is the result you want. Without that routing, a loaded layer prints nothing, which looks the
   same as a clean run. The log's "Created vulkan instance" line says whether validation is on.
2. **Run with synchronization validation** after changing a barrier, an image layout or a
   semaphore wait stage. Set `VK_LAYER_VALIDATE_SYNC=1` in the environment. It reports hazards
   that ordinary validation does not, such as:
   - a barrier whose first scope misses the stage that a semaphore is waited at;
   - a present that is not ordered after the transition to `PRESENT_SRC`;
   - a layout transition whose first scope names a stage but no access, so its write is not
     ordered after the previous frame's write to the same image.

   CI runs the test suites with it on. It does not run the apps.
3. **Run the render device suite** on your GPU: `ctest --test-dir out/build/x64-Debug -R
   render_device`.
4. **Look at the picture last.** Screenshots and the `data_out/` images are for checking what
   the log and the tests cannot.

### Driving a running app

- **Capture a window with `PrintWindow`, using flag 2.** It draws the window's own content,
  swapchain output included, whatever window is in front. A capture of the screen area instead
  records whatever is on top, unless the app's window is confirmed to be the foreground window.
- **Send keys with `keybd_event`.** SDL reads the arrow keys sent by .NET's `SendKeys` as
  nothing, though it reads Escape and Enter. Send each key's down and up as separate events.
- **A mouse message posted to an SDL window does nothing.** SDL does not read the mouse from
  posted messages. A click path is left to its tests.
- **Close an app by posting `WM_CLOSE` to its window.** SDL turns it into a quit request, so
  `release()` runs and the app writes what it writes on a clean exit. Ending the process skips
  `release()`.
- **A `debug` line is not evidence that code ran.** The log is flushed at `info` and above. Debug
  lines wait in the buffer, and ending the process discards them. Log at `info`, or quit the app
  cleanly, before reading the log.

## Traps

- **A deleted copy of the fixtures is not copied again.** The copy's rule is satisfied by its
  manifest in the build directory, which deleting the copy leaves in place. Delete the manifest
  too, as [Build.md](Build.md#data-directories) says, or let the next edit to a fixture copy
  the whole directory again.
- **Boost.Test prints a one-byte enum as a character.** An unscoped enum with a `std::uint8_t`
  or `std::int8_t` base reaches the stream as a `char`, so a failed `BOOST_CHECK_EQUAL(a, b)` or
  `BOOST_TEST(a == b)` reports unreadable bytes. Compare such enums with `BOOST_CHECK(a == b)`,
  or wrap the comparison in a second pair of parentheses, `BOOST_TEST((a == b))`. Neither
  prints the operands. A scoped enum does not compile in either printing form.
- **Run the moya executable from its own directory.** It is
  `out/build/x64-Debug/moya/moya.exe`. Started from another directory it can stop on a
  missing-DLL dialog and use no CPU, which looks like a hung render.
- **A debug moya render is slow.** It renders `raytrace-scene.rib` at 320 by 240 in about 25
  seconds.
