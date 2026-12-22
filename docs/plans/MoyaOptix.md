# Moya OptiX — The Path Tracer on NVIDIA GPUs

Drafted 2026-12-03 against `517ce844`. This plan takes up section 11 of
[the moya rebuild roadmap](../roadmap/MoyaRebuild.md). When it closes, moya renders on an NVIDIA
GPU through CUDA. OptiX traverses boxes and triangles, and moya's own code intersects everything
else. The stages run queued and sorted by material, and textures are read from device memory, as
they do on the HIP device and through the same code. moya.exe, the editor's delegate and the
session can each render on either GPU or on the CPU. A picture from an NVIDIA GPU agrees with the
CPU's within a statistical tolerance, and gives the same bytes on every run.

The rebuild's decisions are ADR-0186 to ADR-0194, and the decisions of its plans are ADR-0195 to
ADR-0273, all accepted. This plan follows eight of them:

* [ADR-0191](../adr/offline/0191-offline-one-c-kernel-source-for-every-device.md): one C++ kernel
  source compiles for the CPU, HIP and CUDA. CUDA's back end traverses through OptiX.
* [ADR-0192](../adr/offline/0192-offline-path-stages-run-fused-on-the-cpu-queued-on-the-gpu.md): a
  GPU runs each stage as its own kernel over queues of paths, sorted by material.
* [ADR-0193](../adr/offline/0193-offline-moya-owns-its-ray-acceleration-structure.md): a GPU's
  hardware traverses boxes and triangles, and every other primitive is intersected by moya's own
  code on every device.
* [ADR-0194](../adr/offline/0194-offline-stateless-samples-one-picture-per-device.md): each device
  gives one picture on every run, and a GPU's picture is compared with the CPU's statistically.
* [ADR-0266](../adr/offline/0266-offline-each-device-brings-its-traversal-textures-and-schedule.md):
  each device brings its traversal, its texture access and its schedule, behind `Device`.
* [ADR-0267](../adr/offline/0267-offline-a-gpu-adds-each-sample-from-its-own-slot-in-order.md) and
  [ADR-0268](../adr/offline/0268-offline-a-gpu-runs-a-sample-again-when-a-tile-is-missing.md): a GPU
  adds each sample from a slot of its own in index order, and runs a sample again when a tile of
  texture is missing.
* [ADR-0270](../adr/offline/0270-offline-a-transformation-decomposes-into-rotation-and-triangular-scale.md):
  a transformation decomposes into a rotation and an upper triangular scale, the form OptiX's SRT
  motion takes.

The plan keeps the roadmap's item, with five changes:

