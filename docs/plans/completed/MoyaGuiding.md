# Moya Guiding — Path Guiding, Caustics and Dispersion

Drafted 2026-12-13 against `3b21e096`. This plan takes up section 14 of
[the moya rebuild roadmap](../../roadmap/MoyaRebuild.md). When it closes, moya learns where light
comes from while it renders, and samples directions from what it learned on surfaces and in
volumes. A caustic cast through glass onto a diffuse surface is found by manifold next event
estimation, from every kind of light, a point light included. A dielectric's index of refraction
may vary with wavelength, so glass splits white light into colours. RIB and USD name each of
these, the session takes edits to them, and every device gives one picture on every run.

The rebuild's decisions are ADR-0186 to ADR-0194, and the decisions of its plans are ADR-0195 to
ADR-0296, all accepted. This plan follows six of them:

* [ADR-0187](../../adr/offline/0187-offline-moya-owns-its-algorithms-libraries-own-formats.md):
  moya implements its own algorithms, and uses reference libraries for formats, OpenSubdiv and
  OIDN. The roadmap names Open PGL, which is an algorithm, so whose guiding moya runs is a record.
* [ADR-0189](../../adr/offline/0189-offline-light-is-carried-as-sampled-spectra.md): light is
  carried as four sampled wavelengths. A surface that refracts each wavelength its own way cannot
  send four wavelengths in one direction.
* [ADR-0191](../../adr/offline/0191-offline-one-c-kernel-source-for-every-device.md) and
  [ADR-0192](../../adr/offline/0192-offline-path-stages-run-fused-on-the-cpu-queued-on-the-gpu.md):
  one kernel source for every device, its stages fused on the CPU and queued on a GPU. MNEE and
  dispersion are kernel code. Open PGL runs only on the CPU.
* [ADR-0194](../../adr/offline/0194-offline-stateless-samples-one-picture-per-device.md): samples
  are stateless, and each device gives one picture on every run. A field trained from earlier
  samples is state, so this record is the one guiding must meet.
* [ADR-0244](../../adr/offline/0244-offline-media-are-tracked-by-null-scattering-with-spectral-mis.md):
  media are tracked by null scattering with spectral MIS over the four wavelengths. A path whose
  wavelengths a dispersive surface splits changes what that MIS weighs.

The plan keeps the roadmap's three items, with five changes:

