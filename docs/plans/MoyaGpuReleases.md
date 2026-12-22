# Moya GPU Releases — AMD Rendering in What a Release Ships

Drafted 2026-12-21 against `b41fe2a1`. When this plan closes, moya, the editor and hdMoya from a
release render on an AMD GPU with no ROCm installed. They render on the CPU, as they do today,
where no GPU opens. The Windows release is checked on an RX 6600. The Flatpak ships with its GPU
rendering marked as untested. The denoiser's weights are carried once, so the download does not
grow for it.

The plan follows these records:

* [ADR-0265](../adr/offline/0265-offline-hip-kernels-are-compiled-ahead-of-time.md): the HIP back
  end is a build option, and its kernels are compiled ahead of time.
* [ADR-0273](../adr/offline/0273-offline-oidns-hip-device-is-built-by-its-port.md): OIDN's HIP
  device is built by OIDN's overlay port.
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

* **The back end is 49 MB installed, and about 6 MB compressed with xz.** It is `moya_hip`, three
  code objects, HIP RT's library and kernels, and OIDN's HIP device, from `out/build/hip-release`.
* **AMD's runtime is 145 MB installed, and about 34 MB compressed.** It is `amdhip64_7.dll`, which
  imports `rocm_kpack.dll`, and `amd_comgr.dll`.

**The runtime:**

* **`moya_hip` holds the runtime's path on the build machine.** `V3D_HIP_RUNTIME` is compiled in as
  an absolute path. The library tries that path first, and then the runtime's name.
* **A driver may not have the runtime.** The driver of this machine is from November 2024. It
  installs `amdhip64_6.dll` and no `amdhip64_7.dll`.
