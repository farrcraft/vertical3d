# Running and testing moya

How moya is laid out, and how to build and test it.

## Running moya

moya is five CMake targets, and it is built on one api library:

| Directory | Target | Contents |
|---|---|---|
| `moya/libmoya` | `v3dlib_moya` | The renderer. At its root, moya's run-time directory, where the CPU device, the GPU devices and the material library find their files: the running executable's directory, unless a host such as hdMoya places it elsewhere. Namespace `v3d::moya` |
| `moya/libmoya/ri` | `v3dlib_moya` | The RenderMan Interface: the scene client that RIB requests reach. Namespace `v3d::moya::ri` |
| `moya/libmoya/osl` | `v3dlib_moya` | Open Shading Language: what loads `moya_osl`, holds the shading systems and groups it makes, reads a shader's parameters through it, gives a shader the shading point, moya's services and moya's textures, and runs a scene's groups from the CPU's texture access. Namespace `v3d::moya::osl` |
| `moya/libmoya/osl/library` | `v3dlib_moya_osl`, `moya_osl` | The table of entry points `moya_osl` exports, and with `V3D_MOYA_OSL` on, `moya_osl` itself, which links OSL's shading system, compiler and query, holds moya's renderer services, compiles groups to PTX where OSL is built with OptiX, and is loaded from moya's run-time directory. Namespace `v3d::moya::osl::library` |
| `moya` | `moya` | The command-line driver, `moya.cxx`, and its demo scenes in `moya/data/` |
| `moya/tests` | `v3dtest_moya` | The test suite, run by ctest as the parts named `moya_<part>`, labelled `moya` |
| `moya/tests/osl` | `v3dtest_moya_osl` | The cases that run OSL through `moya_osl`, among them a shader's globals, spaces, attributes and traces, those of a material's OSL nodes that need a shader read, OSL patterns rendered against their twins in MaterialX, the reference scenes of OSL shaders, OSL's texture reads against the image node's, OSL's closures against moya's own models, `moya_bench`'s OSL room, and with `V3D_MOYA_CUDA` on too, groups and moya's services compiled to PTX for OptiX, which the toolkit's `ptxas` assembles, built with `V3D_MOYA_OSL` on and run by ctest as `moya_osl` |
| `moya/hydra` | `hdMoya` | The Hydra render delegate, a module Plug loads, as [Hydra.md](Hydra.md) says. Namespace `v3d::moya::hydra` |
| `moya/hydra/tests` | `v3dtest_moya_hydra` | The delegate's suite, run by ctest as `moya_hydra`, which loads the delegate through Plug |
| `moya/hydra/blender` | `hdMoya_blender`, `moya_blender` | moya's add-on for Blender and the files its module is built with, built against Blender's libraries, as [Hydra.md](Hydra.md#blender) says |
| `api/rib` | `v3dlib_rib` | RIB: the lexer, reader, writer and recorder, the handler they call, and the names and limits of the sampling requests. Namespace `v3d::rib` |
| `api/rib/source` | `v3dlib_rib` | What the RIB lexer reads through: the character stream, a token's kind and text, and its position. Namespace `v3d::rib::source` |

The command-line driver, its options, what it prints and its log are in the user manual's
[CommandLine.md](../manual/moya/CommandLine.md). The rules a developer needs when running it:

- **Run moya from its own directory**, `out/build/x64-Debug/moya`. Started anywhere else, Windows
  cannot find its DLLs and shows a modal dialog. The process then waits on the dialog and uses
  no CPU.
- **Three demo scenes are copied into `data/moya/` beside the executable** at build time, from
  `moya/data/`: `test-scene-01.rib` (two quads), `raytrace-scene.rib` (a metal and a glass
  sphere), and `raytrace-scene.usda`, the same scene as a USD stage. None names a `Display` or a
  product, so each writes its beauty to an EXR file named after it in the working directory,
  unless `--output` names another.
- **The driver renders through the scene client and the path tracer**, as `--scene` and `--hits`
  read through the scene client. `--width` and `--height` set the scene client's resolution
  before the scene is read, so they win over the scene's `Format`.
- A Debug build is slower than a Release build. It renders `raytrace-scene.rib` at 320 by 240 in
  about 25 seconds.

moya is not RenderMan compliant, and does not aim to be. It prints Pixar's copyright notice before
every render, as a program that is not compliant must.

### Inside another program

A program that links `v3dlib_moya` holds a `scene::Scene` of its own and renders it with
`integrate::render()`. Nothing one scene holds is shared, so two renders of two scenes on two
threads do not meet.

- **A RIB stream fills the scene through a `ri::SceneClient`**, as the driver does. The function
  the client's `frame()` is given runs after each `WorldEnd`. The driver applies the scene there,
  renders it, and writes each of its outputs.
- **The editor fills its scene from its own document**, with no RIB between, as
  [editor/Rendering.md](../editor/Rendering.md) says.
- **A `Display` of type `framebuffer`** writes no file. The picture is the snapshot
  `integrate::render()` returns.
- **`integrate::passesOf(scene)`** gives the passes a render takes when no pixel stops early. The
  `stop` function of the `integrate::Checkpoints` a render is given is asked before each pass,
  with the passes the film holds, so a caller reports progress from it. It runs on the rendering
  thread.
- **A `stop` that answers true ends the render** there. The render writes its checkpoint, if it
  keeps one, and returns the snapshot of the passes it took, as
  [Integrator.md](Integrator.md#checkpoint-and-resume) says.

## Building and testing

- **`api/rib` is added by `api/CMakeLists.txt`** from the library manifest, like every api
  library.
- **`v3dlib_rib` links `v3dlib_log`, `v3dlib_type` and glm**, and never Vulkan or SDL. A realtime
  dependency arriving through one of those libraries breaks its build, and its CI suites, first.
- **Three suites cover the offline code on every build**: `rib` tests the RIB library alone,
  `moya` tests the renderer, and `moya_hydra` tests the Hydra render delegate. `v3dfuzz_rib`
  fuzzes the reader, with the `rib` suite's fixtures in `api/rib/tests/data/` as its corpus.
- **moya's suite runs as parts**, one ctest test each, since in Debug it takes most of an hour
  whole. `moya/tests/CMakeLists.txt` groups the cases into parts by their names' prefixes:
  `moya_lights` holds the lights' cases, and `moya_scattering` the BSDFs'. `ctest -L moya` runs
  them all, `ctest -R moya_lights` one part, and `ctest -L renders` those that render scenes through
  the integrator. A new case's name starts with its file's prefix, which puts it in that file's
  part. `moya_parts` fails when a case is in no part or in two.
- **A case file sits in the directory of `moya/tests` that mirrors the `moya/libmoya` directory
  it checks.** A BSDF lobe's cases are in `kernel/bsdf/`, and the scene's in `scene/`. A file is
  placed by what its cases check, not by the header it includes most. A file whose cases render
  whole scenes through the integrator is in `renders/`, in the directory of its part: `lights/`,
  `paths/`, `transport/` or `volumes/`. The cases that run moya and `moya_bench` are in `tools/`,
  the stages' in `stages/`, and the manual's in `manual/`. The helpers that several directories
  share are in `support/`, those every GPU suite shares in `support/gpu/`, and the programs those
  launch in `support/gpu/programs/`.
- **The `moya_hip`, `moya_cuda` and `moya_osl` suites are laid out the same way**, each in its own
  directory: `hip/`, `cuda/` and `osl/`. The top of the directory holds `TestMain.cxx` and the
  cases that check its own part of `moya/libmoya`: `device/hip`, `device/cuda` or `osl`. A case
  that checks another directory is in the directory that mirrors it, as in moya's suite, so the
  denoiser's cases are in `denoise/` and the session's in `scene/`. The scenes each suite renders
  are in `renders/`, and the bench's cases in `tools/`. The suite's own helpers are in `support/`,
  and the programs a GPU suite launches in `support/programs/`. `moya_osl`'s cases that run OSL on
  a GPU device are in `device/`, and its shaders in `shaders/`.
- **The moya suite renders against committed EXRs** in `moya/tests/data/`, each the path
  tracer's render of the `.rib` beside it, compared within five standard errors. A scene's files
  are in the directory of its group, its name up to the first hyphen, so `caustics-ball` is in
  `data/caustics/`. The cases that
  compare them are in `moya/tests/support/References.h`, and each takes the device it renders on, so
  the `moya_hip` suite holds the GPU to the same files.
- **The scenes of OSL shaders are held by the `moya_osl` suite**, since only a build with OSL
  renders them. `osl-patterns` feeds OpenPBR from OSL patterns, and `osl-surfaces` makes
  surfaces of OSL closures. Each renders on the CPU as its committed EXR, by the comparison the
  path scenes are held to, and fails it with its OSL shaders left out. Each has a twin,
  `<scene>-twin.rib`, that writes every OSL shader in MaterialX. The twin draws the same samples,
  and every pixel's red, green and blue lie within 10⁻⁴ of the scene's, times the larger of 1 and
  the scene's value.
- **`foundation-chart.png` is moya's chart**: 24 colours with no geometry, sampled
  through the filter, the sampler and the spectrum table, and shown through the sRGB display. It
  has no `.rib`, since the chart has no geometry for a RIB file to describe. An RGB build draws
  no wavelengths, so its suite leaves this case and the EXR references out.
- **Every RIB file of the moya manual renders in the `moya_manual` part.** Its case finds each
  `.rib` file under `docs/manual/moya/` and reads it where it is in the tree, so it needs no list.
  It puts the `shaders` directory beside a scene first on the shader search path. Where the scene
  names a file of the `data` directory beside it by its bare name, the case names it by its
  absolute path, as `scripts/pictures.ts` does. Each scene renders at 64 by 36 and 4 samples a pixel
  on the CPU, and fails when a line is logged as a warning or an error, or no picture is written.
  A request moya does not read, a shader it cannot find and a file it cannot open are each logged
  as a warning.
- **A failing case writes what it rendered to `data_out/`** beside the test executable. That is
  also how a reference is made again when a change is meant to alter the picture.
- **The build mirrors `moya/tests/data/` beside the suite.** An edited, added or deleted
  `.rib`, `.usda`, `.mtlx` or `.exr` is copied or removed at the next build of `v3dtest_moya`.
  The cases that read every scene in its directories then see the tree's scenes and no others.
- **The `moya_hip` suite runs kernel code on an AMD GPU** through the HIP device, and is built
  only with `V3D_MOYA_HIP` on. The HIP library and the device's code objects are copied beside
  it. Its `main` opens a HIP device before any case runs. Where none opens, because the runtime
  does not load, finds no GPU or the GPU runs none of the code objects, it prints why and exits
  with 77, which ctest reports as skipped. Each kernel a case launches is compiled for every GPU
  target, and the device loads the first code object the GPU runs.
  - **The device cases** check what the CPU's device cases check. A launch runs every pixel once,
    and a stop is asked between blocks. Buffers are copied, sized and aligned. Every run gives the
    same bytes, and rays traced by brute force meet what they meet on the CPU. Their bodies, and
    the values case's, are in `moya/tests/support/gpu/GpuCases.h`, which every GPU suite runs.
  - **The tracing cases** trace random rays through HIP RT, by brute force on the GPU, and through
    the CPU's hierarchy, and hold every ray to one answer. Their scenes hold triangles in nested
    and mirrored groups, moving quadrics and points, curves, and meshes and instances that move.
    A chain too deep, an instance hidden from a kind of ray, and an empty scene are checked
    alone. The hit view on the GPU holds the CPU's in every pixel. Figures whose parts lie in one
    plane are met by their parts' numbers, and one of them has 200 parts. A mesh edited into a part
    and out of it is met as on the CPU.
  - **The texture cases** run texture lookups of the suite's own through the HIP device's pool of
    pages, and hold every texel to the one the CPU's access reads. Their bodies are in
    `moya/tests/support/gpu/GpuLookups.h`, which every GPU suite runs. The first run misses every
    page and the second reads them all. A pool far smaller than its texture reads the same
    texels, and runs fewer lookups at a time when a run's requests do not fit.
  - **The filter cases** run a kernel of the suite's own through HIP RT, with a filter that
    refuses hits. A cut-out stack of triangles, tested in hardware or by moya's own test, is
    passed through where refused, and each of its triangles is asked about once. A solid stack
    is never asked about.
  - **The runtime cases** give a copy of the HIP library a list of runtimes to choose from, in a
    directory beside the suite. Some are stand-ins the suite builds, such as one that finds no GPU
    and one that is an old HIP on a newer GPU. The cases check which is passed over, and the reason
    given when none serves. They also check that a runtime under `HIP_PATH` is never loaded.
  - **The values case** runs BSDF evaluation and sampling, light sampling and the ZSobol sequence
    on the GPU for fixed inputs, and holds them to the CPU's. A BSDF's value and density and the
    sequence agree exactly. A draw agrees within the rounding of the device's sines and
    logarithms.
  - **The path cases** render the path tracer's reference scenes on the GPU, and hold each to the
    committed EXR the moya suite holds the CPU's render to, by the same comparison. A GPU render
    gives the same bytes twice, and a pool of texture pages too small for the scene gives the bytes
    a pool that holds every page gives. A scene of many materials gives the same bytes sorted by
    material and unsorted. A sample that reads more pages than the pool holds is refused with that
    reason. The bodies of all these but the first are in `moya/tests/support/gpu/GpuPaths.h`, which
    every GPU suite runs. RI's `constant` surface emits the colour its geometry gives, and renders
    as on the CPU. The bodies of that case are in `moya/tests/support/cases/ConstantColours.h`,
    and moya's own suite runs the first of them.
  - **The record cases** render the compositing scenes on the GPU, and hold each to its committed
    EXR as the moya suite does: every channel, each Cryptomatte ID and manifest, and each pixel's
    deep samples. A GPU render gives the same bytes twice, each pixel's trail holds the CPU's
    events in order, and an adaptive render stops the same pixels on every run. The bodies of all
    but the first are in `moya/tests/support/gpu/GpuRecords.h`, which every GPU suite runs.
  - **A scene the GPU renders other than as committed is listed** against its case, with the
    reason, in the case's `known`. A listed scene still renders and is logged with its reason,
    and the case fails if it no longer differs, so no entry outlives its difference. Both lists
    are empty.
  - **The session cases** are moya's own session cases, from `moya/tests/support/cases/Sessions.h`,
    run on the GPU. Each session is compared with renders on the same device. After each kind of
    edit, an edited session ends on the bytes of a fresh render of the edited scene. Coarse
    pictures, growing passes, stops, resumes and checkpoints behave as on the CPU.
  - **The denoiser cases** are moya's own denoiser cases, from
    `moya/tests/support/cases/Denoising.h`, run on the GPU. The GPU resolves every kind of channel
    of a film into the floats a snapshot reads, and OIDN's HIP device denoises the same beauty
    twice to the same bytes, without falling back to the CPU. The GPU's denoised beauty lies within
    a root mean square of a hundredth of the picture's mean from the CPU's.
  - **The choosing cases** are shared, from `moya/tests/support/gpu/GpuChoosing.h`. They open the
    GPU through `device::Devices` with the back end chosen, and run moya.exe with `--gpu` on a
    reference scene with each `--device`, and with the scene's `Option "moya" "device"` alone. Each
    file moya.exe writes holds the bytes of the same render made in the suite on that device, and
    the log names the device. A choice of an index past the machine's GPUs renders on the CPU, and
    says why, both in the suite and in moya.exe. The back end's library is copied beside moya.exe in
    this build.
  - **The bench cases** run `moya_bench`'s short pass and read the GPU's rows. Every scene the
    CPU is timed over has a row on the GPU. A counted render's rays a sample are within a
    hundredth of the CPU's, but for the textured room's, which are more, since a path that missed
    a page traces its rays again. The painted room's edits, the mixed room, sorted and
    unsorted, and the table of sampling are timed on the GPU. The bodies are in
    `moya/tests/support/gpu/GpuBench.h`, which every GPU suite runs.
- **The `moya_cuda` suite runs kernel code on an NVIDIA GPU** through the CUDA device, and is
  built only with `V3D_MOYA_CUDA` on. The CUDA library and the device's module are copied beside
  it. Its `main` opens a CUDA device before any case runs. Where none opens, because CUDA's driver
  or OptiX does not load, the driver finds no GPU or OptiX does not load the module, it prints why
  and exits with 77, which ctest reports as skipped. Each source of programs a case launches is
  compiled to a module of OptiX-IR.
  - **The device and values cases** are the HIP suite's, whose bodies both suites share from
    `moya/tests/support/gpu/GpuCases.h`, with programs of the suite's own. A launch of a program the
    module does not hold fails with its name, and the device's name gives the GPU's architecture.
  - **The tracing and filter cases** are the HIP suite's, from
    `moya/tests/support/gpu/GpuTracing.h`, traced through OptiX. The moving case allows a few rays
    that graze an edge to disagree, since OptiX turns an instance along a straight line between
    keys. A further case refits a mesh while building for updates.
  - **The texture cases** are the HIP suite's, from `moya/tests/support/gpu/GpuLookups.h`, with a
    lookup program of the suite's own.
  - **The path cases** are the HIP suite's, from `moya/tests/support/gpu/GpuPaths.h`, rendered
    through the device's stages over OptiX. The path scenes are held to their committed renders as
    on HIP, and the case's list of scenes rendered otherwise is empty.
  - **The record cases** are the HIP suite's, from `moya/tests/support/gpu/GpuRecords.h`, with the
    compositing scenes held to their committed renders as on HIP. The case's list of scenes rendered
    otherwise is empty.
  - **The session cases** are the HIP suite's, from `moya/tests/support/cases/Sessions.h`. A session
    builds OptiX's structures for updating.
  - **The denoiser cases** are the HIP suite's, from `moya/tests/support/cases/Denoising.h`,
    denoised by OIDN's CUDA device.
  - **The choosing cases** are the HIP suite's, from `moya/tests/support/gpu/GpuChoosing.h`, with
    `--gpu cuda`.
  - **The bench cases** are the HIP suite's, from `moya/tests/support/gpu/GpuBench.h`, reading the
    rows of the CUDA device in `moya_bench`'s short pass.
- **The debug heap's report at exit is off, because it lists blocks that libraries keep.** ctest
  runs the suite with `--detect_memory_leaks=0`. Without it, the report lists more than 8000
  blocks for any case, even one that only draws the chart. OpenImageIO and the other libraries
  allocate those as they load, before the suite's own code runs. A case then adds the blocks each
  library allocates once, on its first use:
  - MaterialX keeps its empty iterators from the first material compiled.
  - Blosc keeps its state from the first OpenVDB grid read.
  - OpenImageIO keeps its strings and its thread pool from the first texture made.
  - OpenImageIO and OIDN keep 8 blocks of 16 bytes for each pool thread still running at exit, so
    the count can differ between two runs.

  A block is moya's leak only when the stack that allocated it shows moya made the allocation and
  owns it. Its size does not tell the two apart.
- **To look at a reference at a useful size**, copy its `.rib` to a scratch directory, raise its
  `Format`, and give it an absolute shader search path. Render it with the driver from the
  driver's directory.

[Testing.md](../contributing/Testing.md) covers the test framework, image comparison and the rest
of the suites.