* **This machine has no NVIDIA GPU.** It has the Radeon RX 6600 alone, and no CUDA toolkit. The
  back end can be compiled here and in CI, but no picture can be made here. Where the GPU cases
  run is chosen first, and every step that renders runs there.
  [Step 1](#step-1--the-toolchain-and-a-gpu-to-run-on).
* **The GPU-general half of the HIP back end is shared before any CUDA is written.** The
  schedule, the wave's arrays, the slots, the pool of texture pages and the loop that runs waves
  are named for HIP and live in `device/hip` and `device/gpu/Hip*`. The roadmap says OptiX
  shares everything but traversal with HIP, and that needs a layer both reach.
  [Steps 3](#step-3--the-record-what-the-gpu-back-ends-share) and
  [6](#step-6--the-shared-gpu-layer).
* **OptiX traces from a pipeline, not from a kernel.** HIP RT's trace is a function any kernel
  calls. `optixTrace` may be called only from OptiX's own programs, which `optixLaunch` starts.
  The stages that trace must become those programs, and that is a record of its own.
  [Step 5](#step-5--the-record-the-stages-in-an-optix-pipeline).
* **Two GPU back ends need a rule for which opens.** `device::Kind::Gpu` means "the GPU back end",
  and `Devices` holds one `HipDevice`. A build with both back ends, on a machine with both GPUs,
  needs a choice the user can make. [Step 3](#step-3--the-record-what-the-gpu-back-ends-share).
* **Denoising on the device.** OIDN has a CUDA device, so a render on an NVIDIA GPU denoises
  without taking its channels to the host, as the HIP device does.
  [Step 14](#step-14--denoising-on-the-device).

## What the survey found

The tree was read at `517ce844`. The facts about OptiX, CUDA and other renderers were read from
their own documents and sources on 2026-12-03.

**The HIP back end:**

* **The HIP library is about 5,300 lines**, split between `device/gpu/`, libmoya's host classes,
  and `device/hip/`, the library's code and the headers kernel code and libmoya share.
* **The stage code is GPU-general in all but its names.** `hip/stages/Staging.h`, `Wave.h`,
  `PathArrays.h`, `Path.h` and `Params.h` hold the queued schedule. Beyond `hip_runtime.h`, they
  call only `atomicAdd`, `atomicExch` and `atomicOr`, which CUDA has under the same names.
  `hip/Pages.h` and `hip/Textures.h`, the pool of pages kernel code reads, are the same.
* **Traversal is HIP RT's alone.** `hip/Tracing.h` includes `hiprt_device.h` and defines the
  custom functions and filters HIP RT calls. `hip/Traversal.h` and `hip/Counted.h` hold HIP RT's
  types. Every other header names HIP RT only through them.
* **The entries are one source.** `hip/Kernels.cxx` defines 28 `extern "C" __global__` entries:
  the hit view, traced rays, resolve, and each stage with its `_counted` twin. The stages are
  templates over the traversal.
* **The host's work is `gpu::HipWork`**, which runs waves, sizes the paths in flight, lists the
  live pixels, sorts by material, reruns samples whose pages were missing, and counts. It reaches
  the GPU through `HipDevice`, which reaches it through `hip::Gpu`, the library's table of
  allocation, copies, code objects, launches and HIP RT's builds.
* **`hip::Gpu` is close to a general GPU's table.** Only `build()`, which takes a
  `hip::HierarchiesInput`, and `load()`, which takes code objects, are HIP's own.
* **`gpu::HipTextures`** holds the pool of pages and feeds it from the host's tile cache. It
  names no HIP call; it reaches the GPU through `HipDevice`.

**The device layer:**

* **`device::Kind` is `Cpu` or `Gpu`.** `Devices` opens one `gpu::HipDevice` the first time a
  render asks for the GPU, and gives the CPU when it does not open.
* **`Device::Denoising::Kind` is `Cpu` or `Hip`**, the OIDN device that reads a device's memory.
* **`MOYA_KERNEL` and `MOYA_KERNEL_DATA` already expand under `__CUDACC__`**
  (`kernel/Qualifiers.h`), as they do under `__HIP__`. No CUDA compile has checked them.
* **The kernel reads glm and NanoVDB.** NanoVDB is written for CUDA. glm's support for CUDA has
  not been tried here.

**OptiX, as of 2026-12-03:**

* **OptiX is 9.1.0**, released 2025-12-10, and needs driver R590 or later. Its SDK is headers
  alone, at `NVIDIA/optix-dev` on GitHub. The implementation is in the driver.
* **Its licence is NVIDIA's DesignWorks SDK licence**, which is not open source. It allows
  distribution in binary form within a product for NVIDIA hardware, and forbids use that would
  put it under an open-source licence. This repository is MIT licensed.
* **Device code is compiled ahead of time to OptiX-IR or PTX**, by nvcc, or to PTX by NVRTC. The
  driver compiles it to machine code on the target machine, in `optixModuleCreate`. NVIDIA's guide
  says not to compile to cubin. Compiling needs no GPU.
* **OptiX loads from the driver at run time.** `optixInit()` loads `nvoptix.dll` or
  `libnvoptix.so.1`, and returns an error where there is no driver. A binary links nothing of
  OptiX's.
* **Custom primitives** are lists of boxes with an intersection program. **Cut-outs** are any-hit
  programs. **Built-in curves** are round linear, B-spline, Catmull-Rom and Bézier, and flat
  ribbons. **Built-in spheres** exist. Blackwell traverses spheres and linear curves in hardware.
* **Motion** is of instances, by matrix and SRT motion transforms, and of geometry, by a GAS with
  motion keys interpolated linearly.
* **Instances nest** to a depth each pipeline sets, up to 31.
* **Shader execution reordering**, `optixReorder` with hit objects, exists since OptiX 8.0. It
  reorders on Ada and Blackwell, and does nothing on Turing and Ampere.
* **OptiX 9.0 forbade `optixTrace` in callables**, and gave `optixTraverse` for them.

**CUDA:**

* **The CUDA toolkit is 13.5**, released 2026-11-04. nvcc on Windows takes MSVC 19.5x, Visual
  Studio 2026, with C++20. It takes no Clang host on Windows. On Linux it takes Clang 7 to 22 and
  GCC 6 to 16.
* **CUDA 13 compiles for sm_75 and newer**, Turing onward. OptiX's minimum under CUDA 13 is
  compute_75.
* **Clang compiles CUDA too**, to PTX, but not to OptiX-IR. LLVM says its CUDA on Windows "should
  work".
* **vcpkg's `cuda` port finds an installed toolkit**, and installs none. vcpkg has no OptiX port.
* **The toolkit installs and nvcc runs on a machine with no GPU.** CI can install it through the
  `Jimver/cuda-toolkit` action or NVIDIA's pip wheels: nvcc's wheel is 35 MB on Windows and 47 MB
  on Linux, compressed.
* **GitHub's GPU runners** hold a Tesla T4, a Turing GPU, at $0.052 a minute on Linux and $0.102
  on Windows, for organisations on GitHub Team or Enterprise Cloud.

**How other renderers share a GPU back end:**

* **Cycles** has `device/cuda`, `device/optix`, `device/hip` and `device/hiprt`, and
  `OptiXDevice` derives from `CUDADevice` as `HIPRTDevice` derives from `HIPDevice`. Its kernel is
  one source, with a small header for each back end under `kernel/device/`. It compiles CUDA to a
  cubin for each architecture, and OptiX's kernels to PTX loaded through
  `optixModuleCreateWithTasks`. It moves objects by SRT motion transforms and triangles and curves
  by motion keys, and traces round curves through OptiX's built-in curves. It does not call
  `optixReorder`.
* **pbrt-v4** is CUDA and OptiX alone. It compiles its OptiX programs to PTX and embeds them in
  the executable.
* **RenderMan XPU** shares its materials and integrators as C++ compiled by both compilers, and
  keeps ray tracing and texturing apart. Its GPU ray tracer is its own CUDA code, not OptiX.
* **Karma XPU** runs an OptiX engine on the GPU beside Embree on the CPU.
* **HIP RT runs on NVIDIA GPUs** through Orochi and CUDA, which the HIP RT build here turned off.

**OIDN:** its CUDA device needs CUDA 12.8 or newer to build, and is off by default. It reaches
CUDA through the driver API by default.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0274 | How the CUDA back end is built, found and loaded, and where OptiX's headers come from | [2](#step-2--the-record-the-build-and-the-library) |
| 0275 | What the two GPU back ends share | [3](#step-3--the-record-what-the-gpu-back-ends-share) |
| 0276 | Which GPU a render asking for one opens | [3](#step-3--the-record-what-the-gpu-back-ends-share) |
| 0277 | How motion becomes OptiX's evenly spaced keys | [4](#step-4--the-record-the-scene-in-optix) |
| 0278 | How nested instances become OptiX's acceleration structures | [4](#step-4--the-record-the-scene-in-optix) |
| 0279 | How the stages run in an OptiX pipeline, and how paths are sorted there | [5](#step-5--the-record-the-stages-in-an-optix-pipeline) |

Each record step researches how production renderers make the choice, and the owner chooses
among the options before the record is drafted. A record that a later step shows is not needed is
listed as a number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-toolchain-and-a-gpu-to-run-on) | The toolchain, and a GPU to run on | this plan | — | compiles here; no GPU chosen |
| [2](#step-2--the-record-the-build-and-the-library) | The record: the build and the library | `docs/adr` | **0274** | done |
| [3](#step-3--the-record-what-the-gpu-back-ends-share) | The record: what the GPU back ends share | `docs/adr` | **0275**, **0276** | done |
| [4](#step-4--the-record-the-scene-in-optix) | The record: the scene in OptiX | `docs/adr` | **0277**, **0278** | done |
| [5](#step-5--the-record-the-stages-in-an-optix-pipeline) | The record: the stages in an OptiX pipeline | `docs/adr` | **0279** | done |
| [6](#step-6--the-shared-gpu-layer) | The shared GPU layer | `moya/libmoya/device` | 0275 | done |
| [7](#step-7--the-kernel-compiles-for-cuda) | The kernel compiles for CUDA | `moya/libmoya/kernel`, `cmake` | 0191, 0274 | done |
| [8](#step-8--the-cuda-device) | The CUDA device: memory and launches | `moya/libmoya/device` | 0266, 0274 | compiled; cases need a GPU |
| [9](#step-9--traversal-through-optix) | Traversal through OptiX | `moya/libmoya/device` | 0193, 0277, 0278 | compiled; cases need a GPU |
| [10](#step-10--textures-on-the-device) | Textures on the device | `moya/libmoya/device` | 0268, 0275 | compiled; cases need a GPU |
| [11](#step-11--the-stages-in-the-pipeline) | The stages in the pipeline | `moya/libmoya/device` | 0192, 0267, 0279 | compiled; cases need a GPU |
| [12](#step-12--records-adaptive-sampling-and-sorting) | Records, adaptive sampling and sorting | `moya/libmoya/device` | 0267, 0279 | compiled; cases need a GPU |
| [13](#step-13--the-session-and-choosing-the-gpu) | The session, and choosing the GPU | `moya/`, `api/rib`, `vertical3d/src/render` | 0253, 0276 | compiled; cases need a GPU |
| [14](#step-14--denoising-on-the-device) | Denoising on the device | `moya/libmoya/denoise`, `ports/` | 0274 | compiled; cases need a GPU |
| [15](#step-15--the-gpu-against-the-cpu) | The GPU against the CPU | `moya/tests` | 0194 | cases in place but OSL's; need a GPU |
| [16](#step-16--ci-compiles-the-back-end) | CI compiles the back end | `.github/workflows` | 0274 | done here; first run on a pull request |
| [17](#step-17--speed) | Speed | `moya/bench` | — | compiled; figures need a GPU |
| [18](#step-18--the-documents) | The documents | `docs` | — | done; the roadmap waits for a GPU |

## What blocks what

```
1 Toolchain, GPU ──> 2 ADR build ─────────────────────────> 7 Kernel for CUDA ──> 8 CUDA device
                     3 ADR share ──> 6 Shared layer ───────────────────────────────────┤
                     4 ADR scene ───────────────────────────────────> 9 OptiX <────────┤
                                                                      10 Textures <────┘
                     5 ADR pipeline ──> 11 Stages (after 9, 10) ──> 12 Records, sorting
                                                                          │
                                                                          └──> 13 Session, choosing
                                                                                     └──> 14 Denoising
(11 to 14) ──> 15 GPU against CPU ──> 17 Speed ──> 18 Documents
7 ──> 16 CI compiles
```

Step 1 comes first, because what compiles here and where a GPU runs bound every record. Steps 3
to 5 need only the survey and can run beside step 2. Step 6 changes the HIP back end alone and
can land before any CUDA code, with no picture changed. Step 7 needs the build record. Steps 8,
9 and 10 need the shared layer and the kernel's CUDA build, and their records. Step 11 needs a
device that traverses and reads textures, and step 12 completes the schedule it starts. Step 13
puts a session on the GPU, and step 14 builds on it. Step 15 checks everything before it against
the CPU, and step 16 can start once the kernel compiles for CUDA. Step 17 measures, and step 18
checks that the documents read as a whole. Each step updates its own section of the reference
documents as it lands.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Kernel code passes `kernel.ts`. Each step builds
  the objects of the files it changes in the `verify` tree, and the whole tree is analysed before
  the branch is pushed, as [Linting.md](../contributing/Linting.md#analysing-a-change) has it.
* **A build without CUDA is unchanged.** The CUDA back end is an option, off unless asked for.
  With it off, the tree configures, builds and tests as before, on Windows and on Linux.
* **The HIP back end is unchanged.** Every HIP suite case passes on the RX 6600 after each step,
  and the HIP device's pictures give the same bytes before and after step 6.
* **The suites.** The offline suite, moya's suite, the HIP suite and the editor's suite pass.
  Each step with code adds cases, and `failsfirst.ts` is run on the branch before it is pushed,
  to show that each new case fails without it.
* **No CPU picture changes.** Every committed reference render in `moya/tests/data/` gives the
  same bytes on the CPU after every step.
* **The CUDA suite runs on the GPU step 1 chooses.** A step whose cases need an NVIDIA GPU is not
  done until they pass there. Here they are compiled, and skipped with the reason.
* **One picture on every run of the GPU.** A render on the NVIDIA GPU run twice gives the same
  bytes in every channel, with and without a stop part way through a pass.
* **The GPU agrees with the CPU statistically.** Each reference render, rendered on the NVIDIA
  GPU, is within the tolerance `film/Compare.h` measures of the CPU's committed EXR. Each
  traversal case checked against `BruteForce` on the CPU is checked on the GPU. Custom primitives
  agree with the CPU's tests exactly, since both run moya's code without contraction. Triangles
  agree within the hardware's rounding.
* **A suite with no GPU says so.** A case that needs a CUDA device is skipped, with the reason in
  its log, when none is present. It never passes without running.

---

### Step 1 — The toolchain, and a GPU to run on

The facts the records rest on, measured and written into this step, and the owner's choice of
where an NVIDIA GPU runs moya.

* **CUDA compiles here.** Install the CUDA toolkit 13.5 without its driver. Compile a small
  kernel with nvcc and MSVC 14.52 as its host, under C++20 with `-fmad=false`, to a cubin, to PTX
  and to OptiX-IR, against OptiX 9.1's headers from `NVIDIA/optix-dev`. Try the same with Clang
  as the CUDA compiler, from LLVM and from ROCm 10.2's wheels, to PTX.
* **What a device compile of the kernel makes of it.** Compile `Kernel.cxx` for the device with
  nvcc, `-x cu --device-c -std=c++20 -fmad=false`, with glm and NanoVDB, and count what fails.
  Do the same with Clang's CUDA.
* **Which compiler a host target may be.** Build a library with MSVC that includes `cuda.h` and
  `optix.h` and links nothing of CUDA, under Ninja. Then try `enable_language(CUDA)` in the same
  tree.
* **A binary with OptiX starts here.** A host built by MSVC calls `cuInit` through a driver
  loaded by name and `optixInit()`, on this machine with no NVIDIA driver, and reports why it
  cannot open rather than failing.
* **Where an NVIDIA GPU runs moya.** The owner chooses among, at least:
  * a GitHub GPU runner, a Tesla T4 on Windows or Linux, billed by the minute and needing an
    organisation on GitHub Team or Enterprise Cloud
  * a cloud machine rented by the hour, of a chosen GPU
  * an NVIDIA card in this machine or another the owner holds

  The choice says which GPU architecture the suite runs on.
* **A kernel and an OptiX trace run there.** Load the PTX and OptiX-IR modules built here. Trace a
  triangle mesh and a list of boxes with an intersection program. Cut out one triangle with an
  any-hit program. Trace two levels of instances, an instance with SRT motion and a GAS with
  motion keys.

**Recorded** here, as findings the records of steps 2 to 5 cite. If nothing compiles the kernel
for CUDA here, this step says so and the plan stops for the owner, since every later step needs
it.

**Found, on 2026-12-03**, with Visual Studio 18, MSVC 14.52 (cl 19.52.37029) and CMake 4.3. The
test programs are not kept in the tree.

**The toolkit:**

* **It installs from NVIDIA's wheels with no admin rights and no driver.** `pip install --no-deps
  --target C:\code\3rd_party\cuda-13.5` of `nvidia-cuda-nvcc`, `-runtime`, `-crt`, `nvidia-nvvm`
  and `nvidia-cuda-nvrtc` at 13.5.37, `nvidia-cuda-cccl` at 13.3.5.0.6 and `nvidia-curand` at
  10.4.5.25 gives a toolkit under `nvidia\cu13`: `bin\nvcc.exe`, `include`, `lib\x64`, and
  `nvvm\libdevice`. nvcc reports 13.5, V13.5.37. Every wheel goes into one pip call: a second
  call with `--upgrade` into the same target replaces the shared `nvidia` directory and drops
  the first call's files.
* **OptiX's headers are a shallow clone** of `NVIDIA/optix-dev` at tag `v9.1.0`, in
  `C:\code\3rd_party\optix-9.1`. The clone holds `include` and NVIDIA's licence, and nothing to
  build.

**nvcc:**

* **nvcc compiles here with MSVC 14.52 as its host.** A plain kernel, under `-std=c++20
  -fmad=false`, compiles to a cubin for sm_75 and to PTX for compute_75. A set of OptiX programs,
  a ray generation program that calls `optixTrace`, an intersection, an any-hit, a closest-hit
  and a miss program, compiles to PTX and to OptiX-IR against OptiX 9.1's headers. Launch
  parameters declared `extern "C" __constant__` draw warning 20044, that the declaration is
  treated as a definition.
* **nvcc compiles the whole kernel for the device**, `Kernel.cxx` with `-x cu --device-c
  -std=c++20 -fmad=false -arch=sm_75 -D_HAS_STATIC_RTTI=0 -D_HAS_EXCEPTIONS=0 -Xcompiler "/EHs-c-
  /GR- /Zc:__cplusplus"` against glm and NanoVDB, once two flags are given:
  * **`/Zc:__cplusplus`.** Without it, `__cplusplus` is 199711L under an MSVC host, glm takes the
    compiler for C++11, and its vectors' constructors are not `constexpr`. The four `constexpr`
    vectors in `program/Noise.h` then fail. These are the only errors.
  * **`--expt-relaxed-constexpr`.** Without it, each call from kernel code to a `constexpr`
    function of the standard library, `std::min` and `std::numeric_limits<float>::infinity()`
    among them, is warning 20013. 88 such warnings come from moya's headers and glm's.
* **Inline `__device__` tables need relocatable device code.** `sample/Hash.h` and
  `sample/Sobol.h` declare `inline` tables with `MOYA_KERNEL_DATA`. A kernel that reads them
  compiles only with `-rdc=true`, since nvcc's whole-program mode requires such a variable to have
  internal linkage. With it, a kernel reaching them compiles to PTX, a cubin and OptiX-IR, and
  each table is one `.weak .global` in the module.
* **Under nvcc with MSVC's standard library, `std::isnan`, `std::isfinite` and `std::isinf` are
  host functions.** Kernel code calls them in nine places: `bsdf/scattering/Hair.h`,
  `film/Pixels.h`, `geometry/Offset.h`, `geometry/primitive/RayFrame.h`, `Shapes.h` and
  `Triangle.h`, `spectrum/RgbSigmoid.h` and `texture/Lookup.h` twice. `::isinf` and its kin are
  CUDA's device functions and compile correctly. `std::sqrt`, `std::fabs` and `std::fmax`
  resolve to device functions with no warning.
* **A host-only call from kernel code deletes the kernel without failing the compile.** nvcc
  reports warnings 20011 and 20014 and goes on. A kernel that reaches `std::isinf`, or a function
  not marked `MOYA_KERNEL`, compiles to an entry with an empty body: the PTX holds no store at
  all, not even the stores outside the call. `--diag-error 20011,20014` makes each such call an
  error, and the compile fails.
* **Three warnings remain after those flags.** Warning 161 marks 16 of NanoVDB's pragmas as
  unrecognized. Warning 20012 says the qualifiers on `SampledSpectrum`'s defaulted constructor are
  ignored. Warning 20091 marks 13 reads of a `MOYA_KERNEL_DATA` table from the host half of a
  function, in `program/Noise.h`, `sample/Sobol.h`, `sample/ZSobol.h`, `spectrum/Colorimetry.h`
  and `spectrum/Daylight.h`.

**Clang as the CUDA compiler:**

* **ROCm 10.2's clang has no NVPTX target.** Visual Studio's bundled Clang 22.1.3 has one. It
  warns that CUDA 13.5 is newer than 12.9, the last it supports in part, and needs cuRAND's
  headers, which its CUDA wrapper includes.
* **Clang compiles the whole kernel for the device.** `Kernel.cxx` with `-x cuda
  --cuda-device-only --cuda-gpu-arch=sm_75 -std=c++20 -O3 -ffp-contract=off -fno-exceptions
  -fno-rtti -Wall -Wextra` gives no error and no warning. Its `std::isinf` is a device function.
* **Clang cannot build a kernel that reaches moya's functions.** A kernel that calls
  `RgbSigmoid` and `offsetStart` fails on glm's asserts, since MSVC's `_wassert` is a host
  function, until `NDEBUG` is defined. Its PTX then calls `fmax(float, float)` as an external
  function it never defines, and ptxas stops: "Unresolved extern function '_ZL4fmaxff'". Clang
  makes no OptiX-IR.

**The host:**

* **MSVC builds a host that includes `cuda.h`, `optix.h`, `optix_stubs.h` and
  `optix_function_table_definition.h`** under Ninja at `/W4 /WX`, and links nothing of CUDA's or
  OptiX's.
* **That host starts here and says why it cannot open.** `LoadLibrary("nvcuda.dll")` fails with
  error 126, and `optixInit()` returns `OPTIX_ERROR_LIBRARY_NOT_FOUND` (7804).
* **CMake's CUDA language joins an MSVC tree.** With `CMAKE_CUDA_COMPILER` set to the wheels'
  nvcc, CMake 4.3 identifies "NVIDIA 13.5.37 with host compiler MSVC 19.52.37029.0", and a CUDA
  library with separable compilation builds beside a C++ target under Ninja. Unlike HIP's
  language, it does not need Clang as the C++ compiler.

**Where an NVIDIA GPU runs moya: not chosen yet.** On 2026-12-03 the owner chose to compile only
for now. Steps 2 to 7 and step 16 go ahead, since none of them renders. The last part of this
step, the trace cases run on a GPU, waits for the choice, and so does every step whose cases need
an NVIDIA GPU. This step stays open until then.

### Step 2 — The record: the build and the library

**The question.** How the CUDA back end is compiled, how the build finds the toolkit and OptiX's
headers, and how moya loads the result, so that a build and a machine without CUDA lose nothing.

**The options for the compiler:**

* **nvcc by a custom command**, as moya compiles HIP with ROCm's clang: OptiX's programs to
  OptiX-IR or PTX, and plain CUDA kernels to a cubin for each architecture in a CMake list.
  Cycles builds this way. MSVC builds every target of the tree.
* **Clang as the CUDA compiler**, to PTX alone. One compiler family would build both GPU back
  ends, and OptiX-IR, which NVIDIA recommends, would be given up.
* **CMake's CUDA language**, with nvcc and MSVC as its host.
* **NVRTC at run time**, from source shipped with moya.

**The record also settles:**

* Whether OptiX's programs are OptiX-IR or PTX, and whether the stages that do not trace are a
  cubin for each architecture or PTX the driver compiles. Either way the driver compiles OptiX's
  modules on the user's machine, which ADR-0265 ruled out for HIP. The record says whether OptiX's
  compile cache is used, and what a first render waits for.
* Which architectures a build compiles for by default: CUDA 13 starts at sm_75.
* Where OptiX's headers come from, given NVIDIA's licence and this repository's MIT licence. They
  may be committed in the tree, or fetched by an overlay port from `NVIDIA/optix-dev` at a pinned
  tag. They may be found at a path the user installs, as `PBRT_OPTIX_PATH` finds them for pbrt-v4.
* How CUDA is reached: the driver API loaded by name, as Cycles and OIDN do, or the runtime.
* Whether the CUDA device is a library loaded at run time, as the HIP device is, and the option
  that turns the back end on.
* Whether HIP RT on CUDA, through Orochi, is a rival to OptiX: it would give one traversal for
  both GPUs, and give up NVIDIA's RT cores and OptiX's driver updates. ADR-0191 named OptiX.

**Decided, on 2026-12-03**, as
[ADR-0274](../adr/offline/0274-offline-cuda-kernels-are-compiled-ahead-of-time-by-nvcc.md):

* **nvcc compiles the kernels ahead of time by a custom command**, with MSVC as its host, as
  ROCm's clang compiles HIP's. Cycles, pbrt-v4 and OptiX's samples build with nvcc. Clang cannot
  build moya's kernel, as step 1 found, and makes no OptiX-IR. CMake's CUDA language would make
  CUDA a language of the whole tree. NVRTC would ship a compiler, and find an unmarked function
  only on a user's machine.
* **OptiX's programs are OptiX-IR. Stages that do not trace are a cubin for each architecture**
  in a list whose default is sm_75, sm_86, sm_89 and sm_120, with PTX for compute_120, as Cycles
  does. The driver compiles OptiX's modules on the user's machine whatever the build does, and
  OptiX's disk cache, on by default, keeps the result, so only the first render waits. If step 5
  makes every stage an OptiX program, the cubins go.
* **OptiX's headers come from an overlay port** fetching `NVIDIA/optix-dev` at a pinned tag.
  NVIDIA's licence allows distribution "in binary format only" (§1.1(ii)) and forbids use that
  puts the headers under an open-source licence (§2.1(xii)), so they cannot be committed to this
  MIT tree. Blender's developers reached the same reading. Whoever distributes a built CUDA
  library must bind its recipients to terms consistent with NVIDIA's (§1.1(ii)(b)).
* **CUDA is reached through the driver API**, loaded by name, as Cycles, OIDN and Dr.Jit reach
  it. No CUDA runtime ships, and OptiX takes the driver's context.
* **The CUDA device is a library loaded at run time**, `moya_cuda`, behind `V3D_MOYA_CUDA`, off by
  default. The toolkit is found at `V3D_CUDA_PATH`, installed outside vcpkg. The library is the
  only binary that holds OptiX's code.
* **HIP RT on NVIDIA through Orochi is not a rival.** It traverses in software there, and leaves
  the RT cores unused.

### Step 3 — The record: what the GPU back ends share

**The question.** Which parts of the HIP back end become a GPU layer both back ends use, how a
back end supplies what differs, and which GPU opens when a render asks for one.

**The options:**

* **A GPU layer with a back end beneath it.** The schedule, the wave's arrays, the slots, the
  pool of pages and the loop of waves are one `device::gpu` code, and each back end gives a table
  of memory, copies, launches and its traversal's build. Kernel code includes a small header for
  each back end that names its atomics and its entry qualifiers, as Cycles' `kernel/device/`
  does.
* **The CUDA device derives from the HIP device**, or the reverse, as Cycles' OptiX device
  derives from its CUDA device. One back end's host classes then hold the other's.
* **Each back end keeps its own copy**, sharing kernel headers alone.

**The record also settles:**

* What `device::Kind` holds: one `Gpu` that opens the first back end found, in an order the
  build sets, or a kind for each back end, as Cycles' preferences name CUDA, OptiX and HIP.
* What `--device`, a scene's `device` option and the editor's render settings name.
* What `Denoising::Kind` gains for OIDN's CUDA device.
* How the `_counted` twin of each stage is kept for a second back end.

**Decided, on 2026-12-03**, as
[ADR-0275](../adr/offline/0275-offline-gpu-back-ends-share-one-layer.md) and
[ADR-0276](../adr/offline/0276-offline-a-scene-asks-for-a-gpu-the-machine-picks-which.md), two
records because they are two decisions:

* **One GPU layer, with each back end beneath it.** The schedule, the wave's arrays, the slots,
  the pool of pages and the loop of waves are named for a GPU. A back end gives a table of memory,
  copies, code, launches and its traversal's builds, and kernel code a small header for its
  atomics and entry qualifiers. Cycles derives its OptiX device from its CUDA device, but within
  one vendor's API. Deriving across vendors would put HIP's types in CUDA's classes, and copies
  would drift apart.
* **The entries come from one list of stages**, each with its `_counted` twin, that each back
  end instantiates over its own traversal.
* **`Denoising::Kind` gains `Cuda`.**
* **A scene, `--device` and the editor keep `cpu` and `gpu`.** The back end and GPU are chosen
  on the machine, by moya.exe's `--gpu` or the environment variable `MOYA_GPU`, as
  `cuda`, `hip` or either with `:index`. With no choice made, CUDA and then HIP are tried, and
  a chosen GPU that does not open renders on the CPU with the reason. Cycles, Arnold, RenderMan
  XPU and Karma XPU each keep the scene to CPU or GPU and choose the GPU on the machine.

### Step 4 — The record: the scene in OptiX

**The question.** How moya's prototypes, instances and motion become OptiX's acceleration
structures, and how its cut-outs run.

**The record settles:**

* Triangles as triangle build inputs. Points, quadrics and curves as lists of boxes tested by
  moya's own code, as ADR-0193 says, against OptiX's built-in curves and spheres. Cycles uses the
  built-in curves. They round differently from the CPU's own tests.
* Moving geometry: a GAS with motion keys, which OptiX has and HIP RT does not, against one box
  for each time segment, as ADR-0269 chose for HIP RT. A GAS with keys interpolates vertices
  linearly between evenly spaced keys, and moya's samples may be uneven.
* Moving instances as SRT motion transforms, which ADR-0270's decomposition already gives, with
  keys OptiX takes evenly spaced against HIP RT's uneven frames.
* Instances nested to `kInstanceDepth`, as instance acceleration structures within each other,
  with the pipeline's graph depth set from it.
* Cut-out surfaces as any-hit programs that run the material's opacity program, and whether
  opacity micromaps are used.
* A ray's kind as a visibility mask.
* What a change rebuilds, and what OptiX updates in place.
* How `Hit` is filled from OptiX's attributes and its instance IDs, so that a stage reads the
  same `Hit` from any traversal.

**Decided, on 2026-12-03**, as
[ADR-0277](../adr/offline/0277-offline-optix-takes-even-motion-keys-moya-computes.md) and
[ADR-0278](../adr/offline/0278-offline-optix-nests-instances-as-moyas-scene-does.md). OptiX's
guide, its headers at 9.1 and the sources of Cycles, pbrt-v4, Mitsuba 3 and NVIDIA's samples
were read for it. [Traversal.md](../offline/Traversal.md#optixs-traversal) states every rule:

* **Motion is keyed evenly from moya's own.** OptiX takes keys evenly spaced over one range and
  turns a rotation at an uneven speed. A deforming geometry has motion keys, so a deforming
  mesh is traversed in hardware and a custom primitive has a box at each key. A moving instance
  holds an SRT motion transform with keys from `transformAt()`, close enough that the rotation
  stays within hundredths of a degree of the CPU's. Uneven samples are keyed on a grid that
  holds them where one fits. Cycles keys evenly by construction and changed its CPU's rotation
  to OptiX's, and Mitsuba refuses uneven keys.
* **Instances stay nested**, as an instance acceleration structure for each group and depth, as
  on HIP RT. Cycles, Mitsuba and pbrt-v4 flatten to one level, which multiplies instances by
  each level's count. An instance's ID is its index in the scene.
* **Curves, points and quadrics stay moya's own tests**, as ADR-0193 holds, against OptiX's
  built-in curves and spheres, which Cycles and Mitsuba use.
* **Cut-outs run any-hit**, turned off by the instance flag for a solid chain and called once for
  each triangle crossed. No opacity micromaps: none of the renderers read uses them, and
  moya's opacity programs give no bounds over a region.
* **The editor's session builds for updating and refits a mesh whose points alone moved, and
  moya.exe builds for tracing and compacts**, as Cycles splits its viewport from its final
  render. These two are rules of the device, in the reference document, not records.

### Step 5 — The record: the stages in an OptiX pipeline

**The question.** How the stages that trace run under OptiX, where `optixTrace` may be called
only from its own programs, and how paths are sorted there.

**The options:**

* **Each stage that traces is a ray generation program**, launched by `optixLaunch` over the
  wave's list, as Cycles' OptiX device runs intersect and shadow. The stages that do not trace
  stay CUDA kernels.
* **Every stage is a ray generation program**, so the whole pass is OptiX launches.
* **One program runs the fused path**, as the CPU does, with `optixReorder` sorting paths by
  material in place of the queues.

**The record also settles:**

* Whether shading that traces, such as a subsurface walk, a light sample's shadow ray and a
  medium's tracking, stays in the stage that holds it, which then becomes a ray generation
  program.
* Whether `optixReorder` replaces or follows the buckets by material, given that it does
  nothing on Turing and Ampere.
* How a stage's parameters reach OptiX's launch parameters, and the stack each program needs.

**Decided, on 2026-12-03**, as
[ADR-0279](../adr/offline/0279-offline-every-gpu-stage-is-an-optix-program.md), which amends
ADR-0274. The sources of Cycles, pbrt-v4 and Dr.Jit, OptiX 9.1's guide and headers, and NVIDIA's
writing on shader execution reordering were read for it.
[Devices.md](../offline/Devices.md#the-cuda-back-end) states every rule:

* **Every entry is a ray generation program**, those that do not trace included, in one pipeline
  compiled to OptiX-IR. The cubins ADR-0274 named go. Cycles and pbrt-v4 make only their tracing
  stages programs, and Cycles makes every shading stage one under OSL. In moya, generate,
  intersect, shadow and both shading stages trace, so only leave the scene, the sort and
  accumulate would have stayed CUDA kernels. None of moya's kernel code uses shared memory,
  barriers or warp votes, which OptiX's programs may not.
* **Shading that traces stays in its stage**, so the trail's shadow rays and the camera's probe
  for media need nothing of their own.
* **Paths are sorted into buckets by material, and `optixReorder` is not used.** A queued stage
  stores its hit and ends, so no hit object is held where shading starts. Reordering does nothing
  on Turing and Ampere, and a fused path that reorders would split the schedule from HIP's. Cycles
  does not call it, and Dr.Jit reorders only in its fused mode.
* **A ray is traced by `optixTraverse`** and read from its hit object, with no closest-hit or miss
  program, as Cycles traces its shadow rays. The trace depth is one.
* **A launch's parameters are the entry's parameters' address and its `Region`**, as a HIP
  entry takes.

### Step 6 — The shared GPU layer

* **The GPU-general half of the HIP back end is the layer step 3 chooses.** The schedule, the
  wave's arrays, the slots, the pool of pages and the loop of waves are named for a GPU, not for
  HIP, and the HIP back end reaches them as a back end.
* **No HIP behaviour changes.** HIP RT's traversal, the HIP library's table and its loading keep
  their behaviour.

**Tests:** every HIP reference render on the RX 6600 gives the same bytes as before. The HIP
suite and moya's suite pass unchanged.

**Done, on 2026-12-03.** The layer is `device/gpu/`, as
[Devices.md](../offline/Devices.md#the-gpu-layer) says. `GpuDevice`, `GpuWork` and `GpuTextures`
hold the memory, launches, schedule and pool of pages. `gpu::Gpu` and `gpu::Module` are the table,
and `internal::GpuLibrary` loads any back end's library. The stages, the wave and the pages are
`device/gpu/stages/`, reached through `Vendor.h`, and `MOYA_GPU_STAGES` lists the stages each back
end makes entries of. `HipDevice` and `HipWork` derive from the layer and keep HIP RT's traversal,
the hit view, traced rays and how a stage is launched. `hip::Gpu` adds HIP RT's builds to the
table, whose version is now 3. The 39 scenes with a committed reference render each gave the same
bytes on the RX 6600 from a HIP build before the change and one after. The HIP suite ran its 65
cases on the GPU and passed, as did moya's suite. The change adds no cases, since it changes no
behaviour.

### Step 7 — The kernel compiles for CUDA

* **The kernel compiles for CUDA** with the compiler and flags step 2 chooses: C++20, no
  exceptions, no RTTI and no fused multiply and add. A function a kernel reaches that is not
  marked `MOYA_KERNEL` fails the compile, as it does for HIP.
* **The option and the toolkit's path** are as the record names them, and a build without them
  is unchanged.
* **The configure stops with the reason** when the toolkit or OptiX's headers are missing, or
  nvcc refuses the host's compiler.

**Tests:** a CUDA suite whose kernels compute values the CPU computes, as the HIP suite's
`ValuesKernel.cxx` does, compiled here and skipped with the reason.

**Done, on 2026-12-03.** `V3D_MOYA_CUDA` turns the back end on, and the toolkit is found at
`V3D_CUDA_PATH`, which is `CUDA_PATH` unless it is set. OptiX's headers come from
`ports/optix`, in the manifest's `cuda` feature. The configure compiles a probe with nvcc and
stops with nvcc's reason, which it gave here before MSVC was given `/GR-`.
`v3d_moya_cuda_programs` compiles a source to one module of OptiX-IR for `compute_75`.
[Devices.md](../offline/Devices.md#the-cuda-back-end) states the rules.

* **The whole kernel compiles for CUDA**, with every warning an error. The device's module,
  `moya_cuda.optixir`, holds the hit view, traced rays, resolve and every stage of the GPU
  layer's list, as ray generation programs that trace by brute force, since OptiX's traversal is
  step 9's. It compiles in about a minute, to 8.8 MB.
* **Four of the standard's functions are host functions under nvcc with MSVC's library**:
  `std::isnan`, `std::isinf` and `std::isfinite`, as step 1 found, and `std::copysign`. Every
  other function of `cmath` kernel code calls compiles for the device. `kernel/Float.h` gives
  the four on every device, `kernel.ts` reports the standard's anywhere else, and the 15 calls
  are moved to it.
* **A constant glm vector cannot be read by device code through a reference.** The four in
  `program/Noise.h` are functions that return them.
* **Of step 1's three remaining warnings**, 161 is switched off around NanoVDB's include,
  `SampledSpectrum`'s defaulted constructor no longer carries `MOYA_KERNEL`, and 20091 no
  longer appears in a compile to OptiX-IR.
* **A thread finds its place through `launched()`** in `Vendor.h`, OptiX's launch index on CUDA.
  A program reads its parameters and region from `moya_launch`, a `cuda::Launch` that holds the
  region's four parts, since CUDA allows a constant variable no constructor.
* **The values case's program compiles**, from
  `moya/tests/cuda/support/programs/ValuesKernel.cxx`, with the HIP suite's `Values.h` moved to
  `moya/tests/` for both. A function it reaches with `MOYA_KERNEL` taken off fails the build.
* **The suite itself and the values case move to step 8.** Launching a program needs the CUDA
  device, so a case written now could only skip.
* **The local build is `out/build/cuda`**, moya alone with the back end on, borrowing x64-Debug's
  install, with `ports/optix` installed into a root of its own.

### Step 8 — The CUDA device

* **The CUDA library is loaded at run time**, as the record says, and opens the first NVIDIA GPU
  its modules run on, or gives why it cannot.
* **Memory, copies and launches** through the back end's table step 3 defines, with a launch in
  blocks and a stop asked between them, as the HIP device runs.
* **`ready()` and `name()`** say whether the device runs and what it is.

**Tests:** the CUDA suite, which skips with the reason where no CUDA device opens, as the HIP
suite does. Launches over an image with and without a stop, copies, and a device that does not
open here with its reason, as the HIP suite's `DeviceTest.cxx` does. The values case, whose
program step 7 compiles.

**Compiled, on 2026-12-03; its cases wait for a GPU.** `gpu::CudaDevice` is the GPU layer's
device over the CUDA library, `moya_cuda`, as
[Devices.md](../offline/Devices.md#the-cuda-device) says. The library loads CUDA's driver by name,
and OptiX from the driver, and links neither.

* **Code is a module of OptiX-IR**, and each entry gets a pipeline of its own the first time it
  is launched. The pipeline holds the entry's ray generation program, a miss program and a hit
  group that run nothing, and a record of each. OptiX gives no list of a module's programs, so
  the pipelines cannot all be made when the module loads.
* **A launch is one OptiX launch for each block**, as a HIP launch is one kernel launch for each.
  Its region goes to the GPU's one launch variable, so launches take a lock.
* **The device traces by brute force alone.** `traversal()` and a pass of the integrator throw
  until step 9 builds OptiX's traversal.
* **`Denoising::Kind` gains `Cuda`**, as ADR-0275 says. The denoiser falls back to copies on the
  CPU where OIDN has no CUDA device, which is so until step 14.
* **The bodies of the HIP suite's device and values cases are shared**, in
  `moya/tests/support/gpu/GpuCases.h`, and each suite declares its own cases over them. The CUDA
  suite adds a launch of a missing program and the device's name. `Launches.h`, the programs the
  launch cases run, moved to `moya/tests/` beside `Values.h`.
* **Here, the suite builds and skips** with the driver's reason, and moya's suite holds a CUDA
  library that does not load to its reason. The HIP suite passes on the RX 6600 with the shared
  bodies. The CUDA suite's 14 cases have not run on an NVIDIA GPU, since step 1 has chosen none.
* **The verify tree builds no CUDA library**, since it has the back end off. clang-tidy was run
  by hand over the library and the CUDA suite from `out/build/cuda`, and is clean.

### Step 9 — Traversal through OptiX

* **The CUDA device builds OptiX's structures** of the prototypes, as step 4 chooses, keeping
  what an edit did not touch.
* **moya's own primitives** are intersection programs that call moya's code.
* **Motion, instances and cut-outs** as the record says.
* **`bruteForce()`** traces the triangles a `geometry::World` placed in the GPU's memory.

**Tests:** the traversal cases checked against `BruteForce` on the CPU, run through OptiX. Moving
geometry and instances hit where the CPU's do at several times.

**Compiled, on 2026-12-03; its cases wait for a GPU.** `CudaDevice::traversal()` builds OptiX's
structures, as [Traversal.md](../offline/Traversal.md#optixs-traversal) says, and the work runs the
hit view and traced rays through them.

* **The layout is computed on the host, in `gpu::CudaLayouts`**, with no CUDA type: the
  keys, the boxes, the SRT keys, the scenes for each depth, the placings, and what is kept or
  refit. The CUDA library's `cuda::Gpu::build()` turns it into OptiX's structures. The layout is
  therefore tested on the CPU, in moya's suite.
* **A traversal lists its filters**, `cuda::Traversal<F...>`, since OptiX's programs make no
  indirect calls, and a module's any-hit and intersection programs are defined once, by
  `MOYA_CUDA_TRACING`. The table's version is 2.
* **`CudaDevice::building()` chooses fast tracing or fast updating**, and is fast tracing until
  step 13 sets it from the session. Only fast updating refits a mesh.
* **`transformAt()` is `compose(keyAt())`**, so an SRT key is moya's own key at its time. The
  CPU's results are the same bytes.
* **The HIP suite's tracing cases are shared**, in `moya/tests/support/gpu/GpuTracing.h`, and both
  suites declare them over their own device, filter program and counts. The CUDA suite allows 80 of
  8000 rays of the moving case to disagree, since OptiX interpolates a rotation linearly between
  keys. It adds a case that refits a mesh while building for updates.
* **Here, the CUDA suite builds and skips** with the driver's reason, and the module of programs
  compiles with every warning an error. moya's suite runs the seven layout cases. The HIP suite
  passes on the RX 6600 with the shared bodies. The CUDA suite's tracing cases have not run on an
  NVIDIA GPU.
* **The verify tree builds the layout and its cases**, but no CUDA library. clang-tidy was run by
  hand over the library and the CUDA suite from `out/build/cuda`, and is clean.

### Step 10 — Textures on the device

* **The CUDA device reads textures through the shared pool of pages**, fed from the host's tile
  cache, and runs a sample again when a page is missing, as ADR-0268 says.

**Tests:** the HIP suite's texture cases, run on the CUDA device: lookups against
`kernel::texture::Resident`, a miss that runs a sample again, and a sample that reads more pages
than the pool holds.

**Compiled, on 2026-12-03; its cases wait for a GPU.** Step 6 left nothing of the pool to a back
end. `GpuTextures` reaches the GPU only through the table, whose `available()` the CUDA library
already gives. The pages are read by `stages::Textures`, which the device's module already
compiles. [Devices.md](../offline/Devices.md#the-cuda-device) says so.

* **The texture cases are shared**, in `moya/tests/support/gpu/GpuLookups.h`, and both suites
  declare them over their own device and lookup program. `Lookups.h`, the program's parameters,
  moved to `moya/tests/` beside `Values.h`. The CUDA suite's program is
  `cuda/support/programs/LookupsKernel.cxx`, and compiles to OptiX-IR with every warning an error.
* **A sample that reads more pages than the pool holds** is a pass's case, so it runs in step 11.
  The lookup cases hold a pool far smaller than its texture, and a run whose requests do not fit.
* **Here, the CUDA suite builds and skips** with the driver's reason. The HIP suite's two texture
  cases pass on the RX 6600 with the shared bodies. The CUDA suite's have not run on an NVIDIA
  GPU.
* **The verify tree builds neither suite.** clang-tidy was run over the shared cases and the CUDA
  suite's file by turning it on in `out/build/cuda`, and is clean.

### Step 11 — The stages in the pipeline

* **A pass runs the stages over waves of paths** on the CUDA device, through the shared
  schedule, each stage a program of OptiX's pipeline as step 5 chooses.
* **Each sample adds from its own slot in index order**, so the picture is the same on every run.
* **A counted pass** runs each stage's counted twin, and gives each stage's share of the time.

**Tests:** a pass gives the same bytes on two runs, and with a stop part way through. The path
tracer's reference renders are within the tolerance of the CPU's.

**Compiled, on 2026-12-03; its cases wait for a GPU.** Step 6 left the schedule, the slots and
the order of accumulation to the GPU layer, so `CudaWork` gives only the traversal and the launch
of a stage, as `HipWork` does. [Devices.md](../offline/Devices.md#the-cuda-device) says so.

* **The stages trace through OptiX's structures**, and a pass given the brute-force traversal
  throws `std::logic_error`, as on HIP. `cuda::DeviceTraversal` now lists the three filters the
  stages trace with: every hit, `opacity::Keeping` and `opacity::Passing`.
* **Each stage has a counted twin**, whose name ends in `_counted`, over `cuda::Counted`. It adds
  each ray to its count in an atomic add of its own, since OptiX's programs make no warp votes.
  The device's module grows from 8.8 MB to 13.4 MB.
* **The HIP suite's pass cases are shared**, in `moya/tests/support/gpu/GpuPaths.h`, and the CUDA
  suite declares them with the path scenes held to their committed renders. The sort case is among
  them, since the sort is the layer's and runs on the CUDA device already.
* **A stop part way through a pass is a session's case**, since a pass that stops is dropped
  and only a session resumes it. It moves to step 13 with the HIP suite's session cases.
* **The counted pass is checked by the bench's case** in step 17, as on HIP.
* **Here, the CUDA suite builds and skips** with the driver's reason, and the device's module
  compiles with every warning an error. The HIP suite's pass cases pass on the RX 6600 with the
  shared bodies. The CUDA suite's pass cases have not run on an NVIDIA GPU.

### Step 12 — Records, adaptive sampling and sorting

* **First hits, the denoiser's features, LPE events, coverage and deep samples** are recorded on
  the CUDA device as on the HIP device.
* **Adaptive sampling** skips pixels the host marked done.
* **Paths are sorted by material** into buckets, as on HIP.

**Tests:** the compositing reference renders are within the tolerance of the CPU's. A picture is
the same with and without the sort.

**Compiled, on 2026-12-04; its cases wait for a GPU.** Step 6 left the records, the list of pixels
still sampling and the sort to the GPU layer, and step 11 compiled every stage that records into
the device's module. The library needed no change.
[Devices.md](../offline/Devices.md#the-cuda-device) says so.

* **The record cases are shared**, in `moya/tests/support/gpu/GpuRecords.h`, and the CUDA suite
  declares them with the compositing scenes held to their committed renders. A record is the same on
  every run, a trail holds the CPU's events, and an adaptive render stops the same pixels on every
  run.
* **The sort case moved in step 11**, with the pass cases, since the sort runs in every pass.
* **Here, the CUDA suite builds and skips** with the driver's reason. The HIP suite's record cases
  pass on the RX 6600 with the shared bodies. The CUDA suite's have not run on an NVIDIA GPU.

### Step 13 — The session, and choosing the GPU

* **A render session runs on the CUDA device**, taking edits between passes.
* **moya.exe's `--gpu` and `MOYA_GPU` choose the GPU**, as ADR-0276 says, while RIB's options
  and the editor's render settings keep `cpu` and `gpu`. A GPU that does not open renders on the
  CPU, and the log and the editor's status say why.
* **A build with both back ends** copies both libraries beside each executable that renders.

**Tests:** the HIP suite's session and choosing cases, run on the CUDA device, and a choice that
names a GPU the build or the machine lacks.

**Compiled, on 2026-12-04; its CUDA cases wait for a GPU.** `device::Devices` chooses the GPU as
[Devices.md](../offline/Devices.md#choosing-a-device) says, and moya.exe, the editor and the
suites take the choice from it.

* **`device::Choosing` holds the choice**: the GPU named, and each back end's library.
  `Choosing::machine()` reads `MOYA_GPU`, and finds the library of each back end the build has
  beside the executable, which a compile definition on `Devices.cxx` names. moya.exe's `--gpu`
  replaces the name, and is refused when `gpuNamed()` does not read it. The editor's delegate
  takes a `Choosing` in place of a HIP library's path.
* **A back end opens the GPU of an index.** `gpu::Module::start` takes it, so both tables move up
  a version, CUDA's to 3 and HIP's to 4. OIDN's device takes the same index. HIP's runtime acts
  on a thread's own GPU, so the HIP library makes its GPU the calling thread's in each call.
* **`Device::building()` replaces `CudaDevice::building(cuda::Building)`**, since host code names
  no device. A session that takes edits asks for updating as it starts, and `render()`'s session
  for tracing. The CPU and the HIP device ignore it.
* **A build with both back ends copies both libraries** beside moya.exe, the editor and the
  editor's suite.
* **The choosing cases are shared**, in `moya/tests/support/gpu/GpuChoosing.h`, with a case of an
  index past the machine's GPUs, in the suite and through moya.exe. moya's suite checks the names
  `gpuNamed()` reads and the reasons a chosen GPU does not open, a back end the build lacks among
  them. The CUDA suite declares the session cases but the four that denoise, which move to step 14
  with OIDN's CUDA device.
* **Here, the CUDA suite builds and skips** with the driver's reason, and moya.exe in the CUDA
  tree renders on the CPU, saying why. The HIP suite's choosing and session cases pass on the
  RX 6600. The CUDA suite's have not run on an NVIDIA GPU.

### Step 14 — Denoising on the device

* **OIDN's CUDA device** is built as the record says, as OIDN's port builds its HIP device.
* **A render on the CUDA device denoises in the GPU's memory**, and gives the picture OIDN's CPU
  device gives within its tolerance.

**Tests:** the HIP suite's denoiser cases, and the four session cases that denoise, run on the CUDA
device.

**Compiled, on 2026-12-04; its cases wait for a GPU.** Step 8 gave `Denoising::Kind::Cuda` and
step 13 the GPU's index, so the denoiser already asked OIDN for its CUDA device. What was missing
was the device itself. [Devices.md](../offline/Devices.md#the-cuda-device) and
[Dependencies.md](../contributing/Dependencies.md#the-oidn-and-ispc-overlay-ports) say so.

* **The oidn port's `cuda` feature builds OIDN's CUDA device**, as its `hip` feature builds the
  HIP device under ADR-0273, and the manifest's `cuda` feature asks for it. nvcc from the
  toolkit at `V3D_CUDA_PATH` compiles it, passed to the port untracked. OIDN 2.5.1's device and
  its CUTLASS compile with CUDA 13.5 and MSVC 14.52 unpatched, in 5.8 minutes for both
  configurations.
* **The device reaches CUDA through the driver, which it loads by name.** The device links CUDA
  13's `cuda.lib`, a static library that loads `nvcuda.dll` when it starts. The module imports
  nothing of CUDA's, needs no check of the toolkit's version, and starts where there is no
  driver. It retains the driver's primary context, as the CUDA library does, so it reads the
  memory moya allocated.
* **The port installs `OpenImageDenoiseCuda.cmake`**, which names the module.
  `V3D_MOYA_CUDA` stops the configure when it is missing, and `v3d_moya_cuda_libraries` copies
  the module beside moya.exe, the editor and the suites.
* **The CUDA suite declares the denoiser cases** of `moya/tests/support/cases/Denoising.h` and the
  four session cases that denoise, as the HIP suite does.
* **Here, the CUDA suite builds and skips** with the driver's reason, and every other suite of
  `out/build/cuda`, whose OIDN is `oidn[cuda]` in a root of its own, passes. The CUDA suite's
  denoising cases have not run on an NVIDIA GPU.

### Step 15 — The GPU against the CPU

* **Every reference render** of the path tracer, compositing, volumes and the session is rendered
  on the NVIDIA GPU, and held to the CPU's committed EXR within the tolerance.
* **One picture on every run**, in every channel, with and without a stop.
* **The OSL reference renders**, `osl-patterns` and `osl-surfaces`, are rendered on the GPU in a
  build with OSL, and held to the CPU's committed EXR within the tolerance. MoyaOsl's step 21
  compiled their groups for OptiX and left these cases to this step. None is written yet.

**Tests:** the CUDA suite's reference cases pass on the GPU step 1 chose, and the OSL suite's
cases of the OSL reference renders on the GPU.

**No code is left, on 2026-12-04; the cases wait for a GPU.** Steps 11 to 13 put every case this
step names in the CUDA suite. `moya_cuda_paths_every_scene_renders_as_committed_test` holds
every path scene to its committed render, the volume scenes among them, and
`moya_cuda_records_every_compositing_scene_renders_as_committed_test` every compositing scene.
The session cases, shared with the HIP suite, end where a fresh render does, with and without a
stop. The paths and records cases give the same bytes on two runs, in every channel. None has
run on an NVIDIA GPU, since step 1 has chosen none.

**The OSL reference renders joined this step on 2026-12-13**, when MoyaOsl closed. Their cases
are code still to write, in the OSL suite, built with `V3D_MOYA_CUDA` on too.

**Guiding, manifold walks and dispersion joined this step on 2026-12-15**, when MoyaGuiding
closed. Their cases are written and compiled in the CUDA suite, and none has run. The caustic and
guided references are among the path scenes held to their committed renders.
`moya_cuda_paths_a_guided_render_agrees_with_the_cpus_test`,
`moya_cuda_paths_a_guided_render_trains_the_cpus_field_test` and
`moya_cuda_paths_a_walked_render_agrees_with_the_cpus_test` hold the GPU to the CPU.
`moya_cuda_session_a_guided_walked_and_dispersed_session_edited_ends_where_a_fresh_render_does_test`
holds a session's edits to a fresh render, and
`moya_cuda_bench_a_short_pass_times_guiding_and_walks_on_the_gpu_test` the bench's rows.

### Step 16 — CI compiles the back end

* **A Windows job and a Linux job build the CUDA back end** on runners with no GPU, with the
  toolkit installed as the record says.
* **No job runs the GPU cases** unless step 1 chose a GPU runner, in which case a job of its own
  runs the CUDA suite there.

**Tests:** the jobs build on a pull request. A kernel header that drops `MOYA_KERNEL` from a
function the device calls fails the job.

**Done here, on 2026-12-04; the jobs first run on a pull request.**
[CI.md](../contributing/CI.md) and [Dependencies.md](../contributing/Dependencies.md#the-cuda-toolkit)
say so.

* **[cuda.yml](../../.github/workflows/cuda.yml) has a Windows job and a Linux job**, as
  hip.yml does. The Windows job builds the `ci-cuda` preset, moya alone with `V3D_MOYA_CUDA` on.
  The Linux job runs build.sh's new `cuda` stage in the portable image, with Clang 20 as nvcc's
  host and under both sanitizers.
* **The toolkit comes from NVIDIA's redistributable archives on both systems**, not the wheels
  step 1 used. The Linux wheels hold no `lib/stubs/libcuda.so`, which OIDN's CUDA device links
  against through `CUDA::cuda_driver`, and no unversioned `libcudart.so`, so `oidn[cuda]` failed
  to configure on Linux. The archives hold the standard layout. The owner chose them on both
  systems, so that one method serves everywhere. Five components are needed: `cuda_nvcc`,
  `cuda_cudart`, `cuda_crt`, `libnvvm` and `cccl`. Nothing in the tree uses cuRAND or NVRTC, which
  step 1 installed only to try Clang.
* **The toolkit is not cached.** Each job downloads the archives of the release `CUDA_RELEASE`
  names on every run, and checks each against the sha256 the release's manifest gives. They
  download in seconds, so a cache entry would save no time and take room from the packages. ROCm
  is installed the same way.
* **Each job's packages are saved under `vcpkg-cuda-`**, and a first run restores the packages of
  the job beside it, as the hip jobs do. It then builds only OptiX's headers and OIDN's CUDA device.
* **No job runs the GPU cases**, since step 1 chose no GPU runner. Each checks that the CUDA suite
  exits 77 with its reason, and that moya asked for the GPU renders on the CPU.
* **The archives lack the `lib64` link NVIDIA's installer makes**, from which nvcc links on Linux,
  so the stage makes it. nvcc's path is now looked for again when `V3D_CUDA_PATH` changes, since a
  tree that moved from the wheels to the archives kept the old one.
* **Here, the `ci-cuda` preset configures and builds** from a directory of its own, with the
  archives' toolkit at `CUDA_PATH`, as the Windows job does. `oidn[cuda]` builds with it. The
  suite skips because `nvcuda.dll` does not load, and moya renders on the CPU. With `MOYA_KERNEL`
  taken from `geometry::offsetStart`, nvcc stops the build: "calling a `__host__` function … from
  a `__host__ __device__` function is not allowed". actionlint and zizmor pass the workflow.
* **On Linux, the `cuda` stage passes in the portable image.** The archives install, `oidn[cuda]`
  builds, and moya builds under both sanitizers with Clang 20 as nvcc's host. The suite skips
  because `libcuda.so.1` does not load, and moya renders on the CPU.

### Step 17 — Speed

* **`moya_bench` runs on the CUDA device**, for each scene it runs on the CPU and the HIP device,
  and `moya/bench/Baseline.md` records its figures beside theirs, naming the GPU.
* **The time from an edit to a picture** is measured on the CUDA device.

**Tests:** the CUDA suite runs the bench's short pass, as `hip/tools/BenchTest.cxx` does.

**Compiled, on 2026-12-04; its cases and figures wait for a GPU.**
[Traversal.md](../offline/Traversal.md#speed) and
[RunningAndTesting.md](../offline/RunningAndTesting.md) say so.

* **`moya_bench` times the first GPU of each back end the build has**, CUDA's and then HIP's, as
  `Devices` tries them. Its GPU tables take a `GpuDevice`, so one set of tables serves both, each
  row naming the device. A back end whose GPU does not open prints "No CUDA GPU is timed" or "No
  HIP GPU is timed" with the reason, and a build with neither says it has no GPU back end.
* **The time from an edit to a picture** is the GPU's interactive table, which the CUDA device
  now prints as the HIP device does. A session on it builds OptiX's structures for updating.
* **The bench cases are shared**, in `moya/tests/support/gpu/GpuBench.h`, and the CUDA suite
  declares them with `CUDA` as the HIP suite does with `HIP`. Each reads only its own back end's
  rows, and checks that its own back end's GPU was timed.
* **Here, the CUDA suite builds and skips** with the driver's reason, and `moya_bench --gpu` in
  the CUDA tree prints that no CUDA GPU is timed and why. The HIP suite's bench cases pass on the
  RX 6600 with the shared bodies. `Baseline.md` has no CUDA figures, since they need an NVIDIA
  GPU, and neither have the CUDA suite's bench cases run.

### Step 18 — The documents

* **Devices.md** describes the shared GPU layer and the CUDA device. **Kernel.md** gives the CUDA
  compile as what enforces the rules. **Traversal.md**, **Textures.md** and **Integrator.md**
  describe OptiX's traversal and the pipeline.
* **Dependencies.md** has a section on the CUDA toolkit and OptiX's headers. **Build.md** names
  the option. **RunningAndTesting.md** says how the CUDA cases run and skip.
* **The offline README** names the CUDA device in its glossary, pipeline and parts.
* **The moya manual** and **the editor's manual** say how to choose a GPU.
* **The roadmap** records section 11 as done.

**Done, on 2026-12-04, but for the roadmap's last word.** Steps 7 to 17 had each updated their own
section of the reference documents. Kernel.md, Traversal.md, Textures.md, Dependencies.md,
Build.md, RunningAndTesting.md and both manuals already named the CUDA back end where they name
HIP's. What still named HIP alone was corrected:

* **Devices.md's opening** names the NVIDIA GPU through CUDA and OptiX among the devices.
* **The offline README** names the CUDA device in its glossary and its parts, and OptiX beside
  HIP RT as a GPU's traversal. It says a GPU runs each stage as a launch of its own, and no
  longer lists an NVIDIA GPU as not built.
* **Integrator.md** says a stage is a kernel on HIP and a ray generation program on CUDA, and that
  a counted render on either runs each stage's counted twin.
* **Output.md** names OIDN's CUDA device for an NVIDIA GPU.
* **The editor's Rendering.md** says a build with either back end carries its library, and that
  the delegate takes `MOYA_GPU` through `device::Choosing`.
* **The roadmap's section 11** lists what the back end built, as section 10 does, but says it has
  not run on an NVIDIA GPU and that this plan holds it open until it has. It becomes "Done" when
  step 1 chooses a GPU and the CUDA suite passes there.
