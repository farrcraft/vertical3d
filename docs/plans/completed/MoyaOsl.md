# Moya OSL — Patterns and Closures Written in OSL

Drafted 2026-12-07 against `ab05918b`. This plan takes up section 13 of
[the moya rebuild roadmap](../../roadmap/MoyaRebuild.md). When it closes, a material's network may
hold nodes written in Open Shading Language beside its MaterialX nodes. An OSL node may feed a
MaterialX node's input, and a MaterialX node an OSL node's. A shader that returns closures may be
a material's surface, and its closures become moya's BSDF. OSL reads textures through moya's
cache, at the shading point's footprint, and reads primvars, matrices and the shading point as
moya holds them. RIB and USD name OSL shaders, and moya.exe, the Hydra delegate and the session
render them on the CPU. The CUDA device runs them through OptiX. A device that cannot run OSL
does what a record decides. A material written in OSL and the same material in MaterialX give
pictures that agree within a statistical tolerance.

The rebuild's decisions are ADR-0186 to ADR-0194, and the decisions of its plans are ADR-0195 to
ADR-0283, all accepted. This plan follows seven of them:

* [ADR-0190](../../adr/offline/0190-offline-materials-are-a-bsdf-library-and-materialx-graphs.md):
  materials are moya's BSDF library fed by MaterialX graphs, and OSL is a second way to write
  patterns, on the devices OSL supports. Its "Revisit when" is not met: OSL still has no back end
  for AMD GPUs.
* [ADR-0187](../../adr/offline/0187-offline-moya-owns-its-algorithms-libraries-own-formats.md):
  moya implements its own algorithms, and uses libraries for formats. OSL is a language moya
  reads, and its texture system is not moya's.
* [ADR-0202](../../adr/offline/0202-offline-a-material-is-a-network-of-shading-nodes.md): a material
  is a network of `shader` and `connection` nodes, each node of a language. `osl` is one of the
  scene's languages already.
* [ADR-0222](../../adr/offline/0222-offline-a-bsdf-is-a-list-of-weighted-closures.md): a BSDF is a
  list of weighted closures, so that any OSL closure tree renders as authored.
* [ADR-0194](../../adr/offline/0194-offline-stateless-samples-one-picture-per-device.md): each device
  gives one picture on every run. Code OSL compiles at run time is held to it too.
* [ADR-0265](../../adr/offline/0265-offline-hip-kernels-are-compiled-ahead-of-time.md): HIP's
  kernels are compiled ahead of time. Its "Revisit when" names shaders compiled for each scene,
  which this plan brings.
* [ADR-0279](../../adr/offline/0279-offline-every-gpu-stage-is-an-optix-program.md): every GPU stage
  is an OptiX program, so an OSL group can be a program of the same pipeline.

The plan keeps the roadmap's item, with five changes:

* **OSL brings LLVM and OpenImageIO, and vcpkg has no port of it.** OSL needs LLVM 14 to 23 with
  Clang's libraries, OpenImageIO 3.0 or newer, pugixml, and Flex and Bison. None is in the tree
  now. Its Windows CI builds but runs no test. What builds here, and what it costs, is measured
  first. [Step 1](#step-1--osl-built-and-run-here).
* **The roadmap says patterns, and closures too.** OSL patterns feed moya's own surfaces, as
  RenderMan's do. OSL closures make a surface, as Arnold's and Cycles' do. The roadmap names
  both: "Their closures map onto the BSDF library." How a closure tree becomes moya's closures,
  and what happens to `layer`, emission and volumes, is a record.
  [Step 5](#step-5--the-record-closures-become-moyas-bsdf).
* **A network mixes two languages.** MaterialX nodes compile into moya's node program, and OSL
  nodes compile into an OSL group that LLVM compiles. How the two meet in one material is a
  record. [Step 4](#step-4--the-record-an-osl-node-in-a-materials-network).
* **The HIP device cannot run OSL.** OSL's only GPU back end is CUDA through OptiX. Cycles falls
  back to its own node machine on every other GPU, and Redshift runs OSL on HIP by means it has not
  published. What an OSL material does on the HIP device is a record of its own.
  [Step 6](#step-6--the-record-a-device-without-osl).
* **The OptiX half is compiled, not run.** This machine has no NVIDIA GPU, and
  [MoyaOptix](../MoyaOptix.md) has not chosen one yet. Its steps here are done to the point the CUDA
  back end's are: compiled here and in CI, with cases that wait for the GPU MoyaOptix's step 1
  chooses. [Step 21](#step-21--osl-through-optix).

## What the survey found

The tree was read at `ab05918b`. The facts about OSL and other renderers were read from their own
sources on 2026-12-07.

**The tree:**

* **The scene names OSL already.** A `shader` node's `language` is `materialx`, `osl` or `ri`.
  `material::compile()` reads only `materialx` and `ri`, and gives any other node's material
  moya's fallback with a report.
* **A material's program is moya's own.** `material::compile()` reads a network into a MaterialX
  document, flattens it, and compiles every node into `kernel::program::Instruction`s over a
  store of `kRegisters` floats. The program gives OpenPBR's parameters, or a hair's.
  `material::fold()` runs the constant registers on the host.
* **The program runs inside `bsdf::atSurface()`**, in the shade stage, with the device's texture
  access as a template parameter. The same program gives a displacement, an opacity in the
  traversal's filter, and a medium's parameters.
* **The CPU's stages are compiled ahead of time for each instruction set**, in the libraries
  `moya_cpu_sse42`, `moya_cpu_avx2` and `moya_cpu_avx512`. A library links only kernel headers and
  glm, never libmoya. It reaches the host through functions it is given by address: a texture
  lookup calls `texture::Cache::fetch()` that way.
* **A GPU runs the stages as queued kernels**, compiled ahead of time. On the CUDA device every
  stage is a ray generation program of one OptiX pipeline. A texture lookup that misses a page of
  the pool marks its path, and the wave runs its sample again once the page is loaded.
* **moya's noises match MaterialX's OSL implementations** within 10⁻⁵, checked against values OSL
  gave at eight points. Many of the program's nodes compute what MaterialX's OSL implementations
  compute.
* **RIB's `Pattern` and `Bxdf` make MaterialX nodes**, of the definition their type names, with
  `reference` inputs that connect one node's output to another's input. `shaderSearchPath` finds a
  `.mtlx` document for an RI shader of that name.
* **The Hydra delegate reads the `mtlx` render context or the universal one.** It names no
  shading system for OSL, and OpenUSD's port is built without `PXR_ENABLE_OSL_SUPPORT`, so
  `sdrOsl` is not built.
* **vcpkg's baseline has `llvm` 23.1.5, with Clang a default feature, and `openimageio`
  3.2.1.2.** It has no `openshadinglanguage` port. The tree builds neither LLVM nor OpenImageIO
  now. MaterialX is 1.39 from vcpkg.
* **The CI cache is near its size.** [CiWorkflows](../CiWorkflows.md) is bringing it within its
  10 GB. LLVM is one of the largest ports vcpkg builds.

**OSL, as of 2026-12-07:**

* **The stable release is 1.15.9.0**, of 2026-12-04, and 1.16.1.0's first release candidate came
  the same day, with 1.16 due on 2026-12-10. The licence is BSD-3-Clause.
* **It needs C++17, LLVM 14 to 23 with Clang's libraries, OpenImageIO 3.0 to 3.2, Imath 3.1,
  pugixml 1.8, Flex and Bison.** Partio, Python and Qt are optional. OptiX 7 or newer and CUDA
  are optional, for the GPU. CUDA 13.2 or newer with an LLVM older than 22.1.2 does not build.
* **On Windows, OSL's CI builds with VS 2022 and VS 2026 and skips the tests.** Issue #2039
  reports that OptiX support does not build on Windows, and #1645 that batched execution leaves
  unresolved externals there.
* **`oslc` compiles `.osl` to `.oso`.** The shading system loads `.oso`, builds a group of shaders
  and their connections, optimises the group for its parameters, and compiles it through LLVM's
  JIT. The renderer reads a group's outputs by symbol.
* **The renderer subclasses `RendererServices`**: matrices, attributes and user data, textures,
  trace and messages. Since 1.14 the same services may be free functions, `rs_*`, that the
  renderer compiles to LLVM bitcode for OSL to inline, and compiles for CUDA for the GPU.
* **Batched execution shades 4, 8 or 16 points at once**, for SSE2, AVX, AVX2 and AVX-512, with
  `BatchedRendererServices`. It was broken under LLVM 21 and newer until 1.15.8.0.
* **On the GPU, OSL gives each optimised group as PTX** with an entry the renderer calls as an
  OptiX direct callable, and its own operations as a PTX library. The renderer supplies its
  services as a PTX module. Textures on the GPU go through the renderer's `rs_texture`.
* **OSL has no back end for AMD or Apple GPUs**, and none is on record as planned. A C++ back end,
  merged in 2026-07, writes an optimised group as C++ and may compile it to a library. Its authors
  call it a step towards other languages. It still needs LLVM.
* **OSL's standard closures follow MaterialX 1.38**: `oren_nayar_diffuse_bsdf`,
  `burley_diffuse_bsdf`, `dielectric_bsdf`, `conductor_bsdf`, `generalized_schlick_bsdf`,
  `translucent_bsdf`, `transparent_bsdf`, `subsurface_bssrdf`, `sheen_bsdf` and
  `chiang_hair_bsdf`, with `uniform_edf`, `anisotropic_vdf`, `medium_vdf`, `layer` and `holdout`.
  The older closures, `diffuse`, `microfacet` and their kin, remain. No closure is OpenPBR's own.
* **A renderer registers each closure** with an id and its parameters, and after a shader runs
  walks `Ci`, a tree of sums, products by a weight, and leaves of its own ids.
* **A renderer may read textures itself.** It overrides `get_texture_handle`, `texture`
  and their kin, and the build option `OSL_NO_DEFAULT_TEXTURESYSTEM` keeps OSL from making an
  OpenImageIO texture system. OpenImageIO stays a dependency, since the handle is its type.
  `texture()` is given the coordinates' derivatives in x and y.
* **Derivatives are carried as `Dual2`**, a value and its two partials, only where a shader needs
  them. The renderer gives the shading point's.

**MaterialX, as of 2026-12-07:**

* **1.39.6 is the release**, of 2026-12-02, with OpenPBR 1.1.2.
* **MaterialX writes OSL two ways.** `OslShaderGenerator` writes one shader for a material.
  `OslNetworkShaderGenerator`, since 1.39.5, writes a group of shaders over one `.oso` for each
  node definition, which `LibsToOso` compiles. Imageworks wrote it to mix MaterialX with its own
  OSL.

**USD and RIB:**

* **A UsdShade shader names an OSL file** by `info:implementationSource` of `sourceAsset` and
  `info:osl:sourceAsset`. OpenUSD's `sdrOsl` parses `.oso` files when OpenUSD is built with OSL. A
  delegate names the shading systems it reads through `HdRenderDelegate::GetShadingSystems()`.
  OpenUSD 26.05 renamed "source type" to "shading system".
* **RenderMan's RIB names an OSL pattern by its `.oso`'s name**, found on the shader search path,
  as `Pattern "marble" "m1" ...`, and connects it by `reference`, as `"reference color
  baseColor" ["m1:Cout"]`. Older RenderMan named it through `PxrOSL`. No RenderMan 27 page was
  found that states the current rule.

**How other renderers run OSL:**

* **Cycles** runs OSL on the CPU and through OptiX, since Blender 3.5. On CUDA without OptiX, HIP,
  Metal and oneAPI it renders its own node machine instead, without a message. It registers
  MaterialX's closures and its own, and flattens the tree into its BSDFs. Its texture services
  read its own image manager.
* **Arnold** takes OSL as patterns or as materials through closures, and has had MaterialX 1.38's
  closures since 7.3.5. Its GPU renderer, NVIDIA only, runs part of OSL.
* **RenderMan** takes OSL for patterns only, and its BSDFs are C++. XPU runs OSL patterns on
  NVIDIA GPUs, and RIS has a batched mode.
* **Redshift** runs OSL on HIP since 3.6, with a recent driver. How is not public.
* **Karma XPU's** documents name MaterialX and UsdPreviewSurface, and not OSL.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0284 | How OSL, LLVM and OpenImageIO are built and found, which OSL version, and whether `oslc` ships | [2](#step-2--the-record-the-build) |
| 0285 | How OSL runs on the CPU: one point or a batch, and how the CPU's libraries reach it | [3](#step-3--the-record-osl-on-the-cpu) |
| 0286 | How an OSL node joins a material's network beside MaterialX nodes | [4](#step-4--the-record-an-osl-node-in-a-materials-network) |
| 0287 | How OSL's closures become moya's BSDF, its light and its media | [5](#step-5--the-record-closures-become-moyas-bsdf) |
| 0288 | What a device that cannot run OSL does with a material that needs it | [6](#step-6--the-record-a-device-without-osl) |
| 0292 | That an emission or a medium that does not fold is shaded where a path meets it, and how its light is sampled | [14](#step-14--the-record-light-from-an-osl-group) |
| 0293 | That OSL is built with its operations as bitcode in every build, which OptiX needs | [21](#step-21--osl-through-optix) |

Each record step researches how production renderers make the choice, and the owner chooses
among the options before the record is drafted. A record that a later step shows is not needed is
listed as a number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--osl-built-and-run-here) | OSL built and run here | this plan | — | done |
| [2](#step-2--the-record-the-build) | The record: the build | `docs/adr` | **0284** | done |
| [3](#step-3--the-record-osl-on-the-cpu) | The record: OSL on the CPU | `docs/adr` | **0285** | done |
| [4](#step-4--the-record-an-osl-node-in-a-materials-network) | The record: an OSL node in a material's network | `docs/adr` | **0286** | done |
| [5](#step-5--the-record-closures-become-moyas-bsdf) | The record: closures become moya's BSDF | `docs/adr` | **0287** | done |
| [6](#step-6--the-record-a-device-without-osl) | The record: a device without OSL | `docs/adr` | **0288** | done |
| [7](#step-7--the-port-and-the-build) | The port and the build | `ports/`, `vcpkg.json`, `cmake/` | 0284 | done |
| [8](#step-8--a-shader-is-found-and-read) | A shader is found and read | `moya/libmoya/material` | 0202, 0284 | done |
| [9](#step-9--the-shading-point-and-the-services) | The shading point and the services | `moya/libmoya/osl` | 0285 | done |
| [10](#step-10--patterns-on-the-cpu) | Patterns on the CPU | `moya/libmoya/material`, `kernel` | 0285, 0286 | done |
| [11](#step-11--textures-through-moyas-cache) | Textures through moya's cache | `moya/libmoya/osl` | 0187, 0285, **0290**, **0291** | done |
| [12](#step-12--closures-on-the-cpu) | Closures on the CPU | `moya/libmoya/osl`, `kernel/bsdf` | 0222, 0287 | done |
| [13](#step-13--displacement-holdouts-and-the-surface-node) | Displacement, holdouts and the surface node | `moya/libmoya/material` | 0287 | done |
| [14](#step-14--the-record-light-from-an-osl-group) | The record: light from an OSL group | `docs/adr` | **0292** | done |
| [15](#step-15--light-and-media-from-osl-closures) | Light and media from OSL closures | `moya/libmoya/material`, `light` | 0287, 0292 | done |
| [16](#step-16--light-path-expressions-of-closure-labels) | Light path expressions of closure labels | `moya/libmoya/kernel`, `lpe` | 0287 | done |
| [17](#step-17--rib-names-osl-shaders) | RIB names OSL shaders | `api/rib`, `moya/libmoya/ri` | 0284 | done |
| [18](#step-18--usd-names-osl-shaders) | USD names OSL shaders | `moya/hydra`, `ports/usd` | 0284 | done |
| [19](#step-19--edits-while-rendering) | Edits while rendering | `moya/libmoya` | 0253 | done |
| [20](#step-20--the-hip-device) | The HIP device | `moya/libmoya/device` | 0288 | done |
| [21](#step-21--osl-through-optix) | OSL through OptiX | `moya/libmoya/device` | 0279, 0285, **0293** | done, compiled; its runs wait for an NVIDIA GPU |
| [22](#step-22--osl-against-materialx) | OSL against MaterialX | `moya/tests` | 0194 | done |
| [23](#step-23--ci-the-flatpak-and-the-install) | CI, the Flatpak and the install | `.github/workflows`, `flatpak/`, `cmake/` | 0284 | done |
| [24](#step-24--speed) | Speed | `moya/bench` | — | done |
| [25](#step-25--the-documents) | The documents | `docs` | — | done |

## What blocks what

```
1 OSL built here ──> 2 ADR build ──> 7 Port ──> 8 Shader read ──> 9 Shading point, services
                     3 ADR CPU ─────────────────────────────────────────┤
                     4 ADR network ──────────────────────> 10 Patterns <┘
                     5 ADR closures ────────────────────────────> 12 Closures (after 10)
                     6 ADR no OSL ──────────────────────────────> 20 HIP (after 10)
9 ──> 11 Textures
12 ──> 13 Displacement, holdouts, surface node
13 ──> 14 ADR light from a group ──> 15 Light and media from closures
12 ──> 16 Closure labels
10 ──> 17 RIB ──> 18 USD
(10 to 16) ──> 19 Edits ──> 22 OSL against MaterialX ──> 24 Speed ──> 25 Documents
(10 to 16) ──> 21 OptiX (compiled; run on MoyaOptix's GPU)
7 ──> 23 CI, Flatpak, install
```

Step 1 comes first, because what builds and runs here bounds every record. Steps 3 to 6 need
only the survey and step 1, and can run beside step 2. Step 7 needs the build record, and step 8
a shading system to read a shader with. Step 9 gives OSL the shading point, and step 10 runs a
pattern in a material once the CPU and network records are made. Step 11 can land once the
services exist. Step 12 needs patterns running and the closure record, and step 13 builds on it.
Step 14 settles how an OSL group's emission and media meet the record that never folds a group,
and step 15 lands them. Step 16 needs only the closures. Steps 17 and 18 let the clients name
what step 10 renders. Step 19 checks every kind of node against edits, and step 22 holds the
whole of OSL to MaterialX. Step 20 needs a material that needs OSL. Step 21 compiles what the CPU
runs for OptiX. Step 23 can start once the port builds, step 24 measures, and step 25 checks that
the documents read as a whole. Each step updates its own section of the reference documents as
it lands.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Kernel code passes `kernel.ts`. The verify preset
  builds on each step.
* **A build without OSL is unchanged.** OSL is an option of moya's build. With it off, the tree
  configures, builds and tests as before, on Windows and on Linux, and installs no LLVM.
* **No picture changes.** Every committed reference render in `moya/tests/data/` gives the same
  bytes after every step, on the CPU and on the HIP device, and the editor's render of a scene
  gives the bytes it gave.
* **The suites.** The offline suite, moya's suite, the HIP suite, the delegate's suite and the
  editor's suite pass. Each step with code adds cases, and `failsfirst.ts` is run on the change to
  show that each new case fails without it.
* **One picture on every run.** A render with an OSL material run twice gives the same bytes in
  every channel, with and without a stop part way through a pass, on every instruction set.
* **OSL is held to MaterialX.** Where an OSL shader computes what a MaterialX node computes, a case
  compares the two at the same points, and a render of each agrees within the tolerance
  `film/Compare.h` measures.
* **A suite without OSL says so.** A case that needs OSL is not built in a tree without it, and a
  case that needs an NVIDIA GPU is skipped with the reason when none is present. Neither passes
  without running.

---

### Step 1 — OSL built and run here

The facts the records rest on, measured and written into this step.

* **What builds.** Build OSL 1.15.9 and 1.16's release candidate with MSVC 14.52 under Ninja,
  against vcpkg's LLVM 23 with Clang's libraries, OpenImageIO 3.2, Imath and pugixml, by a probe
  overlay port. Say which features of LLVM and OpenImageIO OSL needs, and which can be off. Say
  where Flex and Bison come from on Windows. Build with `OSL_NO_DEFAULT_TEXTURESYSTEM` on.
* **What it costs.** The time of a cold install of LLVM, OpenImageIO and OSL, Debug and Release,
  and the size of the installed tree and of vcpkg's archives, beside today's.
* **Its tests.** Run OSL's own test suite here, since its CI does not run it on Windows, and list
  what fails.
* **A group runs from moya's side.** A small host at `/W4 /WX` loads one of MaterialX's node
  definitions compiled by `oslc`, builds a group, and runs it at a point. A function of one of
  the CPU's libraries, given the host's function by address, calls it, as a texture lookup calls
  the cache.
* **One answer on every run.** The same group, run twice and on many threads, gives the same
  bits. Say whether OSL's JIT contracts multiplies and adds into FMAs, which setting stops it, and
  whether its results then match moya's noises bit for bit.
* **Batched execution.** Build with batched execution on, and run the same group 8 and 16 at a
  time. Say whether issue #1645 still holds.
* **The free-function services.** Compile a service, such as a matrix lookup, to bitcode with the
  Clang LLVM gives, and have OSL inline it.
* **OptiX.** Build with OptiX on, against CUDA 13.5 and OptiX 9.1 from `C:\code\3rd_party`. Say
  whether issue #2039 still holds, and whether a group's PTX and OSL's own PTX library are made
  with no GPU. Nothing is run.
* **The C++ back end.** Write a group as C++ through `debug_output_cpp`, and say whether ROCm 10.2's
  clang compiles it for the RX 6600 against a small set of services.
* **Linux.** The same build under Clang 20 in the portable image, as the Linux jobs build.

**Recorded** here, as findings the records of steps 2 to 6 cite. If OSL does not build or run here,
this step says what it needs, and the plan stops for the owner.

**Found, on 2026-12-07**, with Visual Studio 18, MSVC 14.52 (cl 19.52.37029), vcpkg's CMake 4.4.4,
a Ryzen 7 5800X of 16 threads with AVX2 and no AVX-512, and the vcpkg baseline `b58529e3`. The
probe port, its manifest, the two small hosts and the builds are not kept in the tree. They were
built under `D:\osl-probe`, since the tree's disk had 30 GB free.

**What builds:**

* **OSL 1.15.9 builds as an overlay port** over vcpkg's `llvm[clang,tools,target-x86,target-nvptx]`
  with no default features, `openimageio` with none, `imath`, `pugixml`, `robin-map` and `zlib`.
  The manifest has to name `llvm` with `default-features: false` itself. The port's own
  dependency does not turn LLVM's default features off, and they add lld, libxml2, zstd and the
  bindings.
* **OSL needs Clang's libraries, not only LLVM's.** `oslc` preprocesses with Clang, so
  `oslcomp.dll` links `clangFrontend` and its kin. vcpkg's LLVM is static only, and OSL links it
  into its own DLLs: `oslexec.dll` is 44 MB and `oslcomp.dll` 27 MB in Release.
* **LLVM needs no RTTI.** vcpkg builds it without, and OSL compiles the one file that derives
  from LLVM's classes with `/GR-`.
* **Flex and Bison come from vcpkg.** `vcpkg_find_acquire_program(FLEX)` and `(BISON)` download
  winflexbison 2.5.24.
* **Building it needs four fixes.** Each configuration is given its own `llvm-config`, the Release
  one under `tools/llvm` and the Debug one under `debug/tools/llvm`, or the Debug build links
  Release LLVM and fails on `_ITERATOR_DEBUG_LEVEL`. `oslc` compiles OSL's standard shaders
  while building, and starts only with vcpkg's `bin` on the path, so the shaders are built in
  Release alone. `OSLConfig.cmake` computes its prefix by hand, three directories above
  `lib/cmake/OSL`, and is edited to two after vcpkg moves it to `share/OSL`. A build directory
  with LLVM's tools on the path has to name `cl` as its compiler, or CMake takes LLVM's
  `clang++`, which fails on OSL's `alignas`.
* **`OSL_NO_DEFAULT_TEXTURESYSTEM` builds, and needs a patch to run in Debug.** The renderer
  passes OSL an OpenImageIO `TextureSystem` all the same, since `ShadingSystem` and
  `RendererServices` take one. `RuntimeOptimizer` holds a `RendererServices` of its own made with
  none, so every group it optimises reports "RendererServices was not passed a working
  TextureSystem". A Release OSL prints the report and goes on. A Debug OSL aborts there. 1.16.1's
  release candidate holds the same member. A one-line patch gives the member the shading
  system's texture system.
* **OSL 1.16.1's release candidate builds the same way**, with tests and batched execution, in
  7.5 minutes.

**What it costs:**

* **A cold install takes 2 hours 10 minutes**, Debug and Release together: LLVM 2 hours,
  OpenImageIO 4.9 minutes, tiff 2.5 minutes and OSL 6.8 minutes. The rest are already in the
  tree.
* **LLVM's build tree is 141 GB**, and OSL's 5 GB. A build of the port needs that much free, or
  vcpkg's `--clean-after-build`.
* **vcpkg's archives are 3.93 GB for LLVM**, 673 MB for OSL and 48 MB for OpenImageIO. The whole
  binary cache is 9.2 GB today.
* **The installed root is 23 GB**: 12 GB of Debug libraries and 5.9 GB of Release ones, nearly all
  LLVM's and Clang's, and 1.6 GB of LLVM's tools. `x64-Debug`'s `vcpkg_installed` is 5.3 GB today.
  moya would ship OSL's DLLs alone, since LLVM is linked into them.

**Its tests:**

* **OSL's suite runs here.** It needs Python, which runs each case's `runtest.py`, and
  OpenImageIO's `oiiotool` and `idiff`. Of 1314 cases in 1.15.9, 1258 pass. Of 1330 in 1.16.1's
  release candidate, 1274 pass.
* **One failure is in an answer the shading system gives, and it is small.** Of the 56 failures
  in 1.15.9:
  * 31 are `rs_bitcode` cases, which need `USE_LLVM_BITCODE`, off by default on Windows.
  * 10 are the harness on Windows. cmd's `echo` keeps quotes and trailing spaces, and `oslc -M`
    writes a dependency's full path. `color-reg` and `transformc-reg` write `out_rgb_…` and
    `out_RGB_…`, which a case-insensitive file system holds as one file. The `example-*` cases
    do not find OSL's package.
  * 12 are OpenImageIO 3.2. Its message for a missing file differs from the reference in 8, and
    `texture-udim`'s 4 draw text, which needs OpenImageIO's `freetype` feature.
  * 2 are `osl-imageio`, which needs OSL's OpenImageIO plugin, not built here.
  * `render-displacement.opt` differs from its reference by at most 0.11 at one pixel. It passes
    in 1.16.1.
* **1.16.1 fails 32 `rs_bitcode` cases and the same others**, but for `param-hints-layers` and
  `render-displacement.opt`, which pass, and two failures of its own. `backend-cpp` compiles a
  group's C++ with `c++` and an unquoted path holding a space, which fails on Windows.
  `example-tinyrender.opt` fails as the other examples do.

**A group runs from moya's side:**

* **A host at `/W4 /WX` builds against OSL's and OpenImageIO's headers** with no warning.
* **MaterialX's OSL implementations run.** A shader that includes MaterialX 1.39's `mx_funcs.h`
  and its `mx_noise2d_float`, `mx_noise3d_vector3`, `mx_fractal3d_float`, `mx_cellnoise3d_float`
  and `mx_worleynoise3d_vector3` compiles with `oslc`. The host builds a group of it, and runs it
  at ProgramTest's eight points. Each point is shaded through a function of a static library
  compiled with `/arch:AVX2`, which is given the host's function by address, as a texture lookup
  reaches the cache.
* **The group is built, optimised and compiled in 16 to 21 ms**, and a point then takes 170 to
  190 ns on each of 16 threads.
* **It agrees with moya's noises, but not bit for bit.** Of 72 values, 54 have the same bits as
  `kernel/program/Noise.h` gives at the same point. The others differ by 1 or 2 units in the last
  place, at most 6 × 10⁻⁸. OSL's noises are not JIT code. They are compiled by MSVC into
  `oslexec.dll` and called from the group, so moya's and OSL's differ as two compilations of the
  same arithmetic do.

**One answer on every run:**

* **The same group gives the same bits** on 16 threads, 16000 points each, and in five runs of
  the host, which all give the same hash of the answers.
* **OSL's JIT does not fuse multiplies and adds by default.** `llvm_jit_fma` is 0 by default since
  1.15.2. Setting it to 1, and setting `llvm_jit_target` to `""`, `x64` or `AVX2`, gives the same
  bits for this group, since its arithmetic is in the noises MSVC compiled.

**Batched execution:**

* **It builds with MSVC**, as `lib_b8_AVX2_oslexec.dll`, `lib_b8_AVX2_noFMA_oslexec.dll` and
  `lib_b16_AVX512_oslexec.dll`, modules `oslexec` loads while running. Issue #1645's unresolved
  externals do not occur. OSL gives its vectorising flags, `-fopenmp` and `-march`, only to Clang
  and Intel's compilers, so under MSVC these modules are compiled without them.
* **Its cases pass at a width of 8.** Of the suite's 393 `.batched` cases, 384 pass, and the nine
  that fail are the harness failures above. A width of 16 needs AVX-512, which this machine does
  not have, so it was built and not run.

**The free-function services:**

* **They do not run on Windows.** With `USE_LLVM_BITCODE` on, Clang compiles OSL's own operations
  and `testshade`'s `rs_*` services to bitcode against MSVC's headers without an error. Every JIT
  then fails: LLVM reports "module flag identifiers must be unique: Debug Info Version" and
  "Broken module found". Every case of the suite fails that way, with or without `rs_bitcode`.
  That is why the option is off on Windows by default. The cause was not found.

**OptiX:**

* **OSL builds with OptiX on** against CUDA 13.5 and OptiX 9.1 from `C:\code\3rd_party`, with two
  changes to 1.15.9's build. Its CMake links `dl` and `rt` for CUDA on every platform, which fails
  `testshade` and `testrender` on Windows, so issue #2039 still holds. nvcc's front end rejects
  fmt's headers without `/utf-8`, given through `OSL_EXTRA_NVCC_ARGS` as `-DFMT_UNICODE=0`. 1.15's
  CMake declares that variable as `$OSL_EXTRA_NVCC_ARGS`, but a `-D` on the command line still
  reaches it.
* **A group's PTX is made with no GPU.** A host whose services say they support `OptiX` gets a
  group's PTX of 5.5 KB from `ptx_compiled_version`, for `sm_75`, with the entry
  `__direct_callable__osl_layer_group_probe_name_layer`. OSL's own PTX library,
  `shadeops_cuda_ptx`, is 4.1 MB. Nothing was run.

**Linux:**

* **The same port builds in the portable image under Clang 20**, with two changes. The image
  needs `flex` and `bison`, which `vcpkg_find_acquire_program` takes from the system on Linux.
  OSL turns `USE_LLVM_BITCODE` on there by default, and looks for `clang++`, `llvm-as`,
  `llvm-link`, `llc` and `opt` beside the Debug `llvm-config`, whose prefix holds no tools, so the
  port names vcpkg's own, of LLVM 23.
* **A cold install takes 1 hour 10 minutes**: LLVM 1 hour, OpenImageIO 3.5 minutes and OSL 4.3
  minutes. LLVM's build tree is 51 GB, the installed root 14 GB, and the binary cache of every
  package the probe built 3.4 GB.
* **OpenImageIO has to be in the program once.** The `x64-linux` triplet builds OpenImageIO
  static. A shared OSL then holds a copy of it, and the program another, each with its own table
  of `ustring`s, so `find_symbol` finds no output the program names and the host crashes. A
  static OSL works, linked as `OSL::oslexec` and `OSL::oslcomp`, since the static `oslexec`
  needs `oslcomp` and its target does not name it. The host is then 95 MB.
* **The host builds at `-Wall -Wextra -Werror`**, once a `memset` of `ShaderGlobals` is a value
  initialisation instead, which Clang 20 reports as `-Wnontrivial-memcall`.
* **It gives the same bits as on Windows.** The answers' hash is the one Windows gives, with and
  without `llvm_jit_fma`, and 16 threads agree with it, though OSL's noises are compiled by MSVC
  on Windows and by Clang on Linux. The group is built in 14 to 15 ms, and a point takes 130 to
  170 ns.

**The C++ back end:**

* **It is in 1.16 only**, behind the `debug_output_cpp` attribute or `OSL_DEBUG_OUTPUT_CPP`. The
  noise group is written as 185 lines of C++ that include `osl_cpp_runtime.h`, a header OSL keeps
  in its source and does not install.
* **ROCm 10.2's clang compiles it for the host, and not for the RX 6600.** For gfx1032 the
  group's code refers to OpenImageIO's `ustring` and its hash, which are host functions, and
  calls OSL's operations, such as `osl_snoise_vv` and `osl_cellnoise_vv`, which OSL builds for
  the host and for CUDA only. A HIP build would need strings as hashes, as OSL's OptiX path holds
  them, and OSL's operations compiled for HIP.

### Step 2 — The record: the build

**The question.** How OSL and what it needs reach the tree, and what a build and a machine
without OSL lose.

**The options for the port:**

* **An overlay port of OSL** over vcpkg's LLVM and OpenImageIO, as `ports/hiprt` and
  `ports/optix` are moya's.
* **OSL and LLVM built by moya's own CMake** through `FetchContent` or an external project.
* **A prebuilt OSL found at a path**, as the CUDA toolkit is found at `V3D_CUDA_PATH`.

**The record also settles:**

* Which OSL version: 1.15, or 1.16 once released.
* Which features of LLVM are built: Clang's libraries, and which targets. NVPTX is needed for
  OptiX.
* Whether batched execution and OptiX are built, as step 1 found them to build.
* The build option that turns OSL on, and whether it is on by default for moya.
* Whether moya ships `oslc` and the standard headers beside moya.exe, so a user compiles a
  `.osl`, and whether moya reads `.osl` files and compiles them itself.
* Whether MaterialX's OSL node definitions, compiled by `LibsToOso`, ship with moya.
* Whether OpenImageIO, once in the tree, replaces any reader moya has now. ADR-0187 leaves
  formats to libraries.

**Decided, on 2026-12-07**, in
[ADR-0284](../../adr/offline/0284-offline-osl-comes-from-an-overlay-port-off-by-default.md):

* **An overlay port, `ports/openshadinglanguage`**, over vcpkg's LLVM and OpenImageIO. Arnold
  and RenderMan ship OSL built into their own trees, and Cycles takes it from Blender's prebuilt
  libraries. A build by moya's CMake would build LLVM in each build directory, and a prebuilt OSL
  would bring a second OpenImageIO, which step 1 found breaks a program.
* **OSL 1.16**, due on 2026-12-10, before the port lands. The port carries step 1's patches:
  each configuration's `llvm-config`, the standard shaders built in Release, `OSLConfig.cmake`'s
  prefix, the Debug texture system, and OptiX's `dl` and `rt` on Windows.
* **LLVM's features are `clang`, `tools`, `target-x86` and `target-nvptx`**, with no default
  features, named by the manifest itself. NVPTX is in every build, so that a tree with CUDA does
  not build LLVM a second time.
* **The port's features build OptiX and batched execution.** The manifest's `cuda` feature asks
  for OptiX when OSL is on. Whether batched execution is asked for is
  [step 3's](#step-3--the-record-osl-on-the-cpu).
* **`V3D_MOYA_OSL`, off by default**, asks for the manifest feature `osl`, as `V3D_MOYA_HIP` asks
  for `hip`. This machine's `x64-Debug` tree and a CI job turn it on.
* **moya compiles `.osl` itself.** A `.osl` on the shader search path with no newer `.oso` beside
  it is compiled in memory through `oslcomp`, as Arnold and Cycles compile one. `oslc`, `oslinfo`
  and `stdosl.h` with its kin are installed beside moya.exe, as Arnold and RenderMan ship them.
* **MaterialX's `.oso` files** are compiled by `LibsToOso` in the tree for step 22's suite, and
  shipped only if [step 4](#step-4--the-record-an-osl-node-in-a-materials-network) runs MaterialX
  nodes through OSL.
* **OpenImageIO is OSL's dependency alone**, with no default features. moya's image readers
  stay, since which formats moya reads is a question of its own.

### Step 3 — The record: OSL on the CPU

**The question.** How the CPU's fused stages run an OSL group at a shading point.

**The options:**

* **One point at a time**, through `ShadingSystem::execute`, called from the shade stage by a
  host function given by address. Cycles and Arnold shade one point at a time.
* **A batch of points**, through `BatchedExecutor`, at the width of the library's instruction set,
  as RenderMan's batched mode does. The fused stage shades one path at a time, so the record says
  how points are gathered into a batch.
* **The C++ back end's code compiled ahead of time** into the CPU's libraries. A scene's shaders
  are not known when moya is built, so this is a compile on the user's machine.

**The record also settles:**

* Where the shading system and its groups live: in libmoya, or in a library of their own. In a
  library of its own, an app that links libmoya loads LLVM only when a scene asks for OSL.
* How the JIT's target follows the CPU device's instruction set, and how the record holds
  ADR-0194's one picture on every run.
* Whether the services are virtual, free functions inlined as bitcode, or both.
* How a group's state is held per thread.

**Decided, on 2026-12-07**, in
[ADR-0285](../../adr/offline/0285-offline-osl-shades-one-point-at-a-time-on-the-cpu.md):

* **One point at a time**, through `ShadingSystem::execute`, as Cycles shades. The shade stage
  calls a function its library is given by address, as a texture lookup reaches the cache.
  RenderMan's RIS shades batches by default, and says the gain is least where rays diverge.
  Batches would need a queue that gathers paths by material, against the CPU's one path per
  thread, and OSL has no batched library for SSE4.2. The port's batched feature is not asked for.
* **The JIT's target follows the device's instruction set**, with `llvm_jit_fma` 0, and a case
  holds every instruction set to the same bytes.
* **`moya_osl` is a library of its own**, which libmoya loads the first time a scene holds an OSL
  node, from the executable's directory, as it loads the CPU's libraries. It holds the shading
  system, the groups and moya's `RendererServices`, and gives libmoya a table of functions.
  libmoya never links OSL.
* **A host with its own OpenImageIO cannot load it.** Blender holds its own OSL, LLVM and
  OpenImageIO, so the delegate's Blender build renders an OSL material as moya does without OSL.
* **The services are virtual**, since step 1 found the free-function services break every JIT on
  Windows. The `rs_*` services for CUDA are [step 21's](#step-21--osl-through-optix).
* **Each TBB worker holds a `PerThreadInfo` and a `ShadingContext`** in an
  `enumerable_thread_specific`, made when the worker first shades OSL. A group is built once for
  each material and version and shared by every thread.
* **`trace()` traces** through the device's traversal, given to `moya_osl` by address, as Cycles
  serves it.

### Step 4 — The record: an OSL node in a material's network

**The question.** How one material's network of MaterialX and OSL nodes becomes what a device
runs.

**The options:**

* **The OSL nodes are one group, run as one instruction of the program.** The program runs its
  instructions in order. One instruction runs the group, with the registers of the MaterialX
  outputs it reads as its inputs, and writes the registers the group's outputs feed. A network
  whose OSL nodes read MaterialX nodes that read OSL nodes needs more than one group.
* **The whole material becomes OSL when one node is.** Each MaterialX node becomes the `.oso` of
  its definition, as `OslNetworkShaderGenerator` connects them, and the program is not used. A
  material then renders through one of two paths, chosen by whether it holds an OSL node.
* **An OSL node gives its value only through a pattern input.** OSL is a node the program calls,
  and an OSL surface is a separate kind of material.

**The record also settles:**

* How an OSL output's type meets a MaterialX input's: OSL's `color`, `point`, `vector`, `normal`,
  `float`, `int`, `string`, `matrix` and arrays.
* How a node's parameters and its connections are named in the scene, and how a parameter that
  names no input of the shader is reported, as a MaterialX node's is.
* What `material::fold()` does with an OSL node: OSL's own optimiser holds a constant parameter
  constant.

**Decided, on 2026-12-07**, in
[ADR-0286](../../adr/offline/0286-offline-osl-nodes-run-as-groups-inside-the-node-program.md), which
amends ADR-0223:

* **Each set of OSL nodes joined without a MaterialX node between them is one group**, and the
  group is one instruction of the program. Arnold and RenderMan link OSL nodes to their own in
  the same way. Cycles compiles every node of a material to OSL once OSL is on, which would give
  a MaterialX node two implementations, whose answers step 1 found differ in the last bits.
* **A MaterialX output that feeds an OSL input** reaches the group as per-point user data, read
  from its registers. The group's outputs are written to registers. A network of OSL, then
  MaterialX, then OSL makes two groups, in the program's order.
* **The types:** `float` and `int` take one register, `color`, `point`, `vector` and `normal`
  three, and `matrix` sixteen. A `color` meets only a `color3`, and the three geometric types
  only a `vector3`, by MaterialX's rule. `string` and arrays are constant parameters, and a
  connection that carries one is refused with a report.
* **Parameters and connections are named as a MaterialX node's**, by the shader's parameter
  names and `node:output` references. A parameter the shader does not have is reported.
* **`fold()` runs a group on the host** when its inputs are all constant and OSL reports that it
  reads no globals and no user data. Otherwise the instruction stays, and OSL's optimiser holds
  its constant parameters constant. [ADR-0289](../../adr/offline/0289-offline-an-osl-group-is-never-folded.md)
  amends this: no group is folded, as step 10 found.
* **The MaterialX part of a material runs on every device.** Only the group's instruction needs
  OSL, which [step 6](#step-6--the-record-a-device-without-osl) takes up.

### Step 5 — The record: closures become moya's BSDF

**The question.** What an OSL surface's closure tree becomes in moya, and which closures moya
takes.

**The options:**

* **Each leaf becomes a closure of moya's list**, its weight the product of the weights above it,
  as Cycles and testrender flatten the tree. `layer` scales the base by the top's albedo, as
  testrender does.
* **A tree is matched onto OpenPBR's parameters** where it has OpenPBR's shape, and flattened
  where it does not, so a MaterialX surface written in OSL renders as moya's OpenPBR does.
* **OSL gives patterns alone**, as RenderMan takes it. An OSL surface is reported, and the
  material takes moya's fallback.

**The record also settles:**

* Which of OSL's closures moya registers: MaterialX 1.38's, `chiang_hair_bsdf`, the older ones,
  and Cycles' own.
* What a closure with no model of moya's becomes, such as `burley_diffuse_bsdf` or
  `translucent_bsdf`.
* What `uniform_edf` makes, since a material's light is made on the host before rendering.
* What `anisotropic_vdf`, `medium_vdf` and `subsurface_bssrdf` make, given moya's media.
* What `holdout` and `transparent_bsdf` make, given moya's alpha and cut-outs.
* What a closure's `label` adds to a light path expression.
* Whether RI's built-in surfaces become OSL shaders, as ADR-0236's "Revisit when" asks.

**Decided, on 2026-12-07**, in
[ADR-0287](../../adr/offline/0287-offline-osl-closures-flatten-into-moyas-closure-list.md):

* **Each leaf becomes a closure of moya's list**, weighted by the products above it, as Cycles and
  OSL's `testrender` flatten a tree. A `layer` scales its base by one less its top's albedo, the
  rule moya's layering already holds. A MaterialX OpenPBR written in OSL renders close to moya's
  own, since MaterialX's graph computes the coat's darkening and roughening as patterns.
* **The closures registered** are MaterialX's, `chiang_hair_bsdf` among them, and OSL's older
  standard ones from `stdosl.h`: `diffuse`, `oren_nayar`, `microfacet`, `reflection`,
  `refraction`, `translucent`, `transparent`, `emission` and `background`, onto the same models.
  Cycles' own closures are not registered, and a shader that uses one is reported.
* **The library gains a model for each closure it has none for**: Burley's diffuse, Lambert's
  translucency and Schlick's Fresnel for `generalized_schlick_bsdf`. MaterialX's nodes of the
  same names take them too.
* **`transparent_bsdf` is a dielectric of index one**, which passes light straight through.
* **`uniform_edf` follows the rule for emission**: a constant emission makes the material's
  light, and one that varies gives its default and is reported, as MaterialX's does.
* **`anisotropic_vdf`, `medium_vdf` and `subsurface_bssrdf` make moya's media**, as a MaterialX
  volume and OpenPBR's subsurface make them.
* **`holdout` is a matte**, new to moya: its weight's share is cut from the pixel's colour and
  its alpha, as Cycles, Arnold and RenderMan cut it.
* **A closure's `label` is its event's label** in a light path expression, so `<RG'coat'>`
  picks it out, as OSL's expressions define.
* **RI's built-in surfaces stay MaterialX definitions.** OSL is off by default, so RI has to
  render without it, and ADR-0236's "Revisit when" is not met.

### Step 6 — The record: a device without OSL

**The question.** What a render on the HIP device, and on any later GPU OSL does not run on, does
with a material that needs OSL.

**The options:**

* **The render runs on the CPU**, and says why, as a GPU that does not open renders there.
* **The material takes its fallback on that device**, and the render says so, as Cycles takes its
  own node machine without a message.
* **The nodes run through OSL's C++ back end**, compiled for the GPU on the user's machine. That
  reverses ADR-0265 for a scene's shaders, as its "Revisit when" foresees.
* **The render is refused.**

**The record also settles:**

* Whether the choice is the same in moya.exe, the editor's render and a Hydra host.
* Whether a scene can name one of the options.
* How a picture of an OSL material on that device is checked, given ADR-0194.

**Decided, on 2026-12-07**, in
[ADR-0288](../../adr/offline/0288-offline-a-device-without-osl-gives-its-outputs-defaults.md):

* **Each group's instruction writes its outputs' defaults** on a device that cannot run OSL, and
  the rest of the program runs, as Cycles renders its own nodes on such a device. An OSL surface
  takes moya's fallback there. The render stays on the device.
* **The render reports each material whose OSL it left out**, once, with the gather's other
  reports. moya.exe, the editor's render and the Hydra delegate do the same.
* **A scene cannot ask for another choice.** A user who needs the OSL part asks for the CPU device.
* **The HIP device's picture of an OSL material is its own**, as ADR-0194 allows, and a reference
  render of it holds the defaults, beside the CPU's of the same scene.
* **Running groups on the host for the GPU's paths was weighed and left out**: each wave would
  wait for the host, and a group that traces would need the scene on the CPU too. OSL's C++ back
  end is the record's "Revisit when", once it compiles for an AMD GPU.

### Step 7 — The port and the build

* **The port `ports/openshadinglanguage`** of OSL 1.16, with step 1's patches, and features for
  OptiX and batched execution. The manifest's feature `osl` asks for it, with LLVM's and
  OpenImageIO's features named, and `V3D_MOYA_OSL`, off by default, asks for the feature.
* **`moya_osl`**, a shared library that links OSL, installed beside the CPU's libraries. libmoya
  loads it at run time and never links it.
* **`oslc`, `oslinfo` and the standard headers** are installed beside moya.exe.
* **A build without OSL** neither builds nor links any of it.
* **Dependencies.md** gains the port's section: what it patches, and what an update of OSL
  checks again.

**Tests:** a case that makes a shading system and loads one `.oso`; the build without OSL
configured and built.

**Landed, on 2026-12-08:**

* **The port builds OSL 1.16.1's release candidate**, `v1.16.1.0-RC1`, since 1.16.1 is not yet
  released. Moving to the release is a change of the port's `version-string` and hash.
* **Of step 1's patches, three are the portfile's and one is a patch.** Each configuration's
  `llvm-config` is a cache value. `OSLConfig.cmake`'s prefix is replaced after the config is
  moved. The shaders are built in Release, with vcpkg's Release `bin` put on the path by the
  portfile. The texture system is a one-line patch. OptiX's `dl` and `rt` need no
  change: 1.16 links CUDA's imported targets. The portfile also strips the package's own path from
  `oslversion.h`.
* **The port's `optix` and `batched` features are written and not built.** `optix` turns on
  `USE_LLVM_BITCODE`, which OSL needs for OptiX. Step 1 found that option breaks the CPU's JIT on
  Windows, and no manifest feature asks for `optix`. Step 21 settles that.
* **`moya_osl`** is built from `moya/libmoya/osl/library`, beside `v3dlib_moya_osl`, a target of
  the table it exports alone. It makes a shading system with an OpenImageIO texture system and
  OSL's own services, sets `llvm_jit_fma` to 0, and loads an `.oso`. libmoya's `osl::Library`
  loads it from the run-time directory, with its imports found beside it, and
  `osl::ShadingSystem` holds a shading system it made. Nothing in libmoya calls them yet.
* **`v3d_moya_osl_library`** copies `moya_osl` beside an executable with every DLL vcpkg copied
  beside it, and moya.exe has it. **`v3d_install_moya_osl`** installs `moya_osl` beside the apps,
  OSL's headers in `osl/`, and `oslc` and `oslinfo` in a Release install. The install's search
  for DLLs now reads `moya_*.dll` beside the apps too. The installed tree was not built here.
* **A build without OSL is unchanged.** Reconfiguring `x64-Debug` with the manifest's new
  feature installed and rebuilt no package. Its libmoya compiles the loader, which holds no OSL.
* **What it costs**, measured on E:, since C: had 33 GB free: LLVM's cold build took 1.4 hours,
  Debug and Release, OpenImageIO 3.1 minutes, tiff 1.3 and OSL 4.7 to 5 minutes. LLVM's archive is
  3.93 GB and OSL's 113 MB. The `moya` and `osl` features install 25 GB: 12 GB of Debug
  libraries, 6.1 GB of Release ones and 1.6 GB of LLVM's tools. `oslexec.dll` is 42 MB and
  `oslcomp.dll` 26 MB in Release.
* **The tests:** `moya_osl` is a suite of four cases, built only with OSL on. It opens
  `moya_osl` and loads an `.oso` that `oslc` compiles while the suite builds. It checks that a
  source file and a missing file are refused with their reasons. It passes. The cases compile
  clean under clang-tidy and `/analyze` in an analysis tree with OSL on.

### Step 8 — A shader is found and read

* **A node of language `osl` names its shader** by name. The shader is the `.oso` of that name in
  the first directory of the options' `shaderSearchPath` that holds one, as an RI shader's
  document is found, or a path.
* **Its parameters are read through OSL's query**, so a node's inputs are checked against the
  shader's parameters, types and defaults, as a MaterialX node's are.
* **A shader that is not found, does not load or has no such parameter is reported** once, with
  the gather's other reports, and the material takes its fallback.
* **A `.osl` file is compiled** in memory when no newer `.oso` of its name is beside it.

**Tests:** shaders found on the search path and by path; each refusal reported with its reason.

**Landed, on 2026-12-08:**

* **`moya_osl`'s table is of version 2**, with `compile` and `query`. Neither needs a shading
  system: `compile` runs OSL's compiler on a source in memory, and `query` runs OSL's query on
  an `.oso`'s bytes. Each gives its result through functions libmoya passes it, so nothing the
  library allocates crosses to libmoya. The types they pass are in `library/Parameter.h` and
  `library/Shader.h`. `moya_osl` links `OSL::oslcomp` and `OSL::oslquery` too.
* **`osl::read()` reads a shader from a file**, and `osl::Library::installed()` loads `moya_osl`
  once for every material. A name is `<name>.osl` or `<name>.oso` in the first directory of the
  search path that holds either, the source when it holds both. A source is compiled unless the
  `.oso` beside it is newer, by the seconds the file system gives. A name ending in `.oso` or
  `.osl` is a path, found as `scene::found()` finds a texture.
* **`stdosl.h` is read from `osl/` beside the executable.** An install already put OSL's standard
  headers there. `v3d_moya_osl_library` now copies them beside moya and the OSL suite too.
* **An OSL node is checked and left out.** Each input is checked against the parameter of its
  name: one the shader lacks, an output, and a value not of its type or length are reported. A
  colour, a point, a vector and a normal each take one another's values, as OSL's
  `TypeDesc::equivalent` allows. The node is then reported as read and not run, since step 10
  runs it. The defaults are read and kept on `osl::Parameter`, and nothing checks against them
  yet.
* **The surface's fallback is the diffuse one of a surface that is not compiled**, with the `Cs`
  colour as before, and `geometry::internal::Programs` keeps the reports of reading its network
  for the gather. An OSL displacement is compiled as a displacement that does not displace, so
  its reports reach the gather through the path a failed displacement already takes.
* **A connection to or from an OSL node is not checked yet**, since the network record's join is
  step 10's. A connection naming a parameter the shader lacks is left out without a report.
* **OSL's reader writes why it cannot parse an `.oso` to its default error handler**, the
  console, and keeps no reason for the query. The report then says OSL cannot parse it.
* **The tests:** the OSL suite gains seven cases in `osl/ShaderReadTest.cxx`. They cover the
  query's parameters, compiling unless a newer `.oso` is beside the source, and includes from the
  source's directory. They cover the refusals, the search path, the inputs' checks and a shader
  not read. A shader of every type, `osl/kinds.osl`, is compiled while the suite builds. moya's
  suite gains two cases in `OslNodeTest.cxx`, built with OSL off as well as on. One reports a
  shader not found by name or by path. The other has the gather report an OSL surface and
  displacement, with the surface's colour kept.

### Step 9 — The shading point and the services

* **OSL's shader globals come from moya's shading point**: `P`, `N`, `Ng`, `I`, `u`, `v`,
  `dPdu`, `dPdv`, `time` and the ray's type, with derivatives from the point's footprint.
* **The services give matrices** between the world, the object, the camera, NDC, raster and
  screen spaces, and named coordinate systems from the scene, at the point's time.
* **`getattribute` reads primvars**, as `geompropvalue` reads them, and the attributes RenderMan
  and Cycles name, such as the object's name and the camera's resolution.
* **`trace` traces** through the device's traversal, and gives the hit's distance and its
  values through `getmessage("trace", ...)`.

**Tests:** a shader that writes each global and each matrix to its outputs, checked against the
shading point's values at known points. A shader that traces towards a known surface, and one
that misses.

**Landed, on 2026-12-08:**

* **`moya_osl`'s table is of version 3**, with `group`, `endGroup` and `execute`. A group is of
  one loaded shader with its parameters' defaults, the outputs libmoya names kept as OSL's
  renderer outputs, and is optimised and compiled when it is made. `execute` runs it at a
  `library::Point` and writes the outputs' floats, integers as floats. Step 10 makes groups of a
  material's nodes and their connections. libmoya holds a group as `osl::Group`, made by
  `osl::ShadingSystem::group()`.
* **Each TBB thread that runs a group holds a `PerThreadInfo` and a `ShadingContext`**, in an
  `enumerable_thread_specific` of the shading system's, ended with it. `moya_osl` links TBB.
* **`osl::globalsOf()` makes the globals** from a hit, its ray and its shading point, in libmoya,
  as host code. A triangle's `dPdu` and `dPdv` are its edges, and `u`'s and `v`'s derivatives
  the footprint's axes along them. Another primitive's `dPdu` and `dPdv` are its frame's tangent
  and bitangent, with no derivatives of `u` and `v`, since the surfaces hold no parametric
  derivatives of a quadric or a curve. `I` has no derivatives. The ray types are Cycles' names.
* **The services are `osl::Services` in libmoya**, reached through the plain table
  `library::Services`, and `library::internal::Renderer` in `moya_osl` calls it. The camera's
  spaces follow RI's screen, NDC and raster, held to the kernel camera's `raster()`.
* **The scene had no named coordinate systems, so it gains the kind `coordinateSystem`**: a name
  and a `transform` over the shutter. RI's `CoordinateSystem` inside the world makes one, and a
  name given again in the world moves it. UsdShade's coordinate system bindings are not read.
* **`getattribute` gives the camera's attributes by OSL's names**, the innermost instance's name
  as `geom:name` and `identifier:name`, `object:location`, and any primvar the surfaces hold by
  name. The surfaces hold only the primvars a material's program reads, so step 10 adds the
  names OSL reports a group needs. An attribute of a named object, and `get_array_attribute`, are
  not served.
* **`trace` traces through a function libmoya's services are given**, which the cases give the
  CPU device's traversal through `view::trace()`. Step 10 gives the CPU libraries' own.
  `getmessage("trace", ...)` gives `hit`, `hitdist`, `P`, `N`, `Ng`, `u`, `v` and `geom:name`.
* **The tests:** the OSL suite gains four cases in `osl/ServicesTest.cxx`, over the shaders
  `globals.osl`, `attributes.osl` and `traced.osl`. Each runs at points on a turned and stretched
  panel, from in front of it and behind it, at two times. They check each global against the
  shading point, each space against the kernel camera and a moving coordinate system, the
  attributes against the scene, and a trace that meets a wall and one that misses. moya's suite
  gains a case for RI's coordinate systems in `SceneClientTest.cxx`.

### Step 10 — Patterns on the CPU

* **A material's OSL nodes run on the CPU** as the network record decided, on each instruction
  set's library, and give the parameters of OpenPBR and of a hair.
* **A pattern that feeds a displacement or an opacity runs there too**, through the same path.
* **A group is built once per material and version** and shared by every thread.

**Tests:** an OSL pattern feeding OpenPBR's base colour, rendered against the same material in
MaterialX. OSL feeding MaterialX, and MaterialX feeding OSL. Every instruction set gives the same
bytes, and a render run twice gives the same bytes.

**Landed, on 2026-12-09:**

* **An OSL node read joins its network as a MaterialX node** of a definition the network makes
  for it alone, `ND_osl_<node>`. Its inputs and outputs are the parameters a connection can
  carry: `float`, `int` as `integer`, `color` as `color3`, the geometric types as `vector3` and
  `matrix` as `matrix44`. A connection that carries a string, an array or a closure is refused
  with a report. Two OSL nodes connect directly, with no `convert` between. An OSL node that is a
  terminal is still read, checked, reported and left out, until steps 12 and 13.
* **The Emitter compiles each set of OSL nodes joined with no MaterialX node between them into
  one `Osl` instruction**: the group's number, its inputs gathered into registers by `Copy`
  instructions, and its outputs' defaults. `moya_osl`'s table is of version 4: `group` takes an
  `osl::library::Description` of layers, links, inputs and outputs, and `execute` takes the
  inputs' floats, which the group reads as OSL user data placed by `add_symlocs`. Each input is a
  parameter given with `ParamHints::interpolated`.
* **A group is made at compile time**, through the shading system every material shares,
  `osl::ShadingSystem::installed()`, each shader's text loaded once. `material::Compiled` holds
  the groups, so the material cache keeps one for each material and version, and
  `geometry::Prototypes::oslGroups` holds every material's, renumbered as images are.
* **The attributes OSL reports a group reads with no object become primvars**, but those the
  services give. An attribute named only while the group runs is read where the surfaces hold it.
* **The CPU runs a group through its texture access.** `device::cpu::Textures` gains `shade()`,
  which calls `osl::Groups::run()` by its address, and `kernel::program::execute()` calls it for
  an `Osl` instruction when the access has it, and writes the defaults otherwise. The CPU's table
  is of version 23, with `nearest`, through which `trace()` traces in a render. The shading point
  keeps the incident direction, the innermost instance and the ray's kind, so
  `osl::globalsOf()` makes the globals from the point alone. A point an indirect ray met is of no
  OSL ray type, since the point does not keep the kind of bounce.
* **`structures::Builder` makes the scene's `osl::Groups`** when the device is its own host, and
  `Work::paths()` and the lights' host shading take them. A GPU runs no OSL, and each group gives
  its defaults there. A displacement's groups run on the host while it is diced, where a trace
  meets nothing.
* **`fold()` runs no group on the host**, unlike the rule step 4 records, as
  [ADR-0289](../../adr/offline/0289-offline-an-osl-group-is-never-folded.md) records. OSL reports the
  globals and attributes a group reads, but not a trace, a named space or a message. Each of those
  reads the point while the group runs, so a group OSL reports reads nothing may still vary. An
  `Osl` instruction varies, and OSL's optimiser holds the group's constant parameters constant.
* **The tests:** the OSL suite gains seven cases in `osl/PatternTest.cxx`, over the shaders
  `ramp.osl`, `tint.osl`, `scaled.osl` and `dirt.osl`. One renders an OSL pattern into
  OpenPBR's base colour against its twin in MaterialX. One renders OSL into OSL into MaterialX,
  and MaterialX into OSL, each against its twin. One renders the same bytes on every instruction
  set and twice. Two check a pattern into opacity and into a displacement against their twins.
  One compiles a pattern into a hair's tint as one group. The last keeps a primvar a shader
  reads, and refuses a string connection. `osl/ShaderReadTest.cxx` reads its shaders as a
  material's surface, which is still reported with the file it was read from.

### Step 11 — Textures through moya's cache

* **`texture()` reads moya's cache** through `get_texture_handle` and `texture`, filtered over the
  footprint OSL gives, as the image node is. UDIM, the address modes and the colour space follow
  what moya's lookup does.
* **A file name that is not constant** is looked up when the shader runs, or refused, as the CPU
  record says.
* **`gettextureinfo`** gives a texture's size and channels.
* **`texture3d` and `environment`** read what moya holds, or are reported.

**Tests:** an OSL texture read against the image node at the same coordinates and footprint; a
UDIM image; a missing file giving its default.

**Landed, on 2026-12-09:**

* **`texture()` reads moya's textures through the CPU's access.** `moya_osl`'s table is of
  version 5, and its services gain `texture` and `shape`. The `RendererServices` gives no texture
  handle, so OIIO opens no file, and `texture()` hands the name, the coordinate, the footprint,
  the wrap modes and `"closest"` to `osl::Services`. It reads the image through
  `kernel::texture::filtered()` on `device::cpuTextures()`, at `(s, t)` with the footprint's `t`
  turned to run up, so `texture(file, u, 1 - v)` reads what an image node reads at `(u, v)` to
  1e-5. `periodic`, `clamp` and `mirror` are the image node's modes, and every other mode reads
  zero outside the texture. A UDIM tile is OIIO's: column and row from `s`'s and `t`'s whole
  parts, `t` down within the tile.
* **OSL reads an image as a colour in its own colour space**, the request
  `osl::imageOf(file)`. OSL drops the `"colorspace"` option before the services see it, so a
  shader cannot name another, as
  [ADR-0290](../../adr/offline/0290-offline-osl-reads-a-texture-as-colour-in-its-files-space.md)
  records. Each constant name a group reads, which OSL reports as `textures_needed`, joins its
  material's images, so the image is made into a texture as any other is.
* **A name made while the group runs reads only an image a material names otherwise.** It reads
  the first the scene's programs hold as OSL's kind of request. A group that OSL reports reads
  unknown textures is reported when it is compiled. No texture is made while a thread shades, as
  [ADR-0291](../../adr/offline/0291-offline-osl-reads-only-textures-made-before-the-render.md)
  records.
* **A texture moya does not hold is missing**: a file not found, a tile not found, or a name no
  material holds. It gives `"missingcolor"` and `"missingalpha"`, or the fill.
* **`gettextureinfo()` gives `exists`, `channels` and `resolution`.** OSL's optimiser folds it
  for a constant name with no shading state, so `osl::ShadingSystem::group()` takes a `Shaper`,
  which the Emitter makes of `texture::shapeOf()`, and `moya_osl` answers the optimiser through
  it. Given `s` and `t`, it is answered while the group runs, for the UDIM tile there.
* **`texture3d()` and `environment()` read nothing** and give their missing colour or fill, and
  a material whose OSL shader calls either is reported. moya holds no volume texture, and an
  environment's lookup is a light's, not a pattern's.
* **A primvar's derivatives are given.** `getattribute()` reads a primvar again where the
  triangle's weights move by `u`'s and `v`'s derivatives, so a texture read at a primvar `st` is
  filtered over the same footprint as the image node.
* **`structures::Builder` makes the groups after the textures**, and `osl::Groups` and the
  host's displacement pass the textures and the images to `osl::Services`. `texture::Cache`
  gains `channels()`.
* **The tests:** the OSL suite gains five cases in `osl/TextureTest.cxx`, over the shaders
  `textured.osl`, `sized.osl` and `painted.osl`. One reads 384 points of a ramp under four wrap
  modes and three interpolations against `kernel::texture::lookup()` at the same coordinates and
  footprint. One reads two tiles of a UDIM image, and a gap and a point off the grid as missing.
  One reads a file not found and a name no material holds as missing. One checks
  `gettextureinfo()` folded and at a tile. One renders `painted.osl` against `ND_image_color3`
  on a square, apart by less than 1e-4. moya's suite gains two cases in `TextureMakerTest.cxx`
  for `texture::shapeOf()` and `Cache::channels()`.

### Step 12 — Closures on the CPU

* **The library's new models**: Burley's diffuse, Lambert's translucency and Schlick's Fresnel,
  in `kernel/bsdf/scattering/`, each with its value, density, sample and albedo, and reached by
  MaterialX's nodes of the same names.
* **MaterialX's closures and OSL's older standard ones are registered**, and an OSL surface's
  `Ci` is flattened into the shading point's BSDF, a `layer` by its top's albedo.
* **MaterialX's surfaces written in OSL** render as their MaterialX documents do, within the
  tolerance.

**Tests:** each new model's energy, reciprocity and sampling against its value; each closure alone
against moya's model of the same parameters; a layered tree; a Cycles closure reported.

**Landed, on 2026-12-09:**

* **Two new models, `Burley` and `Schlick`.** `scattering::Burley` is MaterialX's
  `burley_diffuse_bsdf`: Lambert's times Schlick's factor towards F90 at each cosine, sampled by
  the cosine, with MaterialX's fit as its albedo. `scattering::Schlick` is
  `generalized_schlick_bsdf`'s reflection: GGX's by a `reflectance::GeneralSchlick` factor,
  compensated and sampled as a conductor is, with the albedo a layer below it is scaled by.
  Lambert's translucency is `Diffuse` through the surface, which the BSDF already held.
  `Fresnel::conductor()` gives a complex index's exact factor.
* **The Fresnel factors have a directory of their own.** `Fresnel`, `F82`, `GeneralSchlick` and
  `ThinFilm` moved from `kernel/bsdf/scattering/` to `kernel/bsdf/reflectance/`, in the namespace
  `bsdf::reflectance`, so `scattering/` holds the models and what they share.
* **An OSL surface is closured.** `material::compile()` compiles a surface node of language
  `osl` through `Emitter::closures()`. The surface and the OSL nodes joined to it are one group
  that reads its closures and gives no outputs. The program gathers the group's inputs into
  registers of its own. `surface::Material` holds `closured`, the group and its inputs.
  `bsdf::atSurface()` runs the program, then the group through the texture access's `shade()`,
  and the walk still reads the node's `Cs`, which a device that runs no OSL renders diffuse.
* **moya_osl registers MaterialX's closures and OSL's older standard ones** and flattens `Ci`
  after the outputs. The tree is at most `kMostNodes` nodes of `kNodeFloats` floats, laid out
  in `kernel/bsdf/Nodes.h`, each a closure or a layer with its group and its weight. Its table is
  of version 6, and `osl::Description` gains `closures`. `bsdf::Flattened::add()` makes the
  closures, a layer scaling its base by one less its top's albedo at outgoing's cosine. The
  BSDF's two frames go to the first two normals, an isotropic closure naming a frame by its normal
  alone. Materials.md's [OSL surfaces](../../offline/Materials.md#osl-surfaces) holds the table of
  closures and the models they become.
* **A group that needs a closure moya does not register is refused**, naming it, since OSL makes
  such a group and fails only when it compiles the closure. Its material is reported and diffuse.
* **The tests:** moya's suite gains `BurleyTest.cxx`, `SchlickTest.cxx` and
  `FlattenedTest.cxx`. They check each model's sampling by chi-squared, its reciprocity, and its
  albedo against the furnace and the hemisphere's integral. They check the Schlick factor's mean,
  a translucent node through the surface, a node against its model, a layer over a base, nested
  layers' energy, and the frames. `ConductorTest.cxx` gains a case for `Fresnel::conductor()`.
  The OSL suite gains `osl/ClosureTest.cxx` over `closures.osl`, `layered.osl` and
  `cycles.osl`. It checks nine closures each alone against moya's model, a reflection as a
  mirror, a layered tree and a weighted sum. It checks that a Cycles closure is reported and a
  surface closured. It renders a dielectric over an Oren-Nayar base against OpenPBR of the same
  parameters, each channel's mean within 2%.
  `osl/ShaderReadTest.cxx` reads its shaders as displacements, which are still reported.

**Landed, on 2026-12-09, the rest:**

* **A MaterialX document's own BSDF nodes reach the models.** A `surface` node over a tree of BSDF
  nodes, other than a lone `chiang_hair_bsdf`, makes the material flattened. `internal::BsdfTree`
  flattens the tree into the layout `kernel/bsdf/Nodes.h` gives OSL's closures, each node as
  MaterialX's own OSL implementation calls the closure of its name. The material's program gives
  the tree in its registers from the first, and `bsdf::atSurface()` adds it through
  `Flattened::add()` on every device. `layer`, `mix`, `add` and `multiply` weigh their nodes, and
  the program computes each weight as a product. A transmitting `generalized_schlick_bsdf`'s
  index is computed from its `color0` by nodes, as moya_osl computes it. A tree holds at most
  `kMostTreeNodes`, nine, the nodes a shading point's registers hold. A surface node over a BSDF
  other than a hair's is no longer reported and given OpenPBR's defaults.
* **The surface node's emission, opacity and thin wall are reported** and not taken, and a
  flattened material encloses no medium, as an OSL surface encloses none. Step 13 takes them up.
* **`chiang_hair_bsdf` is registered**, and is a node of `Node::Hair`, within `kNodeFloats`. A
  hair reads no normal or tangent, so its node holds TT's and TRT's roughness and the cuticle
  angle in their place. Its absorption lies in place of a layer's top and a film, as
  `kNodeHairRoughnessTT` says. `Flattened::add()` makes the BSDF's fibre from a tree's first
  hair, in the frame and at the offset a hair's material takes, which `Flattened::Place` carries.
  A hair after the first adds nothing, since a BSDF holds one fibre. A chiang hair in a MaterialX
  tree is the same node. `moya_osl`'s table is of version 7, since the layout of the closures it
  writes changed.
* **`Flattened::add()` reads a tree no further than the floats it is given**, so a program's
  registers can hold a tree.
* **The tests:** moya's suite gains `MaterialTreeTest.cxx`. It checks a surface over
  `burley_diffuse_bsdf`, `translucent_bsdf` and a reflecting `generalized_schlick_bsdf` against
  moya's model of each, and a transmitting one as a dielectric of `color0`'s index. It checks a
  layer, a mix fed by a node, and a multiply by a colour weighing their nodes, and a hair in a
  tree. It checks the surface node's reports and the limit of nodes, and renders a dielectric over
  an Oren-Nayar base against OpenPBR of the same parameters, each channel's mean within 2%.
  `FlattenedTest.cxx` gains a hair node against the hair model, and a case for one fibre and the
  floats given. `HairTest.cxx`'s surface over an Oren-Nayar node is flattened. The OSL suite's
  `ClosureTest.cxx` gains `chiang_hair_bsdf` against moya's hair. It also holds MaterialX's
  `burley_diffuse_bsdf`, `translucent_bsdf`, `generalized_schlick_bsdf` reflecting and
  transmitting, and `chiang_hair_bsdf` to OSL's closures of the same names, called as MaterialX's
  OSL calls them.
* **A whole MaterialX surface written in OSL** against its document is
  [step 22](#step-22--osl-against-materialx)'s, which holds the whole of OSL to MaterialX.

### Step 13 — Displacement, holdouts and the surface node

* **A displacement shader written in OSL** moves `P`, as a MaterialX displacement does.
* **A holdout is a matte**: its weight's share is cut from the pixel's colour and alpha, in the
  beauty and in every output that writes an alpha.
* **A MaterialX `surface` node over BSDF nodes takes its emission, opacity and thin wall**, and
  a flattened material encloses the media its dielectric nodes bound, as an OSL surface does.
  Step 12 reports each and leaves it out.

**Tests:** a displaced sphere against its MaterialX twin; a holdout's alpha and colour; a surface
node's emission, opacity and medium.

**Done, on 2026-12-09.** Emission and media from OSL closures, and light path expressions of
closure labels, which this step first held, are steps 14 to 16.

* **An OSL displacement moves `P`.** A material's `displacement` terminal may be an OSL node whose
  shader is a `displacement`. `Emitter::displaced()` makes its group, with the OSL nodes joined to
  it, and the group gives the change it makes to `P`, in world space, in three floats after its
  closures. `moya_osl`'s table is of version 8, and a group's description says whether it
  displaces. `compileDisplacement()` gives the change as a vector3 displacement of scale one and
  sets `Compiled::displacesInWorld`, so the tessellator turns it into the tangent, the bitangent
  and the normal at each point. A volume terminal of an OSL node is still reported.
* **A holdout is a matte.** `holdout` is `Node::Holdout`, which `Flattened::add()` sums into
  `Bsdf::holdout` rather than making a closure. Its share, the mean of its weight held to [0, 1],
  is cut from a camera ray's coverage, weighed by the mean of the throughput that reached it. The
  colour loses it already, since its weight is the share of the point's closures it takes, and a
  whole holdout ends the path. `Covered::held` carries the share, and `Deep::join()` gives it to
  the entry of what met nothing, with no light, so a deep file flattens to the beauty's alpha.
  Cryptomatte's coverage is not cut.
* **A MaterialX `surface` node over BSDF nodes takes its emission, opacity and thin wall.** Its
  `edf` is read as a medium's EDF is, and a constant one gives the material's light, through
  `materialEmitter()`, at a luminance of one. Its opacity is a geometry opacity when constant and a
  programmed one otherwise, which `Opacity.h` reads from `Material::treeOpacity`. `thin_walled`
  makes each dielectric node thin through `Flattened::Place::thin`. `material::foldTree()` sets
  them after the program is folded, and again after colour conversion. An emission or a medium
  that varies is reported and left out.
* **A flattened material encloses the medium its dielectric nodes bound.** `BsdfTree` records the
  register of its first dielectric's index, and the VDF of the first `layer` over one. Such a
  material encloses a medium of that index unless it is thin walled, and the VDF is its medium,
  made through `internal::mediumNode()` as a layered material's is.
* **The tests:** `MaterialTreeTest.cxx` gains a surface node that emits, one cut out, a dielectric
  that bounds its medium, and an emitting tree rendered against its OpenPBR twin. The OSL suite's
  `PatternTest.cxx` displaces a turned cube by `swell.osl` against its MaterialX twin, within
  1e-4. `ClosureTest.cxx` holds a holdout's alpha and colour at three shares and its deep
  samples against the beauty's alpha, over `holdout.osl`. `ShaderReadTest.cxx` reads its shaders
  as volumes, which are still reported.
* **failsfirst.ts**, run on the commit, reports the five new cases of `MaterialTreeTest.cxx`
  failing to build on the base. Its debug tree builds without OSL, so it reports the three cases
  of the OSL suite as not configured there, which shows nothing about them.

### Step 14 — The record: light from an OSL group

* **The two records disagree.** The closure record makes a material's light on the host from a
  constant emission, and a varying one gives its default.
  [ADR-0289](../../adr/offline/0289-offline-an-osl-group-is-never-folded.md) never folds an OSL
  group, so every group's emission varies and no OSL surface could give light.
* **The record settles which rule gives way**: an OSL group's emission folded when it is
  constant, a light that samples a varying emission, or another choice the research finds. It
  says the same for a medium a closure gives.
* **The research** asks how renderers that run OSL closures make an emitting surface a light:
  Cycles, Arnold and appleseed.

The owner chooses among the options before the record is drafted, as for steps 2 to 6.

**Done, on 2026-12-09.**
[ADR-0292](../../adr/offline/0292-offline-emission-and-media-are-shaded-where-met.md) amends
ADR-0287, and ADR-0289 stands.

* **The research.**
  * Cycles shades a light sample's point for emission, through `shader_setup_from_sample()`, and
    skips that only for a shader whose emission it finds constant. An OSL node always varies
    and is never merged. A shader that may emit is a light whose triangles enter the light tree
    by area times an emission estimate, which is one for an OSL node.
  * appleseed makes every triangle of a group that needs `emission` a light, and runs the group
    at each sample. Each shape's importance is one, and estimating it by running the group is
    left as work to do.
  * OSL's testrender picks the triangles of a shader marked as a light uniformly, and runs the
    shader at each sample. It reads `medium_vdf` at the hit where a path crosses in, and pushes
    that medium onto the path's stack.
  * Arnold and RenderMan leave a shader's emission to rays, and sample only explicit mesh lights.
    Cycles and Arnold give a medium that varies through a volume shader run at points inside.
* **The choice.** Of folding a constant group, area alone, emission only where met and the status
  quo, the owner chose emission shaded where met and at light samples, with importance estimated
  on the host. Of no OSL media, a volume run inside the surface and folding at one point, the
  owner chose the medium given where the path crosses in.
* **The rule.**
  * A material that may emit is shaded for its emission where a path meets it and where a light
    sample lands on it. An emission that folds to a constant keeps its light's colour and skips
    the shading.
  * The host estimates each emitting triangle's importance by running the material at points of
    the triangle, as a volume light's bricks are weighed. A floor keeps every triangle drawable.
  * A device that cannot run OSL leaves out the lights of OSL emitters.
  * A medium that does not fold is the one the closures give where the path crosses into the
    surface. A medium that folds stays the material's. A medium a surface gives never emits.
  * An OSL volume shader on a material's volume terminal belongs on the per-point medium
    program, and is not decided here.

### Step 15 — Light and media from OSL closures

* **Emission is summed into the BSDF.** `uniform_edf` and `emission` add their weight to a sum
  the BSDF holds, as a holdout's is, and a flattened material's emission that varies adds to it
  too. A path that meets an emitting surface gathers that sum where it meets it.
* **A light sample carries its triangle and its place on it**, so a varying emitter's material is
  shaded there for its emission. A light of an emission that folds gives its colour unshaded.
* **The host estimates each triangle's importance.** Building the lights runs the material at
  points of each emitting triangle, through the CPU texture access that runs groups, and draws the
  triangles by area times that estimate, with a floor. A geometry's lights compare the material's
  program and parameters, so an edit of them estimates again.
* **A material emits when it may.** A closured material emits when its group needs an emission
  closure, as `closures_needed` reports.
* **A device without OSL** leaves out the lights of OSL emitters.
* **`medium_vdf` and `anisotropic_vdf`** give the medium a surface encloses, as a MaterialX
  `layer` over a VDF does. A medium that does not fold is read where the path crosses in, and each
  surface the path is inside carries it. A shadow ray copies it, and a camera ray that starts
  inside takes it at the first back face it meets.
* **A surface node over BSDF nodes** whose emission or medium varies is read by the same rule, so
  step 13's report of each goes, and an OpenPBR emission that varies is no longer a default.

**Tests:**

* An emitting OSL material lighting a room, against the same light from a constant emission.
* A textured emitter whose estimate follows its texels, with less noise than area alone gives.
* A group that emits only where a texture is bright, met by paths and by light samples alike.
* A device without OSL leaving the emitter's light out.
* A medium from `medium_vdf`, and one that varies over the surface taken where each path enters.
* A varying emission of a surface node and of an OpenPBR surface.

**Done: the emission on 2026-12-09, and the media on 2026-12-10.**

* **Emission is summed into the BSDF.** `Node::Emission` is a node that scatters nothing. Its
  weight times its first colour is the radiance it sends out. `uniform_edf` makes one of its
  emittance and `emission` one of white. `Flattened::add()` sums it, scaled by its group, into
  `Bsdf::emission`, and `Flattened::emitted()` sums the colours alone. `moya_osl`'s table is of
  version 9.
* **A material whose emission is shaded is `emissive`.** A closured material is always. A layered
  material is when OpenPBR's emission luminance or colour does not fold, and a flattened one when
  its `edf` does not. `compileOpenPbr()` keeps the compiled program for it, and `compileTree()`
  keeps a varying emission, so neither reports one now. `atSurface()` adds the emission the
  program gives to the BSDF's.
* **A shaded light is shaded where it is met.** `materialEmitter()` marks its light `shaded`. A
  closured material makes one only where the texture access runs groups and its group `emits()`,
  which `closures_needed` decides, so a device without OSL makes none. A path that meets it
  gathers `Bsdf::emission`. `lightSample()` shades the point it draws through `shadedFrom()`, as a
  hit of the light's chain at the triangle's barycentric place, by `emittedAt()`.
* **The host estimates each triangle.** `light::internal::estimates()` shades each triangle at its
  centre and halfway from it to each corner, by `emittedColour()`, and `weighed()` holds each
  estimate to at least a hundredth of the area-weighted mean. `appendMesh()` draws the triangles
  by area times that, and gives the light the power of their sum. `emitting()` puts the
  program's and the group's text in a shaded light's bytes, so an edit of either estimates again.
* **The tests:** `FlattenedTest.cxx` sums an emission node at the root and under a layer.
  * `LightsTest.cxx` renders a shaded square against a rect light by each strategy. It draws
    `square()`'s triangles by the per-face `Cs` they emit, with the floor. It renders a square
    whose triangles emit white, black and twice white against a twin of two constant lights, by
    each strategy. A closured material with no groups makes no light.
  * `MaterialTreeTest.cxx` renders a varying emission of a surface node and of an OpenPBR surface
    against their constant twins.
  * The OSL suite's `ClosureTest.cxx` flattens `emission()` into a node. It lights a plane by
    `glowing.osl`'s `uniform_edf` and `emission()` against a constant OpenPBR emission. A group
    that emits only at x above zero lights it as a half square does, by each strategy.
  * A per-face `Cs` stands for a texture in the estimate's case. That the estimate gives less
    noise than area alone is not measured.
* **failsfirst.ts**, run on the commit, reports the six new cases of the moya suite failing to
  build on the base. Its debug tree builds without OSL, so it reports the three cases of the OSL
  suite as not configured there, which shows nothing about them.

The media:

* **A medium closure is a node.** `Node::Medium` scatters nothing at the surface. Its weight times
  its first colour is an absorption, and times its second a scattering, with its anisotropy and
  its index in the floats of a roughness and an index. moya_osl makes one of `anisotropic_vdf`'s
  albedo and extinction, and of `medium_vdf`'s albedo and the extinction its transmission colour
  gives over its depth. `Flattened::enclosed()` sums a tree's medium nodes into a
  `volume::Enclosed`, a medium and an index, joining lobes by anisotropy. `moya_osl`'s table is
  of version 10, and a group's `encloses()` says whether it needs a medium closure.
* **A material whose medium is shaded is `shadedMedium`.** A flattened material is when the medium
  its tree bounds does not fold, and `foldTree()` then leaves its folded medium empty, so
  `compileTree()` no longer reports it. A closured material is when its group `encloses()`, and it
  then encloses. A volume terminal clears it. `atSurface()` gives such a material's medium in
  `Bsdf::enclosed`, and `enclosedAt()` shades the point for it alone.
* **Each surface a path is inside holds its own medium.** `Enclosure` carries a medium and whether
  it is shaded, and `mediumOf()` gives it. `enclosureOf()` takes the medium given, at its index
  when it names one. A path that crosses as it scatters takes the BSDF's, and so does a shadow ray
  from the point. `passesBy()` and `around()` shade the point by `enclosedAt()`, the camera ray at
  the back face it meets.
* **The tests:** `FlattenedTest.cxx` sums medium nodes under a layer and at the root, joining
  three anisotropies into two lobes.
  * `MaterialTreeTest.cxx` compiles a VDF whose absorption is `Cs` into a shaded medium, with no
    report.
  * `MediaTest.cxx` paints a cube one absorption on the face a camera looks in by and another
    elsewhere. Seen through, it absorbs by the first, as its constant twin does. A camera inside
    it absorbs by the far face's, and a cube passed by inside a clear glass of higher priority by
    the face it was passed at.
  * The OSL suite's `ClosureTest.cxx` flattens `medium_vdf` under a layer and `anisotropic_vdf`
    alone into medium nodes. It renders the painted cube by `murky.osl`'s `medium_vdf` and its
    `anisotropic_vdf` against an OpenPBR deep glass of the first colour.
* **failsfirst.ts**, run on the commit, reports the two new cases of `FlattenedTest.cxx` and
  `MaterialTreeTest.cxx` failing to build on the base, and the three of `MediaTest.cxx` failing.
  Its debug tree builds without OSL, so it reports the two cases of the OSL suite as not
  configured there, which shows nothing about them.

### Step 16 — Light path expressions of closure labels

* **Light path expressions read closure labels**, so a quoted label matches a closure's event.
* **A node carries its label.** A node's `kNodeFloats` are all used, so a label needs a float more
  in each node, and the table's version rises.
* **A label is carried** by each closure, a sample and an event, and `kernel/integrate` and lpe's
  `Reader::describe()` give scattering symbols of each label beside the lights'.
* **The labels of a render's OSL groups** are given to `LightPaths` and to the expressions
  `lpe::compile` compiles.

**Tests:** an expression of a closure's label against the beauty; a label that no closure carries
matching nothing.

**Done on 2026-12-10.**

* **A render's labels are its light groups', then the expressions'.** OSL's own expressions take
  a closure's label from the expressions, so a label no expression quotes needs no number.
  `lpe::labelsOf()` gives the light groups' names, then each label an expression quotes that
  none of them is, in the order first quoted. `structures::Builder::labels()` gathers them once
  the lights are built and gives them to the groups by `osl::Groups::label()`. `LightPaths`,
  `Picturing` and the trails read them there.
* **A node carries its label.** `kNodeFloats` is 27, and `kNodeLabel`, its last, holds one more
  than the label's place, or zero for none. `kMostTreeNodes` stays 9. moya_osl numbers a
  closure's label against the labels `library::Services` carries, whose table is of version 11.
  OSL 1.16 gives a closure's strings as their hashes, so each string field of a closure's record
  is a `ustringhash`, matched by `Strutil::strhash()`. The older closures but `emission`,
  `background` and `holdout` now take a `label` keyword too.
* **A label is carried** by `Closure`, `Sample` and `Bsdf::Part`, and `scatteredBy()` puts it
  in the event. `kNoLabel` moves to `kernel/Constants.h`. Each label has `kLabelSymbols`, 7,
  symbols laid out as the first seven, its light in the camera's place, so a render of n labels
  reads 10 + 7n. `Reader::describe()` reads them back, and `Expressions::step()` reads a label
  past the automaton's as none. An event in a medium and an object carry no label, since a
  medium's and an emission's nodes are summed.
* **The tests:** `LpeTest.cxx` matches a closure's events by its label in each place it is
  written, and checks that every event has a symbol of its own. It gathers a render's labels, and
  steps a label past the automaton's as none.
  * `FlattenedTest.cxx` gives a node's label to its closure, its part and its sample.
  * The OSL suite's `ClosureTest.cxx` numbers `closures.osl`'s labels of a MaterialX closure and
    an older one under two sets of labels and none. It renders a surface of closures labelled
    `coat` and `base` and of none. Its channels of each first reflection's label and of the light
    seen sum to the beauty, and a label no closure carries holds nothing.
* **Beside the step:** the HIP kernels compile again, since `media::Enclosure`'s medium takes a
  default initialiser that clang's check of designated initialisers asks for. `Shading.cxx`
  includes `<initializer_list>`, and two of the OSL suite's cases widen before they multiply, as
  the OSL verify tree asks. The HIP suite passes on the RX 6600, its references unchanged.
* **failsfirst.ts**, run on the commit, reports the case of `FlattenedTest.cxx` and the four of
  `LpeTest.cxx` failing to build on the base. Its debug tree builds without OSL, so it reports
  the two cases of the OSL suite as not configured there, which shows nothing about them.

### Step 17 — RIB names OSL shaders

* **A `Pattern` whose type names a `.oso` on the shader search path** makes a node of language
  `osl`. Its parameters are inputs and its `reference` parameters connections, as a MaterialX
  pattern's are.
* **A `Bxdf` written in OSL** is a surface, if the closure record allows one.
* **`PxrOSL`, RenderMan's older form,** is read as RenderMan's documents give it, or refused
  with a report.
* **The manual's RIB page** gains an example.

**Tests:** a RIB scene with an OSL pattern described and rendered against its MaterialX twin.

**Done on 2026-12-10.**

* **A type MaterialX does not define names an OSL shader when one is found.** A `Pattern` or a
  `Bxdf` whose type MaterialX defines is a node of language `materialx`, as before. Any other
  type is a node of language `osl`, whose shader is the type, when `osl::fileOf()` finds the
  shader. It finds `<type>.osl` or `<type>.oso` on the shader search path, or a file when the type
  ends in `.osl` or `.oso`. Any other type stays `materialx`, and its material reports the
  definition it lacks. `osl::fileOf()` is `material::internal::oslFile()` moved to
  `osl/Shader.h`, so the reader and the compiler find a shader alike.
* **The reader uses the search path the requests have set.** The scene holds an edit back until
  the frame applies it, so the options' path is not yet there when a geometry makes its material.
  `Frame::shaderSearchPath()` gives it, and `Materials::material()` passes it to `Network`.
* **A `Bxdf` written in OSL is the surface**, with no MaterialX `surface` node over it, since
  its output is not a `BSDF`. Its closures make the BSDF, as step 12 made them.
* **`PxrOSL` is logged once and adds no node.** RenderMan 20's page on it now answers 403, and no
  RenderMan page that could be read says how it names its shader or its outputs. A reference to
  it reads nothing, and is logged as any reference to a missing handle is.
* **The manual's RIB page** names OSL shaders in the `Pattern` and `Bxdf` rows and the shader
  search path's, and Materials.md gains an example, [An OSL shader in a
  network](../../manual/moya/Materials.md#an-osl-shader-in-a-network). Rib.md states the rule.
* **The tests:** `SceneMaterialsTest.cxx` reads OSL patterns by name, joined to each other and
  to a MaterialX node, and an OSL `Bxdf` by path as the surface. A type MaterialX defines stays
  MaterialX's though a shader of its name is on the path, and a type with no shader stays
  MaterialX's. A `PxrOSL` is heard and adds no node. The OSL suite's new `RibTest.cxx` renders a
  RIB file whose `Pattern` names `ramp` against its twin of MaterialX nodes, apart by less than
  1e-4. It renders a `Bxdf` naming `layered` against OpenPBR's, each channel's mean within 2%.
* **failsfirst.ts**, run on the commit, reports the two new cases of `SceneMaterialsTest.cxx`
  failing on the base. It reports the two of `RibTest.cxx` failing to build, since the base does
  not list the file, which shows nothing about them. The pattern's case was seen failing while the
  reader read the search path from the scene, which read `ramp` as a MaterialX node, as the base
  does. The `Bxdf`'s case was not seen failing.

### Step 18 — USD names OSL shaders

* **The delegate names OSL among its shading systems**, so UsdImaging gives it shaders of
  `info:osl:sourceAsset` and their parameters.
* **OpenUSD's `sdrOsl`** is built if the delegate needs it to read a shader's parameters.
* **Each reference scene with an OSL material** is written in USD too, and makes the scene its RIB
  file makes.

**Tests:** a stage with an OSL pattern described against its RIB twin, and rendered.

**Done on 2026-12-10.**

* **A node names its OSL file by its source.** The scene index gives a shader's `info:`
  attributes, but `info:id`, as its node's type info whenever its implementation source is not
  `id`. A node whose `info:implementationSource` is `sourceAsset` and that has an
  `info:osl:sourceAsset`, its source type in any case, is a node of language `osl`. A node whose
  universal `info:sourceAsset` ends in `.osl` or `.oso` is one too. Its shader is the file the asset
  resolves to, beside the layer, and its outputs keep their names. A node of OSL given as
  `sourceCode` is logged and left out, since moya compiles a shader only from its file.
  `prim::Material::Node` carries its language, and `Materials` sets it.
* **The delegate names no shading system, and `sdrOsl` is not built.** Neither is needed. The
  scene index reads a node's identifier through Sdr for the render context, not the delegate's
  source types, and gives the type info either way. An authored parameter gives its own type, and
  the material's compile reads the rest of a shader's parameters from the shader. An `info:id`
  stays a MaterialX definition, since in USD it is an identifier of Sdr's registry, which holds no
  OSL shader of moya's.
* **The reference scenes had no OSL material**, since step 22 commits them. The new
  `materials-osl` pair is one: a pattern of bands that feeds OpenPBR's base colour, and a surface
  written in OSL, each a `.osl` file under `data/osl/`. RIB names each by its file, and USD by
  its source asset. Step 22 writes its scenes in USD too.
* **The tests:** `DelegateTest.cxx` reads a pattern of the source type `osl` feeding OpenPBR, a
  surface of `OSL` as the material's surface, and a universal source of an `.osl` file. It
  leaves out OSL's source code and a `glslfx` source with the connections they feed.
  `StagesTest.cxx` holds `materials-osl.usda` to its RIB file. The two differ only in each
  shader's file, which USD resolves and RIB keeps as written. The file's description and hit view
  are committed, and the suite's scenes are 42. The OSL suite's new `StageTest.cxx` renders the
  stage and the RIB file through moya.exe. The two lie 2e-6 apart, within 1e-4, and the bands'
  blue tint and the glaze's green base each show.
* **failsfirst.ts**, run on the commit, reports the case of `DelegateTest.cxx` failing on the
  base. Its debug tree builds without OSL, so it reports the case of `StageTest.cxx` failing to
  build there, which shows nothing about it. The changed case of `StagesTest.cxx` is not new, so
  it was run by hand in failsfirst's tree. It fails on the base: the stage holds neither OSL
  shader, the glaze's material has no surface, and the pattern's connection is missing.

### Step 19 — Edits while rendering

* **A changed parameter of an OSL node** takes effect between passes, and rebuilds only its
  material's group.
* **A changed `.oso`** is read again when the scene says the node changed.
* **The editor's render** renders a USD stage it imported with OSL in it, if its import keeps the
  shader, or says what it left out.

**Tests:** a session that edits an OSL parameter and gives the picture a new render gives.

**Done on 2026-12-10.**

* **An edit of an OSL node compiles its own material alone.** The material cache compiles a
  material again when a node or connection of its network changed, as for MaterialX's nodes, and
  the compilation makes its groups again. A material the edits did not touch keeps its
  compilation and its groups. moya needed no change for it, since the cache already held each
  material's groups with its compilation.
* **A shader is read each time its material is compiled.** `osl::read()` reads the file anew, and
  the shading system loads a text it has not seen as a shader of its own. A file written again is
  read when the scene says its node changed, as setting its `shader` to the path it holds does. A
  file written again with no edit is not read. The shading system keeps every text it loaded for
  as long as it lives. Materials.md and Traversal.md state the rules.
* **The editor's import keeps no material, and now says so.** The editor renders every surface
  matte, so an imported stage's OSL material is not kept. `interchange::usd::read()` notes each
  `Material` prim it leaves out, by its path, and the import's message counts them with the rest.
  Interchange.md and the editor's Files.md state the rule, and the changelog says so.
* **The tests:** the OSL suite's new `EditTest.cxx` edits the gain of a pattern of two
  materials' while a session renders. The session's picture has the bytes of a render of the
  edited scene, and the edit compiles one material. It writes the other material's `.oso` again
  as another shader and sets its node's `shader` to the same path. The picture has the bytes of
  a render of the new file, and one material is compiled.
  * `UsdTest.cxx` reads the new `osl_material.usda`, a mesh bound to a material whose surface
    is an OSL shader, as the mesh and one note naming the material. `keyed_root.usda`'s
    material is noted too.
  * `DocumentTest.cxx` imports the stage, and its message counts one thing left out.
* **failsfirst.ts**, run on the commit, reports the cases of `UsdTest.cxx` and
  `DocumentTest.cxx` failing on the base. Its debug tree builds without OSL, so it reports the
  two of `EditTest.cxx` failing to build there, which shows nothing about them. They pass on the
  base, since moya did not change. Both were seen failing, each in its bytes and its count of
  materials compiled, when the material cache kept a material whose network an edit touched.

### Step 20 — The HIP device

* **On the HIP device, each OSL group's instruction writes its outputs' defaults**, an OSL surface
  takes the fallback, and the MaterialX part of each material runs. The log, moya.exe's output,
  the editor's status and the delegate's say which materials lost their OSL.

**Tests:** an OSL scene asked of the HIP device on the RX 6600, with a pattern and a surface in
OSL, held to a reference render with the defaults; the report given once.

**Done on 2026-12-10.**

* **The kernel already gave each group's defaults on the HIP device.** The GPU's texture access
  runs no groups, so an `Osl` instruction writes its outputs' defaults, and a closured material
  takes its own closures, one diffuse of its surface node's `Cs`. The host makes no groups for a
  GPU, so a closured material's emission makes no light there. A displacement's groups still move
  the surface on every device, since the host dices it. Materials.md states the rule.
* **A build on a device that runs no OSL names what it left out.** `integrate::Built::withoutOsl`
  names each material that needs OSL: one whose surface is an OSL node, and one whose program or
  medium's program runs a group. The log names each once in a session, as `material <name>
  renders without its OSL, because the device runs no OSL`. moya.exe's log is that log. The
  delegate's render stats give the names as `moya:withoutOsl`.
* **The editor's status says nothing, since the editor's render never meets OSL.** Its scene holds
  one RI material, and its import keeps no material, as step 19 made it.
* **The tests:** the OSL suite's new `HipTest.cxx`, built when HIP is on too, renders
  `materials-osl.rib` through moya.exe on the HIP device. Each sphere has the bytes of a twin
  whose pattern is its output's default, black, and whose surface MaterialX does not define, so
  that it is diffuse. Each differs from the CPU's picture. The log names the two materials once,
  and neither the twin's nor the CPU's render names one. A session on the HIP device names the
  pattern's material at its first build and at the build an edit makes, and logs it once.
  `DelegateTest.cxx`, in a build with OSL, renders `materials-osl.usda` on each device: the
  GPU's stats name both materials, and the CPU's none. The delegate's suite loads `moya_osl` and
  the HIP device's libraries from beside itself when the build has them. `StageTest.cxx` reads its
  pictures through the suite's new `Pictures.h`.
* **The tree:** `E:\v3d-osl\hip` is moya with OSL and HIP, sharing the OSL tree's vcpkg install
  and `out/build/hip`'s HIP RT and OIDN, configured by `E:\v3d-osl\configure-hip.cmd`.
* **failsfirst.ts**, run on the commit, reports the delegate's case as not run, since its debug
  tree builds without OSL. It does not see `HipTest.cxx`, which the OSL suite adds only when HIP
  is on. All three cases were run by hand in `E:\v3d-osl\hip` with the Builder recording no
  material. Each failed: the moya.exe case on its log, the session's on its record and its log,
  and the delegate's on its stat.

### Step 21 — OSL through OptiX

* **Each group's PTX is a direct callable** in the CUDA device's pipeline, with OSL's own PTX
  library and moya's services compiled for CUDA.
* **Textures read the pool of pages**, and a miss marks the path as any lookup's does.
* **Closures on the GPU** are allocated and flattened as on the CPU.
* **A pipeline is linked again** when a scene's groups change.

**Tests:** compiled here and in CI. Each OSL reference render on an NVIDIA GPU is held to the
CPU's. Those cases wait for the GPU
[MoyaOptix's step 1](../MoyaOptix.md#step-1--the-toolchain-and-a-gpu-to-run-on) chooses.

**The build, settled on 2026-12-10**, in
[ADR-0293](../../adr/offline/0293-offline-osl-is-built-with-its-operations-as-bitcode.md), which
amends ADR-0284:

* **OSL's OptiX support needs `USE_LLVM_BITCODE`, and bitcode now runs on the CPU here.** With
  bitcode on, the port's build of OSL 1.16.1's release candidate passes all 50 cases of the OSL
  suite in Debug. moya.exe renders `materials-osl.rib` on the CPU to the same bytes as without it.
  Step 1's "Debug Info Version" failure does not occur with OSL 1.16 and LLVM 23.
* **A Debug LLVM stops in its bitcode reader unless OSL parses the bitcode whole.** OSL reads its
  bitcode lazily, erases the functions a group does not use, then reads the rest. LLVM 23's reader
  then runs its cleanup a second time. Its GUID table is keyed by a value's address and still
  holds the erased values. A new value at a reused address fails the assertion `insertGUID called
  with different value`. The port defines `OSL_FORCE_BITCODE_PARSE`, which OSL already offers.
* **Every OSL build compiles bitcode**, as the owner chose, so the CPU's OSL is one build in every
  tree. The manifest's new `osl-cuda` feature asks for the port's `optix` feature, and the
  top-level CMakeLists.txt asks for it when `V3D_MOYA_OSL` and `V3D_MOYA_CUDA` are both on.
* **The port names LLVM's tools and Python.** OSL looks for `clang++`, `llvm-as`, `llvm-link`,
  `llc` and `opt` under LLVM's prefix, and vcpkg keeps them in `tools/llvm`. OSL embeds the
  bitcode with Python scripts, so the port takes Python from `vcpkg_find_acquire_program`. With
  Python found, OSL picks nanobind for bindings it does not build and requires Python's
  development files, so the port names pybind11, which OSL looks for only when it builds them.
* **What it costs.** OSL builds in 5.5 minutes with OptiX, Debug and Release. A case of the OSL
  suite that builds groups takes 1.3 to 3 times as long in Debug, and one that builds none takes
  as long as before. Release was not measured; [step 24](#step-24--speed) times group builds.
* **The tree.** `E:\v3d-osl\optix-installed` holds a classic install of the port with `optix`,
  made by `E:\v3d-osl\optix-probe.cmd`, which removes the package first, since classic mode keeps
  a package whose port changed. `E:\v3d-osl\build` is rebuilt against the port with bitcode.

**A shading system for OptiX, done on 2026-12-10:**

* **`osl::ShadingSystem::makeOptix()` makes a shading system whose services support OptiX.**
  `moya_osl`'s table is of version 12, with `createOptix`, `program` and `operations`.
  `createOptix` gives null where OSL holds no operations as PTX, as where it was built without
  OptiX. Each group it makes is optimised, its outputs are placed, and then it is compiled to PTX
  on the host through LLVM's NVPTX back end, with no GPU. `osl::Group::program()` gives the PTX,
  the fused direct callable's name and the bytes of its group data, and
  `ShadingSystem::operations()` gives OSL's own operations as PTX.
* **The callable's arguments are OSL's**: the globals, the group data, the inputs as user data,
  the outputs, an index and interactive parameters. The outputs are placed by `SymArena::Outputs`
  one after another, each output's own bytes, as the inputs are by `SymArena::UserData`. A
  group's data lies on the callable's stack up to `library::kOptixGroupData`, 1024 bytes. Each
  group is named `group<n>`, so callables never share a name.
* **A group's PTX rounds as OSL compiles it for OptiX**, as the owner chose: OSL's NVPTX target
  fuses multiply and add, its operations are compiled with `-ffast-math`, and no option turns
  either off. The port does not patch them. Materials.md states the rule.
* **OSL reads user data and writes outputs a byte at a time** in the PTX, since OSL takes a placed
  symbol's pointer to have no alignment. [Step 24](#step-24--speed) measures what it costs.
* **The tests:** the OSL suite's new `OptixTest.cxx`, built when CUDA is on too, compiles a
  group of `ramp` feeding `tint`, with `tint`'s `by` as an input. Its PTX names its callable,
  which reads its outputs' pointer, and the toolkit's `ptxas` assembles it for `sm_75` with
  `--compile-only`, as it does OSL's operations. Two groups of one shape name their callables
  apart. A group for OptiX does not run on the CPU, and a group for the CPU gives no PTX.
* **failsfirst.ts** has no OSL, so the cases were shown failing by hand in `E:\v3d-osl\cuda`:
  with groups named by their last layer, with no shading system for OptiX, and with the outputs
  not placed. `execute()`'s own refusal of a group for OptiX is not seen alone, since OSL's
  `execute` refuses one too.
* **The tree:** `E:\v3d-osl\cuda` is moya with OSL and CUDA, with its own vcpkg install of the
  manifest's `moya`, `cuda`, `osl` and `osl-cuda` features, made by
  `E:\v3d-osl\configure-cuda.cmd`. LLVM and OpenImageIO came from the binary cache. OSL with
  OptiX was built.

**moya's services for CUDA, done on 2026-12-10:**

* **`moya_osl/cuda/Services.cxx` defines every function OSL leaves to the renderer.** These
  are the `rs_*` functions and the `osl_*` ones a group calls directly. They cover matrices,
  `getattribute()`, texture options and lookups, trace options and `trace()`, messages, closure
  allocation, printing, dictionaries and point clouds. LLVM's Clang from vcpkg's `tools/llvm`
  compiles it as CUDA against the toolkit. Then `opt` internalises all but those functions, and
  `llc` makes PTX.
  `moya_osl` embeds both: the bitcode is the shading system's `lib_bitcode`, and the PTX is
  `ShadingSystem::services()`, through the table's version 13 and its `services` entry.
* **The services read `kernel::osl::State`**, the globals' render state, through the new
  `kernel/osl/` headers. `Spaces.h` and `Attributes.h` hold the camera's spaces and attributes and
  a primvar's value, which the CPU's `osl::Services` now calls too, so both give the same values.
  `Messages.h` keeps a point's messages, and `State.h` the scene, the point and closure memory.
* **The owner's choices**: `trace()` meets nothing on the GPU, since a direct callable may trace
  no ray, and messages are kept for the point, 8 of them in 256 bytes, with OSL's semantics.
  Materials.md states both.
* **OSL inlines none of the services**, nor any of its operations. With LLVM 23 it marks each
  library function `available_externally` and leaves inlining to its O1 pipeline, which inlines
  nothing, so every call is resolved by the services' PTX in the pipeline. OSL also declares
  every variable of the linked bitcode as another module's, so the services hold none. They are
  compiled for `sm_60` and PTX 6.0 with denormals flushed, as OSL compiles a group, since LLVM
  refuses to link modules whose `nvvm-reflect-ftz` differs. [Step 24](#step-24--speed) measures
  whether forcing the inlining pays.
* **The tests:** `OptixTest.cxx` assembles the services' PTX with `ptxas`, and checks that it
  defines every function OSL's operations leave outside, calls none of its own and declares no
  variable. A group of each kind of call the services answer, the new `messages.osl` among them,
  calls only functions the operations or the services define, and assembles. A CPU shading system
  gives no services. moya's suite's new `OslStateTest.cxx` holds the kernel headers: the camera's
  spaces and attributes, spaces still and moving, names by hash, messages and their limits, and
  closure memory. The OSL suite passes with the CPU's services moved onto the kernel's functions.
* **failsfirst.ts** on the commit: the seven cases of `OslStateTest.cxx` fail to build on the
  base, whose kernel has no `kernel/osl/` headers. `OptixTest.cxx` is not in failsfirst's tree,
  which builds without OSL, so its new cases were seen failing by hand in `E:\v3d-osl\cuda`. With
  `osl_getmessage` renamed in the services, the services' case and the groups' case each fail.
  With a table in device memory, the services' case fails on the variable it declares.

**Closures flattened on the GPU, done on 2026-12-11:**

* **The CPU's walk is the GPU's.** `moya_osl/library/internal/Flattener.h` holds `Flattener`,
  over the closures' parameters in `ClosureParameters.h`. moya_osl compiles it for the CPU, and
  LLVM's Clang compiles it into the services. The services define
  `__direct_callable__moya_flatten`, which takes the globals and a pointer to `kFlattenedFloats`
  floats and writes the nodes of the globals' `Ci`. A label is numbered among the hashes of the
  render's labels, which `kernel::osl::Scene` now holds.
* **The walk recurses nowhere**, since a direct callable cannot. It visits closures from a list of
  at most 32, and where a tree nests deeper it lets go of those it would visit last, so it keeps
  the nodes the recursive walk kept. The services call `std::fmax` nowhere, since Clang leaves
  its overload outside the module.
* **The tests:** the services' case in `OptixTest.cxx` finds the callable in their PTX, which
  still declares no variable. `OslStateTest.cxx` numbers labels by hash. `ClosureTest.cxx`
  flattens forty nested closures, the new kind 18 of `closures.osl`, to the first sixteen in
  order. It holds the new walk to the old one, and passes on the base.
* **failsfirst.ts** on the commit: the labels' case of `OslStateTest.cxx` fails to build on the
  base, whose scene has no labels. It reports the deep sum's case as failing to build, only because
  its tree builds without OSL, and that case passes on the base. `OptixTest.cxx` is not in its
  tree. By hand in `E:\v3d-osl\cuda`, the services' case fails with the callable renamed, and the
  deep sum's with a walk that drops the closure it would visit next.

**The CUDA device's access runs a group, done on 2026-12-11:**

* **`gpu::stages::Textures::shade()` runs a group in three direct calls** on CUDA, from an `Osl`
  instruction and from a closured surface. The services' new `__direct_callable__moya_globals`
  makes OSL's globals of the point, the group's callable runs it, and `moya_flatten` flattens
  a group of closures' `Ci` after its outputs. HIP declares no `shade()`, so it runs no group.
* **The CPU's globals are the GPU's.** `kernel::osl::pointOf()` makes the point both read,
  and `library::Point` is now `kernel::osl::Point`. moya_osl's new `internal/Globals.h`
  makes OSL's globals of it, which the CPU's `Shading` and the services' callable both call.
  An input's value and an output's are converted by `kernel::osl::userValue()` and
  `outputValue()` on both.
* **`kernel::osl::Groups`** holds each group's callable, its group data's bytes and its inputs'
  and outputs' integer flags, with the scene the services read. The pipeline's callables are the
  services' two, then the groups' from `kFirstGroupCallable`. The host gives the access no
  groups yet, so every group still gives its defaults on the GPU, and no picture changes.
* **The owner's choices**: a point gives its closures `kClosureBytes`, 4096, on the stack,
  enough for the sixteen nodes a flattened tree keeps with the sums and layers above them, where
  Cycles gives 1024. Group data lies on the callable's stack up to `kGroupDataBytes`, now 2048
  as Cycles allows, and the device runs no larger group. Materials.md states both.
* **The tests:** `OslStateTest.cxx` holds the inputs' and outputs' values, which groups run
  from which inputs into which outputs, and the point of a shading point on no geometry. The
  services' case in `OptixTest.cxx` finds the new callable. The OSL suite holds the CPU's
  globals, now made through the shared header.
* **failsfirst.ts** on the commit: the four new cases of `OslStateTest.cxx` fail to build on the
  base, whose kernel has no `kernel/osl/Point.h`, `Group.h` or `Groups.h`. `OptixTest.cxx` is not
  in its tree, which builds without OSL. By hand in `E:\v3d-osl\cuda`, the services' case fails
  with the globals' callable renamed.

**Groups made again for OptiX, done on 2026-12-11:**

* **A group keeps what it was made of.** `osl::Origin` holds its description, the name and
  `.oso` text of each layer's shader, and the shape each `gettextureinfo()` of constant names
  was given while it was optimised. A shading system now keeps the text of every shader it loads,
  from a file too. `osl::ShadingSystem::again()` makes the group through another shading system
  of those, replaying the shapes, so a group for OptiX folds what the CPU's folded.
* **A group says which of its outputs and inputs hold integers.** moya_osl's table is of version
  14: `library::Making::integers` marks each output of integers. The inputs' flags come from the
  description's types.
* **`osl::Callables`** makes each group of a render again through a shading system for OptiX.
  It gives the services' and operations' PTX and each runnable group's PTX, in the order of the
  callables. It gives the tables `kernel::osl::Groups` holds, by the number of the CPU's group.
  A group the build before made again is taken from it. A displacement's group is not made,
  since the host runs it. A group not made, or whose data is past `kGroupDataBytes`, has
  callable 0, and `unrun()` says why. `kernel::osl::Groups::runnable()` refuses a group whose
  callable is below `kFirstGroupCallable`.
* **The tests:** the OSL suite's `TextureTest.cxx` holds a group's origin, its shapes found and
  not found, and its integer outputs and inputs. `OptixTest.cxx` makes a group of two layers again
  for OptiX, and assembles its PTX, and a group of `sized.osl` again with the shape it was given.
  Its callables case makes five groups: a pattern, one not made, one with an input of integers, a
  group of closures and a displacement. It checks each one's callable and flags, that only the
  missing group is reported, and that a second build keeps the first one's groups.
  `OslStateTest.cxx` refuses a group of the flattening callable. A group past `kGroupDataBytes` is
  not made by any case, since no shader of the suite holds that much data.
* **failsfirst.ts** on the commit finds one new case, the origin case of `TextureTest.cxx`, and
  reports it as failing to build, only because its tree builds without OSL. It does not see
  `OptixTest.cxx`, nor the check added to a case of `OslStateTest.cxx`, which is no new case. By
  hand in `E:\v3d-osl\cuda`, the origin case fails with moya_osl marking no integers, the case
  made again fails with `again()` replaying no shape, and the callables case fails with the
  earlier build ignored.

**The pipeline links callables, done on 2026-12-11:**

* **`cuda::Gpu::callables()` gives every pipeline the GPU's direct callables**, from modules of
  PTX, by a `cuda::CallablesInput` of the modules' texts and each callable's module and name. The
  CUDA library's table is of version 4. `CudaDevice::callables()` passes the input on.
* **Each pipeline links them** after the entry's program, the miss program and the two hit groups,
  with a record of the table for each, in the order given. Its stack allows a callable one call
  deep. A function a module calls is found in another module when the pipeline is linked, as OSL's
  groups call its operations and the services. Each module keeps itself in the pipeline by a
  callable of its own, as OSL's operations do by `__direct_callable__dummy_shadeops`.
* **The callables change between launches.** The library lets every pipeline of every module it
  loaded go, under the launch lock, and each is linked again at its next launch. A module whose
  text the GPU holds is not compiled again. One that does not compile, or a callable no module
  defines, is refused and leaves the callables as they were.
* **The tests:** the CUDA suite's new `CallablesTest.cxx` links two modules of PTX that nvcc
  compiles from `CallablesKernel.cxx` and `OneKernel.cxx`, through the new CMake function
  `v3d_moya_cuda_ptx`. One callable calls a function the other module defines. The cases run each
  callable by its place, and link a pipeline again when the callables change order. They keep
  the callables when a module does not compile or a callable is missing, and run a program once
  the callables are taken away. The suite skips here, since no NVIDIA GPU is present, so the cases
  have not run, and failsfirst.ts, whose tree has no CUDA, cannot show them failing. clang-tidy
  was run by hand over the library's changed files and the new cases from `E:\v3d-osl\cuda`,
  and is clean.

**The groups placed in a device's memory, done on 2026-12-11:**

* **`osl::DeviceGroups` places a render's groups** as `kernel::osl::Groups`, in a device's
  memory: the tables `osl::Callables` gives, and the scene the services read. It holds the
  camera, the pixel aspect, the coordinate systems, the instances' names, the primvars' names and
  the render's labels, each by its hash, and the surfaces the device shades. `label()` replaces
  the labels.
* **A name is hashed as OSL hashes it.** moya_osl's table is of version 15, whose `hash` gives
  OSL's hash of a string, and `osl::Library::hash()` calls it. libmoya does not link OSL, so it
  has no hash of its own.
* **The tests:** `OptixTest.cxx` finds the hash `hash()` gives of `lamp` in the PTX of a group of
  `globals.osl`, which names that space, and gives an empty name 0. It places the groups of a
  scene of two coordinate systems, one still and one moving, and two instances, on the CPU device,
  and reads each table and each name back through `groups()`. Labels given again replace the
  first.
* **failsfirst.ts** does not see `OptixTest.cxx`, whose tree builds without OSL. By hand in
  `E:\v3d-osl\cuda`, the hash's case fails with moya_osl's hash moved by one, and the placing
  case fails with labels left unplaced.

**The host gives the CUDA device its groups, done on 2026-12-11:**

* **`osl::GpuGroups`** keeps a render's groups for a CUDA GPU from build to build. Each build
  makes them again through one shading system for OptiX, keeping what the build before made.
  It links them through a function it is given, and places them through `osl::DeviceGroups`.
  A link that fails places nothing, and a build of no groups takes the callables away.
  `osl::Callables::input()` lays out the modules: the services', the operations' and each
  group's. The callables are the services' two, the groups', then the operations'
  `__direct_callable__dummy_shadeops`.
* **The builder keeps one on the CUDA device**, linked through `CudaDevice::callables()`.
  `Work::paths()` now takes a `Work::OslGroups` of the CPU's groups and the GPU's, which
  `Builder::oslGroups()` gives. `GpuWork` points the access at the GPU's, which HIP never has.
* **The log names each material with a group the GPU does not run**, with the group and why, and
  `Built::withoutOsl` names it. HIP's message is as before. Materials.md states both.
* **The tests:** `OptixTest.cxx` builds a scene's groups through `GpuGroups` on the CPU device,
  with a link that keeps what it is given. It checks the modules and callables in order, that
  the operations' module defines the callable named, the group not made, the tables placed and
  labelled, and a second build keeping the first one's group. A link that fails places nothing,
  and a build of no groups links an empty input. The builder's path on CUDA has not run, since no
  NVIDIA GPU is here.
* **failsfirst.ts** does not see `OptixTest.cxx`, whose tree builds without OSL. By hand in
  `E:\v3d-osl\cuda`, the case fails with the build before ignored, and with a failed link
  ignored.

**Textures read the pool of pages, done on 2026-12-11:**

* **The pool's reader is the kernel's.** `kernel::texture::Pages` holds the catalog, the page
  table, the pool, the requests and the missed flag, and reads a texel, as
  `gpu::stages::Textures` did. The access derives from it and adds the groups. The owner chose
  this over handing the services an untyped pointer or a callable of the stages' module.
* **One lookup on both devices.** `kernel/osl/Texture.h` holds `kernel::osl::Lookup`, which
  `library::Lookup` now names, and `textureAt()`, `tileOf()` and `infoTexture()`. The CPU's
  `osl::Services` calls them through the cache, and the CUDA services' `rs_texture()` and
  `rs_get_texture_info()` through the point's pages, which `kernel::osl::State::textures` names
  and `shade()` sets. moya_osl's `internal/Lookups.h` turns OSL's options into a lookup, writes
  its result and answers `gettextureinfo()` by hash, for the CPU's renderer and the services
  alike. A page missing marks the item missed, as any lookup's does.
* **The scene holds the files.** `kernel::osl::Scene` holds each file by its name's hash with its
  image, the first that reads it as a colour in its own space, and each texture's channels.
  `DeviceGroups` and `GpuGroups::build()` take the textures and images, which the builder gives.
* **Clang leaves some of `<cmath>` undefined.** The float overloads of `std::fmax`, `std::fmin`
  and `std::log2` that the lookup called are functions the services' PTX calls and never defines,
  so `kernel/Float.h` gives `largerOf()`, `smallerOf()` and `log2Of()`, which `Lookup.h` calls.
* **The tests:** `OslStateTest.cxx` finds files and channels in a scene, and reads a resident
  texture through `textureAt()`: the closest texel, each wrap, a UDIM tile found and not, and
  `infoTexture()` with and without a coordinate. `OptixTest.cxx` places the files of four images,
  one a data image and one a file named twice, and every texture's channels, and none without
  textures. The services' case checks the new calls resolve. The OSL suite's texture cases hold
  the CPU's reads, now through the kernel. No lookup has run on an NVIDIA GPU. The HIP suite,
  which runs on this machine's GPU, reads its lookups through the moved `Pages` and passes.
* **failsfirst.ts** on the commit: the four new cases of `OslStateTest.cxx` fail to build on the
  base, which has no `kernel/osl/Texture.h` and no files in its scene. `OptixTest.cxx` is not in
  its tree, which builds without OSL. By hand in `E:\v3d-osl\cuda`, the placing case fails with
  the files left unplaced. The services' case failed on the undefined float overloads of `fmax`,
  `fmin` and `log2` before `Float.h` gave the kernel's own.

**A material of OSL closures makes a light on the CUDA device, done on 2026-12-11:**

* **The host shades the lights through the groups the GPU runs.** `osl::GpuGroups::runs()`
  gives each group of the last build as the CPU made it, with null for each the GPU's tables
  give no callable, a displacement's among them. On a device that is not its own host, the
  builder makes an `osl::Groups` of these over the host's own surfaces, and the lights' shading
  runs it. A trace there meets nothing, as on the GPU. The labels reach it as they reach the
  others. HIP has no `GpuGroups`, so it makes none and its lights are as before. Lights.md and
  Materials.md state the rule.
* **The tests:** `OptixTest.cxx`'s case of `GpuGroups` adds a displacement's group. It checks
  that `runs()` holds the group the GPU runs, and null for the one not made and the
  displacement's. It holds none before a build, after a release and after a failed link. The
  builder's path on CUDA has not run, since no NVIDIA GPU is here.
* **failsfirst.ts** has no case to find: the commit adds checks to a case of `OptixTest.cxx`,
  which is not in its tree. By hand in `E:\v3d-osl\cuda`, the case fails with `runs()` keeping
  every group the CPU made.

**What waits for an NVIDIA GPU:** every case of the CUDA suite, the builder's path on CUDA, and
the OSL reference renders held to the CPU's. They run once
[MoyaOptix's step 1](../MoyaOptix.md#step-1--the-toolchain-and-a-gpu-to-run-on) chooses a GPU.

### Step 22 — OSL against MaterialX

* **MaterialX's own OSL implementations** of the program's nodes, compiled by `LibsToOso`, give
  the same values as moya's program at the same points, within a tolerance each node states.
* **Reference renders**: OSL scenes with committed EXRs, held statistically as the others are,
  and each against its MaterialX twin. Each is written in USD too, and `StagesTest.cxx` holds it
  to its RIB file, as `materials-osl` is held.
* **A whole MaterialX surface written in OSL**, such as OpenPBR from MaterialX's OSL generator,
  renders as its document does, within the tolerance. Step 12 checked OpenPBR's opaque base
  alone.

**Tests:** the node comparison and the references, with `failsfirst.ts` run on them.

**MaterialX's OSL of each node, done on 2026-12-11:**

* **The suite writes MaterialX's OSL itself, as `LibsToOso` writes it.** vcpkg's port of
  MaterialX cannot build `LibsToOso`: only MaterialX's `MATERIALX_BUILD_OSOS` builds it, and an
  overlay port of MaterialX would build MaterialX and USD again in every tree. As the owner chose,
  the manifest's `osl` feature turns on MaterialX's `osl-generator`, and the OSL suite writes a
  shader of each node definition through `OslShaderGenerator`, with `LibsToOso`'s options. moya
  compiles each in memory, as it compiles any `.osl`. Nothing ships.
* **Every node the program compiles agrees with MaterialX's OSL.** The new
  `osl/NodeTest.cxx` compares every definition that MaterialX implements in OSL and moya's program
  compiles with no report: 628 of them, each at six points of inputs, positive, of either sign and
  zero. The nodes of MaterialX's geometric group, and those of a file name or a closure, are left
  out. Each float agrees within 1e-4 of the larger of 1 and OSL's value, since OSL is built with
  its fast math, which OptiX needs. blackbody agrees within 1e-3, since OSL reads it from a table,
  and range within 5e-4.
* **`transformmatrix` of a `vector3` by a `matrix44` is the one difference kept.** MaterialX's OSL
  transforms the vector as a direction, and its GLSL and MDL as a point, as moya's program does.
  The case checks that it still differs.
* **What the comparison found, and moya now does:**
  * **A shader's colours are in ACEScg.** moya set no `colorspace`, so OSL's `blackbody()`,
    `luminance()` and `transformc()` worked in Rec. 709. blackbody lay 30% from the program.
  * **The program's functions give what OSL's give outside their domains**, where they gave an
    infinity or a NaN. A division by zero gives zero, in modulo, remap and unpremult too. A power,
    a logarithm, a square root, an arc sine and an arc cosine are OIIO's safe forms, which OSL
    calls. Materials.md states both rules.
  * **clamp and smoothstep differ only where the low is above the high**, which MaterialX does not
    define. OSL's `clamp()` gives the low there and the program the high, and OSL's
    `smoothstep()` tests the low first. The case gives a low below its high, and range's output
    range too, since range clamps to it.
* **The tests:** the OSL suite's `NodeTest.cxx`, and `ProgramTest.cxx`'s new case of the
  functions outside their domains. Patterns.md says how the nodes are checked. On the commit,
  failsfirst.ts reports that ProgramTest's case fails on the base. Run with `--build` naming the
  OSL tree, it reports that NodeTest's case fails there too.

**The reference renders, done on 2026-12-11:**

* **Two scenes of OSL shaders, each with a committed EXR.** `osl-patterns` feeds OpenPBR from
  OSL patterns: a checkered floor, bands of a sine, a noise that gives a colour and a roughness,
  and rings fed by MaterialX's `position` that feed MaterialX's `mix`. `osl-surfaces` makes
  surfaces of OSL closures: a conductor, a glass, a dielectric layered over Oren-Nayar, a sheen
  layered over Oren-Nayar, and a sum of a generalized Schlick and a Burley diffuse, on a Burley
  floor. The shaders are in `moya/tests/data/osl/`.
* **The OSL suite holds them.** Only a build with OSL renders them, so they are not path scenes.
  The new `osl/ReferenceTest.cxx` holds each to its committed render by the path scenes'
  comparison, which `References.h` now gives for any list of scenes, and holds that each fails
  it with its OSL shaders left out.
* **Each twin draws the same samples, so the comparison is tight.** `<scene>-twin.rib` writes
  each pattern in MaterialX's nodes, and each surface in `osl-surfaces-twin.mtlx` as the BSDF
  nodes whose OSL in MaterialX calls the same closures. Every pixel's red, green and blue lie
  within 10⁻⁴ of the scene's render, times the larger of 1 and its value. The two lie about
  10⁻⁵ apart. The comparison of luminance alone missed a twin's glaze of another hue, and this
  one fails it.
* **Each scene is written in USD**, and `StagesTest.cxx` holds it to its RIB file among the
  materials stages.
* **What is left of the step** is a whole MaterialX surface written in OSL.
* **The tests:** `osl/ReferenceTest.cxx`'s three cases, and the stages case's two new stages.
  RunningAndTesting.md, Patterns.md and Materials.md say how the scenes are held. The change
  adds no code, so the cases pass on the base. Scaling the albedo moya_osl gives MaterialX's
  diffuse and sheen closures fails the first two, and swapping its red and blue fails the twin's
  alone. The third holds the scenes themselves, as its reason says.

**A whole MaterialX surface written in OSL, done on 2026-12-12:**

* **OpenPBR from MaterialX's OSL generator renders as its document does.** The OSL suite's new
  `osl/SurfaceTest.cxx` writes `open_pbr_surface` through `OslShaderGenerator` with
  `oslConnectCiWrapper` on, so the shader sets `Ci`, and renders a sphere of it under a dome
  beside OpenPBR's document, for sixteen sets of inputs. NodeTest's generator moved to
  `osl/Generated.h`, which both use. The sphere is a mesh, which `Tracing.h` now gives, so that
  its emission makes a light.
* **Most lobes draw the same samples.** Eleven sets agree within 0.5% in each channel's mean,
  most within 10⁻⁵. They are the defaults, a coloured base, a rough diffuse base, a metal,
  anisotropy, fuzz, a thin film, emission, half opacity, a coat that does not darken and a
  transmission that reflects nothing.
* **Three differences are MaterialX's graph's, and the case states each.** A coat agrees within
  2%, since the graph darkens the base by an albedo it estimates from the base colour. A
  subsurface agrees within 5%, since MaterialX's `subsurface_bsdf` has no surface of its own, so
  its walk enters by a diffuse lobe, where OpenPBR's enters by its rough dielectric and goes
  deeper. Glass is more than 5% darker, and the case checks that it still is. MaterialX's
  specification weighs what a `dielectric_bsdf` that transmits alone transmits by one less its
  Fresnel factor, as OSL's BSDL does. OpenPBR's graph lays a reflection over it that takes its
  albedo too. moya follows the specification, which MaterialX's GLSL does not.
* **What the comparison found, and moya now does, as the owner chose:**
  * **OSL's `subsurface_bssrdf` and a document's `subsurface_bsdf` walk.** Each is a new
    `Subsurface` node, of its colour, its radius as the mean free path in each channel and its
    anisotropy. It is a white diffuse lobe through the surface that walks the medium
    `volume::openpbr::walkedOf()` gives those, as OpenPBR's subsurface walks, and the path holds
    the medium it took where it entered. The walk leaves by `Flattened::walk()`, a white diffuse
    lobe of weight one. On a thin wall the node reflects its colour. A flattened or closured
    material that may give one subsurfaces and encloses, and moya_osl asks OSL whether a group
    needs `subsurface_bssrdf`. moya_osl's table is of version 16. Before, the closure was a
    diffuse reflection, 12% from the document.
  * **A specular reflection under a thin film covers by its film**, as OpenPBR's layering lets
    through what the film does not reflect. It covered by the bare reflection, 1% from the
    document.
* **The tests:** `osl/SurfaceTest.cxx`'s case. `FlattenedTest.cxx` gains three cases, of the
  subsurface node, the walk's lobe and a filmed reflection's cover. `MaterialTreeTest.cxx` gains
  two, of a document's subsurface node and a sphere of it against
  OpenPBR's subsurface. Materials.md, Integrator.md and Volumes.md state the rules.

### Step 23 — CI, the Flatpak and the install

* **CI builds OSL** on Windows and Linux, in a job the cache can hold, as
  [CiWorkflows](../CiWorkflows.md) sizes it.
* **The Flatpak and the installer** ship OSL's libraries, LLVM's and OpenImageIO's, and `oslc`
  if the build record ships it.
* **The licences** of OSL, LLVM and OpenImageIO are installed with them.

**Windows CI and the release's OSL, done on 2026-12-12, not yet run in CI:**

* **The cache holds OSL for one Windows job, in Release alone, as the owner chose.** vcpkg's
  LLVM archive is 3.93 GB of Debug and Release: 1.86 GB of Debug libraries, 1.23 GB of Release
  ones and 0.63 GB of its tools. The cache held 6.64 GB of its 10 on 2026-12-12, and a user's
  repository on the Free plan cannot buy more. The new preset `ci-osl` builds moya alone in
  Release, with `V3D_MOYA_OSL`, on vcpkg's `x64-windows-release` triplet for target and host.
  Built so here, LLVM took 45 minutes and its archive is 1.93 GB, and every archive the install
  uses is 2.53 GB. The cache then holds about 9.2 GB.
* **`osl.yml` runs on every pull request.** Its `windows-packages` job builds the packages when
  the cache lacks them, in up to 330 minutes, and saves them under `vcpkg-osl-`. The triplet is
  hashed into every package's ABI, so the entry has no base. Its `windows` job restores them,
  builds moya and runs every suite the tree builds, and fails if OSL's suite was not built.
  OSL's own CI, Cycles and appleseed take a prebuilt LLVM instead. That would test another LLVM
  than the release ships.
* **A release's Release build ships OSL.** A release restores no cache, and LLVM built cold
  takes most of a hosted job's six hours. ctest's new `release-packages` job, which runs only on
  a cold run, installs the Release build's packages: the manifest's default features and `osl`,
  on `x64-windows-release`, as the full tree's configure asks for them. It hands their archives
  to the Release build as an artifact, and that build configures with OSL on the same triplet.
  It then checks that the install holds `moya_osl`, `oslc`, `oslinfo` and `stdosl.h`, and that
  the installed moya renders `osl-surfaces.rib`. A pull request's Release build has no OSL.
  GitHub's `needs` holds the whole matrix, so on a cold run ctest's other jobs wait too. A runner
  of another toolset than the packages job's builds every package itself, and says so.
* **The licences on Windows needed nothing.** `scripts/notices.ts` writes the copyright file of
  every package the install holds into `NOTICES.txt`, LLVM's, OSL's and OpenImageIO's among them.
* **What a run must show:** the free space each packages job prints before its install, against
  LLVM's build tree, and each job's time, recorded here and in CI.md.
* **The tests:** the `ci-osl` configuration, built here, and its 23 suites, which pass, OSL's
  among them, in its first Release build. The change adds no case. CI.md says what runs.

**The Flatpak, done on 2026-12-13, built here and not yet run in CI:**

* **The Flatpak builds OSL against the SDK's `llvm23` extension**, as the owner chose. Flathub
  has it for the 26.08 runtime, and it held LLVM 23.1.7 on 2026-12-13, where vcpkg's baseline
  builds 23.1.5. The extension's LLVM is shared. A module copies `libLLVM.so.23.1` and
  `libclang-cpp.so.23.1` into `/app/lib`, since the runtime has no LLVM, and installs LLVM's
  licence, which flatpak-builder installs only from a module's sources. A glob of `libLLVM*`
  also took `libLLVMTableGen`, so the copy names the two.
* **OpenImageIO, OSL, pugixml and robin-map are modules**, at the archives vcpkg's ports take,
  whose SHA-512s match theirs. OpenImageIO uses every optional package it finds, so each one the
  runtime or a module holds is turned off by name. Its configure found the runtime's libtiff,
  libjpeg-turbo and libpng, and the modules' OpenEXR, OpenColorIO, openjph and libdeflate, as
  vcpkg's build does. OSL takes the port's options and patch, and the SDK's flex, bison and Python.
* **moya's CMake finds OSL's tools and headers by OSL's package**, not by vcpkg's layout. It runs
  the `OSL::oslc` and `OSL::oslinfo` executables the package names, in Release where the package
  gives one, and finds the standard headers in `share/OSL/shaders` below the prefix that holds
  OSL's headers. vcpkg puts OSL's package in `share/OSL` and its tools in `tools/`, where OSL's
  own install puts them in `lib/cmake/OSL` and `bin/`. Both OSL trees here configure to the same
  paths they had.
* **The Flatpak's copies of `oslc`, `oslinfo` and the headers are moya's**, beside it in
  `/app/lib/vertical3d` as on Windows. The OSL module's own in `/app/bin` and `/app/share/OSL` are
  removed.
* **flatpak.yml checks OSL on every pull request.** Its job checks that the build holds
  `moya_osl.so`, `oslc`, `oslinfo` and `osl/stdosl.h`, and renders `osl-surfaces.rib` from the
  tree's suite through the build. Its module cache's key includes the OSL port, whose patch the
  module applies.
* **Built here** cold in Flathub's image under Docker, as Releasing.md shows, with eight jobs:
  with sixteen, OpenUSD's compiler ran out of the VM's 31 GB. The tree configured with
  `V3D_MOYA_OSL` on. `osl-surfaces.rib` rendered through the build to within 3.6e-7 in every
  channel of the committed EXR, which its reference case holds fails without its shaders. The
  Flatpak's `oslc` compiled `matte.osl` against its own headers.
* **What a run must show:** flatpak.yml's time with its cache missed and hit, against its 240
  minutes, recorded here and in CI.md.
* **The tests:** the Flatpak's build and its renders, above, and moya's OSL suite in the Debug
  OSL tree, which passes with the change. The change adds no case.

**What the runs showed, read on 2026-12-13:**

* **osl.yml's first run, on `30f6d3b7`, passed cold.** Its `windows-packages` job built every
  package in 3 hours 46 minutes of its 330, LLVM in 1.9 hours of them. Before its install the
  drive vcpkg builds on, D:, had 146.9 GB free, and C: had 29.7 GB. Its `windows` job took 27
  minutes. The next run, on `5ab3534a`, restored the packages in 3 minutes, and its `windows` job
  took 25.
* **flatpak.yml's first run with OSL, on `5ab3534a`, built and then failed its check.** Its module
  cache missed, since its key holds the OSL port, and its job took 1 hour 55 minutes of its 240.
  The Flatpak held every OSL file, and moya rendered `osl-surfaces.rib`, but could not write the
  picture into the checkout: "Permission denied". The container runs as root, and the checkout
  is the runner's user's. Root inside flatpak's sandbox cannot write a directory it does not own.
  The step now has moya write to a directory it makes and opens to every user. The build here
  under Docker wrote its picture with no such failure. The change runs at the next pull
  request's run.

### Step 24 — Speed

* **`moya_bench` times an OSL room** beside the same room in MaterialX, on each instruction set,
  and the time to build each group.
* **Baseline.md** records the figures and the run.

**Done on 2026-12-13:**

* **The OSL room is the lit room in OSL.** Its floor is OpenPBR, fed by one OSL pattern that gives
  its base colour, two colours mixed by a noise of the position, and its specular roughness from
  the same noise. Its walls are an OSL surface of closures, a rough dielectric's reflection
  layered over Oren-Nayar's diffuse. These are `mottled` and `glazed`, which step 22's twins hold
  to MaterialX within 10⁻⁴. Its twin writes the same in MaterialX's nodes, as those twins do. The
  benchmark writes the sources, compiles each to an `.oso`, and the room reads the `.oso` files.
  moya reads an `.oso` beside a source only when the `.oso` is newer by a whole second.
* **A first table times the integrator over both rooms** at each instruction set, as the lit
  room's table does. **A second gives each material's compile time**, which for an OSL material
  holds building its group and LLVM's compile, and each OSL shader's compile from its source.
  Both are printed only in a build with OSL, and a build without OSL says that it times no OSL
  room.
* **What the run found.** The OSL room renders within a fifth of its twin's rate, faster in one run
  and slower in another, so no difference shows through the load on the machine. Its programs
  take the same share, about a fifteenth. An OSL material compiles in 14 to 27 ms and its twin in
  under 1 ms, and each shader takes about 6 ms more from its source.
* **The run was not on an idle machine.** Other programs held about two fifths of the processor.
  Baseline.md gives the OSL room's rate as a share of its twin's in two runs, and the lit room of
  each run, rather than rates to compare with its other tables.
* **The tests:** the OSL suite's new `osl/BenchTest.cxx` runs the short pass and checks both
  rooms' rows and every material's compile time. With the bench's OSL tables left out, it fails.
  Traversal.md, Testing.md, RunningAndTesting.md and the offline README say what the benchmark
  times.

### Step 25 — The documents

* **Materials.md, Patterns.md, Textures.md and Devices.md** read as a whole with OSL in them, and a
  new page says how OSL runs, if Materials.md cannot hold it.
* **The moya manual** says how to write, compile and use an OSL shader from RIB and USD.
* **Build.md, Dependencies.md, Testing.md and CI.md** say what OSL adds.
* **The roadmap's section 13** is done, or says what waits for an NVIDIA GPU.

**Done on 2026-12-13:**

* **How OSL runs has a page of its own.** A third of Materials.md was OSL, so the new
  `offline/Osl.md` holds `moya_osl`, how a shader is found and read, how a group is made and run,
  what a shader reads, and a group compiled for OptiX with moya's services on the GPU.
  Materials.md keeps how an OSL node joins a network and how closures become the BSDF. Devices.md,
  Textures.md, Scene.md, the offline README and ADR-0285, ADR-0288, ADR-0290 and ADR-0291 point
  at the new page. The README's list of what is not built named OSL shaders as left out, and now
  names what OSL still does not do.
* **The manual's new `Osl.md` says how to write, compile and use a shader**: a pattern and a
  surface, the closures moya renders, what a shader reads, `oslc` from an install with `-I` to
  its headers, RIB and USD, and where OSL runs. Its RIB and USD examples render with the OSL
  build here, with no warning, and differ from a render without their shaders. An `oslc` beside
  the shaders found its headers through vcpkg's layout, which an install does not have, so the
  page gives `-I`. The page replaces the section of Materials.md that said only the CPU runs OSL.
* **Testing.md lists moya's optional suites**, `moya_osl` among them. Build.md, Dependencies.md
  and CI.md said what OSL adds already. CI.md gains the OSL jobs' times from their runs.
* **The roadmap's section 13 is done on the CPU.** The OSL reference renders on an NVIDIA GPU
  join [MoyaOptix's step 15](../MoyaOptix.md#step-15--the-gpu-against-the-cpu), which holds the
  CUDA device's renders against the CPU's.
* **The tests:** the change is documents alone, and adds no case.

## Outcome

Closed on 2026-12-13. A material's network may hold nodes written in Open Shading Language beside
its MaterialX nodes, and each may feed the other. OSL is built from an overlay port, off by
default, and moya loads it at run time through `moya_osl`. OSL nodes run as groups inside the
node program, one point at a time on the CPU. A shader's closures flatten into moya's closure
list, and give light, media and a walk below the surface. Its labels name events in a light path
expression. OSL reads textures through moya's cache, and the scene through moya's services. RIB
and USD name OSL shaders, and a session takes edits to them. The HIP device renders a material
without its OSL and says so. The CUDA device's groups are compiled for OptiX. Every OSL reference
scene renders within 10⁻⁴ of its twin in MaterialX. A release ships OSL on Windows and in the
Flatpak.

* **What turned out differently.** OSL's operations are LLVM bitcode in every build, since its
  OptiX support needs them, and ADR-0293 amends ADR-0284 for it. Four records the draft did not
  foresee were made: a group is never folded, a texture is read as colour in its file's space, OSL
  reads only textures made before the render, and the bitcode. CI builds OSL in Release alone, since vcpkg's LLVM of both configurations does not fit
  the cache beside the rest. The Flatpak builds OSL against the SDK's LLVM rather than its own.
  How OSL runs needed a page of its own, `offline/Osl.md`.
* **What was left open.** The OSL reference renders on an NVIDIA GPU are cases still to write, in
  [MoyaOptix's step 15](../MoyaOptix.md#step-15--the-gpu-against-the-cpu), and nothing OSL compiles
  for OptiX has run on a GPU. TODO.md holds a glass of OSL closures with no medium closure, which
  encloses no medium. What OSL leaves out by design is in Osl.md and the manual's Osl.md.
