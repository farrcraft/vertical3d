# Moya GPU Releases — AMD Rendering in What a Release Ships

Drafted 2026-12-21 against `b41fe2a1`. When this plan closes, moya, the editor and hdMoya from a
release render on an AMD GPU with no ROCm installed. On Windows they use the HIP runtime the GPU's
driver installs, and the Flatpak carries AMD's. They render on the CPU, as they do today, where no
GPU opens. The Windows release is checked on an RX 6600. The Flatpak ships with its GPU rendering
marked as untested. The denoiser's weights are carried once, so the download does not grow for it.

The plan follows these records:

* [ADR-0265](../adr/offline/0265-offline-hip-kernels-are-compiled-ahead-of-time.md): the HIP back
  end is a build option, and its kernels are compiled ahead of time.
* [ADR-0273](../adr/offline/0273-offline-oidns-hip-device-is-built-by-its-port.md): OIDN's HIP
  device is built by OIDN's overlay port.
* [ADR-0329](../adr/project/0329-releases-windows-uses-the-drivers-hip-the-flatpak-carries-amds.md):
  Windows uses the driver's HIP, the Flatpak carries AMD's.
* [ADR-0176](../adr/project/0176-releases-the-windows-release-links-its-libraries-as-dlls.md): the
  Windows release links its libraries as DLLs.
* [ADR-0180](../adr/project/0180-releases-signpath-foundation-signs-the-windows-release.md):
  SignPath signs the Windows release, and every component has an OSI licence.
* [ADR-0259](../adr/project/0259-releases-a-release-build-restores-nothing-from-the-cache.md): a
  release restores nothing from the cache.

Two things are left out:

* **CUDA.** Its suite has not run on an NVIDIA GPU, which [MoyaOptix](MoyaOptix.md) holds open.
  Shipping it also raises NVIDIA's licence terms and SignPath's rule.
* **macOS**, where moya renders on the CPU alone, as [MacosHomebrew](MacosHomebrew.md) says.

---

## What the survey found

The tree was read at `b41fe2a1`, and the sizes were measured on 2026-12-21.

**What a release ships today:**

* **No release has a GPU back end.** `release.yml` builds through `ctest.yml` and `flatpak.yml`,
  which turn on `V3D_MOYA_OSL` and never `V3D_MOYA_HIP`. `hip.yml` compiles the back end and
  publishes nothing.
* **No install rule covers the back end.** `v3d_moya_hip_libraries` copies its files beside build
  targets only.
* **The installer grew from 31 MB in 0.1.0 to 266 MB in 0.2.1.** Four files hold about 220 MB of
  the 304 MB zip: `vertical3d.exe`, `vertical3d-headless.exe`, `moya.exe` and `hdMoya.dll`. Each is
  60 to 65 MB and barely compresses. Read-only data is 57 of `moya.exe`'s 60 MB.
* **OIDN's trained weights are the likely cause.** The port builds OIDN static, and its core
  library is 81 MB. The spectrum table is linked in as well, from a 9 MB object. Step 1 confirms
  which it is.

**What the back end adds:**

* **The back end was 49 MB installed with one kernel for each RDNA generation**, and about 6 MB
  compressed with xz. It is `moya_hip`, the code objects, HIP RT's library and kernels, and OIDN's
  HIP device, from `out/build/hip-release`.
* **Naming each RDNA 2 GPU makes it about 120 MB installed.** The kernels are then 112 MB, against
  39 MB. Compressed together with xz they are 12 MB, since the seven for RDNA 2 are nearly alike.
  A zip compresses each file alone, and holds them in about 50 MB.

**The runtime:**

* **`moya_hip` holds the runtime's path on the build machine.** `V3D_HIP_RUNTIME` is compiled in as
  an absolute path. The library tries that path first, and then the runtime's name.
* **The driver of an RDNA 2 GPU has HIP 6 alone.** The driver of this machine is from November 2024.
  It installs `amdhip64_6.dll`, version 6.2, and no `amdhip64_7.dll`.
* **HIP 6 loads no generic target.** It loads kernels compiled for the GPU by name, and the HIP
  suite passes on it.
* **HIP RT traces in hardware only on a named target.** Under a generic target it runs the same
  tests as ordinary code. RDNA 2 is now named on Windows. RDNA 3 and 4 are still generic, on both
  systems.
