# Moya HIP — The Path Tracer on AMD GPUs

Drafted 2026-11-30 against `06620e12`. This plan takes up section 10 of
[the moya rebuild roadmap](../../roadmap/MoyaRebuild.md). When it closes, moya renders on an AMD GPU
through HIP. HIP RT's hardware traverses boxes and triangles, and moya's own code intersects
everything else. The integrator's stages run as kernels over queues of paths, sorted by material.
Textures are read from device memory. moya.exe, the editor's delegate and the session can each
render on the GPU or the CPU. A GPU picture agrees with the CPU's within a statistical tolerance,
and gives the same bytes on every run.

The rebuild's decisions are ADR-0186 to ADR-0194, and the decisions of its plans are ADR-0195 to
ADR-0264, all accepted. This plan follows six of them:

* [ADR-0191](../../adr/offline/0191-offline-one-c-kernel-source-for-every-device.md): one C++ kernel
  source compiles for the CPU, HIP and CUDA. A device layer holds memory, ray traversal and the
  texture cache. A GPU back end is an optional build with its vendor's SDK.
* [ADR-0192](../../adr/offline/0192-offline-path-stages-run-fused-on-the-cpu-queued-on-the-gpu.md): a
  GPU runs each stage as its own kernel over queues of paths, sorted by material.
* [ADR-0193](../../adr/offline/0193-offline-moya-owns-its-ray-acceleration-structure.md): a GPU's
  hardware traverses boxes and triangles, and every other primitive is intersected by moya's own
  code on every device.
* [ADR-0194](../../adr/offline/0194-offline-stateless-samples-one-picture-per-device.md): each device
  gives one picture on every run, and a GPU's picture is compared with the CPU's statistically.
* [ADR-0212](../../adr/offline/0212-offline-the-path-state-is-declared-once-laid-out-per-device.md):
  the path state is declared once, and a GPU lays it out as one array per field.
* [ADR-0204](../../adr/offline/0204-offline-stages-take-their-traversal-as-a-type.md) and
  [ADR-0229](../../adr/offline/0229-offline-stages-take-their-texture-access-as-a-type.md): a stage
  takes its traversal and its texture access as types, so a device brings its own.

The plan keeps the roadmap's items, with four changes:

* **The toolchain is measured on this machine first.** The development GPU is a Radeon RX 6600,
  gfx1032. AMD's Windows tables mark it supported by the HIP runtime but not by the HIP SDK, and
  ROCm 10.2 does not list it. LLVM compiles for gfx1032 and for `gfx10-3-generic`, and HIP RT
  traverses in hardware on RDNA 2. Whether a kernel built here runs here decides how the build is
  chosen, so it is measured before any record. [Step 1](#step-1--the-toolchain-on-this-machine).
* **The host gets a device seam before any kernel moves.** The abstract `Device` holds memory and
  nothing else. About fifty of libmoya's sources name `CpuDevice` or a `device::cpu` type,
  including the hierarchy builder, the tracing view, the texture view and every launch. A second
  device cannot be added beside the first until the host reaches both the same way.
  [Steps 7](#step-7--the-device-seam) and [8](#step-8--the-hierarchy-and-textures-behind-the-seam).
* **Determinism on the GPU is a decision of its own.** ADR-0194 asks one picture on every run of a
  device, and a pixel adds its samples in index order. A queued schedule finishes a pixel's samples
  in any order. How the GPU keeps the order is not settled by ADR-0192, so it is a record.
  [Step 4](#step-4--the-record-the-queued-schedule).
* **Denoising on the device.** OIDN has a HIP back end, so a GPU render can denoise without taking
  its channels to the host. The roadmap does not name it. [Step 17](#step-17--denoising-on-the-device).

## What the survey found

The tree was read at `06620e12`.

**The device layer:**

* **`Device` holds memory only.** `device/Device.h` declares `name()`, `allocate()`, `upload()`
  and `download()`. A launch belongs to each device's own class, as
  [Devices.md](../../offline/Devices.md#launching-kernel-code) says. `CpuDevice` is the only device.
* **The film, the filter, the lights, the textures and the record buffers take `Device&`.** These
  already work for any device that holds memory.
* **Everything that launches or builds takes `CpuDevice&`.** `integrate/Render.h`,
  `integrate/Session.h`, the session's internal parts (`Sampling`, `Picturing`, `Records`,
  `Tallies`, `TrailSteps`, `State`, `structures/*`), all of `accel/`, `geometry/Prototypes.h`,
  `geometry/internal/{Walk,Displace}.h` and `view/{Hits,Tracing}.h`. The hierarchy builders use
  `CpuDevice::each()` to build in parallel.
* **CPU types reach host structures.** `view::Tracing::hierarchy()` gives a
  `device::cpu::Traversal`. `texture::Textures::view()` gives a `device::cpu::Textures`, and
  `light::Shading` holds one. `accel::Hierarchy` and `MovingHierarchy` are built straight into the
  CPU's eight-wide node layouts.
* **The host runs kernel code.** Mesh lights and emitting volumes run materials and grids through
  `light::Shading` when the light tree is built. Displacement runs material programs when geometry
  is gathered. `material/Fold.cxx` runs programs with no textures. All of this runs on the host and
  reads the CPU's texture access.
* **The CPU's kernels are a table of entry points.** Each instruction set's library exports
  `moya_cpu_module`, a `cpu::Module` of `hits`, `trace`, `paths` and `profiled`, at
  `kModuleVersion` 22. `CpuLibrary::open()` loads it at run time.

**The kernel:**

* **`MOYA_KERNEL` and `MOYA_KERNEL_DATA` already expand for HIP** (`kernel/Qualifiers.h`), and are
  the only HIP hook in the tree. CMake has no HIP language, option or target.
* **The kernel compiles as C++20 with contraction off.** A HIP device compile contracts by default,
  so the device build must pass `-ffp-contract=off` as the kernel target does.
* **Whether every function carries `MOYA_KERNEL` is checked by review alone.** No compiler has
  checked it yet.
* **Three pieces of shared code are CPU only.** `device/cpu/Textures.h`'s `texel()` calls a host
  function by its address. `kernel/texture/Texels.h`'s `started()` and `finished()` are the
  profiler's hooks. `device/cpu/Entry.cxx` uses intrinsics, `<bit>` and lambdas, which is right for
  the CPU's library and is not shared.

**The integrator:**

* **One kernel function runs a whole sample.** `kernel/integrate/Paths.h`'s `paths()` runs generate
  and then `trace()`, a loop that intersects, tracks media, meets lights, shades, passes cut-out
  surfaces, gathers emission, samples lights and scatters. It adds each sample to its pixel in
  index order.
* **The path state is ready for arrays.** `MOYA_PATH_FIELDS` lists every field, and stage code
  reaches a field through `MOYA_PATH(state, field)`.
* **Cut-out surfaces are tested inside the traversal.** The traversal's filter runs the material's
  opacity program, with textures. On HIP RT that is a filter function.
* **Records are written per sample.** First hits, the denoiser's features, LPE events, coverage and
  deep samples go into buffers a pass downloads and merges on the host.
* **Adaptive sampling** skips pixels the host marked done between passes. A pass is
  `kSamplesPerPass`, 16, samples.

**Traversal and textures:**

* **`Hit` is already sized for HIP RT and OptiX**: a distance, a time, a primitive, two
  coordinates and a chain of up to `kInstanceDepth`, 4, instances.
* **Subdivision and displacement become triangles** when geometry is gathered, so the traversal
  meets triangles, points, quadrics and four forms of curve. A light's shape is a primitive.
* **Motion is of transformations and of geometry.** HIP RT moves instances by keys and has no
  moving geometry. Cycles makes moving triangles a custom primitive with its own test.
* **`kernel::texture::Resident`** holds every level of every texture in device memory, and is the
  oracle every texture access is checked against. The CPU's cache loads tiles on demand within
  `textureMemory`, 1 GiB by default.

**The tests:** moya's suite is one binary, `v3dtest_moya`, run as ten ctest parts. The traversals
are checked against `BruteForce`. Light and BSDF samples are held to their densities by
chi-squared. The path tracer's and compositing's reference renders are compared with committed EXRs
within 5 sigmas, by `film/Compare.h`. `DeviceTest.cxx` checks a launch, a stop and one picture at
any thread count on the CPU. `moya_bench` has no GPU.

**HIP and HIP RT, as of 2026-11-30:**

* **The HIP SDK for Windows is 7.2**, an installer that needs admin rights. ROCm's newer line,
  10.2, installs on Windows as pip wheels, which llama.cpp's CI uses. vcpkg's `rocm` port supports
  Linux only. GitHub's Windows images have no HIP.
* **CMake has had a HIP language since 3.21.** No Visual Studio generator builds it. AMD
  documents no build with MSVC as the C++ compiler and HIP enabled. Cycles compiles its kernels
  with `hipcc --genco` through a custom command, one code object for each GPU, and loads them at
  run time.
* **HIP RT is 3.2**, MIT licensed in source, with Orochi inside. It builds boxes, triangle meshes,
  lists of boxes for custom primitives, and scenes of instances nested to several levels. Instances
  move by keyed frames. Custom intersection and filter functions are a table by geometry and ray
  type. The HIP SDK ships a HIP RT library, and vcpkg has no port.
* **Compiling needs no GPU.** A CI runner can build the HIP back end without running it.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0265 | How the HIP back end is built, found and loaded, and where HIP RT comes from | [2](#step-2--the-record-the-build-and-the-library) |
| 0266 | How host code reaches any device: what `Device` holds, and what each device brings | [3](#step-3--the-record-the-device-seam) |
| 0267 | How the GPU queues paths, sorts them, and keeps one picture on every run | [4](#step-4--the-record-the-queued-schedule) |
| 0268 | Where a GPU's textures live, and what it does when they do not fit | [5](#step-5--the-record-textures-on-the-device) |
| 0269 | How moya's scene becomes HIP RT's geometry and scenes, with motion and cut-out surfaces | [6](#step-6--the-record-the-scene-in-hip-rt) |
| 0270 | How a transformation is decomposed, so that every device moves an instance the same way | [6](#step-6--the-record-the-scene-in-hip-rt) |
| 0273 | Where OIDN's HIP device is built, and how it shares moya's HIP runtime | [17](#step-17--denoising-on-the-device) |

Each record step researches how production renderers make the choice, and the owner chooses
among the options before the record is drafted. A record that a later step shows is not needed is
listed as a number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-toolchain-on-this-machine) | The toolchain on this machine | this plan | — | done |
| [2](#step-2--the-record-the-build-and-the-library) | The record: the build and the library | `docs/adr` | **0265** | done |
| [3](#step-3--the-record-the-device-seam) | The record: the device seam | `docs/adr` | **0266** | done |
| [4](#step-4--the-record-the-queued-schedule) | The record: the queued schedule | `docs/adr` | **0267** | done |
| [5](#step-5--the-record-textures-on-the-device) | The record: textures on the device | `docs/adr` | **0268** | done |
| [6](#step-6--the-record-the-scene-in-hip-rt) | The record: the scene in HIP RT | `docs/adr` | **0269**, **0270** | done |
| [7](#step-7--the-device-seam) | The device seam | `moya/libmoya/device`, `integrate`, `view` | 0266 | done |
| [8](#step-8--the-hierarchy-and-textures-behind-the-seam) | The hierarchy and textures behind the seam | `moya/libmoya/accel`, `texture`, `light` | 0266 | done |
| [9](#step-9--the-kernel-compiles-for-hip) | The kernel compiles for HIP | `moya/libmoya/kernel`, `cmake` | 0191, 0265 | done |
| [10](#step-10--the-hip-device) | The HIP device: memory and launches | `moya/libmoya/device/hip` | 0265, 0266 | done |
| [11](#step-11--traversal-on-hip-rt) | Traversal on HIP RT | `moya/libmoya/device/hip` | 0193, 0269 | done |
| [12](#step-12--textures-on-the-device) | Textures on the device | `moya/libmoya/device/hip`, `texture` | 0268 | done |
| [13](#step-13--the-stages-as-kernels) | The stages as kernels | `moya/libmoya/kernel/integrate`, `device/hip` | 0192, 0212, 0267 | done |
| [14](#step-14--records-and-adaptive-sampling-on-the-gpu) | Records and adaptive sampling on the GPU | `moya/libmoya/device/hip`, `integrate` | 0267 | done |
| [15](#step-15--sorted-by-material) | Sorted by material | `moya/libmoya/device/hip` | 0192, 0267 | done |
| [16](#step-16--the-session-on-the-gpu) | The session on the GPU | `moya/tests` | 0253, 0266 | done |
| [17](#step-17--denoising-on-the-device) | Denoising on the device | `moya/libmoya/denoise`, `ports/` | 0265, **0273** | done |
| [18](#step-18--choosing-the-device) | Choosing the device: moya.exe, RIB and the editor | `moya/`, `api/rib`, `vertical3d/src/render` | 0266 | done |
| [19](#step-19--the-gpu-against-the-cpu) | The GPU against the CPU | `moya/tests` | 0194 | done |
| [20](#step-20--ci-compiles-the-back-end) | CI compiles the back end | `.github/workflows` | 0265 | done |
| [21](#step-21--speed) | Speed | `moya/bench` | — | done |
| [22](#step-22--the-documents) | The documents | `docs` | — | done |

## What blocks what

```
1 Toolchain ──> 2 ADR build ──────────────────────────> 9 Kernel for HIP ──> 10 HIP device
                3 ADR seam ──> 7 Seam ──> 8 Hierarchy, textures ─────────────────┤
                6 ADR scene ─────────────────────────────────────> 11 HIP RT <───┤
                5 ADR textures ──────────────────────────────────> 12 Textures <─┘
                4 ADR schedule ──> 13 Stages (after 11, 12) ──> 14 Records ──> 15 Sorted
                                                                     │
                                                                     └──> 16 Session ──> 18 Choosing
                                                                                  └──> 17 Denoising
(13 to 18) ──> 19 GPU against CPU ──> 21 Speed ──> 22 Documents
9 ──> 20 CI compiles
```

Step 1 comes first, because what runs on this machine bounds the build the record of step 2
chooses. Steps 3 to 6 need only the survey and can run beside step 2. Steps 7 and 8 change the
CPU's path alone and can land before any HIP code, with no picture changed. Step 9 needs the build
record. Steps 10, 11 and 12 need the seam and the kernel's HIP build, and their records. Step 13
needs a device that traverses and reads textures. Steps 14 and 15 complete the schedule step 13
starts. Step 16 puts a session on the GPU, and steps 17 and 18 build on it. Step 19 checks
everything before it against the CPU, and step 20 can start once the kernel compiles for HIP.
Step 21 measures, and step 22 checks that the documents read as a whole. Each step updates its own
section of the reference documents as it lands.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Kernel code passes `kernel.ts`. The verify preset
  builds on each step.
* **A build without HIP is unchanged.** The HIP back end is an option, off unless asked for. With it
  off, the tree configures, builds and tests as before, on Windows and on Linux.
* **The suites.** The offline suite, moya's suite and the editor's suite pass. Each step with code
  adds cases, and `failsfirst.ts` is run on the change to show that each new case fails without
  it.
* **No CPU picture changes.** Steps 7 and 8 move code behind a seam. Every committed reference
  render in `moya/tests/data/` gives the same bytes as before each of them, and so does the CPU
  after every later step.
* **One picture on every run of the GPU.** A GPU render run twice gives the same bytes in every
  channel, with and without a stop part way through a pass.
* **The GPU agrees with the CPU statistically.** Each reference render, rendered on the GPU, is
  within the tolerance `film/Compare.h` measures of the CPU's committed EXR. Each traversal case
  checked against `BruteForce` on the CPU is checked on the GPU too. Custom primitives agree with
  the CPU's tests exactly, since both run moya's code without contraction. Triangles agree within
  the hardware's rounding.
* **A suite with no GPU says so.** A case that needs a HIP device is skipped, with the reason in
  its log, when none is present. It never passes without running.
* **Linux.** portable.yml's clang job builds `v3dlib_moya` and runs moya's suite under the
  sanitizers, with the HIP back end off. The HIP build is compiled on Linux in CI as step 20 says.

---

### Step 1 — The toolchain on this machine

The facts the records rest on, measured here and written into this step.

* **A kernel compiled here runs here.** Install the HIP SDK, 7.2 or newer. Compile a small kernel
  ahead of time for `gfx1032` and for `gfx10-3-generic`, load each through `hipModuleLoadData`,
  and run it on the RX 6600. Do the same through hiprtc at run time. Repeat with ROCm 10.2's
  wheels if the SDK refuses.
* **HIP RT runs here in hardware.** Build HIP RT 3.2 from source against the SDK and run its own
  tests. Trace a triangle mesh, a list of boxes with a custom intersection function, a filter
  function, two levels of instances and an instance with two keyed frames.
* **Which compiler a host target may be.** Build a library with MSVC as the C++ compiler that
  includes HIP's host headers and links `hip::host`, under Ninja. Then try `enable_language(HIP)`
  in the same tree.
* **What a device compile of the kernel makes of it.** Compile `Kernel.cxx` with `hipcc
  -x hip --cuda-device-only -std=c++20 -ffp-contract=off` and count what fails.

**Recorded** here, as findings the records of steps 2 to 6 cite. If no route runs a kernel on the
RX 6600, this step says so and the plan stops for the owner to choose a GPU, since every later
step runs on one.

**Found, on 2026-11-30**, with HIP SDK 7.2 at `C:\Program Files\AMD\ROCm\7.2`, Visual Studio 18
with MSVC 14.52 and CMake 4.3. The test programs are not kept in the tree.

* **The RX 6600 runs HIP.** `hipInfo` reports gfx1032, 14 compute units, 8 GB, wave size 32.
* **The SDK's offline compiler cannot compile against this machine's standard library.** The SDK's
  clang is 21. MSVC 14.52's `yvals_core.h` refuses any clang older than 22 (STL1000), which
  `_ALLOW_COMPILER_AND_STL_VERSION_MISMATCH` silences. Its `<cmath>` then declares `isgreater` and
  its kin as constexpr overloads whenever the compiler is clang. HIP makes a constexpr function
  host and device, so they collide with the device declarations in clang's
  `__clang_cuda_math_forward_declares.h`. No macro turns them off. Every HIP source fails, since
  `hip_runtime.h` includes `<cmath>`. That covers `hipcc --genco`, `clang -x hip` and CMake's HIP
  language. MSVC 14.52 is the only toolset installed.
* **The clash is the only obstacle to an offline compile.** A scratch copy of MSVC's headers whose
  `<cmath>` skips the clang block under `__HIP__`, reached through `INCLUDE`, builds code objects
  for `gfx1032` and for `gfx10-3-generic`. Each loads through `hipModuleLoadData` and runs
  correctly on the RX 6600. A `gfx1030` code object does not load: "no kernel image is available".
* **hiprtc compiles and runs here, with no workaround.** It brings its own headers and never reads
  MSVC's. A kernel compiled at run time for gfx1032, with `-std=c++20 -ffp-contract=off`, runs
  correctly. `gfx10-3-generic` compiles too once `--rocm-path` names the SDK, and runs.
* **MSVC builds a host against HIP.** A library built by cl under Ninja, linking `hip::host` from
  the SDK's `find_package(hip)`, builds. HIP's headers raise C4201 at `/W4`, so they are included
  as external headers. A host built by cl loads code objects and calls hiprtc and HIP RT.
* **CMake's HIP language cannot join the tree.** Once the clash is worked around, CMake 4.3 stops at
  `Windows-Clang.cmake`: a project may not mix MSVC and Clang as the compilers of C++ and HIP.
* **The SDK ships HIP RT 3.1.0**, not 3.2: `hiprt.h` gives 3.1.0 and API 3001. Its files are
  `hiprt0300164.dll` and `.lib`, the library as bitcode in `hiprt03001_7.2_amd_lib_win.bc`, and
  its own kernels in `hiprt03001_7.2_amd.hipfb`.
* **HIP RT runs here, linked from bitcode.** Moya's style of kernel compiled by hiprtc to
  relocatable bitcode (`-fgpu-rdc -Xclang -mno-constructor-aliases -DHIPRT_RTIP=11`), and given to
  `hiprtBuildTraceKernelsFromBitcode`, traced every case right on the RX 6600. The cases were:
  * a triangle mesh, through a geometry traversal and a scene traversal, closest and any
  * a list of boxes whose custom function tests a sphere
  * a filter function that cuts out one triangle, which rejects a hit by returning true
  * a scene instanced within a scene, which gave the hit both instance IDs
  * an instance keyed at two times, which hit where it was at times 0, 0.5 and 1, and missed
    where it was not

  On a miss, the instance IDs after the first are left as they were, so a hit is told from a
  miss by its primitive alone.
* **HIP RT's compile from source fails in the SDK's build.** `hiprtBuildTraceKernels` compiles
  against headers embedded in the DLL, and that set includes `hiprt/impl/BvhConfig.h` without
  shipping it. The tag 3.1.0 source's copy then redefines `MaxFatLeafSize`. HIP RT also adds
  `-ffast-math` to a trace kernel's compile unless the caller passes fast math itself. moya's
  rule of no contraction needs it kept off.
* **The kernel compiles for the device.** `Kernel.cxx`, compiled with `clang -x hip
  --cuda-device-only --offload-arch=gfx1032 -std=c++20 -ffp-contract=off -fno-exceptions
  -fno-rtti -fsyntax-only` against the scratch headers, glm and NanoVDB, gives no errors. Nothing
  in it is a `__global__` entry, so no device function is emitted. A host-only call from kernel
  code is reported only once an entry reaches it, which is step 9's work.

**ROCm 10.2's wheels:**

* **They install with no admin rights.** `pip install --index-url
  https://stable.repo.amd.com/rocm/whl-next/ "rocm[devel]==10.2.0"` installed into a virtual
  environment beside the SDK, which stayed in place. The SDK is under
  `Lib\site-packages\_rocm_sdk_devel`, its clang under `lib\llvm\bin`, and its device libraries
  under `lib\llvm\amdgcn\bitcode`, which a compile names with `--rocm-device-lib-path`. HIP reports
  7.17, and hiprtc is `hiprtc0717.dll`. gfx1032 has no `device-` extra, and none is needed to
  compile. The wheels ship no HIP RT.
* **Its clang is 24, and it compiles against MSVC 14.52's headers as they are.** No override and
  no scratch headers are needed. Code objects for `gfx1032` and for `gfx10-3-generic` built offline
  run correctly on the RX 6600.
* **The kernel compiles for the device.** `Kernel.cxx`, compiled as above with the stock headers,
  gives no errors and no warnings once `_HAS_STATIC_RTTI=0` is defined. Clang 24's HIP wrapper
  includes `<complex>`, which reaches `<memory>` and `<functional>`, and those name `typeid` unless
  static RTTI is off. cl allows that under `/GR-`, and clang's `-fno-rtti` does not.
* **Its bitcode does not link with the SDK's HIP RT.** Moya's style of kernel compiled by clang 24
  to relocatable bitcode fails in the SDK's `hiprtBuildTraceKernelsFromBitcode` with
  `HIPRTC_ERROR_LINKING`. That HIP RT links with the SDK's clang 21, which does not read a newer
  compiler's bitcode. A HIP RT and the compiler of moya's kernels come from the same ROCm.

**HIP RT from source:**

* **HIP RT 3.2.0 builds against ROCm 10.2 with MSVC.** Its own CMake, under Ninja with cl and
  `FORCE_DISABLE_CUDA=ON`, with `HIP_PATH` naming the wheels' SDK, builds `hiprt0300264.dll` and
  its tests. Its host code reaches HIP through Orochi and needs no HIP compiler.
* **Its own tests pass on the RX 6600.** All 24 of `hiprt*` that need no CUDA pass, among them
  `Cutout`, `CustomIntersection`, `SceneIntersection`, `MotionBlur`, `MotionBlurMatrix`,
  `MotionBlurSlerp`, `Shear`, `Rebuild`, `Update` and `TraceKernel`. `CudaEnabled` fails, as it
  must in a build without CUDA. The `Obj*` cases need scene files the repository does not hold.
* **moya's cases pass through it, compiled at run time.** Every case listed above for the SDK's
  HIP RT passes through `hiprtBuildTraceKernels`, compiled by 10.2's hiprtc, which Orochi chose
  over the 7.1 `hiprtc0701.dll` the build copies beside the library. On a miss, the instance IDs
  after the first are again left as they were.
* **A build without its kernels baked in reads them from source at run time**, by paths relative
  to the working directory, `..\hiprt\impl` and `..\contrib\Orochi`. A library moya ships bakes its
  kernels in or precompiles them to bitcode, as its `BAKE_KERNEL`, `BITCODE` and `PRECOMPILE`
  options do.

### Step 2 — The record: the build and the library

**The question.** How the HIP back end is compiled, how the build finds the SDK and HIP RT, and how
moya loads the result, so that a build and a machine without HIP lose nothing.

**The options:**

* **Code objects compiled by a custom command, loaded at run time.** `hipcc --genco` compiles the
  device kernels once for each GPU named in a CMake list, and a host library, built by MSVC,
  loads the matching code object through `hipModuleLoadData`. Cycles builds its HIP and HIP RT
  kernels this way. No target of the tree but the custom command needs HIP's compiler.
* **A HIP target built by CMake's HIP language**, compiled whole by ROCm's clang, as llama.cpp
  builds its Windows release. The host half and the kernels are one library.
* **Kernels compiled at run time by hiprtc**, from source shipped with moya, for whatever GPU is
  present, and cached. Cycles falls back to this when it has no code object for the GPU.

**The record also settles:**

* Whether the HIP device is a library loaded at run time, as the CPU's instruction sets are, so
  that moya.exe starts on a machine with no HIP runtime.
* Which GPUs a build compiles for by default, including a generic target.
* Where HIP RT comes from: built from source by an overlay port in `ports/`, the copy the HIP SDK
  ships, or AMD's binary.
* How the HIP SDK is found, as `VULKAN_SDK` finds the Vulkan SDK, and the option that turns the back
  end on.
* Whether HIP RT's own kernels are linked as bitcode or compiled with moya's.

**Decided, on 2026-11-30**, as
[ADR-0265](../../adr/offline/0265-offline-hip-kernels-are-compiled-ahead-of-time.md):

* **Compiled ahead of time by a custom command**, with ROCm 10.2's clang, for a CMake list of
  targets whose default is `gfx10-3-generic`, `gfx11-generic` and `gfx12-generic`. Nothing
  compiles at run time. CMake's HIP language would need the whole tree on ROCm's clang, and
  Blender, Houdini, RenderMan and the VFX Reference Platform all build their Windows hosts with
  MSVC.
* **HIP RT's bitcode is linked at build time**, into one code object for each target, so moya
  builds HIP RT's table of custom functions itself. Step 9 measures that the link works for a
  generic target, which step 1 did not try.
* **The HIP device is a library loaded at run time**, built by MSVC, as each CPU instruction set
  is. moya.exe starts on a machine with no HIP runtime.
* **HIP RT 3.2 comes from an overlay port**, built from source against the same ROCm, with its
  kernels as bitcode.
* **`V3D_MOYA_HIP` turns it on, and is off by default.** The build finds ROCm through `HIP_PATH`,
  as it finds the Vulkan SDK through `VULKAN_SDK`, and refuses a clang older than MSVC's standard
  library accepts.

### Step 3 — The record: the device seam

**The question.** How libmoya's host code reaches a device it does not name: which operations
`Device` holds, and what stays a device's own.

**The options:**

* **`Device` grows every operation a render needs**: launching each kernel by name, running host
  work in parallel, building a hierarchy and making a texture access. Each device implements them,
  and the host holds only a `Device&`. Cycles' `Device` works this way.
* **A table of entry points for each device**, loaded from a library, as `cpu::Module` is now. The
  host asks the device for its table and calls through it. The CPU's instruction sets and a GPU
  are then the same kind of thing.
* **The host's render code becomes templates over the device type**, so a render is instantiated
  once for each device. No virtual call, and every type stays concrete.

**The record also settles:**

* Where host work runs: the hierarchy build, light tree and displacement stay on the CPU's threads
  whichever device renders. A GPU render then has a CPU device beside it.
* How kernel code the host runs, for mesh lights, emitting volumes and displacement, reads textures
  when the render's textures are on a GPU.
* What a stop means for a device whose launch is a queue of kernels.

**Decided, on 2026-11-30**, as
[ADR-0266](../../adr/offline/0266-offline-each-device-brings-its-traversal-textures-and-schedule.md):

* **`Device` grows to the operations a render needs**, as Cycles' does. It holds memory, builds
  the device's traversal from an `accel::Assembly`, and makes its texture access. It makes the
  work that runs a pass, the hit view and traced rays. Each runs once per pass or per build.
* **The table of entry points stays inside the CPU device.** `cpu::Module` and its loader keep
  their behaviour, and the HIP library exports one function that starts its GPU. Step 10 put
  `HipDevice` in libmoya, because a library that made the `Device` itself would link a second
  copy of libmoya to read `geometry::World` and the texture cache.
* **Host work runs on the CPU's threads** whichever device renders. A GPU render has a
  `CpuDevice` beside it, and host work that runs kernel code reads textures through the CPU's
  cache.
* **A stop on a GPU is asked between the iterations of its loop**, as the CPU asks between tiles,
  and the pass reports whether it finished. Step 4 says what a pass that stopped keeps.

### Step 4 — The record: the queued schedule

**The question.** How the GPU runs the stages over queues, how it sorts by material, and how it
keeps one picture on every run when a pixel's samples finish in any order.

**The options for order:**

* **Each sample's contribution kept until its pixel's samples are all done**, in a slot of its own,
  and added in index order by a final kernel. The film's sums are those of the CPU's order. The cost
  is memory for a pass's samples.
* **One sample of each pixel in flight at a time**, so each wave of paths adds its samples in index
  order. The queue holds at most one path for each pixel, which limits how full a GPU stays on a
  small image.
* **Contributions added by atomics in any order.** Fastest, and the picture changes from run to run.
  It breaks ADR-0194 and is listed to be weighed against it.

**The record also settles:**

* How many paths are in flight, and how the state's arrays are sized against device memory.
* Which stages are kernels of their own: generate, intersect, shadow, shade surface, shade volume,
  meet a light, leave the scene and accumulate, as Cycles and pbrt-v4 split them.
* How the queues are kept: counters and compaction, or a pass over every path.
* How paths are sorted by material: a sort by key each bounce, or buckets by counters and prefix
  sums as Cycles does.
* How a subsurface walk and the tracking through a medium, each a loop inside a stage on the CPU,
  are split.

**Decided, on 2026-11-30**, as
[ADR-0267](../../adr/offline/0267-offline-a-gpu-adds-each-sample-from-its-own-slot-in-order.md):

* **Each sample's contribution has a slot of its own**, with its records, and a final kernel adds
  each pixel's slots in index order. pbrt-v4 keeps one sample of a pixel in flight, which leaves
  the GPU idle on coarse pictures, crops and an adaptive render's last pixels. Cycles adds by
  float atomics, which changes the picture from run to run.
* **A pass runs in waves**, each a block of pixels times the pass's samples. The paths in flight
  are sized from free device memory, and capped.
* **The kernels** are generate, intersect, shadow, shade a surface, shade a medium, leave the scene
  and accumulate.
* **Queues are counts and lists appended to by atomics.** Their order never reaches the picture.
* **Sorting counts paths into a bucket per material** and takes a prefix sum, as Cycles does.
  Step 15 measures whether Cycles' partitions for locality pay here.
* **Tracking through a medium and a subsurface walk** each loop within their own kernel.
* **A stop is asked between waves**, and a pass that stops is dropped whole.

### Step 5 — The record: textures on the device

**The question.** Where a GPU's textures live, and what happens when a scene's textures do not fit
in its memory.

**The options:**

* **Every level of every texture resident**, as `kernel::texture::Resident` holds them. A scene
  that does not fit fails, or renders on the CPU.
* **A tile cache in device memory with demand loading.** A lookup of a tile not resident records a
  request, the host loads it, and the path is run again. OptiX's demand loading and RenderMan XPU
  work this way.
* **The GPU's texture units**, through `hipTextureObject_t` as Cycles does. Their filtering is not
  moya's, so a GPU picture would read textures differently from the CPU's.

**The record also settles** the memory limit on the device, how the CPU's cache feeds the device,
and how UDIM tiles are found.

**Decided, on 2026-11-30**, as
[ADR-0268](../../adr/offline/0268-offline-a-gpu-runs-a-sample-again-when-a-tile-is-missing.md),
which amends ADR-0225:

* **A tile cache, as ADR-0225 already chose.** Every texture resident does not fit a production
  scene. The GPU's texture units filter differently from moya. RenderMan XPU reads a level coarser
  on the GPU to save memory, which moya's rule that a texel never depends on memory forbids.
* **A miss ends its sample, which runs again from generate within its wave**, once the host has
  loaded its tiles, as OptiX's demand loading launches again. A path that waited at the stage that
  missed would need every texture-reading stage to resume, and cannot wait inside HIP RT's
  traversal.
* **A pool of tiles in device memory, with a page table and a map of requests.** The host feeds it
  through `texture::Cache`, and evicts the tile used longest ago, only between waves.
* **The pool takes `textureMemory`**, capped by what the device holds after the path state. A wave
  whose requests do not fit runs its marked samples again in smaller groups.
* **UDIM grids** go to device memory as the CPU's access holds them.

### Step 6 — The record: the scene in HIP RT

**The question.** How moya's prototypes, instances and motion become HIP RT's geometries and
scenes, and how its filters run.

**The record settles:**

* Triangles as HIP RT triangle meshes. Points, quadrics and curves as lists of boxes, each tested
  by moya's own intersection in a custom function.
* Moving geometry: a custom primitive tested by moya's own triangle and curve code at the ray's
  time, as Cycles does, or geometry keyed into segments.
* Instances nested to `kInstanceDepth` as HIP RT scenes within scenes, and moving instances by
  HIP RT's keyed frames against moya's own keys.
* Cut-out surfaces as filter functions that run the material's opacity program.
* Rebuilding what changed: what HIP RT updates in place, and what it builds again.
* How `Hit` is filled from HIP RT's result, so that a stage reads the same `Hit` from any traversal.

**Decided, on 2026-11-30**, as
[ADR-0269](../../adr/offline/0269-offline-hip-rt-bounds-a-deforming-primitive-per-time-segment.md) and
[ADR-0270](../../adr/offline/0270-offline-a-transformation-decomposes-into-rotation-and-triangular-scale.md).
HIP RT 3.1's headers give two kinds of geometry, triangle meshes and lists of boxes, motion on
instances alone, four levels of instances and a 32-bit mask:

* **A deforming primitive is one box for each segment between its samples**, and the custom
  function refuses a ray outside its segment's times, as Cycles splits time steps into entries.
  One box over the whole shutter is loose where motion is fast. Running moya's moving hierarchy
  inside a custom function gives up the hardware's traversal.
* **A transformation decomposes into a rotation and an upper triangular scale on every device**,
  the form `hiprtFrameSRT` and OptiX's SRT motion take. Moya's polar decomposition agrees with it
  at every sample, and differs between samples only where a sample holds shear. The CPU changes
  in step 11.
* **Still meshes are triangle meshes**, and points, quadrics and curves lists of boxes.
* **Instances nest to four**, and moving ones hold their keys as SRT frames at their own times,
  which HIP RT accepts unevenly spaced.
* **A ray's kind is a mask bit.**
* **A cut-out surface is a filter function.** A geometry that may be cut out has a geometry type of
  its own, so solid geometry has no filter.
* **An update builds again what the assembler names**, and refits nothing.
* **`Hit` maps each level's instance ID** through a table for each HIP RT scene.

### Step 7 — The device seam

* **The host reaches the CPU through the seam ADR-0266 chooses.** `integrate`, `view` and the
  session's parts no longer name `CpuDevice`, and `Render.h` and `Session.h` take the device the
  record says.
* **The CPU's library is one device behind the seam.** Its table of entry points and its loader
  keep their behaviour.

**Tests:** every committed reference render gives the same bytes. `DeviceTest.cxx`'s cases are
written against the seam, so a second device runs them as they are.

**Done, on 2026-11-30, with step 8.** Host code could not stop naming the CPU while
`view::Tracing` and `texture::Textures` gave the CPU's own types, so the two steps landed as one.

* **`Device` gained `host()`, `traversal()`, `bruteForce()` and `work()`.** A
  `device::Traversal` is a handle host code never looks inside. A `device::Work` runs a pass, the
  hit view and a list of rays, says whether the device is `ready()`, and counts a profiled render.
* **The CPU's are `CpuTraversal` and `CpuWork`.** The work calls the library's entry points as
  `Sampling`, `Picturing`, `view::hits()` and `view::trace()` did, and launches the brute-force
  traversal from libmoya. The integrator's `Tallies` became the CPU work's own.
* **`integrate` and `view` take a `Device`.** Only the structures' sources, `Given` and
  `Gathered`, take a `CpuDevice`, which `host()` gives, because gathering and building
  hierarchies are host work.
* **`DeviceTest.cxx` checks the seam**: the CPU is its own host, a work is ready where its
  library loads, counts only once asked, traces through either traversal alike, and integrates
  only through the hierarchy.

### Step 8 — The hierarchy and textures behind the seam

* **A device builds its own hierarchy.** `accel/` builds what the CPU traverses, and
  `view::Tracing` gives a device's traversal through the seam, not a `device::cpu::Traversal`.
* **A device makes its own texture access.** `texture::Textures::view()` and `light::Shading` no
  longer name `device::cpu::Textures`.
* **Host work stays on the CPU**, as the record says, whatever device renders.

**Tests:** every committed reference render gives the same bytes, and the assembler's cases still
agree with assemblies built from nothing.

**Done, on 2026-11-30, with step 7.**

* **`view::Tracing` holds a `device::Traversal`** the device builds, and `CpuTraversal` copies an
  assembly into the CPU's layout as `Tracing` did. `accel/` still builds the CPU's eight-wide
  nodes, as host work.
* **`texture::Textures` gives its `catalog()` and the cache it reads through**, and a device makes
  its access from them. `device::cpuTextures()` makes the CPU's.
* **`light::Shading` and displacement keep `device::cpu::Textures`.** ADR-0266 has host work read
  textures through the CPU's cache whichever device renders, so naming the CPU's access there is
  the rule, not a leftover.

### Step 9 — The kernel compiles for HIP

* **A target compiles every kernel header for the device**, as ADR-0265 says, with C++20, no
  exceptions, no RTTI and contraction off. Under that compile a function not marked `MOYA_KERNEL`
  and called from device code fails. A missing mark is then found by a compiler rather than by
  review.
* **The CPU-only pieces are kept out.** The profiler's hooks in `Texels.h` and the CPU's texture
  access compile on the host only.
* **glm and NanoVDB compile for the device**, through the marks they put on their own functions.

**Tests:** the target builds with the option on. A kernel that runs the BSDF library, the light
sampling and the ZSobol sampler for a fixed set of inputs on the GPU gives the CPU's values.

**Done, on 2026-11-30**, with ROCm 10.2 from its wheels.

* **`V3D_MOYA_HIP` builds `moya_hip_kernels`**, from `device/hip/Kernels.cxx`, for each target in
  `V3D_MOYA_HIP_TARGETS`. Its entries run `paths`, `hits` and `traceRays` over `BruteForce` and
  `Untextured`, and reach every kernel function a CPU launch reaches. The kernel needed no change:
  each target compiles with no error and no warning at `-Wall -Wextra`, in about a minute.
* **An unmarked function fails the compile.** With `MOYA_KERNEL` taken off `areaDensity`, the
  compile stops at both of its callers with "reference to `__host__` function".
* **The CPU-only pieces needed nothing.** The profiler's hooks in `Texels.h` are found by a
  `requires` on the texture access, so an access without them compiles none. The CPU's texture
  access is never reached from a HIP entry.
* **The configure probes ROCm's clang** with a source that includes `<cmath>`, and stops with the
  compiler's reason when MSVC's standard library refuses it.
* **A dependency file comes from the device's compiler.** `-MD` is unused in a compile for the
  device alone, so the build passes `-dependency-file` and `-MT` through `-Xclang`.
* **The suite `moya_hip` runs kernel code on the GPU.** It loads ROCm's runtime at run time and
  exits with 77 without a device. Its values case passes on the RX 6600 through the
  `gfx10-3-generic` code object, over 1024 cases. A BSDF's value and density agree exactly, as
  does ZSobol. A draw differs by at most 6e-5 relative for a BSDF, 1.3e-4 for a light's density
  and 3.5e-4 for a light's point, seen almost edge on. The case allows 1e-3.
* **HIP RT's bitcode links ahead of time for a generic target.** ROCm 10.2's clang compiled HIP
  RT 3.2's device library for `gfx10-3-generic`, as its `precompile_bitcode.py` does. It was
  linked with step 1's tracing kernel and a table of custom functions written by hand, as
  `hiprtBuildTraceKernelsFromBitcode` would generate it. The code object traced every case step 1
  lists right on the RX 6600, with HIP RT 3.2's hierarchies. clang 24's `--hip-link` no longer
  links plain device bitcode: it writes nothing and exits with 0. The link is `llvm-link`'s,
  and the linked module is then compiled for the target.
* **Checked**: the suite under clang-tidy and `/analyze`, a build with the option off, cpplint and
  the gates. The verify build has the option off, so it never compiles the suite.

### Step 10 — The HIP device

* **Memory.** A HIP device allocates, uploads and downloads with `Buffer::kAlignment` held. A
  buffer's `address()` is the device's pointer, and the host cannot read through it.
* **Launches.** A launch runs a kernel over an image in blocks, and returns when every pixel has
  run. A launch that stops asks between blocks, as the CPU's asks between tiles.
* **A machine without HIP** reports the device unavailable with the reason, and the CPU renders.

**Tests:** `DeviceTest.cxx`'s cases run on the HIP device: a launch runs every pixel once, a stop
between blocks, buffers copied and sized, and one picture on every run.

**Done, on 2026-11-30.** The owner chose where the device lies: in libmoya, with every call into
HIP in the library.

* **`HipDevice`, `HipWork` and `HipTraversal` are libmoya's**, built whether or not the back end
  is, and hold no HIP type. `HipDevice::open(host)` gives the device or why there is none.
* **`moya_hip` is built by MSVC** from `device/hip/Library.cxx`. It exports `moya_hip_module`,
  whose `start` gives a `hip::Gpu`: allocation, copies, code objects and launches. It loads
  ROCm's runtime by name, as the suite's own loader did, and that loader is gone.
* **A launch runs in blocks of 256 by 256 pixels**, each one launch of the kernel, and asks a stop
  before each. Every entry takes its parameters' address and a `hip::Region`.
* **The HIP device traces by brute force alone** until step 11, so its `traversal()` and its
  work's `paths()` throw. It counts nothing.
* **The suite runs on the device.** Its device cases mirror the CPU's: every pixel once, a stop
  between blocks, buffers copied, sized and aligned, the same bytes twice and the host's hash, and
  a triangle traced by brute force. The values case loads its kernel through the device. All 13
  cases pass on the RX 6600, through the `gfx10-3-generic` code object. The main suite checks
  that a missing library is named in the failure.

### Step 11 — Traversal on HIP RT

* **The HIP device's traversal gives `nearest` and `any`**, as the concept `Traversal` names,
  through HIP RT, with the scene built as ADR-0269 says.
* **Every primitive but the triangle runs moya's test** from `kernel/geometry/primitive/`.
* **Motion, instances and cut-out surfaces** as the record says.
* **Rebuilding what changed.** An edit rebuilds only the HIP RT geometry and scenes it touched.
* **One decomposition on every device.** `geometry::decompose()` gives a rotation and an upper
  triangular scale, as ADR-0270 says, and the CPU's traversal and sweeps read it.

**Tests:** each case `tests/Tracing.h` runs on each instruction set runs on the HIP traversal and
agrees with `BruteForce`. The hit view of each test scene is compared with the CPU's.
`decompose()`'s cases hold a sheared key to its matrix and its parts to upper triangular form.
Every committed reference render gives the same bytes, unless its motion holds shear.

**The decomposition landed on 2026-11-30.** `geometry::decompose()` is Gram-Schmidt on the linear
part's columns, with the third axis completing a rotation, so a mirror is the scale's last diagonal
element. No committed reference render holds sheared motion, and each gave the same bytes.

**HIP RT joined the build on 2026-11-30**, as
[ADR-0271](../../adr/offline/0271-offline-moyas-build-compiles-hip-rts-device-code.md), which amends
ADR-0265. vcpkg's triplet passes no `HIP_PATH` to a port, and naming it there changes every
package's ABI. The owner chose that `ports/hiprt` build HIP RT's host library alone, which needs no
ROCm and no Python, and install its device sources.

* **moya's HIP build compiles HIP RT's device code**, its builders and Orochi's sort with
  `V3D_HIP_CLANG`. moya's kernels compile to bundled bitcode and link with HIP RT's through
  `--hip-link`, which reads bundled bitcode where step 9 found it ignores plain bitcode.
* **The HIP library links HIP RT and opens its context** on the GPU's primary context when it
  starts. HIP RT finds the HIP runtime moya loaded, by its name.
* **All 13 of the suite's cases pass** through the linked code objects on the RX 6600.

**The traversal landed on 2026-11-30.** `HipDevice::traversal()` builds HIP RT's hierarchies, as
Traversal.md now says.

* **The CPU's primitive test is shared.** `cpu::Geometry` became `kernel::geometry::Held`, and the
  test the CPU's library held became `kernel::geometry::Primitives::meets()`, which HIP RT's
  custom function runs. The arithmetic is the CPU's, and moya's suite passes as before.
* **A group is one HIP RT scene for each depth a chain places it at.** A chain too deep is left
  out of that scene alone, as the CPU leaves it out.
* **HIP RT loaded a second HIP runtime.** It looks under `HIP_PATH` first, which named the 7.2
  SDK, and every allocation it made crashed in that runtime. The library points `HIP_PATH` at its
  own runtime's ROCm while HIP RT's context is made.
* **HIP RT 3.2 inverts a moving frame's shear wrongly.** `SRTFrame::invTransform` reads the
  world's z where the instance's own is meant, so every ray through a moving instance whose frame
  holds shear in its last column missed or hit it askew. The port patches it. The fix should go
  upstream.
* **The suite traces about 27,000 random rays three ways.** HIP RT, brute force on the GPU and
  the CPU's hierarchy give every ray one answer. The scenes hold triangles in nested and mirrored
  groups, moving quadrics and points, curves, deforming meshes and moving and sheared instances.
  The hit view agrees with the CPU's in every pixel. A kernel of the suite's own checks the
  filter through hardware triangles and moya's own test alike.
* **Not done here:** `tests/Tracing.h`'s cases stay in moya's own suite, which never opens a GPU.
  The HIP suite covers the same kinds of scene in its own cases.

**Rebuilding what changed landed on 2026-11-30**, which closes the step. `Device::traversal()`
takes a `device::Earlier`: the traversal before, and the geometries the assembler built again.
A render session passes it at each version after the first.

* **HIP RT's geometries and scenes are shared.** Each is held with the memory it was built from,
  and hierarchies built after keep the ones the input marks kept. The last to hold one destroys
  it. A build's scratch memory is given back when the build ends.
* **A geometry is kept** when the shutter is the same, the assembler did not build it again and
  its type is the same. **A scene is kept** when its group at the same depth places the same kept
  geometries and scenes, with the same masks and frames. Nothing is refit.
* **The suite edits a scene five ways.** An edit to nothing builds nothing. A moved instance
  builds only the scenes that place it. A changed mesh, still or moving, builds its own geometry
  and the scenes above it. After each edit the kept traversal agrees with the CPU's hierarchy of
  the edited scene on 4,000 rays. Keeping a changed mesh, or a scene whose instance moved, makes
  about 100 to 370 of those rays disagree.

### Step 12 — Textures on the device

* **The HIP device's texture access gives a texel**, as `kernel::texture::Texels` names, from
  device memory as ADR-0268 says.
* **Filtering is moya's own**, in kernel code, so a lookup reads the texels the CPU's reads.
* **Memory is bounded** by the device's limit, as the record says.

**Tests:** every lookup case checked against `Resident` on the CPU runs on the HIP access and
agrees exactly. A scene whose textures exceed the limit renders as the record says.

**Done, on 2026-12-01.** `device::hip::Textures` is the HIP device's access, and
`device::gpu::HipTextures` holds its pool, as Textures.md now says.

* **The pool holds pages of 64 texels square**, not the files' tiles, so every texture is paged
  alike whatever its file's tiling. The host fills a page through `texture::Cache::fetch()`.
* **A miss reads zero**, sets its page's request bit and the item's missed flag. `load()` reads
  the requested pages into free slots, then into the slots read longest ago, and counts the
  requests it has no room for.
* **The pool is `textureMemory`**, capped at what `hip::Gpu::available()` says is free when the
  pool is made, and never larger than the textures.
* **The HIP suite makes 801 lookups over two textures**, whose levels end part way through a
  page, and 2,000 over a texture of 125 pages through a pool of 24. A suite kernel makes them,
  making the lookups that missed again after each load, in smaller groups when a run reads none.
  Every lookup reads exactly what the CPU's access reads. Leaving a replaced page in the table,
  losing the missed flag, or misplacing a page each fail the cases.
* **Moved to step 13:** a scene whose textures exceed the limit renders only once the stages run
  as kernels, so that case is step 13's. The device's own kernels read through `Untextured` until
  then.

### Step 13 — The stages as kernels

* **`trace()` is split into stage functions** in kernel code, each a step the CPU's fused loop calls
  in turn and a GPU launches as a kernel. The CPU's loop is the same stages run back to back, so its
  pictures do not change.
* **The path state is one array per field** on the GPU, laid out from `MOYA_PATH_FIELDS`, with a
  `MOYA_PATH` of its own.
* **Shadow rays are a queue of their own**, traced by `any`.
* **Media and subsurface walks** are split as ADR-0267 says.
* **A pass adds its samples in index order**, as the record says.

* **The stages read textures through `hip::Textures`**, each sample with its own missed flag,
  and a wave runs its marked samples again after `HipTextures::load()`, as ADR-0268 says. The
  pool is made after the path state.

**Tests:** the CPU's committed reference renders give the same bytes after the split. A GPU render
of the path tracer's reference scenes is within tolerance of the CPU's, and gives the same bytes
twice. A scene whose textures exceed the pool renders the picture a pool that holds them all
gives.

**The stages split on the CPU on 2026-12-01.** `trace()` runs `intersect()`, `shadeMedium()`,
`shadeSurface()` and `leaveScene()` back to back, each giving the `Stage` that runs next, as
Integrator.md now says.

* **The path state holds what the loop held**: the hit the surface and medium stages read, the
  count of surfaces passed by, and tracking's count of collisions.
* **A shadow ray is a state of its own**, `MOYA_SHADOW_FIELDS`. `lightSample()` makes it,
  `passingOf()` traces it and `lit()` weighs what passed and gathers it. The CPU traces it as soon
  as it is made. `record()` and `gathered()` take either state.
* **Every committed reference render gives the same bytes**: the 42 EXRs moya.exe writes from
  `moya/tests/data/*.rib`, compared with a render of each before the change. The HIP build
  compiles, and its 24 cases pass.
* **No case was added.** The split changes no picture, so the bytes are its test.

**The stages run on the GPU on 2026-12-01**, with textures and records still to come.
`HipWork::paths()` runs a pass in waves of stage kernels, as Integrator.md and Devices.md now say.

* **Every stage takes its state's type as a template parameter.** `hip::PathArrays` lays a wave's
  states out as one array per field, and `hip::Path` holds a reference to a path's element of each,
  so `MOYA_PATH` reads it as it reads a `PathState`. ADR-0212 describes a `MOYA_PATH` defined once
  per layout. A template lets both layouts build in one compile, and the record's Gains hold.
* **A light sample hands its shadow state to `cast()`.** The CPU's traces it at once. The HIP
  device's appends it to the wave's shadow rays, which the shadow stage traces before the path runs
  another stage, so a path gathers its light in the CPU's order. Shadow rays are an array of
  `ShadowState`.
* **A render on a GPU builds what host work reads on the host too.** The lights read the surfaces
  and volumes as they are made, so the builder builds both on the host as well when the device is
  not its own host.
* **The RGB-to-spectrum and albedo tables were host memory.** Both are compiled into the library,
  and a GPU read garbage through them, so every BSDF came out wrong. `structures::Tables` gives a
  GPU a copy of each.
* **Each of the GPU's threads has 16 KiB of stack.** Every stage kernel calls through HIP RT's
  table of functions, so its stack is dynamic, and the runtime's default limit overflowed in the
  first intersect.
* **The HIP suite renders 30 reference scenes on both devices**: every one that reads no texture.
  Each lies within five standard errors of the CPU's in every pixel and in its mean, and most of
  their pixels are the CPU's bit for bit. reference-glass differs most, where HIP RT asks about
  its cut-out quad in another order. Four render the same bytes twice, and the textured scene is
  refused with its reason. Dropping the shadow stage fails 51 of the comparison's checks.
* **Every committed reference render gives the same bytes on the CPU** after the templating.

**The stages read textures on the GPU on 2026-12-01, closing the step.** The stage kernels read
through `hip::Textures`, and a wave generates the paths that missed a page again, as
Textures.md, Integrator.md and Devices.md now say.

* **Each thread reads a copy of the integrator's inputs**, with its texture access pointed at the
  thread's own missed flag. The inputs a launch reads are shared, and the flag is the access's.
  Step 21 measures what the copy costs.
* **A path that missed runs no further, and is marked in the wave.** A shadow ray that missed
  marks its path. Once the wave's steps end, the host loads the requested pages and generates the
  marked paths again, until none is marked. Accumulate then runs.
* **A group whose paths do not fit runs in halves.** When no path of a run finished twice running,
  the next run takes half. A path whose own pages exceed the pool never finishes, so the render
  throws `std::runtime_error`. A path of materials-surfaces reads all four of blocks.png's pages.
* **The pool lives as long as its textures.** `texture::Textures::stamp()` names a set of
  textures as an update left them, and the HIP device makes its pool again when it changes.
* **The HIP suite renders all 33 reference scenes on both devices**, the three textured ones
  added, each within five standard errors of the CPU's. materials-surfaces renders the same bytes
  twice. textured-floor, a new fixture, reads six of its chart's ten pages through a pool of three
  and gives the bytes the full pool gives. materials-surfaces through that pool is refused with its
  reason. The suite's 28 cases pass.
* **Each of PathsTest's four cases fails on the base**, run by hand as `failsfirst.ts` runs them,
  since the script configures no HIP build: the step's tests on 60bc232a's library, built with the
  HIP build's options. Each render reads violated memory, where the host's lights read surfaces
  the base built only on the GPU.

### Step 14 — Records and adaptive sampling on the GPU

* **First hits, features, LPE events, coverage, deep samples and trails** are written on the GPU
  into the buffers a pass downloads, in the layout the host already merges.
* **Light groups and Cryptomatte** follow from those records.
* **Adaptive sampling** skips the pixels the host marked done, and the GPU's queues hold no path for
  them.

**Tests:** compositing's reference renders on the GPU are within tolerance of the CPU's in every
channel. An adaptive render stops the same pixels on every run.

**Done, on 2026-12-01.** `HipWork::paths()` takes every record, as Integrator.md and Devices.md
now say.

* **A path keeps what it records in the film's channels in a slot**, a pixel of the film's layout,
  through `PathInputs::slots`. `keptIn()` and `keptAt()` name the slot on the GPU and the film's
  pixel on the CPU, and `firstHit()`, `features()` and `accepted()` write through them. A path's
  state holds its `slot`, and a shadow ray carries it.
* **Accumulate merges each pixel's slots in index order**, by `Pixels::merge()`. A closest, least
  or most channel then holds the CPU's value, and a first hit's mean the CPU's bytes. A light path
  expression a path matches more than once adds the path's sum, so it differs by rounding.
  `film::blank()` gives a slot's start, the one the film's pixels start from.
* **What a camera sample covers is written where the CPU writes it**, and accumulate adds its
  light. Deep output and Cryptomatte read those records as they read the CPU's.
* **A path that records its pixel's trail traces its shadow rays at once**, as the CPU does, so
  its events fall in the CPU's order. Queued, the bounce it goes on by would come first.
* **A pass's waves hold only the pixels still sampling.** The host lists them from the film's
  flags before each pass, so a stopped pixel has no path, and the GPU stays full at the end of an
  adaptive render. A pass empties every record of what a sample covers first.
* **The HIP suite's record cases** render the six compositing scenes on both devices.
  compositing-hits, a new fixture, holds a channel of the first hit by every combine. Every channel
  lies within five of the CPU's beauty errors, and each Cryptomatte ID and manifest matches
  exactly. Each pixel's deep samples flatten to the GPU's own beauty and alpha by rounding alone,
  as the CPU's do. They are not held to the CPU's: compositing-deep's quarter-opaque card is
  passed in other samples, where HIP RT asks about it in another order. Every scene renders the
  same bytes twice. Each pixel's trail of compositing-lpe holds the CPU's events in order. An
  adaptive render of compositing-crypto stops the same pixels twice, and lies within tolerance of
  the CPU's. The suite's 32 cases pass.
* **Each of the four record cases fails on the base**, run by hand as `failsfirst.ts` runs them:
  HEAD's library refuses every render that asks for a record.
* **Every committed reference render gives the same bytes on the CPU**: the 44 EXRs moya.exe
  writes from `moya/tests/data/*.rib`, against a render of each on the base.

### Step 15 — Sorted by material

* **Paths waiting to be shaded are ordered by material** before the shade kernel runs, as ADR-0267
  says.
* **The order does not reach the picture.** Sorting changes which thread shades a path, never what
  the path adds.

**Tests:** a scene of many materials gives the same bytes sorted and unsorted. `moya_bench`'s
painted room is faster sorted than unsorted on this machine, and the figures go in the baseline.

**Done, on 2026-12-02.** `HipWork::paths()` sorts the paths each step shades, as Integrator.md
and Devices.md now say. Sorting gained nothing measurable on the RX 6600, and the owner chose to
keep it on, as ADR-0267 decided.

* **A path counts itself into its bucket as it joins the surface list.** The bucket is its hit's
  material's, from `Surfaces::materialOf()`, which reads the hit's instances alone. A hit of none
  has a bucket of its own. One thread sums the counts into where each bucket starts and clears
  them, and `moya_sort` places each path in a sorted list, which the surface stage runs. Each
  path's key is kept beside its state.
* **Only a scene of at least two materials is sorted.** The painted room has one: sorted, it ran
  two to four hundredths slower in a Debug build, for the sort's two launches each step.
  `HipDevice::sorting(false)` turns the sort off, for a test or a measurement.
* **A wave is sorted as one run.** Cycles' partitions by runs of neighbouring paths, of 16384 and
  of 65536 paths, were slower than one run in both scenes timed, by up to four hundredths, so
  none was kept.
* **The painted room is not faster sorted, as this step expected.** It is not sorted at all, and
  its rate is unchanged. `moya_bench --gpu` times it and a mixed room, of 64 balls on the floor
  each of its own OpenPBR material. The materials are of seven kinds of lobe, five of them driving
  an input by a noise pattern of their own, so their programs differ. In a Release build of the
  HIP back end, the mixed room sorted ran at 100.0, 97.8 and 101.0 hundredths of its unsorted rate
  in three runs, within the runs' noise. The figures are in `moya/bench/Baseline.md`.
* **The HIP suite's sorting case** renders materials-lobes, materials-surfaces and volumes-glass
  sorted and unsorted, and each gives the same bytes. A sum that starts every bucket at zero fails
  all four of its checks. moya's suite holds a hit's material from its chain to its shading
  point's, through a group whose instance names another and with none. The HIP suite's 33 cases
  and moya's 802 pass, and the verify build and the HIP build with the analysers on are clean.
* **`moya_bench` builds with the GPU's table** when the HIP back end is on, and `--gpu` runs that
  table alone. The short pass's case on edits counts only the interactive table's rows of the
  painted room.

### Step 16 — The session on the GPU

* **A session renders on the device it is given.** It applies edits between passes, rebuilds only
  what they touched on the GPU, and starts the film again, as it does on the CPU.
* **Coarse pictures and growing passes** run on the GPU.
* **A stop waits for one block**, and a resume from a checkpoint ends on the bytes of a render that
  never stopped.

**Tests:** the session's cases on edits run on the GPU. An edited render ends on the bytes of a
fresh GPU render of the edited scene, for each kind of edit the session's cases name.

**Done, on 2026-12-02.** The session needed no change: it already reached the GPU through the
device seam, and every one of its cases passed there on the first run. This step is the cases.

* **The session's cases run on each device.** `moya/tests/Sessions.h` holds them, each taking the
  device it runs on. moya's suite runs them on the CPU and the HIP suite on the GPU, each session
  compared with renders on the same device. They cover every kind of edit, coarse pictures and
  growing passes, denoised pictures and guides, a stop before a pass and during one, and resuming.
* **Two cases are new.** A render stopped before or during its third pass writes a checkpoint, and
  resumed from it ends on the bytes of one that never stopped. An adaptive session edited after
  some pixels stopped samples every pixel of the new version, and ends where a fresh render does.
  The GPU's pass stops before each wave, so a stop waits for one wave.
* **Each was broken by hand.** A GPU that keeps every geometry across an edit fails the geometry
  edit. A pass that never asks its stop fails six stop cases on the GPU, and four on the CPU. A
  GPU that uploads its list of live pixels only when the list shrinks, and a film that keeps its
  stopped flags when an edit empties it, each fail the adaptive edit case alone. A GPU that never
  uploads the list again passes every session case, since a session is compared with the same
  device's renders: that is left to step 19, which holds the GPU to the CPU.
* **Interactive.md and Devices.md** say that a session renders on the device it is given, and
  stops before a tile on the CPU and before a wave on a GPU. **RunningAndTesting.md** lists the
  HIP suite's session cases. The HIP suite's 56 cases and moya's 23 session cases pass.

### Step 17 — Denoising on the device

* **OIDN builds with its HIP back end**, in the overlay port, when the HIP back end is on.
* **A GPU render denoises on the GPU**, from the beauty, albedo and normal in device memory, with no
  copy to the host before it.

**Tests:** a denoised GPU picture is within tolerance of the same picture denoised on the CPU.

**Done, on 2026-12-02**, with
[ADR-0273](../../adr/offline/0273-offline-oidns-hip-device-is-built-by-its-port.md).

* **Measured first.** OIDN 2.5.1's HIP device builds against ROCm 10.2 with MSVC 14.52 once its
  build is given the wheels' clang, which it does not find under `lib/llvm/bin` itself. Its own
  suite passes on the RX 6600, all 20 cases, and it lists gfx1032 among the RDNA 2 GPUs it runs.
  A 1920 by 1080 picture with both guides takes 130 ms. Its debug build fails 13 of the 20 cases,
  because its device code is compiled without optimisation, and passes them once optimised.
* **The port builds the device.** `oidn[hip]`, which the manifest's `hip` feature asks for,
  compiles it with the ROCm the build names, passed in `V3D_HIP_PATH` through
  `VCPKG_KEEP_ENV_VARS`, and patches it to be optimised in every configuration. OIDN's core is
  then a shared library. The port records HIP's major version, and the configure stops when the
  build's ROCm holds another, since the device finds moya's runtime by its name. The owner chose
  this over compiling the device in moya's build, as HIP RT's device code is.
* **A picture is denoised where its film is.** `Work::resolve()` resolves a picture of a film into
  the device's memory, through `kernel::film::resolved()`, which the film's snapshot now reads
  through too. `Device::denoising()` names the OIDN device that reads the device's memory. The
  denoiser filters the beauty, the guides and each denoised channel there, and copies only the
  result to the host. A GPU whose OIDN device cannot be made is reported, and denoised on the CPU
  from host copies. `denoise::denoise()`, which had no caller and took a snapshot alone, is gone.
* **The denoiser's cases run on each device**, from `moya/tests/Denoising.h`: a film's pictures
  resolve as its snapshot reads them, and its beauty denoises twice to the same bytes with no
  fall back to the CPU. The HIP suite adds that the GPU's denoised beauty lies within a root mean
  square of a hundredth of the mean from the CPU's. It lies 0.14% from it. Each case was broken by
  hand, and each break fails one. A HIP work resolved every channel as a mean, a denoiser fell
  back to the CPU, and another dropped the guides on the GPU.
* **No CPU picture changed.** The compositing reference renders, the denoised one among them,
  give the same bytes as before the change, and moya's suite and the whole HIP suite pass.
* **Output.md, Devices.md, Dependencies.md and RunningAndTesting.md** state the rules.

### Step 18 — Choosing the device

* **moya.exe takes a device**, on its command line and as a RIB option, and says which device
  rendered in its log.
* **The editor's render settings name the device**, and the delegate's session renders on it. A
  device that is not present is shown as such, and the CPU renders.
* **A rendered view and the render view** may each run on either device.

**Tests:** moya.exe renders a reference scene on each device. The editor's suite renders through the
delegate on the GPU and compares it with moya.exe's GPU render of the RIB export.

**Done, on 2026-12-02.** The owner chose that the device is a render setting of the document,
named `cpu` or `gpu`. moya.exe asked for a GPU where none opens renders on the CPU with a
warning, as the editor does. Devices.md now says how a device is chosen.

* **`device::Devices` holds a process's devices.** The CPU is always present. The GPU is opened
  the first time a render asks for it, through the HIP library beside the executable, and a GPU
  that does not open is tried once. Each later request for it gives the CPU, and `unopened()`
  says why. `device::Kind` names `cpu` and `gpu`, and "gpu" takes whichever GPU back end the build
  has, so a document saved with it names no vendor.
* **The scene's options gain `device`**, set by `Option "moya" "string device"`, which logs any
  other name once. moya.exe's `--device` replaces it, for a render and for `--hits`, and is refused
  with `--scene` and `--maketexture`. The log names the device each frame renders on.
* **The editor's render settings gain the device**, stored as `render_device`, chosen from a list
  in the render settings, exported as the option and set by the translator. A document that names
  another device is refused. The delegate holds a `Devices`, and settings that name another
  device start its session again on that device. Its status names the device and why the GPU did
  not open, and the render view's first row shows both.
* **A build with the HIP back end copies the HIP library** beside moya.exe, the editor and the
  editor's suite, as it does beside the HIP suite. The HIP tree builds no apps, since
  `V3D_BUILD_APPS` is off there.
* **The cases.** moya's suite checks the names, the fall back to the CPU through a missing
  library, and the option. It checks moya.exe's `--device` too: its refusals, the flag over the
  option, and a render asked of the GPU that ends on the GPU or on the CPU with the reason. The
  editor's suite checks the stored device, and refuses a device no build has. It checks the
  export's option and the translator's, the list in the render settings and the render view's
  row. A delegate whose GPU does not open renders on the CPU, and one asked of the GPU gives
  moya.exe's render of the export. The HIP
  suite opens the GPU through `Devices`, and runs moya.exe on reference-glass with each device,
  and with the scene's option alone. Each file holds the bytes of the suite's own render on that
  device, and the GPU's file differs from the CPU's.
* **The editor's GPU case was run by hand.** No tree builds both the apps and the HIP back end.
  With the HIP tree's library and code objects copied beside the x64-Debug suite and its
  moya.exe, the delegate rendered on the RX 6600 and gave the bytes of moya.exe's GPU render of
  the export. Without them, the case renders on the CPU and checks the reason instead.

### Step 19 — The GPU against the CPU

* **Every reference render runs on each device present**, and the GPU's is held to the CPU's
  committed EXR within the tolerance `film/Compare.h` measures.
* **A case that cannot run on the GPU says why.** A known difference is listed against its case with
  the reason, as Cycles lists its blocked tests, and the list is empty when the plan closes.

**Tests:** this step is the tests. `failsfirst.ts` shows each new comparison fails on a GPU render
made wrong on purpose.

**Done, on 2026-12-02.** The owner chose that a cut-out triangle's decision leaves out where the
ray met it, over the GPU testing the triangle again with moya's code or listing the difference.

* **The reference cases take a device.** `moya/tests/References.h` holds the path scenes and the
  compositing scenes, the committed EXRs' reading and writing, and the comparisons that were in
  `PathsReferenceTest.cxx` and `CompositingReferenceTest.cxx`. Each comparison renders on the
  device it is given. moya's suite runs both on the CPU, and the HIP suite runs both on the GPU,
  in place of its cases that compared the GPU with a fresh render on the CPU.
  `hip/Rendered.h` folds into it. A render that differs is left in `data_out/`, with `-gpu`
  after the scene's name on the GPU.
* **compositing-hits gains a committed render**, so every compositing scene the GPU renders is
  held to one. A channel equal to its committed value matches though both are infinite, as a
  missed ray's depth is.
* **A known difference is listed** in each HIP case's `known`, by scene, with the reason. A
  listed scene is logged and must still differ. Both lists are empty.
* **The one difference found, and fixed.** compositing-deep's deep samples differed in count
  across its cut-out card. `opacity::hashed()` hashed the place on the triangle, and HIP RT's
  hardware rounds a triangle's barycentrics apart from the CPU's test. A triangle's place is now
  left out: a ray meets a triangle once, and every other primitive is tested by moya's code on
  both devices. compositing-deep's committed render is made again. Every path scene's committed
  render still holds the CPU's within its errors. `OpacityTest.cxx` checks that a card a hair
  larger keeps the same samples.
* **Each comparison fails on a GPU render made wrong.** With each path's radiance added five percent
  too bright in the GPU's accumulate stage, the paths case failed 32 of its 33 scenes and the
  compositing case failed too. The paths case passes on the base, and says so with `Covers the
  base:`. The compositing case fails there on compositing-deep.

### Step 20 — CI compiles the back end

* **A Windows job builds the HIP back end** on a runner with no GPU, with the SDK installed as
  ADR-0265 says and cached within the budget the CI plan sets.
* **A Linux job builds it** against ROCm.
* **No job runs the GPU cases.** They are skipped, with the reason, as the suite says.

**Tests:** the jobs build on a pull request. A kernel header that drops `MOYA_KERNEL` from a
function the device calls fails the job.

**Done, on 2026-12-03.** Each job was run here as the workflow runs it before it ran in CI, and
both passed on the pull request, first with their caches cold and then twice with them warm.

* **hip.yml holds both jobs.** `windows` configures the `ci-hip` preset, which is `ci` with moya
  alone and the back end on, and builds it. `linux` runs `scripts/portable/build.sh`'s new `hip`
  stage in the portable image, with Clang under both sanitizers. Each then runs the HIP suite and
  `moya --device gpu`, and fails unless the suite exits 77 or zero and moya renders. With no GPU,
  the suite says "no ROCm-capable device is detected" and moya renders on the CPU.
* **ROCm is installed from AMD's wheels on every run**, at the version hip.yml's `ROCM_VERSION`
  names. It is 4.4 GB unpacked on Windows and 4.8 GB on Linux, and the cache held 6.7 GB of its
  10. Each job's vcpkg packages are cached under the prefix `vcpkg-hip-`. A job with no entry of
  its own starts from ctest's or from Clang's in portable.yml, so its first run builds only HIP RT
  and OIDN's HIP device.
* **The first run's Windows job found no clang in a fresh install.** The devel wheel holds its
  files packed, and `rocm-sdk path --root` unpacks them the first time it runs. The Linux stage
  always asked `rocm-sdk` for the root, but the Windows step took `_rocm_sdk_devel` by name from
  pip's install, which the copy here had unpacked long before. The Windows step now asks
  `rocm-sdk` too, and Dependencies.md says to run it.
* **Both jobs passed on the pull request, with their caches cold.** Each suite skipped with "no
  ROCm-capable device is detected", and moya rendered on the CPU. Windows restored 112 of its 114
  packages from ctest's entry and built HIP RT and OIDN's HIP device, in 48 of its 71 minutes.
  Linux found no entry from the clang job, built every package, and took 75 minutes. Each saved
  its own entry.
* **With the caches warm, each job restored all 114 packages from its own entry.** Windows took
  17 and 23 minutes, and Linux 16 and 13. CI.md's table of jobs gives the longer of each.
* **The manifest's `hip` feature installs through vcpkg** for the first time. Every build before
  borrowed another's packages and installed HIP RT and OIDN into a root of their own.
* **Linux found two faults that MSVC does not show.** ROCm 10.2's headers deprecate
  `hipDevicePrimaryCtxRetain` and `hipDevicePrimaryCtxRelease`, and Clang warned where the
  runtime's table named their types. HIP RT still takes the primary context, so the table spells
  the two types out. `moya_hip.so` linked `v3dlib_type` and `v3dlib_moya_kernel`, which were not
  compiled position independent, and the HIP library's CMake now asks it of both. The HIP suite's
  cases on the RX 6600 pass with the changed table.
* **A kernel function without `MOYA_KERNEL` fails the build.** With it dropped from
  `film::resolved()`, the device compile stopped: "reference to `__host__` function 'resolved' in
  `__host__ __device__` function".

### Step 21 — Speed

* **`moya_bench` runs on the GPU**, for each scene it runs on the CPU, and `moya/bench/Baseline.md`
  records the GPU's figures beside the CPU's.
* **The time from an edit to a picture** is measured on the GPU, as the interactive plan measured it
  on the CPU.

**Tests:** `BenchTest.cxx`'s short pass runs on the GPU when one is present.

**Done, on 2026-12-03.** The owner chose that a counted render on the GPU counts its rays and
times each stage, over the GPU's rows giving only their rates.

* **A counted pass on the GPU runs each stage's counted twin.** `Kernels.cxx` defines each stage
  once, as a template over the traversal, and gives it two entries: the stage, and one ending in
  `_counted` whose parameters hold `hip::Counted`. That traversal traces through HIP RT as the
  device's own does, and adds each ray to a count of nearest or of any rays. The threads of a
  wavefront that trace at once take one atomic add. `HipWork` times each launch of a counted
  pass, and `counts()` gives the rays and each stage's share of the passes' time, which
  `integrate::Profile::kernels` carries.
* **`moya_bench` times the GPU over every scene it times on the CPU**, in tables of its own after
  the CPU's. They hold the five traversal scenes, the lit, textured, fog and subsurface rooms and
  the hair lock, the room with outputs, the painted room's edits, and step 15's sorting. A
  ray rate is of the traces alone on both devices now, with the rays already in the device's
  memory. The GPU's integrator table gives the shares of intersect, a medium, a surface, the
  shadow rays and the other stages where the CPU's gives the shares of traversal and the rest.
* **The figures are in `moya/bench/Baseline.md`**, from a Release build with the HIP back end. The
  RX 6600 renders the lit room 1.5 times as fast as the CPU's best, the textured room 6 times, the
  hair lock 2.2 times and the fog room 1.5 times. The subsurface room renders at 0.6 times. It
  traces coherent triangles 2.5 times as fast, but incoherent triangles, curves and above all
  moving geometry more slowly, the last at a fortieth of the CPU's rate. An edit gives its first
  picture in about the time it does on the CPU, since the host's gather holds most of it.
* **Four findings went to `docs/TODO.md`.** HIP RT misses one or two coherent rays in a thousand
  that the CPU meets. Moya's own primitives trace slowly through HIP RT's boxes. The subsurface
  room is slower than on the CPU. The GPU's session builds volumes for a scene with none.
* **The textured room traces more rays on the GPU**, 4.21 a sample against the CPU's 3.66, since a
  path that misses a page of texture is generated again and traces its rays again.
* **The HIP suite runs the short pass** in `hip/BenchTest.cxx`, since that suite is skipped where
  no GPU opens and moya's suite is not. It holds each scene's GPU rows, and the GPU's rays a sample
  to the CPU's within a hundredth, but for the textured room's, which must be more. With the tally
  of any rays dropped from `hip::Counted`, the lit room and the hair lock fell outside it.
  `Benched.h` runs moya_bench and reads its rows for both suites, and moya's own cases read the
  CPU's rows by their instruction set.

### Step 22 — The documents

* **Devices.md** describes the seam and the HIP device. **Kernel.md** gives the HIP compile as what
  enforces the rules. **Traversal.md**, **Textures.md** and **Integrator.md** describe the GPU's
  traversal, texture access and schedule.
* **Dependencies.md** has a section on the HIP SDK and HIP RT. **Build.md** names the option.
  **RunningAndTesting.md** says how the GPU cases run and skip.
* **The moya manual** and **the editor's manual** say how to choose the device.
* **The roadmap** records section 10 as done.

**Done, on 2026-12-03.** The roadmap records section 10 as done since step 20 closed. Each step had written its own section, so this step read the pages as a
whole and against the tree.

* **The offline README still had the CPU as the only device.** Its glossary, pipeline and parts
  now have the HIP device. The parts add HIP RT's traversal, textures on a GPU, the stages
  queued on a GPU and `moya_bench`'s GPU tables. What is not built is an NVIDIA GPU.
* **Kernel.md said HIP's back end did not exist yet.** It names the CPU and HIP now.
* **RunningAndTesting.md lacked three groups of the HIP suite's cases**: the texture cases, the
  bench cases, and the path cases of sorting and of a sample whose pages do not fit.
* **The moya manual's Quality.md has a section on the GPU**: how to ask for it, what happens where
  none opens, which scenes it gains most on, and what `texturememory` means there. It says a GPU
  render is the same on every run, and agrees with the CPU's within the grain.
* **Integrator.md named the shadow state's old header.** It is `kernel/integrate/shadow/State.h`.
* Devices.md, Traversal.md, Textures.md, Dependencies.md, Build.md, CI.md, the moya manual's
  CommandLine.md and Rib.md, and the editor's manual and Rendering.md already said what the
  plan built.