* **AMD's newer runtime works on that driver.** The HIP trees here name the ROCm wheels' runtime,
  so the HIP suite's passes on the RX 6600 came from it.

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
| [1](#step-1--the-denoisers-weights-once) | The denoiser's weights once | `ports/oidn`, `cmake`, `flatpak` | 0176 | done, but the Flatpak is unbuilt |
| [2](#step-2--the-record-the-hip-runtime) | The record: the HIP runtime | `docs/adr` | **0329** | chosen, record not drafted |
| [3](#step-3--loading-the-runtime) | Loading the runtime | `moya/libmoya/device/hip` | 0329 | open |
| [4](#step-4--the-install-rules) | The install rules | `moya`, `cmake/v3dInstall.cmake` | 0329 | open |
| [5](#step-5--notices-and-signing) | Notices and signing | `scripts/notices.ts`, `Releasing.md` | 0180 | open |
| [6](#step-6--the-windows-release-build) | The Windows release build | `.github/workflows/ctest.yml` | 0259 | open |
| [7](#step-7--checking-the-install-in-ci) | Checking the install in CI | `.github/workflows/ctest.yml` | — | open |
| [8](#step-8--a-release-candidate-on-the-rx-6600) | A release candidate on the RX 6600 | `Releasing.md` | — | open |
| [9](#step-9--the-flatpak) | The Flatpak | `flatpak`, `flatpak.yml` | 0329 | open |
| [10](#step-10--the-documents) | The documents | `docs` | — | open |

## What blocks what

```
1 Weights once
2 ADR runtime ──> 3 Loading ──> 4 Install ──┬──> 5 Notices ──────────┐
                                            ├──> 6 Release build ──> 7 CI check ──> 8 Candidate
                                            └──> 9 Flatpak
                                                         (all) ──> 10 Documents
```

Step 1 depends on nothing and can ship by itself. Step 3 needs the record, and step 4 installs
the files step 3 loads. Steps 5, 6 and 9 need the install rules. Step 7 checks what step 6 builds,
and step 8 needs a candidate with its notices in place. Each step updates its own section of the
reference documents as it lands, and step 10 checks that they read as a whole.

## How every step is verified

* **The gates and the analysers.** Each step is clean at every gate and at `/W4 /WX`. It builds the
  objects of the files it changes in the `verify` tree, and the whole tree is analysed before the
  branch is pushed, as [Linting.md](../contributing/Linting.md#analysing-a-change) has it. Cases a
  step adds are checked by `failsfirst.ts` before the push.
* **The HIP suite passes on the RX 6600** after each step that changes the back end or OIDN.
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

**State:** the work is done and tested on Windows. The Flatpak is not built.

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
* **Unchecked:** the Flatpak's shared OIDN, which its next CI run builds. A static OIDN on Linux,
  and `oidn[cuda]` with the changed port, were not built either.

### Step 2 — The record: the HIP runtime

ADR-0329 chooses between two:

* **A release carries AMD's runtime** beside moya. The download grows by about 34 MB. moya runs on
  the version it was tested with, and an older driver serves. This plan assumes it.
* **A release requires a driver that has the runtime.** The download stays smaller. Users with an
  older driver render on the CPU until they update it.

Before the record is drafted, read how Blender and other renderers ship HIP, and which driver first
installs `amdhip64_7.dll`. Confirm that the licences of `amdhip64_7.dll` and `rocm_kpack.dll` allow
distribution. `amd_comgr`'s is Apache 2.0 with LLVM exceptions.

**State:** the survey is done, and the owner has not chosen. ADR-0329 is not drafted. It covers
Windows and Linux apart, because their runtimes have different licences. No file but this plan
changed.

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
* **HIP 6 refuses moya's kernels as they are built.** On the RX 6600, a copy of moya pointed at the
  driver's `amdhip64_6.dll` found the GPU. It then refused the `gfx10-3-generic` code object and HIP
  RT's two bundles. The same runtime loaded Blender 5.3's kernel for `gfx1032`, so a target that
  names the GPU loads. No moya kernel for `gfx1032` was built, so no picture was rendered on HIP 6.
* **HIP RT 3.2 looks for HIP 6 as well as 7. OIDN's HIP device looks for 7 alone.**
* **What others do.** Blender uses the driver's runtime, 7 and then 6, and lost OIDN on RDNA 2 in
  5.2. llama.cpp and Ollama carry the runtime.
* **What is left:** the owner's choice, and then the record. If the driver's HIP 6 is to serve,
  steps 3, 4 and 8 change with it.

**The owner chose, 2026-12-22:**

* **On Windows, moya uses the driver's HIP 7, or else its HIP 6.** The kernels are built for each
  RDNA 2 GPU by name. The choice holds only if the HIP suite passes on the RX 6600 through the
  driver's `amdhip64_6.dll`. If it fails, the owner is asked again.
* **The Flatpak carries AMD's Linux runtime.** Step 9 checks the licence of each library it loads.
* **Steps 3, 4, 5 and 8 follow this**, and are rewritten when the record is drafted. No AMD runtime
  is installed on Windows.

### Step 3 — Loading the runtime

* **The library looks beside itself first**, and then by name. A release holds no path from the
  build machine. A developer's build still finds its ROCm.
* **HIP RT and OIDN use the same runtime.** HIP RT looks under `HIP_PATH` and `ROCM_PATH` before it
  looks by name, so a user's own ROCm must not be loaded beside moya's.
* **The log says why no GPU opened**, and names the runtime it looked for.

**Tests:** the HIP suite passes with the runtime beside it, with `HIP_PATH` unset and with
`HIP_PATH` naming another ROCm. A missing runtime gives its reason and renders on the CPU.

### Step 4 — The install rules

* **`v3d_install_moya_hip()`** installs the libraries, the code objects, HIP RT's kernels, OIDN's
  HIP device and the runtime beside the apps. `moya/CMakeLists.txt` calls it when `V3D_MOYA_HIP`
  is on, as it calls `v3d_install_moya_osl()`.
* **The DLL scan reads the new libraries too**, and reports one it cannot find.
* **The installer, the zip and the uninstaller follow** from the same rules.

**Tests:** moya, the editor and hdMoya render on the RX 6600 from `out/install`, denoising included.

### Step 5 — Notices and signing

* **`NOTICES.txt` covers AMD's runtime**, which does not come from vcpkg. HIP RT's notice comes from
  its port, as every package's does. `notices.ts` fails when a runtime ships with no notice.
* **Every new component has an OSI licence**, as SignPath's terms ask. Releasing.md lists what was
  checked.

**Tests:** the script's own cases, and the notices file of an install with HIP on.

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

### Step 7 — Checking the install in CI

A hosted runner has no GPU, so the check stops where a GPU is needed.

* **Every file step 4 installs is present**, in the install and after the installer runs.
* **`moya_hip` and the runtime load.** A render asked of the GPU finishes on the CPU, and the reason
  is that no GPU was found, not that a file is missing.
* **The install denoises.** `moya.exe --denoise` exits 0 with a noisy picture when OIDN's CPU device
  is missing, so the check reads the log for the reason.
* **The uninstaller removes every file.**

**Tests:** the check fails when a code object or the runtime is left out of the install.

### Step 8 — A release candidate on the RX 6600

* **The check runs as a user would**, with `HIP_PATH` unset and ROCm's directory out of reach, on
  the November 2024 driver.
* **The zip and the installer each render the reference scenes** on the GPU, through moya, the
  editor and hdMoya. Denoising is included. The pictures agree with the CPU's within the HIP suite's
  tolerance.
* **Releasing.md gains the check** as a step of every release, since no CI job can run it.

### Step 9 — The Flatpak

There is no Linux machine with an AMD GPU here. The Flatpak ships its GPU rendering untested, by the
owner's choice.

* **The back end is built by modules of the manifest**, with ROCm's compiler as a source the build
  uses and the Flatpak does not carry. It carries AMD's Linux runtime as step 2 decides.
* **The sandbox needs `/dev/kfd`** beside `/dev/dri`. Check whether `--device=dri` covers it, and
  add the narrowest permission that does if not.
* **CI checks that the libraries load** and that a render asked of the GPU finishes on the CPU with
  the expected reason.
* **The changelog and moya's manual say** that GPU rendering on Linux is untested.

### Step 10 — The documents

* **Releasing.md, Build.md, CI.md and Dependencies.md** describe the install, the release build and
  the runtime. **Devices.md** says where the library finds the runtime.
* **The moya manual and the editor's manual** list the GPUs a release renders on, and what was
  tested.
* **The plan closes** and moves to `completed/`.