* **RDNA 4 is in doubt.** By HIP RT's source, its host library lays out hierarchies for RDNA 4's
  hardware, while its kernels under the generic target are built for no hardware. No RDNA 4 GPU
  has run them.

**The release build:**

* **A release builds every package from source.** ctest's `release-packages` job builds LLVM, which
  takes most of the six hours a hosted job may run.
* **The build needs ROCm**, which `hip.yml` installs from AMD's wheels on every run. It is 4 GB
  unpacked.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0329 | Where a release's HIP runtime comes from | [2](#step-2--the-record-the-hip-runtime) |

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-denoisers-weights-once) | The denoiser's weights once | `ports/oidn`, `cmake`, `flatpak` | 0176 | done |
| [2](#step-2--the-record-the-hip-runtime) | The record: the HIP runtime | `docs/adr`, `moya/libmoya/device/hip` | **0329** | done |
| [3](#step-3--loading-the-runtime) | Loading the runtime | `moya/libmoya/device/hip`, `ports/hiprt` | 0329 | done |
| [4](#step-4--the-install-rules) | The install rules | `moya`, `cmake/v3dInstall.cmake` | 0329 | done |
| [5](#step-5--notices-and-signing) | Notices and signing | `scripts/notices.ts`, `Releasing.md` | 0180 | done |
| [6](#step-6--the-windows-release-build) | The Windows release build | `.github/workflows/ctest.yml` | 0259 | done, but no cold run has built it |
| [7](#step-7--checking-the-install-in-ci) | Checking the install in CI | `.github/workflows/ctest.yml`, `scripts/install.ts` | — | done, but run in CI only with HIP off |
| [8](#step-8--a-release-candidate-on-the-rx-6600) | A release candidate on the RX 6600 | `Releasing.md` | — | open |
| [9](#step-9--the-flatpak) | The Flatpak | `flatpak`, `flatpak.yml`, `scripts/flatpak.ts` | 0329 | done |
| [10](#step-10--the-documents) | The documents | `docs` | — | open |

## What blocks what

```
1 Weights once
2 ADR runtime ──> 3 Loading ──> 4 Install ──┬──> 5 Notices ──────────┐
                                            ├──> 6 Release build ──> 7 CI check ──> 8 Candidate
                                            └──> 9 Flatpak
                                                         (all) ──> 10 Documents
```

Step 1 depends on nothing and can ship by itself. Step 3 needs the record. Step 4 installs what
step 3 loads from beside itself, and no runtime. Steps 5, 6 and 9 need the install rules. Step 7
checks what step 6 builds, and step 8 needs a candidate with its notices in place. Each step
updates its own section of the reference documents as it lands, and step 10 checks that they read as
a whole.

## How every step is verified

* **The gates and the analysers.** Each step is clean at every gate and at `/W4 /WX`. It builds the
  objects of the files it changes in the `verify` tree, and the whole tree is analysed before the
  branch is pushed, as [Linting.md](../contributing/Linting.md#analysing-a-change) has it. Cases a
  step adds are checked by `failsfirst.ts` before the push.
* **The HIP suite passes on the RX 6600** after each step that changes the back end or OIDN, on the
  driver's HIP 6 and on ROCm's HIP 7. [Devices.md](../offline/Devices.md#the-hip-runtime) says how
  each is chosen.
* **No picture changes.** Every committed reference render gives the same bytes on the CPU.
* **A build with HIP off installs no GPU file.**
* **The cold build is checked before a tag.** The scheduled run builds as a release does. No CI run
  is started without the owner's word.
* **The changelog.** Each step that changes what a release ships adds its entry under Unreleased.

---

### Step 1 — The denoiser's weights, once

* **Confirm what fills the four binaries**, from a link map of `moya.exe`.
* **OIDN's core becomes a shared library**, if its weights are the cause. The apps and hdMoya load
  one copy, on Windows and in the Flatpak. The install's DLL scan then finds it as it finds the
  others.
* **OIDN's devices still load.** The core finds its CPU, HIP and CUDA devices from beside itself.
* **The saving is recorded here.** Three copies fewer should take roughly 140 MB off the Windows
  zip.

**Tests:** the denoiser's cases on the CPU and the RX 6600. moya, the editor and hdMoya denoise from
an install.

**State:** done.

* **The cause is confirmed.** A link map of a static `moya.exe` puts 46.5 MB of its 60 MB in the
  weights. The spectrum table is 9.4 MB, and stays in each binary.
* **OIDN follows the triplet's linkage.** On Windows it is the API, the core with the weights, and
  the CPU device, which the core loads from beside itself. `v3d_moya_denoiser_libraries` copies all
  three beside what denoises, and `v3d_install_moya_denoiser` installs the CPU device.
* **The binaries shrink.** In a Release build without OSL, `moya.exe` goes from 60 to 13 MB, and
  `hdMoya.dll` from 60 to 13 MB. The editor's two are 19 MB each. The core is one file of 48 MB.
* **The saving is about 131 MB of the zip.** It comes from the compressed sizes: a static `moya.exe`
  is 53.9 MB and a shared one 10.1 MB, over four binaries, less 43.7 MB for the core. The install
  without OSL zips to 142 MB. No installer was built.
* **What ran:** every moya suite in `x64-Debug`, and the HIP and Hydra suites in `out/build/hip`,
  whose `oidn[hip]` was built again. From an install of `x64-Release`, `moya.exe` denoises a RIB
  file, and a USD file through hdMoya. The editor's denoising cases pass from the same install.
* **Blender's add-on denoises with its own OIDN.** Blender 5.3 loads another of the same name. The
  add-on's three libraries load from `hdMoya.shared` beside it, and the suite's Blender case passes.
* **CI built the rest**, in the runs of pull request 40 on 2026-12-23. The Flatpak builds with the
  shared OIDN, and moya's render with `--denoise` there logs no error of the denoiser's. Its bundle
  is 239 MB, where 0.2.1's was 297 MB, although it now holds the HIP back end and AMD's runtime.
  On Linux moya's suite passes with the static OIDN. moya builds with `oidn[cuda]` on both
  systems, and no CUDA GPU has run it.

### Step 2 — The record: the HIP runtime

ADR-0329 says where a release's HIP runtime comes from, on Windows and in the Flatpak. The choice
was between carrying AMD's runtime and using the driver's.

**State:** done. The survey found this:

* **AMD's Windows runtime is not wholly open source.** ROCm's build links closed libraries into
  `amdhip64_7.dll`, from
  [amdgpu-windows-interop](https://github.com/ROCm/rocm-systems/tree/therock-10.2/shared/amdgpu-windows-interop).
  Its `LICENSE` is an AMD EULA. It allows copies only under terms as restrictive as its own, and
  bars use that puts any part under a free software licence. HIP's own source and `rocm_kpack.dll`
  are MIT, and `amd_comgr.dll` is Apache 2.0 with LLVM exceptions.
* **AMD has not said that the DLL may be shipped.** Its
  [deployment guidelines](https://rocm.docs.amd.com/projects/install-on-windows/en/latest/conceptual/deployment-guidelines.html)
  for HIP SDK 7.2 say that applications do not distribute the HIP runtime. The same question about
  10.2 is open and unanswered as [rocm-systems 17455](https://github.com/ROCm/rocm-systems/issues/17455).
* **[SignPath's terms](https://signpath.org/terms) bar a proprietary component**, except a system
  library.
* **No Windows driver gives RDNA 2 the HIP 7 runtime**, by Blender's developers in
  [166291](https://projects.blender.org/blender/blender/issues/166291). The RX 6600 is RDNA 2. For
  RDNA 3 and later, drivers up to 26.3.1 install HIP 6 and 7, and 26.5.1 installs 7 alone
  ([158350](https://projects.blender.org/blender/blender/issues/158350)). HIP 6 came back in 26.6.2.
  AMD does not say which driver first installed 7. It is later than this machine's, of November
  2024, and no later than 25.10.
* **HIP 6 refuses moya's kernels for a generic target.** On the RX 6600, a copy of moya pointed at
  the driver's `amdhip64_6.dll` found the GPU. It then refused the `gfx10-3-generic` code object
  and HIP RT's two bundles.
* **HIP RT 3.2 looks for HIP 6 as well as 7. OIDN's HIP device looks for 7 alone.**
* **What others do.** Blender uses the driver's runtime, 7 and then 6, and lost OIDN on RDNA 2 in
  5.2. llama.cpp and Ollama carry the runtime.

**The owner chose, 2026-12-22:**

* **On Windows, moya uses the driver's HIP 7, or else its HIP 6.** The kernels are built for each
  RDNA 2 GPU by name. No AMD runtime is installed. On RDNA 2, denoising may run on the CPU.
* **The Flatpak carries AMD's Linux runtime.** Step 9 checks the licence of each library it loads.

**The proof:** the HIP suite's 73 cases pass on the RX 6600, on the driver's `amdhip64_6.dll` and
on ROCm 10.2's `amdhip64_7.dll`, with the same kernels. The runtime was read from the running
suite's list of modules.

* **The default targets name each RDNA 2 GPU on Windows**, `gfx1030` to `gfx1036`. Linux keeps
  `gfx10-3-generic`, since the Flatpak runs HIP 7.
* **Naming the GPU turned on HIP RT's hardware tests, which counted misses as hits.** The GPU gives
  a miss a distance of infinity, and moya's rays end at infinity. Six cases failed on both runtimes
  until `Tracing.h` held a ray's end to the largest number.
* **OIDN denoises on the CPU under HIP 6**, as expected. The denoiser's case checks which device
  it used on each runtime.
* **An older build tree keeps the generic targets** until it is configured with
  `-UV3D_MOYA_HIP_TARGETS`. `out/build/hip` has been, and is back on ROCm's runtime.
* **Unchecked:** the analysers on the changed objects, any GPU but the RX 6600, and a HIP 7 that a
  driver installed.

### Step 3 — Loading the runtime

* **On Windows a release loads the driver's HIP 7, or else its HIP 6.** It moves on to HIP 6 when
  HIP 7 does not load, does not start, finds no GPU or loads none of the code objects. It loads
  both from the system's directory, so a ROCm on the user's `PATH` is never taken for the driver's.
* **A release holds no path from the build machine.** A developer's build still tries the ROCm it
  was compiled against first.
* **In the Flatpak the library loads the runtime from beside itself.**
* **HIP RT uses the runtime moya chose.** It looks for HIP 8, 7 and then 6 by name, under
  `HIP_PATH` and `ROCM_PATH` first. On a machine whose HIP 7 finds no GPU,
  moya would run on HIP 6 and HIP RT on HIP 7. HIP RT's port is patched to take the path of the
  runtime moya loaded.
* **OIDN's HIP device is asked for only on HIP 7**, so that it does not load a second runtime beside
  HIP 6. The denoiser logs that it denoises on the CPU, and why.
* **The log names the runtime and its version**, and says why no GPU opened and what it looked for.
  On a newer GPU whose driver has HIP 6 alone, it says that a newer driver is needed.

**Tests:** the HIP suite passes on HIP 6 and on HIP 7, with `HIP_PATH` unset and with `HIP_PATH`
naming another ROCm. The order is tested with a runtime that does not load and one that finds no
GPU. A missing runtime gives its reason and renders on the CPU.

**The owner chose, 2026-12-22:** the kernels name each RDNA 3 and RDNA 4 GPU on Windows, as they
name RDNA 2's, so that HIP RT traces in hardware and HIP 6 loads them. This step changes the
targets, and the lines of ADR-0329 and Devices.md that say a newer GPU has a generic target. The
manual says that neither generation is tested.

**State:** done on Windows, on the RX 6600 alone. No RDNA 3 or RDNA 4 GPU has run the kernels.

* **What ran:** the HIP suite's 80 cases, on ROCm 10.2's HIP 7 and on the driver's HIP 6.2, each
  with `HIP_PATH` unset and with it naming ROCm 7.2. `moya.exe` rendered and denoised on both. With
  no list of runtimes beside it, as in a release, it took the driver's HIP 6. No driver with HIP 7
  is installed here, so that library was not loaded from the system's directory.
* **The order is tested with stand-in runtimes** that `moya/tests/hip/support/programs` builds: one
  finds no GPU, and two find an RDNA 3 or an RDNA 4 GPU on HIP 6.2.
* **The kernels take 215 MB**, in 17 code objects of 10 to 12 MB, 35 MB of HIP RT's builders and
  1 MB of its sort. They zip to 97 MB. They are near copies of each other, and LZMA with a window
  over all of them gives 7 MB, which step 4's installer may use.
* **Building every target took 16 minutes** on 16 threads, because one command compiled HIP RT's
  builders for each target in turn. Each target is now a command of its own, and HIP RT's builders
  and sort take 2 minutes. The whole was not timed again.
* **On Windows nothing in HIP RT's build ties RDNA 4 to another layout from HIP 6.4.** Its host lays
  out hierarchies for RDNA 4 there, and the kernels for `gfx1200` and `gfx1201` read them. On an
  older HIP the two differ, so moya refuses the GPU. This is read from HIP RT's source.
* **On Linux the two differ, and step 9 has to fix it.** HIP RT compiles `gfx12-generic` as a GPU
  with no hardware ray tracing, while its host lays out for RDNA 4. Either the GPUs are named there
  too, or `HIPRT_RTIP` is defined as 31 for that target. That compiles, and has not been run.

### Step 4 — The install rules

* **`v3d_install_moya_hip()`** installs the libraries, the code objects, HIP RT's kernels and OIDN's
  HIP device beside the apps. `moya/CMakeLists.txt` calls it when `V3D_MOYA_HIP` is on, as it calls
  `v3d_install_moya_osl()`.
* **No AMD runtime is installed on Windows.** The DLL scan reads the new libraries too, and treats
  the HIP runtime as the driver's, as it does the Vulkan loader. It reports any other library it
  cannot find.
* **The size of the zip and the installer is recorded here.** The kernels should add about 50 MB to
  the zip, and less to an installer that compresses its files together.
* **The installer, the zip and the uninstaller follow** from the same rules.

**Tests:** moya, the editor and hdMoya render on the RX 6600 from `out/install`, denoising included.
The install holds no `amdhip64` and no `amd_comgr`.

**State:** done on Windows, on the RX 6600 and the driver's HIP 6.2. The installer was built and
not run.

* **What is installed:** `moya_hip`, 17 code objects, HIP RT's library and two files of kernels, and
  OIDN's HIP device. `v3d_install_moya_hip()` is beside `v3d_moya_hip_libraries()`, which copies the
  same files in a build. The list of runtimes is not installed. OIDN's HIP device imports
  `amdhip64_7.dll`, which the DLL scan now leaves out.
* **What ran from the install**, with `HIP_PATH` unset and no ROCm on the `PATH`: `moya.exe`
  rendered a RIB file, and a USD file through hdMoya, on the GPU. Without
  the denoiser, each picture is within 1 of 255 of the CPU's. With it, both were denoised on the
  CPU, as HIP 6 has it. `vertical3d-headless.exe` rendered a batch on the GPU. The editor's 15
  delegate cases passed from a copy of the install, on the GPU for the
  case that asks for it. The denoising cases among them render on the CPU.
* **The sizes**, of Release builds without OSL:

  | | Install | Zip | Installer |
  |---|---|---|---|
  | HIP off | 229 MB | 143 MB | 96 MB |
  | HIP on | 443 MB | 242 MB | 104 MB |

* **The installer compresses its files as one stream**, with a dictionary of 64 MB. With the
  settings before it, the installer with HIP on is 148 MB.
* **An install with HIP off holds no GPU file.** The files CPack stages for the installer are those
  of the install.
* **Not checked:** the installer and its uninstaller were not run, since this machine has a
  Vertical3D installed that they would remove. CI runs them with HIP off. HIP with OSL, and Linux,
  were not built.
* **An install over an earlier one works**, with HIP on or off, and gives the same files as one into
  an empty directory. The DLL scan reads only what the install put in place, so it takes no DLL
  from the earlier install.
* **`out/build/hip-release` now builds every app**, and names each GPU. It takes OIDN and HIP RT
  from `out/build/hip`.

### Step 5 — Notices and signing

* **`NOTICES.txt` covers what ROCm puts in the kernels**: its device libraries, which are linked
  into each code object, and HIP's headers. Neither comes from vcpkg. HIP RT's notice comes from its
  port, as every package's does. `notices.ts` fails when the back end ships without ROCm's notice.
* **The Windows release has no notice for AMD's runtime**, since it holds none of it. The Flatpak's
  notices are step 9's.
* **Every new component has an OSI licence**, as SignPath's terms ask. Releasing.md lists what was
  checked, and says that the driver's runtime is a system library the release does not hold.

**Tests:** the script's own cases, and the notices file of an install with HIP on.

**State:** done on Windows.

* **What decides:** the install rule gives `notices.ts` the install tree. When the tree holds any
  file of the HIP back end, the notices in `scripts/notices/` are written. A missing one fails the
  install, and so does a missing `hiprt` package. An install with HIP off has the notices it had
  before.
* **The texts** are of ROCm's device libraries, HIP, Clang's wrapper headers, Orochi and HIPEW.
  ROCm's wheel carries none for the first two, so they come from AMD's sources at the tag
  `therock-10.2`. HIP RT's port names Orochi without its licence, and does not name HIPEW. Both
  are compiled into its library.
* **Every component that ships has an OSI licence.** Releasing.md lists them. CUEW, whose licence
  is a modified Apache 2.0, is in HIP RT's source and compiles to nothing with CUDA off.
* **A build may take HIP RT and OIDN from vcpkg installs of their own**, as
  `out/build/hip-release` does. The install rule names those to `notices.ts` too.
* **For step 9:** the notices are written on Windows alone. The Flatpak's module installs those of
  the back end from `scripts/notices/`, beside the runtime's.

### Step 6 — The Windows release build

* **A cold run installs the ROCm `hip.yml` pins**, in `release-packages` and in the Release build.
  The version is moved in every workflow at once.
* **`release-packages` asks for the `hip` feature** beside `osl`, so its archives are the ones the
  configure looks for.
* **The Release build configures with HIP and OSL both on.** A pull request's Release build keeps
  both off, and `hip.yml` checks HIP there.
* **The time and the disk are measured.** The packages are split between two jobs if one job runs
  short of either.

**Tests:** the scheduled run builds the installer with both on, within its limits.

**State:** the work is done. CI has run the ROCm action, and no cold run has built the release.

* **What changed:** ctest.yml's cold run installs ROCm in `release-packages` and in the Release
  build, asks for the `hip` feature beside `osl`, and configures with `V3D_MOYA_HIP` and
  `V3D_MOYA_OSL`. The four Windows jobs that need ROCm share an action, `install-rocm`.
* **The Release build builds no package.** Its configure now takes archives alone. When the two
  jobs' runners have different compilers it stops, and the failed job is run again. Before, it
  built every package itself, and with the kernels that would pass six hours.
* **hip.yml's Windows job compiles for three GPUs**, one of each RDNA generation, which the
  `ci-hip` preset names. All 17 would take it to between 100 and 130 minutes, and its limit is 120.
* **The time is estimated**, from the logs of the last cold runs and of hip.yml, and from what was
  timed here. Each job has 360 minutes, so the packages stay in one job.

  | Job | Last cold runs | With HIP | From |
  |---|---|---|---|
  | `release-packages` | 137 to 229 min | up to 255 min | OIDN's HIP device took 45 min in Debug and Release together, so about 22 in Release |
  | Release build | 56 to 60 min | 140 to 180 min | hip.yml's times for three targets, scaled to 17 |

* **The disk is not short.** The runner's build drive has 147 GB free as the packages start. ROCm
  takes 4.4 GB of it, HIP RT and OIDN's archives 48 MB, and a Release tree with HIP and no OSL
  3 GB. Linking one GPU's kernels takes 0.7 GB of memory, and a runner links up to six at once.
* **What ran here:** `hiprt` and `oidn[hip]` installed on `x64-windows-release`, for the first
  time, OIDN in 5.7 min on 16 threads. vcpkg planned the packages of the job's own command. moya
  configured in Release with HIP and OSL both on, for all 17 GPUs, with ROCm from `HIP_PATH`. With
  the GPU hidden, as on a runner, moya's suites pass in `out/build/hip` and the HIP suite skips.
* **Only a scheduled run can show** each job's true time and the disk it leaves, which both jobs now
  print. It also shows whether the configure finds every archive, and whether the whole tree
  builds, installs and packs with HIP and OSL both on. The first is Monday's, on 2026-12-28, unless
  a release's tag comes sooner.
* **hip.yml's Windows job passed on pull request 40**, in 36 of its 120 minutes. `install-rocm` took
  one minute there. The job compiled and linked the kernels for `gfx1030`, `gfx1100` and `gfx1201`.
  `release-packages` was skipped, as on every pull request.

### Step 7 — Checking the install in CI

A hosted runner has no GPU, so the check stops where a GPU is needed.

* **Every file step 4 installs is present**, in the install and after the installer runs.
* **`moya_hip` loads.** A render asked of the GPU finishes on the CPU. The reason is that the
  machine has no HIP runtime, not that a file of the release is missing.
* **The install denoises.** `moya.exe --denoise` exits 0 with a noisy picture when OIDN's CPU device
  is missing, so the check reads the log for the reason.
* **The uninstaller removes every file.**

**Tests:** the check fails when a code object is left out of the install, and when an AMD runtime is
in it.

**State:** the work is done. CI has run the check with HIP off, and not yet with HIP on.

* **What changed:** `scripts/install.ts` checks an install tree, and ctest.yml's Release build runs
  it on the install and on what the installer installed. A cold run passes `--hip`, which asks for
  the whole back end. Any other run asks for none of it. The code objects and HIP RT's library are
  read from `moya_hip.dll`, so the script lists no GPU. Its 17 cases are in
  `scripts/tests/install.test.ts`. CI.md, Gates.md and Releasing.md describe it.
* **What ran here:** the check passes on an install of `out/build/hip-release`, on the RX 6600 and
  with the GPU hidden, and on one of `out/build/x64-Release`, which has HIP off. It fails on the
  first with a code object, HIP RT's library or OIDN's CPU device taken out, and with
  `amdhip64_6.dll` put in.
* **The uninstaller's check was there before.** ctest.yml fails when any file but `Uninstall.exe`
  is left, and that now covers the back end's files.
* **Not run:** the installer and its uninstaller, since this machine has a Vertical3D installed that
  they would remove. An install with HIP and OSL both on was not checked either.
* **With HIP off, the check passes in CI**, in pull request 40's Release build. It passed on the
  install and on what the installer installed, and the uninstaller left no file.
* **Only a scheduled run or a release shows it with HIP on**, on a machine with no HIP runtime at
  all. This machine has the driver's HIP 6. A runner has neither of the driver's libraries:
  hip.yml's log says that `amdhip64_7.dll` and `amdhip64_6.dll` do not load from the system's
  directory. The check accepts that reason.

### Step 8 — A release candidate on the RX 6600

* **The check runs as a user would**, with `HIP_PATH` unset and ROCm's directory out of reach, on
  the November 2024 driver and its HIP 6.
* **The zip and the installer each render the reference scenes** on the GPU, through moya, the
  editor and hdMoya. The pictures agree with the CPU's within the HIP suite's tolerance. The log
  names the driver's `amdhip64_6.dll`.
* **Denoising is included, and runs on the CPU**, since the GPU is RDNA 2. The log says so.
* **HIP 7 is checked by the HIP suite alone**, on ROCm's runtime. No GPU here has a driver that
  installs it, and Releasing.md says so.
* **Releasing.md gains the check** as a step of every release, since no CI job can run it.

### Step 9 — The Flatpak

There is no Linux machine with an AMD GPU here. The Flatpak ships its GPU rendering untested, by the
owner's choice.

* **The back end is built by modules of the manifest**, with ROCm's compiler as a source the build
  uses and the Flatpak does not carry. Its kernels are compiled for the generic targets, but for
  RDNA 4's.
* **RDNA 4's kernels must read the hierarchies HIP RT's host lays out.** Those of `gfx12-generic` do
  not, as [step 3](#step-3--loading-the-runtime) found.
* **The Flatpak carries AMD's Linux HIP runtime** beside moya, with each library the runtime loads.
  The step lists those libraries, checks that each licence allows distribution, and adds each
  notice. It stops and asks the owner if one does not. The size they add is recorded here.
* **The sandbox needs `/dev/kfd`** beside `/dev/dri`. Check whether `--device=dri` covers it, and
  add the narrowest permission that does if not.
* **CI checks that the runtime loads from the Flatpak**, and that a render asked of the GPU finishes
  on the CPU because no GPU was found.
* **The changelog and moya's manual say** that GPU rendering on Linux is untested.

**State:** done. CI built the Flatpak whole on 2026-12-23, in the `long` run of pull request 40, and
`scripts/flatpak.ts` passed on it. No GPU has rendered from it, which is the owner's choice.

* **What changed:** the manifest has four new parts: the modules `hiprt`, `rocm` and
  `hip-runtime`, and OIDN's HIP device. `vertical3d` is built with `V3D_MOYA_HIP`. flatpak.yml
  keeps the module cache itself, makes room on the disk and runs `scripts/flatpak.ts`. Its cases
  are in `scripts/tests/flatpak.test.ts`, and hold the manifest to `HIP_RUNTIME` in `notices.ts`,
  to the workflows' version of ROCm and to the HIP RT port's commit.
* **RDNA 4 is named on Linux**, as `gfx1200` and `gfx1201`, in place of `gfx12-generic`. This is
  the first of step 3's two fixes. It is what HIP RT's own source expects, and it traces in
  hardware, as on Windows.
* **The install on Linux** finds HIP RT's library beside `moya_hip` by a run path, and leaves OIDN's
  HIP device beside OIDN's core.
* **The runtime is 13 libraries**, found by following what each one links from `libamdhip64.so.7`.
  [Releasing.md](../contributing/Releasing.md#amds-hip-runtime-in-the-flatpak) lists them with
  their licences. Every licence allows distribution, so the owner has nothing to choose. libelf and
  libnuma are under the LGPL, so the Flatpak carries their source.
* **The runtime adds 186 MB installed and 45 MB compressed with xz.** ADR-0329 expected 34 MB. The
  two sources add 12.5 MB.
* **`--device=dri` covers `/dev/kfd` from Flatpak 1.18.** Older ones, 1.16 among them, do not bind
  it. The narrowest permission that would is `--device=all`, which gives the sandbox every device,
  so the manifest does not ask for it. moya renders on the CPU there.
* **What ran here:** the script cases, the gates, and moya's two suites in `out/build/hip`. A
  script followed each link and each library of what the `rocm` and `hip-runtime` modules unpack,
  against the wheels' own lists, and none was missing. ROCm's clang refuses the SDK's
  `-fcf-protection` for a GPU, so the `oidn` module sets its own flags.
* **The `oidn` module first failed in CI because clang found the wrong ROCm.** The devel wheel's
  tree is links into the core wheel, and AMD's own install turns each into a hard link. The
  manifest left them as links, so clang took the core wheel's directory for its ROCm, which has no
  `amdgcn` at its root. The next error would have been HIP's math functions, since
  `share/hip/version` was not unpacked. The `rocm` module now lays both wheels out as one tree,
  `/app/tools/rocm`, and compiles and links a kernel there. This changed the manifest, its cases in
  `scripts/tests/flatpak.test.ts` and Releasing.md.
* **The later commands were checked on Windows**, with ROCm 10.2's clang for Windows building for
  Linux against the module's own files and Debian's headers of GCC 16 and glibc 2.43. OIDN's
  HIP device, HIP RT's builders and moya's code objects all compile and link. They showed one more
  fault: HIP's headers break GCC 16's `<format>`, so `moya_hip` now reads `<format>` first. That is
  in `moya/libmoya/device/hip/CMakeLists.txt`.
* **What the run showed:**
  * Every module builds. The `rocm` module's probe compiles and links, OIDN's HIP device builds with
    ROCm's clang, and `moya_hip` with the SDK's GCC. The kernels are linked for `gfx10-3-generic`,
    `gfx11-generic`, `gfx1200` and `gfx1201`.
  * The runtime loads in the sandbox and finds no GPU. moya's log names
    `/app/lib/vertical3d/libamdhip64.so.7` and gives "no ROCm-capable device is detected". It then
    rendered on the CPU, and the denoiser logged no error.
  * The bundle is 239 MB, and the app is 769 MB installed.
  * The disk is enough. 100 GB is free once the job has made room.
  * The job took 2 hours 31 minutes of its 240, with no module cached. OpenUSD took 64 minutes of
    it, the `vertical3d` module 32, OIDN 7, and HIP RT, ROCm and the runtime about one together.
* **The bundle was not installed.** The checks run moya in the build's directory, through
  `flatpak build`.
* **The old cache entry is still there.** The key is now `flatpak-modules-`, and a new entry is
  4.7 GB. The one under `flatpak-builder-`, also 4.7 GB, was last read on 2026-12-21. It is evicted
  after seven days, or sooner if the cache passes its 10 GB.

### Step 10 — The documents

* **Releasing.md, Build.md, CI.md and Dependencies.md** describe the install, the release build and
  the runtime. **Devices.md** says where the library finds the runtime.
* **The moya manual and the editor's manual** list the GPUs a release renders on, the driver each
  needs on Windows, and what was tested.
* **The plan closes** and moves to `completed/`.