* **Open PGL has no port and no GPU device.** vcpkg has no `openpgl` port, and Open PGL's only
  devices are the CPU's. Its README says GPU back ends are planned, and a work-in-progress branch
  ports it to CUDA, but nothing is released. Cycles, Karma and V-Ray guide on the CPU alone. What
  builds here, and whether its field is the same on every run, is measured first.
  [Step 1](#step-1--open-pgl-built-and-run-here).
* **A trained field is state that ADR-0194 rules out.** moya promises the same picture on any
  thread count, however samples are split into passes, after a checkpoint is resumed, and after a
  session is edited. A field updated between passes breaks each promise unless a record says how
  it holds. [Step 3](#step-3--the-record-a-trained-field-and-one-picture-on-every-run).
* **MNEE needs a surface's derivatives, which the shading point does not hold.** Hanika's method
  walks a seed path across the glass by Newton's method, which needs how the position and the
  normal change across the surface. The shading point holds neither.
  [Step 15](#step-15--a-surfaces-derivatives).
* **Point lights and zero-angle distant lights cast no caustic today.** A path finds a light by
  sampling it or by hitting it. Glass is opaque to a shadow ray, and a delta light cannot be hit,
  so a caustic from one is missing, not noisy. MNEE is the first way moya has to render one.
* **Dispersion is read and refused today.** `transmission_dispersion_scale` and
  `transmission_dispersion_abbe_number` reach OpenPBR's parameters, and compiling a material
  reports a scale other than zero as not rendered. [Step 9](#step-9--dispersion) renders it.

## What the survey found

The tree was read at `3b21e096`. The facts about Open PGL and other renderers were read from
their own sources on 2026-12-13.

**The tree:**

* **The integrator's stages are one source on every device.** `kernel/integrate/Paths.h` fuses
  them on the CPU: `trace()` switches over the stages, and `bounce()` builds the BSDF, adds
  emission, runs NEE through `direct()` and scatters through `scatter()`. A GPU runs the same
  functions as the stages of `device/gpu/stages/Stages.h`, over the path state laid out one array
  for each field.
* **The path state keeps no history.** `MOYA_PATH_FIELDS` holds the ray, throughput, radiance,
  wavelengths, bounce counts, the last scatter's density for MIS and the stack of media. Nothing
  keeps the vertices a path passed through, which a training sample needs.
* **BSDF sampling is one-sample MIS over closures.** `Bsdf::sample()` picks a closure by its
  albedo and returns that closure's value and density. `Bsdf::evaluate()` and `Bsdf::density()`
  over the whole list exist, and `scatter()` does not use them. NEE weighs each closure's density
  against the light's in `lit()`, and a BSDF sample that meets a light is weighed in `metShare()`.
* **Each bounce takes seven draws** of ZSobol, `kBounceDraws` in `sample/Dimensions.h`. Adding a
  draw moves every later dimension and changes every picture.
* **No state crosses a pass.** Adaptive sampling stops a pixel by comparing two halves of its
  samples between passes, and the light tree is built from the scene alone. A pass is 16 samples.
  An interactive session renders coarse passes it throws away, then passes of 1, 1, 2, 4 and 8
  samples, then 16. A checkpoint resumes to the same bytes, and an edited session ends with the
  bytes a fresh render of the scene gives.
* **A volume scatters in `scatterAt()`** in `media/Tracking.h`, through a mixture of up to two
  Henyey-Greenstein lobes in `volume/Coefficients.h`. NEE in a medium weighs the phase function's
  density in `directInMedium()`.
* **Glass blocks every shadow ray.** `passing()` lets a shadow ray through a cut-out of
  `geometry_opacity` and through the boundaries of nested media, and stops at any other surface.
  A caustic comes only from a BSDF sample that meets a light with area, at full weight after a
  singular bounce. Nothing in the kernel names a caustic, a manifold or guiding.
* **The shading point has no derivatives of position or normal.** It holds the position, the
  geometric and shading normals, a frame, the barycentric weights and the primitive.
  `Surfaces::textureDerivatives()` gives the position's derivatives in texture space, and
  `Surfaces::curvature()` a mean curvature from the corner normals for ray cones. A subdivision
  surface is diced into triangles on the host, with the limit surface's normals at its vertices,
  so the kernel sees triangles with interpolated normals. Curves have their Bézier derivatives.
* **The index of refraction is one `float` per closure**, `Closure::ior`, shared by the four
  wavelengths. OpenPBR's specular index, the medium's outside index and OSL's `dielectric_bsdf`
  all give one value. Nothing zeroes a secondary wavelength.
* **Thin film already varies by wavelength.** `reflectance/ThinFilm.h` computes Airy's phase for
  each of the four wavelengths, and for three fixed wavelengths in the RGB build, `MOYA_RGB`,
  which carries no wavelengths. Spectra.md says kernel code never reads a wavelength itself.
* **Kernel code cannot include a library.** `scripts/kernel.ts` allows only kernel headers, glm,
  NanoVDB and a few standard headers. The CPU's libraries, `moya_cpu_sse42`, `moya_cpu_avx2` and
  `moya_cpu_avx512`, reach the host through functions given by address, as `cpu::Textures` reaches
  the texture cache and OSL. A GPU has no such path.
* **Options are declared once**, in `scene/Kinds.cxx`, and mapped into `kernel::integrate::Settings`
  by `settingsOf()`. RIB reads an allow-list of `Option "trace"` and `Option "moya"`, and RIB has
  no `Integrator` request. The Hydra delegate reads any option as `moya:<name>` on the render
  settings prim.
* **One reference holds a caustic moya cannot render.** `volumes-glass.rib` is a glass ball of
  water lit by a dome and a zero-angle distant light. The benchmark's mixed room has a rough
  glass ball and a caustic expression, `C.*<TG>.*L`.
* **vcpkg's baseline has `embree` 4.4.1 and `tbb`, and no `openpgl`.** `ports/` holds no
  `openpgl` either. TBB is in moya's manifest already.
* **The next record is ADR-0297.** The newest is ADR-0296, in `adr/scene`.

**Open PGL, as of 2026-12-13:**

* **The release is 0.7.1**, of 2025-07-31, under Apache 2.0. Its `devel` branch is 0.8.0, still
  committed to, which adds guiding of the chance to scatter in a volume and an image-space
  guiding buffer. The README calls it pre-1.0 and its API still in flux.
* **It needs TBB**, and OIDN only for the image-space buffer. It dropped Embree in 0.4.0 and
  OpenMP in 0.5.0. It builds with CMake under MSVC, Clang and GCC, for SSE, AVX, AVX2, AVX-512 and
  NEON, and is found by `find_package(openpgl)`.
* **The API** is a `Device`, a `Field` updated from a `SampleStorage` once each iteration, and a
  `SurfaceSamplingDistribution` and `VolumeSamplingDistribution` made at a point, which sample a
  direction and give its density. A `SampleStorage` takes samples from many threads at once.
* **The field is a kd-tree over space**, with a parallax-aware von Mises-Fisher mixture, a plain
  one or a quadtree over directions in each leaf. On a surface it may sample the product with the
  cosine, and in a volume with one Henyey-Greenstein lobe.
* **`FieldConfig::Init(..., deterministic = true)`** makes an update of the field the same on
  every run. 0.7.1 fixes integer robustness in that mode.
* **A training sample's weight is one float**, and its radiance caches are RGB. Open PGL has no
  spectra.
* **Guided Russian roulette is experimental** in 0.7.0, through radiance caches and the
  image-space buffer.

**Other renderers:**

* **Cycles guides through Open PGL on the CPU alone**, surfaces since 3.4 and glossy surfaces
  since 4.0. Guiding is off by default, and deterministic guiding on. Its other options choose
  the directional distribution, and sample the guided direction by MIS, RIS or roughness. A
  probability for surfaces and one for volumes are each 0.5. The field trains on 128 samples and
  is then frozen. While training, it adds at most 4 samples to an update, and updates
  once 1024 samples are stored. A reset of the render resets the field. It converts its spectrum
  to RGB before recording a sample.
* **Karma guides indirect light on the CPU alone. V-Ray guides on the CPU alone**, trained from
  its light cache, and leaves learning while a progressive render runs to later work.
  **RenderMan's RIS** has its own practical path guiding, after Müller and others, not Open PGL.
  Arnold documents none.
* **Cycles' MNEE renders shadow caustics alone**: light refracted through glass onto a surface,
  not light reflected. It needs a light, a caster and a receiver each marked, smooth normals on
  the caster, and ignores bump and normal maps. It walks through up to 6 casters and 64 Newton
  iterations. **RenderMan's PxrUnified** has a manifold walk with the same three marks and a
  global switch. **Karma** renders a caustic only from a light and an object each marked. USD has
  no schema for any of the marks.
* **Hanika and others' MNEE (2015)** seeds a path on the straight line from the point to a light
  sample, and walks it across the glass by Newton's method in half-vector space. It finds at most
  one solution, so it is weighed against other strategies by MIS. The normal's derivatives enter
  the walk, so the caster's normals must vary smoothly. Zeltner and others' specular manifold
  sampling (2020) seeds on the glass at random to find every solution, and estimates the
  probability of a solution by further walks.
* **OpenPBR defines dispersion by Cauchy's formula**, n(λ) = A + B/λ². The Abbe number divided
  by the scale gives V_d. With the specular index as n at 587.6 nm, V_d fixes A and B through the
  lines F at 486.1 nm and C at 656.3 nm. A scale of 0 is no dispersion. Standard Surface's
  `transmission_dispersion` is an Abbe number, 0 for none. MaterialX's `pbrlib` has no dispersion,
  so OpenPBR's graph in MaterialX cannot carry it.
* **pbrt-v4 terminates the secondary wavelengths** at a surface whose index varies: their
  densities go to zero and the hero's is divided by their count. Cycles, which is RGB, picks one
  wavelength at the first dispersive hit and weighs its throughput by that wavelength's RGB.
  Cycles turns dispersion off with MNEE on one device only, for a compiler's bug.

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0297 | Whose guiding moya runs, how it is built, and whether it is on by default | [2](#step-2--the-record-whose-guiding-and-the-build) |
| 0298 | How a field trained from earlier samples keeps one picture on every run | [3](#step-3--the-record-a-trained-field-and-one-picture-on-every-run) |
| 0299 | How a guided direction joins the BSDF's sampling and MIS, and the draws it takes | [4](#step-4--the-record-a-guided-direction-beside-the-bsdfs) |
| 0300 | What a GPU does when a render asks for guiding | [5](#step-5--the-record-guiding-on-a-gpu) |
| 0301 | Which caustics MNEE finds, how they are marked, and how they join MIS | [6](#step-6--the-record-which-caustics-mnee-finds) |
| 0302 | What happens to the four wavelengths at a dispersive surface | [7](#step-7--the-record-wavelengths-at-a-dispersive-surface) |

Each record step researches how production renderers make the choice, and the owner chooses
among the options before the record is drafted. A record that a later step shows is not needed is
listed as a number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--open-pgl-built-and-run-here) | Open PGL built and run here | this plan | — | done |
| [2](#step-2--the-record-whose-guiding-and-the-build) | The record: whose guiding, and the build | `docs/adr` | **0297** | done |
| [3](#step-3--the-record-a-trained-field-and-one-picture-on-every-run) | The record: a trained field and one picture on every run | `docs/adr` | **0298** | done |
| [4](#step-4--the-record-a-guided-direction-beside-the-bsdfs) | The record: a guided direction beside the BSDF's | `docs/adr` | **0299** | done |
| [5](#step-5--the-record-guiding-on-a-gpu) | The record: guiding on a GPU | `docs/adr` | **0300** | done |
| [6](#step-6--the-record-which-caustics-mnee-finds) | The record: which caustics MNEE finds | `docs/adr` | **0301** | done |
| [7](#step-7--the-record-wavelengths-at-a-dispersive-surface) | The record: wavelengths at a dispersive surface | `docs/adr` | **0302** | done |
| [8](#step-8--the-sd-tree) | The SD-tree | `moya/libmoya/guide`, `kernel/guide` | 0297 | done |
| [9](#step-9--dispersion) | Dispersion | `moya/libmoya/kernel/bsdf`, `material` | 0189, 0302 | done |
| [10](#step-10--training-samples-from-a-path) | Training samples from a path | `moya/libmoya/kernel/integrate` | 0297, 0298 | done |
| [11](#step-11--the-field-across-passes) | The field across passes | `moya/libmoya/integrate`, `guide` | 0194, 0298 | done |
| [12](#step-12--guided-surfaces-on-the-cpu) | Guided surfaces on the CPU | `moya/libmoya/kernel`, `device/cpu` | 0299, **0303** | done |
| [13](#step-13--guided-volumes-on-the-cpu) | Guided volumes on the CPU | `moya/libmoya/kernel/integrate/media` | 0299 | done |
| [14](#step-14--guiding-on-the-gpus) | Guiding on the GPUs | `moya/libmoya/device/gpu` | 0300 | done |
| [15](#step-15--a-surfaces-derivatives) | A surface's derivatives | `moya/libmoya/kernel/surface` | 0301 | done |
| [16](#step-16--manifold-next-event-estimation) | Manifold next event estimation | `moya/libmoya/kernel/integrate` | 0301 | done |
| [17](#step-17--mnee-on-the-gpus) | MNEE on the GPUs | `moya/libmoya/device/gpu` | 0192, 0301 | done |
| [18](#step-18--light-path-expressions-and-outputs) | Light path expressions and outputs | `moya/libmoya/kernel/lpe` | — | done |
| [19](#step-19--rib-and-usd-name-the-settings) | RIB and USD name the settings | `moya/libmoya/ri`, `moya/hydra` | 0297, 0301 | done |
| [20](#step-20--edits-while-rendering) | Edits while rendering | `moya/libmoya/integrate` | 0298 | done |
| [21](#step-21--reference-renders) | Reference renders | `moya/tests` | 0194 | done |
| [22](#step-22--speed) | Speed | `moya/bench` | — | done |
| [23](#step-23--ci-the-flatpak-and-the-install) | CI, the Flatpak and the install | — | 0297 | not needed |
| [24](#step-24--the-documents) | The documents | `docs` | — | done |

## What blocks what

```
1 Open PGL here ──> 2 ADR whose guiding ──> 8 SD-tree ──> 10 Training samples ──> 11 Field ──> 12 Surfaces ──> 13 Volumes
                    3 ADR trained field ──────────────────────────────────────────┘           │
                    4 ADR guided direction ───────────────────────────────────────────────────┘
                    5 ADR GPU (after 2) ──> 14 Guiding on the GPUs (after 12, 13)
6 ADR MNEE ──> 15 Derivatives ──> 16 MNEE ──> 17 MNEE on the GPUs
7 ADR wavelengths ──> 9 Dispersion
(9, 13, 16) ──> 18 Outputs ──> 19 RIB and USD ──> 20 Edits ──> 21 References ──> 22 Speed ──> 24 Documents
```

Step 1 comes first, because what builds here and whether a field is the same on every run bound
records 2 to 5. Records 3 and 4 need only the survey and step 1, and can run beside record 2.
Record 5 needs record 2, since a guiding moya owns could run in kernel code. Records 6 and 7 need
only the survey, and their halves of the plan run beside guiding: dispersion from step 9, and MNEE
from step 15. Step 10 records what a path passes through, step 11 trains a field from it as
record 3 decides, and steps 12 and 13 sample from the field. Step 14 brings whatever record 5
decides to the GPUs. Step 15 gives MNEE the derivatives its walk needs, and step 17 runs the walk
in the GPUs' stages. Step 18 names the new paths in the outputs, step 19 lets the clients name
the settings, and step 20 checks them against edits. Step 21 holds the whole of it to references,
step 22 measures, and step 24 checks that the documents read as a whole. Step 23 is not needed.
Each step updates its own section of the reference documents as it lands.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Kernel code passes `kernel.ts`. The verify preset
  builds on each step.
* **No picture changes with each of them off.** Every committed reference render in
  `moya/tests/data/` gives the same bytes after every step, on the CPU and on the HIP device, with
  guiding and MNEE off and every dispersion scale 0. The editor's render of a scene gives the bytes
  it gave. Record 4 says where a guided draw goes so that this holds.
* **The suites.** The offline suite, moya's suite, the HIP suite, the delegate's suite, the OSL
  suite and the editor's suite pass. Each step with code adds cases, and `failsfirst.ts` is run on
  the change to show that each new case fails without it.
* **One picture on every run.** A render with guiding, MNEE or dispersion on gives the same
  bytes in every channel when run again. It does so on every instruction set, on 1 thread and on
  many, split into passes of any size, resumed from a checkpoint, and after a session's edits.
* **No bias.** Guiding and MNEE change only how a direction or a light path is found. A render
  with each on agrees with the same render with each off, within the tolerance `film/Compare.h`
  measures, where the render with it off can find the light at all. Dispersion is held to
  Cauchy's formula at known angles.
* **A GPU agrees with the CPU.** The HIP device's renders agree with the CPU's within the same
  tolerance. The CUDA device's are compiled, and their cases wait for the NVIDIA GPU MoyaOptix
  chooses.

---

### Step 1 — Open PGL built and run here

The facts the records rest on, measured and written into this step.

* **What builds.** Build Open PGL 0.7.1 and `devel`'s 0.8.0 with MSVC 14.52 under Ninja, against
  vcpkg's TBB, by a probe overlay port, and with Clang on Linux. Say which ISA options it needs,
  and whether one library serves the CPU device's three instruction sets.
* **What it costs.** The time of a cold install, Debug and Release, and the size of the installed
  tree.
* **One field on every run.** Train a field in deterministic mode from the same samples twice, on
  1 thread and on 16, added from many threads in a different order each time. Say whether the
  fields sample the same directions with the same densities, bit for bit. Say the same for samples
  added in passes of different sizes, which is the split an interactive session makes.
* **The cost of determinism.** Time an update with deterministic mode on and off, at Cycles'
  limit of 4 samples a pixel for each update and without it.
* **Reached from a CPU library.** A function of one of the CPU's libraries, given the host's
  functions by address, makes a surface distribution at a point and samples it, as a texture
  lookup reaches the cache. Say what that costs a sample, beside a BSDF sample.
* **A field saved and read.** Say whether a field can be written to bytes and read again, for a
  checkpoint, and whether the read field samples the same directions.
* **The field's form.** Say whether a trained field's kd-tree and mixtures can be read out of
  Open PGL as plain arrays, so that code of moya's own could sample them on a GPU.
* **The GPU branch.** Read `wip/gpu-port` and say what it runs, on which GPU, and whether it is on
  a release's path.

**Tests:** the step is a probe. Its host and port stay in the scratchpad, and the plan records
what they found.

**Found, on 2026-12-13**, with Visual Studio 18, MSVC 14.52 (cl 19.52.37029), vcpkg's CMake 4.4.4
and TBB 2023.2.0, a Ryzen 7 5800X of 16 threads with AVX2 and no AVX-512, and the vcpkg baseline
`b58529e3`. 0.7.1 is the tag `v0.7.1`, and `devel` is `c0adbba` of 2026-12-12. The probe port, its
manifest and three small hosts are not kept in the tree.

**What builds:**

* **0.7.1 builds as an overlay port** over vcpkg's `tbb` alone, with one fix. Open PGL's own
  `cmake/FindTBB.cmake` finds vcpkg's TBB and then rejects it, reporting "Cannot find required
  components: ;tbb". With that file removed, `find_package(TBB)` takes TBB's own config.
* **Its package config does not find TBB.** `openpglConfig.cmake` gives the imported target a
  dependency on `TBB::tbb` and never calls `find_dependency(TBB)`, so a consumer has to find TBB
  first. A port would patch the config.
* **One library holds every instruction set.** `OPENPGL_ISA_SSE4`, `OPENPGL_ISA_AVX2` and
  `OPENPGL_ISA_AVX512` each compile a device into the one `openpgl.dll`. The caller names the
  device, `PGL_DEVICE_TYPE_CPU_4`, `_8` or `_16`, when it makes one, and Open PGL does not look at
  the processor. AVX-512 is off by default, and builds here with it on.
* **devel's 0.8.0 builds the same way**, with the same fix and its tools.
* **A host at `/W4 /WX` builds against both with no warning.** devel's `config.h` warns C4267 in
  the inline constructor of `PGLVMMFactoryArguments`, which only Open PGL's own build compiles.
* **Clang 20 in the portable image builds 0.7.1** in 14 seconds, against Ubuntu's `libtbb-dev`,
  with two warnings for unused variables in Open PGL's sources. The host builds at
  `-Wall -Wextra -Werror`.

**What it costs:**

* **A cold install takes 27 seconds**, Debug and Release with all three devices, with TBB already
  in the binary cache. devel takes 36 seconds for both configurations, its tools included.
* **`openpgl.dll` is 1.0 MB in Release and 5.4 MB in Debug**, with PDBs of 12.8 MB and 25.9 MB.
  vcpkg's archive is 8.8 MB. Its only dependency at run time is TBB, which moya already ships.

**One field on every run.** The probe trains a field in four updates of 50,000, 100,000, 200,000
and 400,000 samples in a box lit from two places. Each sample is a function of its index alone,
computed with no function of the C runtime but `sqrt`. After each update the probe makes a surface
distribution at 4096 fixed points with fixed draws, and hashes the bits of each direction sampled,
its density, and the density asked for again. Each of Open PGL's three directional distributions
was trained: the parallax-aware von Mises-Fisher mixture, the quadtree and the plain mixture.

* **In deterministic mode, one device and build give the same field however samples arrive.**
  The bits were the same after every update with samples added from 16 threads and from 1, in
  three shuffled orders, and one at a time or 64 at a time. They were the same with Open PGL on 1
  thread and on 16.
  They were the same with each update's samples split into 1 to 13 storages merged before the
  update, as passes of different sizes would add them.
* **With deterministic mode off, every run differs**, for every distribution.
* **The device's width changes the field.** CPU_4's mixtures differ from CPU_8's, for both kinds
  of mixture. The quadtree is the same on both. A field trained on CPU_8, stored and read on CPU_4,
  samples differently from both. moya's pictures are the same on every instruction set, so moya
  would have to make its Open PGL device of one width whichever of its libraries runs. CPU_4 is
  the width every processor that runs moya has.
* **The build changes the field.** CPU_8's field differs between Debug and Release Open PGL, and
  CPU_4's is the same in both. Clang's build on Linux differs from MSVC's on every device and for
  every distribution, the quadtree included, since Open PGL's fitting and sampling call the C
  runtime's `exp`, `log`, `sin` and `cos`.
* **The version changes the field.** devel's mixtures differ from 0.7.1's on the same samples, and
  its quadtree does not. Moving to a new Open PGL would change every guided reference.

**The cost of determinism.** Deterministic mode sorts each region's samples before it fits them.
32 updates of 16,384 samples, 4 samples a pixel of a 64 by 64 picture, took 80 ms with it and 68 ms
without. 4 updates of 2 million took 880 ms and 780 ms. An update costs 13 to 17 percent more.
Debug Open PGL is about 50 times slower: four updates that take 0.2 seconds in Release took 10.

**Reached from a CPU library:**

* **A DLL compiled with `/arch:AVX2`, which does not link Open PGL**, is given three of the host's
  functions by address: make the distribution at a point, sample a direction, and give a density.
  Through them it samples at 400 ns a point, the cost of calling Open PGL directly on CPU_4.
* **A guided sample costs 290 to 410 ns on one thread**, to make the distribution at the point,
  sample a direction with its density, and ask one more density. CPU_8 takes 290 to 300 ns and
  CPU_4 380 to 410. The product with the cosine adds 60 to 220 ns. moya's lit room renders 1.7
  million samples a second on 16 threads, about 9.4 µs a sample on each thread. At 400 ns, a
  guided direction adds about 4 percent of that for each bounce that takes one, before training.
* **A distribution is an object Open PGL allocates.** It is made once and initialised at each
  point, so each thread holds its own.
* **Making the distribution at a point takes a draw.** By default `Init` chooses one of the regions
  nearest the point at random with the draw, then rescales the draw so the caller can use it again.

**A field saved and read.** `Field::Store` writes the field to a file, 51 KB for this one, and the
field read back samples the same bits on the same device. The file is Open PGL's own format, and
the API offers no way to hold it in memory: both directions take a file name. A `SampleStorage`
can be written and read the same way.

**The field's form.** Neither 0.7.1's API nor devel's gives the kd-tree or the mixtures. A mixture
is held as arrays of `embree::vfloat` of the device's width: weights, concentrations, mean
directions, normalisations and distances. The stored file is that layout. Code of moya's own could
sample a field only by reading a private format that changes with the version and the width.

**The GPU branch.** `wip/gpu-port` adds 4,500 lines in 46 commits, from 2025-06-18 to 2026-09-22,
and `wip/gpu-port-pbrt-working` adds three more, to 2026-09-29. Neither is merged into devel. The
field is trained on the CPU, and `pglFieldFillFieldGPU` copies it into a flat form that code of
headers alone samples under CUDA, SYCL or a CPU back end. There is no HIP back end. devel's README
says only that GPU back ends are planned, and its changelog for 0.8.0 names none.

### Step 2 — The record: whose guiding, and the build

**The question.** Who implements the field moya trains and samples, and how it reaches the tree.

**The options:**

* **Open PGL on the CPU**, as Cycles, Karma and V-Ray guide. The field and its distributions are
  Open PGL's, reached by address from the CPU's libraries. A GPU follows record 5.
* **A field of moya's own**, in kernel code, after Müller and others' practical path guiding or
  a mixture of von Mises-Fisher lobes, as RenderMan's RIS owns its guiding. ADR-0187's rule for
  algorithms holds, and the same code samples on every device.
* **Open PGL trains, and moya samples.** The field is trained on the host by Open PGL, read out as
  arrays, and sampled by kernel code of moya's own on every device. This needs the form step 1
  finds.

**The record also settles:**

* Which Open PGL version, and whether moya waits for none: 0.7.1, or 0.8.0 once released.
* An overlay port, `ports/openpgl`, as moya's other overlays, or Open PGL built by moya's CMake.
* The build option, and whether it is on by default for moya, as `V3D_MOYA_OSL` is off.
* Whether guiding is on by default in a render, as Cycles' is off.
* Where the field lives: in libmoya, or a library loaded at run time as `moya_osl` is.
* Whether ADR-0187 is amended for it.

**Decided, on 2026-12-13**, as
[ADR-0297](../../adr/offline/0297-offline-moya-trains-and-samples-its-own-guiding-field.md):

* **A field of moya's own**, trained on the host and sampled by kernel code on every device. Open
  PGL's field is the same on every run only for one width, build, compiler and version, and no
  API gives it. Neither option that uses it can hold ADR-0194's promise on every device.
  ADR-0187 holds as written.
* **An SD-tree**, after Müller and others: a binary tree over space with a quadtree over
  directions in each leaf, for surfaces and media. A quadtree is built from sums alone, so exact
  sums give the same tree from the same samples in any order, and the same code samples it on
  every device. Step 1 found Open PGL's quadtree the one form the same at both widths.
* **Off by default**, as Cycles has it, and turned on by a render's option, which step 19 names.
* **No port and no build option.** Step 8 builds the SD-tree in place of a port, and step 23 is
  not needed. The version, the port and the library loaded at run time this step listed do not
  arise.

### Step 3 — The record: a trained field and one picture on every run

**The question.** How a field trained from the render's own samples keeps ADR-0194's promises.

**The options:**

* **Training on a fixed schedule of samples.** The field is updated after fixed sample counts,
  such as 1, 2, 4 and on to a limit, from the samples of those counts alone, added in index order,
  and then frozen. The schedule is in samples, not passes, so any split of passes trains the same
  field. A pass that crosses an update is split at it. Cycles trains to 128 samples and freezes.
* **A training pass before the render**, whose samples train the field and are thrown away, as
  V-Ray trains from its light cache. The picture is made from a field fixed before its first
  sample.
* **Training throughout, with the picture made from a stated schedule of fields**, each sample
  weighed by the field it was drawn from, as Müller and others weigh their iterations.

**The record also settles:**

* Whether training samples are kept in the picture, and how they are weighed against later ones.
* What a checkpoint holds: the field, or the samples that rebuild it.
* What an edit does: the field reset, or kept when the edit cannot change light.
* How adaptive sampling's stopped pixels and an interactive session's coarse passes feed the
  field.
* How a spectral sample becomes the weight a quadtree counts: luminance, the hero's value, or the
  four wavelengths' mean.
* Whether ADR-0194 is amended, and how.

**Decided, on 2026-12-13**, as
[ADR-0298](../../adr/offline/0298-offline-a-guiding-field-trains-in-doubling-iterations-then-freezes.md),
which amends ADR-0194:

* **Doubling iterations, then a freeze.** The field is updated when a pixel's sample count reaches
  each power of two, from that iteration's samples alone, and freezes at a limit, 128 by default.
  A pass that crosses an update is split at it. Every sample stays in the picture at full weight.
  A pass thrown away wastes samples drawn without bias, and training to the end weighs iterations
  by an estimated variance, which adds bias and keeps every sample stateful.
* **Luminance, in 64-bit fixed point.** A sample's weight is the luminance of its light, and the
  tree adds it as an integer. Any order of samples then gives the same tree, on the CPU and under
  a GPU's atomics, with no sort.
* **A checkpoint holds the tree, and an edit resets it.** A field kept across an edit would end
  the session with other bytes than a fresh render.
* **Stopped pixels and coarse passes train nothing.** Adaptive sampling stops the same pixels on
  every run, and a coarse pass never reaches the film.

### Step 4 — The record: a guided direction beside the BSDF's

**The question.** How a bounce chooses between the field and the BSDF, and how MIS weighs the
direction it takes.

**The options:**

* **A one-sample mixture.** A draw picks the field with a probability, 0.5 in Cycles, and the
  direction's density is the mixture of the field's and the whole BSDF's. The one-sample MIS over
  closures moves to `Bsdf::density()` over the whole list.
* **Resampled importance sampling**, Cycles' default: a direction from the BSDF and one from the
  field, one kept by the product of their values.
* **The product of the field with the cosine or the BSDF**, as Open PGL's distributions give it.
  A quadtree gives no exact product, so this samples a product built at the point.

**The record also settles:**

* Which closures are guided: diffuse alone, or glossy too below a roughness, as Cycles' 0.05.
* Where the guided draws go in ZSobol's dimensions, so that a render with guiding off keeps its
  bytes. `kBounceDraws` is 7, and adding a draw in the block changes every picture.
* Whether NEE's MIS weights in `lit()` and a BSDF hit's in `metShare()` use the mixture's density.
* Whether Russian roulette is guided, through the field's estimate of incoming light.

**Decided, on 2026-12-13**, as
[ADR-0299](../../adr/offline/0299-offline-a-guided-bounce-mixes-field-and-bsdf-evenly.md):

* **A one-sample mixture at one half.** A bounce takes the field's direction with half the share
  its guided closures hold of the BSDF's albedo. The density is the mixture of the field's and the
  whole BSDF's, so `scatter()` uses `Bsdf::density()` over the list, and `lit()` and
  `metShare()` weigh by the mixture. A chance learned for each region needs a batch fit to stay
  exact, and resampling gives a density MIS can only estimate.
* **Diffuse closures, glossy ones rougher than 0.05, and the phase function** are guided, as
  Cycles guides them.
* **No new draw.** `kScatterChoice` chooses the field or the BSDF and is rescaled to pick the
  closure, and `kScatter` gives the direction either way. A render with guiding off keeps its
  bytes.
* **Roulette stays by throughput.** Guided roulette needs a pixel's estimate while the field
  trains.

### Step 5 — The record: guiding on a GPU

**The question.** What the HIP and CUDA devices do when a render asks for guiding.

**The options:**

* **A GPU renders unguided**, and the log says so, as Cycles and Karma do. Its picture agrees
  with the CPU's within the tolerance, since guiding adds no bias.
* **The host trains, and the GPU samples** the flattened SD-tree in kernel code, from training
  samples the GPU records and copies back.
* **The GPU trains and samples**, with the SD-tree's update run on the GPU.

**The record also settles:**

* How the GPU's queued stages record training samples, if they do.
* Whether the field is uploaded once frozen, or after each update.

**Decided, on 2026-12-13**, as
[ADR-0300](../../adr/offline/0300-offline-every-device-trains-the-guiding-field-in-kernel-code.md):

* **Every device trains in kernel code.** A training sample is added to the current tree's cells
  by 64-bit integer atomics, on the CPU and on each GPU, by one source. Copying samples back would
  move every sample of an iteration across the bus, and add them by other code than the CPU's.
* **The host changes the tree's shape** between iterations, from the sums it reads back, and
  uploads the flattened tree after each update. A GPU splits a tree poorly, and a tree is small.
* **A GPU's paths record their vertices** in their state until they end, and the stage that ends
  a path adds its training samples.

### Step 6 — The record: which caustics MNEE finds

**The question.** Which light paths MNEE renders, and how it joins the strategies moya has.

**The options:**

* **Hanika and others' MNEE**, one solution from a seed on the line to a light sample, as Cycles
  and RenderMan run it.
* **Specular manifold sampling**, with seeds on the glass at random and the probability of a
  solution estimated, to find every solution.

**The record also settles:**

* Which paths: refraction through glass alone, as Cycles, or reflection too. How many interfaces,
  as Cycles' 6.
* How a light, a caster and a receiver are marked, as Cycles, RenderMan and Karma mark them, and
  whether a scene with no marks renders any.
* How MNEE's light joins the light a BSDF sample finds through the same glass, so no path is
  counted twice. A delta light's caustic has no other strategy.
* What the walk needs of the surface: smooth normals, the normal's derivatives, and what a
  displacement or a normal map does to it.
* How MNEE meets the nested media inside glass, and a path's absorption through it.

**Decided, on 2026-12-13**, as
[ADR-0301](../../adr/offline/0301-offline-mnee-finds-refracted-caustics-through-marked-casters.md):

* **Hanika and others' MNEE**, one walk seeded on the line to NEE's light sample. Specular
  manifold sampling costs several walks a sample for solutions MIS with the BSDF already finds.
* **MIS with the BSDF, checked by a walk.** A BSDF path through a caster that meets a light runs
  the walk from that light point, and MNEE's density counts only where the walk reaches the same
  chain, so the sum is unbiased. Cycles' MNEE drops those paths, and loses what its walk misses.
* **The caster alone is marked**, with a render's option to turn MNEE on. Every light and every
  surface that is not singular takes part. A walk runs only where a caster stops a shadow ray.
* **Refraction alone, through at most four interfaces** by default. A seed on the line to the
  light passes by no reflector.
* **Rough casters walked as smooth**, weighed by their BSDF, for lights no path can meet. An area
  light's caustic through rough glass stays with BSDF sampling, since a smooth walk has no
  density to weigh against it.
* **Interpolated normals alone.** The walk ignores normal and bump maps, as Cycles' does.
* **Media inside the glass** weigh the chain by each segment's transmittance, as a shadow ray is
  tracked.

### Step 7 — The record: wavelengths at a dispersive surface

**The question.** What a path's four wavelengths do when a surface refracts each of them its own
way.

**The options:**

* **The secondary wavelengths terminate**, as pbrt-v4 does. Their densities go to zero and the
  hero's is divided by their count, and the path goes on with the hero alone.
* **One wavelength is chosen** by a draw at the first dispersive surface, and the others end.
* **Each wavelength samples its own direction**, as four paths. A path state holds one ray.

**The record also settles:**

* Whether a singular and a rough dielectric differ: a rough surface's lobes overlap, so its
  wavelengths could stay together, weighed by each one's density.
* What the RGB build does, which carries no wavelengths: three fixed wavelengths as thin film
  uses, or a choice of one, as Cycles makes.
* How spectral MIS in a medium weighs a path whose secondaries ended.
* Which materials disperse: OpenPBR, Standard Surface's Abbe number, OSL's `dielectric_bsdf`,
  which has no dispersion parameter, and RI's built-in surfaces.

**Decided, on 2026-12-13**, as
[ADR-0302](../../adr/offline/0302-offline-smooth-dispersion-ends-the-secondary-wavelengths.md):

* **A smooth dispersive surface ends the secondary wavelengths**, as pbrt-v4 does, since each
  wavelength leaves along its own single direction.
* **A rough one keeps all four**, each weighed by MIS over the four lobes' densities for the
  hero's direction. Ending them there would throw away wavelengths whose lobes all have a density.
* **The RGB build picks one channel** by a draw at the first dispersive surface, as Cycles does,
  at the wavelength thin film uses for it and three times its weight.
* **OpenPBR's two inputs and Standard Surface's Abbe number** disperse. OSL's `dielectric_bsdf`
  has no dispersion parameter, so an OSL surface does not, and none of RI's built-in surfaces is
  a dielectric.
* **Spectral MIS in a medium** weighs the hero alone once the others have ended.

---

### Step 8 — The SD-tree

* **The host holds an SD-tree**, as record 2 decided: a binary tree over the scene's bounds whose
  leaves each hold a quadtree over the sphere of directions. Kernel code adds samples to its
  cells by integer atomics, as record 5 decided. The host's update splits a leaf that holds too
  many, and refines a quadtree whose cells hold too much of its energy.
* **The tree is flattened** into arrays that kernel code reads on every device, and kernel code
  finds a point's leaf, samples a direction from its quadtree and gives a direction's density.
* **An update gives the same tree** from the same samples in any order, by exact integer sums.

**Tests:** a quadtree trained from a known distribution samples it within a tolerance, and its
density integrates to one over the sphere. A tree trained from shuffled samples, and from samples
split into parts, is the same bytes. Kernel code samples the flattened tree with the densities
the host's tree gives.

**Done, on 2026-12-13.** `guide::Field` holds the tree over space and each leaf's two quadtrees,
and `kernel::guide::Field` is the flattened form every device reads. The constants are Müller and
others'. A leaf splits above 12000 samples times the root of an iteration's samples a pixel. A
quadrant divides above a hundredth of its leaf's light, and a quadtree reaches a depth of 20.

* **A training sample adds to one leaf quadrant**, by `addAtomic` in `kernel/Atomic.h`, and to
  its leaf's count. The host sums the quadrants up at the update. A weight is counted in units of
  2^-20 and held to 2^28, so 2^16 samples at the cap fill a cell.
* **One type to a kernel header.** `kernel/guide` holds `Square.h` for the map and the quadrants,
  `Weight.h` for the fixed point, `SpaceNode.h`, `DirectionNode.h` and `Field.h`. The host's
  `guide::Quadtree` refines and flattens one quadtree, and `guide::Field` holds the whole.
* **Müller's spatial filter is left out.** It splats a sample over the leaves its box touches by
  a random offset, and a sample lands in its own leaf alone here. A filter that keeps the field the
  same on every run would need a draw of the sample's own, which record 4 does not name.
* **The kernel gate lets `Atomic.h` alone include `atomic`**, for the CPU's branch, as it lets
  `Float.h` alone name the functions nvcc builds for the host.
* **The cases are `moya_guide_*`**, in the foundation part. A cosine lobe trained in two
  iterations integrates to one within 1 percent. It draws three quarters of its directions above a
  cosine of a half, within 2 percent, and gives each drawn direction the density `density()`
  gives. A field trained in order, in reverse and by four threads at once is the same bytes
  through two updates that split. A leaf of 31000 samples splits into four. Light from one
  direction deepens the quadtree to one node at each of its 20 depths, and a leaf that then
  learns nothing stops guiding.

### Step 9 — Dispersion

* **A closure carries a dispersion** beside its index, and the BSDF library computes the index at
  each wavelength by OpenPBR's Cauchy formula.
* **The four wavelengths are treated as record 7 decided**, on the singular and the rough
  dielectric, and in the RGB build.
* **Compiling a material no longer reports a dispersion as not rendered.** OpenPBR's two inputs
  reach the closure, Standard Surface's Abbe number is translated, and the materials record 7
  names read theirs.

**Tests:** a ray through a prism leaves at the angle Snell's law gives for each wavelength. A
glass furnace keeps its energy with dispersion on. A material of scale 0 renders the same bytes
as before. A dispersive glass ball renders the same bytes twice and on every instruction set.

**Done, on 2026-12-13.** `reflectance::Cauchy` holds B over the index at the d line, so a closure's
ratio at a wavelength is its ratio at the d line times a factor, and `Closure::dispersion` carries
it. OpenPBR's transmission disperses about the specular index. The four wavelengths are weighed
through the path's `chances`, which media's spectral MIS already keeps. The wavelengths'
densities are left alone, so the light a path gathered before a dispersive surface keeps all four.

* **One wavelength leads a sample**: the hero, or in the RGB build a channel picked by the scatter
  choice in proportion to the chances, so no draw is added. Each wavelength keeps its own value,
  the density is the mean of each wavelength's density weighed by the chances, and the chances are
  rescaled by each wavelength's density over that mean.
* **A smooth refraction ends the others**, since only the leading wavelength has a chance of its
  direction: their chances become zero and the leading one's four. **A smooth reflection keeps
  all four**, each by its own Fresnel factor, since they leave along one direction. ADR-0302's
  smooth rule is read as the refraction's. The RGB build picks a channel at every dispersive
  surface, and after a smooth refraction only that channel has a chance to pick.
* **A thin wall and a subsurface's walk do not disperse.** A thin slab bends no light.
* **Standard Surface's Abbe number passes to OpenPBR's**, at a scale of one, since MaterialX's
  translation gives it OpenPBR's scale. glTF PBR's `dispersion`, 20 over an Abbe number, is
  translated as OpenPBR's scale, though record 7 did not name it. Compiling a material no longer
  reports a dispersion.
* **`SampledWavelengths::at`** gives a wavelength or an RGB channel's fixed one, which thin film
  and dispersion read.
* **The cases** are in `DielectricTest.cxx` and `SurfaceShadersTest.cxx`. They hold Cauchy's
  formula to OpenPBR's lines, and a prism's refraction to Snell's law at each leading wavelength.
  A prism reflects by each wavelength's Fresnel factor, and a dispersive white furnace keeps its
  energy, smooth and rough. The density weighs the wavelengths by their chances, and an ended
  wavelength has none. The two translations are checked. A dispersive glass ball renders the same
  bytes twice, on one thread and on each instruction set, and a scale or an Abbe number of zero
  renders the bytes of none.

### Step 10 — Training samples from a path

* **A path records the vertices it passes through**, as the field's training needs them: position,
  direction, the light that reached it, and its densities. Where they are held follows record 3.
* **The contribution of each vertex** becomes a training sample as record 3 decided.
* **A render with guiding off records nothing**, and costs no more.

**Tests:** the samples a path of known vertices records match the light along it. A render with
guiding off gives its bytes and its rate.

**Done, on 2026-12-13.** `kernel::guide::Vertices` holds a path's points, and `PathInputs::guide`
the field a pass trains, whose empty tree over space means the render is not guided. `scatter()`
keeps a point, and the CPU's `paths()` trains the field from them once the path ends.

* **A point keeps the light gathered so far**, and the throughput along its direction before
  Russian roulette times the direction's density. The light that arrived along the direction over
  its density is then the light gathered after the point over that product, at each wavelength.
  No stage that adds light changes, since all of it reaches the path's radiance.
* **The weight is over the density**, as Müller and others' is. Without it, a cell guiding drew
  often would learn more light than it holds. Integrator.md states it.
* **Specular samples and those that enter a subsurface's medium keep no point.** A singular
  direction has no density to guide, and a walk's light arrives from inside the surface.
* **A path keeps its first 12 points**, as many as the bounces it makes by default.
* **The points are outside `MOYA_PATH_FIELDS`.** The CPU's `PathState` holds them, and a GPU's
  wave holds an array by path, empty until step 14 fills it. `verticesOf()` reaches either, so a
  GPU's paths grow only in a guided render.
* **The cases are `moya_guide_a_path_*`.** A path's two points, in two leaves, train what
  `Field::train()` gives for their expected weights. A dark point counts with no weight, and a
  path keeps its first `kMostVertices` points alone. Nothing hands `paths()` a field until step
  11, so a render's bytes are unchanged, and step 11's cases cover the call in `scatter()`.

### Step 11 — The field across passes

* **The field is trained** on the schedule record 3 decided, frozen when it says, and held by the
  render.
* **A checkpoint holds** what record 3 named, and a resumed render gives the bytes of one that ran
  through.

* **A GPU is given no field** until step 14, since its wave holds no points yet.

**Tests:** a field trained with passes split two ways is the same. A render guided on 1 thread and
on 16 gives the same bytes. A checkpoint resumes to the same bytes.

**Done, on 2026-12-13.** The options `guiding` and `guidingLimit`, 128 by default, are declared,
and `integrate::internal::Guiding` holds a render's field and its schedule. Nothing samples the
field until step 12, so a picture's bytes do not show it, and the cases read the field from the
checkpoint.

* **The field is over the world's bounds** over the shutter, which `Builder::bounds()` gives, and
  is made again at each build, so an edit trains it from nothing.
* **A pass ends at each update**: `Sampling::before()` caps the samples a pass takes, and
  `sample()` updates the field when the film reaches 1, 2, 4 and on to the limit. Past 16 the
  updates fall where whole passes end, so a guided render adds four passes. A render's snapshot
  now counts whole passes, as its checkpoint does, however its samples were split.
* **A frozen field takes no training samples.** `Field::freeze()` drops its training arrays, and
  kernel code keeps and trains points only while `trains()`. The field freezes after the last
  update at or below the limit, or at once for a limit of zero.
* **A dropped pass trains nothing.** A pass that can stop keeps what the field had taken, and puts
  it back when it is dropped.
* **A checkpoint holds the whole field** as `Field::words()` gives it, what it took since its last
  update included, in the scanline part `moya.guide`, which shares the film's display window as
  every part must. A guided resume from a checkpoint that holds none is refused. `Field::read()`
  refuses words that would read outside the field.
* **A GPU is given no field.** Only a device that is its own host gets one.
* **The cases** are `moya_guiding_*` in `GuidingTest.cxx`, in the paths part, and three more
  `moya_guide_*` and one `moya_checkpoint_*`. One thread and every thread train the same field,
  one that has learned light to guide by. A pass ends at 1, 2, 4, 8 and 16 samples. A field
  frozen at 64 is the same whether the render ends there or goes on, and differs from one frozen
  at 128. A render stopped at 48 samples holds a field part way through an iteration, and resumed
  on one thread ends with the field and picture of one that never stopped. A pass dropped part
  way leaves the field of a render stopped before it. A session that shows pictures, coarse ones
  first, trains the field a batch render does. An unguided render's checkpoint holds no field.

### Step 12 — Guided surfaces on the CPU

* **`scatter()` samples a guided direction** as record 4 decided, from a distribution made at the
  shading point, on each instruction set's library.
* **NEE and a BSDF hit** weigh by the densities record 4 named.

**Tests:** a guided render agrees with an unguided one within the tolerance. A room lit through a
gap, where most paths miss the light, renders with less error at the same sample count guided.
Every instruction set gives the same bytes.

**Done, on 2026-12-14.** `bounce()` hands the BSDF the field where the point's leaf has learned
light, and `Bsdf::sample()`, `part()` and `density()` mix it into each guided closure.

* **The mixture is per closure**, as
  [ADR-0303](../../adr/offline/0303-offline-a-guided-closure-mixes-the-field-with-its-own-lobe.md)
  amends record 4. A whole-BSDF density makes a sample carry every closure's light, which a depth
  limit by kind and an expression's label cannot split without a draw the bounce lacks. A guided
  closure takes the field's direction half the time, by its stretched draw, and its density is
  its chance times the mean of the field's and its own. The field's overall chance is still half
  the guided closures' share of the albedo.
* **`Closure::guided()`** says which closures are guided: not singular, not dispersive, not
  walking, and wider than a GGX alpha of 0.05, `kGuidedSpread`. A hair is guided by its
  roughness. A direction the field draws that the closure sends nothing along ends the path.
* **Training is unchanged.** A point keeps the throughput times the mixture's density, so its
  weight stays the light over the density the direction was drawn with.
* **The field learns only what reaches a point along the directions it scatters in.** In a room
  that light reaches mostly from its own walls, the field stays broad and guiding helps little.
  Light a light sample brings in at the point itself is not trained on, by step 10's rule.
* **The cases** are three `moya_bsdf_*` in `BsdfTest.cxx` and two `moya_guiding_*`. A guided
  diffuse lobe draws about half its directions from where a field learned light. Its densities
  are the mixture's in `sample()`, `part()` and `density()`, its samples follow `density()` by
  chi-squared, and it keeps a white furnace. A mirror beside a guided lobe keeps its share. A
  smooth, dispersive or walking closure is not guided, and a smooth conductor samples the same
  directions with a field. The sphere on its floor renders differently guided and agrees with the
  unguided render. The sun lights a white disk in a dark room through a gap. Guided at 256
  samples, the room renders with at least a tenth less error, agrees with the unguided render, and
  gives the same bytes on every instruction set.

### Step 13 — Guided volumes on the CPU

* **`scatterAt()` samples a guided direction** in a medium, beside the phase function, and
  `directInMedium()` weighs by the mixture's density.
* **A medium's training samples** are recorded at its scattering events.

**Tests:** a guided fog agrees with an unguided one within the tolerance, and has less error at
the same sample count when lit through a gap.

**Done, on 2026-12-14.** `scatterAt()` draws its direction by `volume::guidedPhaseSample()`,
and `directInMedium()` weighs its light sample by `guidedPhaseDensity()`, at a point whose leaf
has learned light, as `guide::Guidance::at()` finds it.

* **The phase function mixes with the field at one half**, as record 4 decided for media.
  ADR-0303 changed only how a closure of a BSDF mixes, and a medium has one phase function, so
  the mixture is over all of it. `kScatterChoice` chooses the field below `guide::kFieldShare`,
  and is stretched to pick the phase function's lobe otherwise. `kScatter` draws the direction
  either way. `kFieldShare` moved from `bsdf` to `guide`, which surfaces and media share.
* **A medium's scattering event keeps a point** for training while the field trains, with its
  throughput times the phase function's value, which is the throughput along the direction times
  its density. A walk below a surface is neither guided nor kept, as a scatter that enters a
  subsurface keeps none.
* **The cases** are `moya_media_a_guided_phase_function_mixes_the_field_and_its_own_density_test`
  and `moya_guiding_a_fog_lit_through_a_gap_has_less_error_guided_test`. A guided phase function
  draws about half its directions from where a field learned light. Its density is the mixture's,
  its samples follow that density by chi-squared, and its weights average to one at each
  wavelength. A ball of fog beside the disk the sun lights, which only the disk lights, renders
  with at least a tenth less error guided, about a third less here. It agrees with the unguided
  render and gives the same bytes on every instruction set. `phaseFit()` now takes a density over
  directions, since the mixture is not symmetric about the path, and `trainedToward()` moved to
  `Scattering.h` for both suites.

### Step 14 — Guiding on the GPUs

* **The HIP device trains and samples the field in kernel code**, as record 5 decided: its
  stages add training samples by atomics, and the host's update uploads the tree. The CUDA device
  is compiled to the same.
* **A wave's `vertices` array is allocated** only in a guided render, and the stage that ends a
  path trains from it. A GPU's shadow stage adds a light sample's light after the scatter stage
  has run. A point's gathered light is then taken once the shadow ray is resolved, or the light
  sample's light is set apart from the point's.

**Tests:** a guided render on the HIP device agrees with the CPU's within the tolerance, and gives
the same bytes twice. A case for the CUDA device waits for MoyaOptix's GPU.

**Done, on 2026-12-14.** A GPU's render is guided, from its own copy of the field, which its
stages sample and train by the CPU's kernel code.

* **The host uploads the field's arrays** before a pass when its field changed since: after an
  update, at a freeze, and when a dropped pass puts back what it had taken.
  `integrate::internal::Guiding` holds the copy. After each pass, while the field trains,
  `pulled()` reads the copy's sums and counts back into the host's field before it is updated, so
  a checkpoint holds what a GPU's passes took.
* **A wave allocates `vertices`, and `kept` beside its shadow rays, only while the field
  trains**, and counts them in the memory a path takes. Generate empties a path's points.
* **The light sample's light is set apart from the point's** by `kept`. `cast()` records how
  many points the path had kept when it took the sample. The shadow stage adds the ray's light to
  what each point kept after that had gathered. On the CPU, that light reached the path before
  those points were kept. Without it, a GPU's field took ten times the CPU's in `paths-room`.
* **Accumulate trains the field** from each path's points, once every shadow ray of the wave has
  added its light.
* **The cases** are `moya_hip_paths_a_guided_render_agrees_with_the_cpus_test` and
  `moya_hip_paths_a_guided_render_trains_the_cpus_field_test`, from `GpuPaths.cxx`, and their
  CUDA twins, which are compiled and wait for MoyaOptix's GPU. Guided, `paths-room` on the HIP
  device differs from its unguided render, agrees with the CPU's guided render within
  `kAllowed`, and gives the same bytes twice. Stopped after three passes, its field has taken
  what the CPU's takes within a tenth of a percent, 4 parts in 10^8 here.
  `references::checkpointed()` renders a reference scene with checkpoints and gives the last one.

### Step 15 — A surface's derivatives

* **The kernel gives a point's derivatives** of position and normal across its triangle, from the
  corners and the interpolated normals, as record 6's walk needs them.
* **A subdivision surface's triangles** give derivatives that vary smoothly, or the record's
  limits say what they do not.

**Tests:** each derivative matches a finite difference on a sphere and a smoothed mesh.

**Done, on 2026-12-14.** `Surfaces::derivatives()` gives how a point's position and shading
normal change across its surface, along two directions at right angles in the plane its geometric
normal faces.

* **A triangle's normal turns** as its corners' normals are interpolated, through the step's sum
  of the triangle's edges. A triangle without a normal at each corner is flat.
* **Every quadric and a round point** turn as their shape's normal does.
  `quadricNormalChange()` gives how each quadric's unnormalised normal changes with the point.
  A curve and a flat point have no derivatives.
* **A subdivision surface's derivatives are its triangles'.** Its normal is continuous across an
  edge, and its change jumps there by under a twentieth of its size on a diced cube. Surfaces.md
  states this limit.
* **The cases** are `moya_surfaces_a_spheres_normal_turns_by_one_over_its_radius_test`,
  `moya_surfaces_derivatives_agree_with_a_finite_difference_test` and
  `moya_surfaces_a_subdivision_surfaces_derivatives_vary_smoothly_test`. The second takes a
  difference across each point on every quadric, a round point and a smoothed octahedron, each
  turned and stretched, where the surface curves no tighter than a ball of radius a quarter.
* **A quadric met from far away is found imprecisely**, which the finite difference showed. It
  is in [TODO.md](../../TODO.md), since MNEE's walk will read the normal at such a hit.

### Step 16 — Manifold next event estimation

* **NEE walks a seed path across the marked glass** to a light, as record 6 decided, and adds its
  light weighed by MIS against the BSDF's. A BSDF path through a caster to a light runs the walk
  for its weight. A rough caster is walked for point and zero-angle distant lights alone.
* **A point light and a zero-angle distant light cast a caustic.**
* **The walk's limits** are settings: its interfaces and its iterations.

**Tests:** the caustic of a glass sphere from an area light agrees with the BSDF's caustic within
the tolerance. A point light's caustic agrees with a small sphere light's at the limit.
`volumes-glass.rib` renders its distant light's caustic. A scene with no marks gives its bytes.

**Done, on 2026-12-14.** `manifold::caustic()` walks a receiver's light sample through the
instances whose `caster` is 1, and the options `mnee`, `mneeInterfaces` (4) and
`mneeIterations` (64) turn it on and hold it. A GPU renders with `mnee` off until step 17.

* **The walk** seeds a chain on the light sample's line and solves the constraints' block
  tridiagonal system by Newton's method. It keeps a step only where its constraints shrink, and
  moves no point farther than a quarter of its distance from the point before it. With the first
  of those alone, a walk of four interfaces through a ball of glass holding a ball of liquid of
  index 1.6 converged two times in three, and with both, every time.
* **A path keeps its chain** in the field `chained`: the receiver, the outside index at each
  caster, and the density of the BSDF's samples. `walkedShare()` runs the receiver's walk again
  when the path meets a light, and weighs its light by the power heuristic where the walk finds
  its chain, its first caster within a thousandth of its reach. A tolerance of a hundredth left
  the walk's caustic 2% dark, since it took a second chain near the first for the walk's.
* **A rough caster** is walked for a point and a zero-angle distant light alone. A light sample
  along a walked chain sends nothing through the caster towards such a light, so its light
  counts once. A caster is not a receiver.
* **The cases** are in `CausticsTest.cxx`. A sphere light's caustic by walks alone, and by walks
  and the BSDF together, agrees with the BSDF's in the caustic's region. A point light's caustic
  through a ball of index 1.1, which brings each receiver one chain, agrees with a small sphere
  light's. Past a ball of index 1.5's focus they differ, since the walk finds one chain and only
  the sphere light's BSDF samples find the other. `volumes-glass.rib` seen from beside the ball
  shows its distant light's caustic. A scene with no caster gives its bytes, and a walked render
  gives the same bytes on every thread count and instruction set.
* **MNEE's open limits** are in [TODO.md](../../TODO.md): one chain per walk, and no walk for a
  dispersive caster, a volume light or a receiver in a medium. It also holds a pixel that `bsdf`
  leaves black on frame 0 of the test's scene.

### Step 17 — MNEE on the GPUs

* **The walk runs in the GPUs' shadow stage**, or a stage of its own, over the same kernel code.

**Tests:** MNEE's caustics on the HIP device agree with the CPU's within the tolerance, and give
the same bytes twice. A case for the CUDA device waits for MoyaOptix's GPU.

**Done, on 2026-12-14.** A GPU walks a caustic's chain as the CPU does, and the host no longer
turns `mnee` off for it.

* **The walk runs within the surface stage**, as the CPU runs it within a bounce, over the same
  kernel code. The stage traces the walk's rays through the traversal and adds the light it finds
  to its path at once. `walkedShare()` runs where a path meets a light, in the stages that meet
  one. Neither a shadow stage nor a stage of its own was needed: the walk reads the BSDF the
  surface stage has built, which a later stage would have to keep or build again.
* **The case** is `moya_hip_paths_a_walked_render_agrees_with_the_cpus_test`, from
  `GpuPaths.cxx`, and its CUDA twin, which is compiled and waits for MoyaOptix's GPU.
  `volumes-glass` seen from beside its ball, its glass and liquid marked, is brighter under the
  ball with walks than without, by more than 8 errors. It agrees with the CPU's walked render
  within `kAllowed` and gives the same bytes twice. `references::glassFromBeside()` makes the
  change, which `CausticsTest.cxx` shares.

### Step 18 — Light path expressions and outputs

* **A path MNEE finds reports its events**, so `C.*<TG>.*L` collects its light, and light groups
  and the other outputs hold it.
* **A dispersive path's events** report as transmission.

**Tests:** an MNEE caustic reaches a caustic expression and not a diffuse one. Its light group
holds it.

**Done, on 2026-12-14.** A walk's light was gathered after the receiver's closure event and then
the light's, so `C<RD>L` held a caustic. It now reports a transmission at each caster between
them.

* **`carriedBy()` gives each caster's event**, a transmission of its refracting closure's label,
  singular for a smooth caster and glossy for a rough one. `gathered()` takes the events between
  a closure's bounce and the light, and steps the trail and the expressions through them. The GPUs
  run the walk within the surface stage over the same code, so they report the same events.
* **Light groups needed no change**: the walk's light already carried its light's event.
* **A dispersive bounce needed no change**: a sample from a dispersive closure takes its lobe from
  whether its direction crosses the surface, as any dielectric's does.
* **The case** is `moya_caustics_a_walked_caustic_reaches_a_caustic_expression_test`. A point
  light's caustic through a ball of index 1.1 puts over nine tenths of what the walks add into
  `C<R.><TS>+L`. `C<R.>L` gives the bytes it gives without walks, and the lamp's group
  `C.*<L.'lamp'>` holds the beauty.

### Step 19 — RIB and USD name the settings

* **The options** are declared in `scene/Kinds.cxx`, guiding's two by step 11. RIB reads them
  under the request record 2 and record 6 named, and the delegate reads them as `moya:<name>`.
* **The marks MNEE needs** are named on a light and an object in RIB and in USD.

**Tests:** a RIB file and its USD twin with guiding, MNEE and dispersion make the same scene.

**Done, on 2026-12-14.** Neither record named a request, so RIB's are in moya's namespace, as
`Option "moya" "device"` is and as the delegate's `moya:` settings and primvars are.

* **RIB reads the options** as `Option "moya"`'s `"int guiding"`, `"int guidingLimit"`,
  `"int mnee"`, `"int mneeInterfaces"` and `"int mneeIterations"`. A switch is 1 for any
  number but 0, and a count out of range is logged and changes nothing.
* **RIB marks a caster** by `Attribute "moya" "int caster" [1]`, which holds for the instances
  after it in its attribute block, an object's instance where it is placed.
* **The delegate needed no change.** It reads `int moya:guiding = 1` and the rest from the
  settings prim, and `int primvars:moya:caster = 1` on a geometry prim, by the rules that read
  every `moya:` setting and primvar. Dispersion is OpenPBR's two inputs, which both clients
  already passed to the material.
* **The cases** are `moya_sceneclient_guiding_and_walks_come_from_option_moya_test`,
  `moya_sceneclient_a_caster_is_marked_by_attribute_moya_test`, and
  `moya_stages_the_caustics_scenes_agree_with_their_rib_files_test`, which holds
  `caustics-ball.usda` to `caustics-ball.rib`: a glass ball marked as a caster and a dispersive
  ball under a point light, guided and walked. The scene has no committed render, which step 21
  adds.

### Step 20 — Edits while rendering

* **An edit resets the field** as record 3 decided, and an edit to a mark or a setting
  restarts the render.

**Tests:** an edited session ends with the bytes of a fresh render, with guiding, MNEE and
dispersion each on.

**Done, on 2026-12-14.** No code changed. Step 11 already makes the field again at each build.
Every build reads the options and the caster marks again, so an edit to any of them starts a
new version as any edit does.

* **The case** is `sessions::guidedWalkedDispersedEdited()`, run as
  `moya_session_a_guided_walked_and_dispersed_session_edited_ends_where_a_fresh_render_does_test`
  on the CPU, on the HIP device, and compiled for CUDA. It adds a smooth glass ball marked as a
  caster and a dispersive ball to the session's scene, guided and walked. It makes ten edits: a
  camera, an instance, a material, a light, guiding off, guiding's limit, walks off, a walk's
  steps, the caster's mark taken away, and dispersion off. Each changes the picture, and the
  session edited after its first pass ends on the fresh render's bytes.
* **It covers the base.** Keeping the field across a build in `Sampling::build()` fails it for
  every edit.
* **Interactive.md** names the field among what a build makes again.

### Step 21 — Reference renders

* **New references**: a glass ball on a floor lit by a point, an area and a distant light; a pool
  under a sun; a dispersive prism; and a room lit through a gap, guided.
* **Each is written in RIB and USD**, as the other references are.

**Tests:** each reference holds to its expected value, and the guided room to its unguided twin
within the tolerance.

**Done, on 2026-12-15.** No code changed. The references join the path scenes, so each is held
to its committed render on the CPU and on the HIP device, compiled for CUDA, and fails with every
light twice as bright.

* **`caustics-ball`** now lights its glass ball and dispersive ball by a point, a rect and a
  distant light, each from its own side, guided and walked.
* **`caustics-pool`** is a pool of rippled water under a sun half a degree across and a sky. The
  water is a caster whose mesh gives its normals, so a walk follows the ripples.
* **`caustics-prism`** is an upright prism of dispersive glass. A small sphere light lies where
  the prism bends the camera's middle ray at its least deviation, so the camera sees its light
  split into colours.
* **`guiding-room`** is a closed room lit by the sun through a gap in its ceiling, guided.
  `moya_paths_references_the_guided_room_agrees_with_its_unguided_twin_test` holds it to the
  same room with guiding off.
* **Each is written in RIB and USD.** The new stages are held to their RIB files with the
  others, and each RIB file's description and hit view are committed in `data/scenes/`.

### Step 22 — Speed

* **`moya_bench` times a guided room** beside its unguided twin, and gives the error of each against
  a converged picture at the same time. It times MNEE's caustics beside the BSDF's.
* **Baseline.md** records the figures and the run.

**Tests:** the bench's suite checks the new rows.

**Done, on 2026-12-15.** `moya_bench` has a table of sampling, on the CPU at each instruction set
and on each GPU. It times a guided room beside its unguided twin, and a glass ball marked as a
caster under a small sphere light, walked, beside its twin with walks off. Each renders 128 by 128
pixels at 256 samples, and each row gives the relative mean squared error against a converged
picture of 16 times the samples from another frame's numbers. Samples a pixel are a power of two,
so a render cannot be given its twin's time. A last column gives the error at the twin's time,
taking it to fall as one over the time.

* **Guiding costs nothing measurable and gains almost nothing here.** On the Ryzen 7 5800X a
  guided sample takes as long as an unguided one, within the noise, and the guided room's error
  is a hundredth below its twin's.
* **A walk makes the caustic ball's sample three times as costly.** Walks cut its error by two
  fifths at the same samples, so at equal time the walked error is nearly twice its twin's. A
  sphere light is one a path can meet, so the twin finds the caustic too.
* **The RX 6600 shows the same.** A guided sample costs a sixteenth more there, and a walked one
  two and a half times an unwalked one.
* **Both findings go to TODO.md**, each with what to read first. moya's suite and each GPU suite
  check the short pass's rows, and that each scene's error differs from its twin's.

### Step 23 — CI, the Flatpak and the install

Not needed. Record 2 adds no dependency, so CI, the Flatpak and the install are unchanged, and
step 21's references run in the jobs that run moya's suite now.

### Step 24 — The documents

* **Integrator.md, Lights.md, Materials.md, Spectra.md, Volumes.md and Devices.md** read as a
  whole with guiding, MNEE and dispersion in them, and a new page says how guiding runs, if
  Integrator.md cannot hold it.
* **The moya manual** says how to turn each on from RIB and USD, and how to mark a caustic.
* **The roadmap's section 14** is done, or says what waits for an NVIDIA GPU.

**Tests:** the change is documents alone, and adds no case.

**Done, on 2026-12-15.**

* **How guiding runs needed a page of its own**, `offline/Guiding.md`. It holds the field, when
  it learns, what a path trains it with, and its copy on each device. Integrator.md keeps how a
  bounce draws from the field. ADR-0297, ADR-0298 and ADR-0300 point at the new page, and
  Interactive.md, Sampler.md and Scene.md link to it.
* **Each page reads as a whole.** Devices.md says the GPU layer runs guiding, walks and
  dispersion as the CPU does, and where it holds a guided path's points. Lights.md says a point's
  and a zero-angle distant light's light through glass comes from a walk alone. Materials.md
  says a dielectric's index varies by wavelength, and which OpenPBR inputs make it. The offline
  README names guiding, MNEE and dispersion among what is built, and lists the caustics a walk
  does not find. Three links that named Integrator.md and led to Volumes.md now name Volumes.md.
* **The manual's new `Caustics.md`** says how to mark a caster and turn caustics on, how to make
  glass disperse, and how to guide paths, from RIB and from USD. Its picture is rendered by
  `scripts/pictures.ts` from `scenes/caustics.rib`, a glass ball's caustic under a point light
  and a crystal's coloured shadow. Quality.md points at it.
* **The roadmap's section 14 is done** on the CPU and the HIP device. The CUDA cases join
  [MoyaOptix's step 15](../MoyaOptix.md#step-15--the-gpu-against-the-cpu).
* **The tests:** the change is documents alone, and adds no case.

## Outcome

Closed on 2026-12-15. moya learns where light comes from while it renders, in an SD-tree it
trains and samples itself on every device. A guided bounce draws from the field half the time
it picks a guided closure, on surfaces and in media. The field learns in iterations that double
and then freezes, so a picture is the same on every run, on any thread count, split into any
passes, resumed from a checkpoint and after a session's edits. Manifold next event estimation
walks a light sample through glass marked as a caster, so a point light and a zero-angle
distant light cast caustics, and an area light's caustic is weighed against BSDF sampling by
MIS. A dispersive dielectric refracts each wavelength by Cauchy's formula, and a smooth one ends
the secondary wavelengths. RIB and USD name each setting, light path expressions report a walk's
events, and four reference scenes hold the whole of it on the CPU and the HIP device.

* **What turned out differently.** Open PGL was not used. Its field differs with the
  processor's width, the build and the version, and it runs only on the CPU, so moya trains its
  own field in kernel code, by integer atomics, on every device. ADR-0303 amended ADR-0299,
  which mixed the field with the whole BSDF, so that a sample keeps one closure's value, kind
  and label. CI, the Flatpak and the install needed no change. How guiding runs needed a page
  of its own.
* **What was left open.** Nothing has run on an NVIDIA GPU: the CUDA cases wait in
  [MoyaOptix's step 15](../MoyaOptix.md#step-15--the-gpu-against-the-cpu). TODO.md holds three
  findings: guiding barely lowers the guided room's error, a walk makes the caustic ball's sample
  three times as costly, and a walk finds one chain through plain glass from a surface.
