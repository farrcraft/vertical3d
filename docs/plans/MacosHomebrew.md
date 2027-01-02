# macOS Release — The Apps on a Mac, Installed Through Homebrew

Drafted 2026-12-15 against `46bf0cc2`. When this plan closes, a release ships for macOS on Apple
Silicon beside Windows and Linux, and `brew install` installs it. Every app runs there: the editor,
moya, imagetool and the five demos. They render through Vulkan on a portability driver, moya
renders on the CPU, and CI builds and tests the whole tree on a macOS runner. The release
workflow builds the macOS release from its tag, and the Homebrew package moves to each new
release.

The plan follows three records and amends two:

* [ADR-0166](../adr/project/0166-releases-a-windows-installer-and-a-flatpak-on-linux.md) says
  macOS is not a release platform. Its "Revisit when" is a request for a platform it leaves out,
  which this plan is. Step 1 amends it.
* [ADR-0107](../adr/project/0107-build-the-api-libraries-build-with-clang-off-windows.md) rejected
  a macOS runner for its cost. Step 4 amends it.
* [ADR-0165](../adr/project/0165-releases-the-apps-ship-as-one-versioned-product.md): the apps
  ship as one versioned product, so the macOS release holds every app of the same version.
* [ADR-0178](../adr/project/0178-releases-a-tag-on-main-starts-a-release.md): a tag on main starts
  a release, and the macOS build is one more job of it.
* ADR-0307 and ADR-0259 decide what runs on each event and what a release may restore from the
  cache, and ADR-0306 where the packages come from. A macOS job follows all three, and the open
  [CI Packages and Tiers](CiPackagesAndTiers.md) plan carries them out.

---

## What the survey found

The tree was read at `46bf0cc2`.

**Nothing in the tree builds for macOS today.** No source names `__APPLE__`. Platform code is
split by `_WIN32` alone, in 52 places across 26 files, and the other branch of each is written for
Linux. No workflow runs on a macOS runner. Every runner is `ubuntu-26.04` or
`windows-2025-vs2026`, all on x86-64.

**The renderer uses no stage MoltenVK lacks.** ADR-0166 rejected macOS partly because MoltenVK
offers no geometry or tessellation shaders and the renderer's use of them was unchecked. No shader
file in the tree is a geometry or tessellation stage, and no source names either stage or the
features that enable them.

**The realtime renderer already asks for portability drivers.** `Instance::enable` adds
`VK_KHR_portability_enumeration` and its flag when the loader offers it, as
[Device.md](../internals/realtime/Device.md#portability-drivers) says. Nothing has run on one.

**moya's CPU device is x86 only.** `CpuLibrary.cxx` reads the CPU's features through `cpuid` on
Windows and `__builtin_cpu_supports("avx512f")` and its kin elsewhere, and loads one of three
kernel libraries, SSE 4.2, AVX2 or AVX-512. `Boxes.h` includes `immintrin.h`. It has a branch
without intrinsics, but nothing builds it, and an arm64 compiler rejects the feature checks and
the header. Apple Silicon is arm64, and nothing in the tree is built for arm64 on any platform.

**moya's libraries are named by platform.** The CPU kernel libraries and `moya_osl` are loaded by
`dlopen` off Windows, with the extension `.so`. macOS names a shared library `.dylib`, and a
library inside an app bundle is found through `@rpath` or `@executable_path`.

**The apps find their files through SDL.** `Application.cpp` takes the data directory from
`SDL_GetBasePath()` and the user's directory from `SDL_GetPrefPath()`. Inside an app bundle the
first returns `Contents/Resources/`, and the second a folder in `~/Library/Application Support/`.
The editor finds `moya` and its USD plugins beside itself, as on Windows and in the Flatpak.

**The dependencies all claim macOS on arm64.** vcpkg builds every package the tree names for
`arm64-osx`, as far as their ports say. The overlay ports in `ports/` were written for Windows
and Linux: oidn, its ISPC tool, OSL, OpenVDB, OpenUSD, thorvg, icu. HIP and CUDA have no macOS
build, so moya on a Mac renders on the CPU only. FMOD is left out of a release, as on the other
platforms.

**A macOS runner is small.** GitHub's standard arm64 macOS runner, `macos-26`, has 3 cores of an
M1, 7 GB of memory and 14 GB of disk. A Linux or Windows runner has 4 cores and 16 GB. A release
builds every package from source with no cache, as [Releasing.md](../contributing/Releasing.md)
says, and vcpkg's LLVM, for OSL, is the largest of them. A job runs for at most 6 hours. Whether
a cold build fits is not known until it is measured.

**Homebrew installs software in two forms**, and the form decides what a release has to be:

* **A cask** installs a built `.app`, usually from a `.dmg` or a `.zip` that a release attaches.
  macOS quarantines a file Homebrew downloads for a cask, so Gatekeeper checks the app when it is
  first opened. An app that is not signed with a Developer ID and notarized by Apple is refused,
  and the user has to allow it in System Settings. Homebrew removed its `--no-quarantine` flag in
  4.7, and said in 5.0.0 that it would disable every cask in its own `homebrew/cask` that fails
  Gatekeeper from September 2026.
* **A formula** builds from source, or installs a bottle: a binary built for a version of macOS
  and an architecture, published by the tap. A formula's files are not quarantined. A formula
  takes its dependencies from Homebrew's own formulae, and in `homebrew/core` it may not bundle
  what Homebrew already packages.
* **Homebrew's own taps**, `homebrew/core` and `homebrew/cask`, accept a project on its
  notability, and a project submitted by its own author is held to a higher bar. **A tap of the
  project's own** is any repository with formulae or casks in it, and has no such rule. A
  repository named `homebrew-<name>` is tapped as `brew tap <owner>/<name>`, and any other with
  its URL. A tap can build its bottles in GitHub Actions with `brew test-bot` and publish them
  with `brew pr-pull`.

**A Developer ID costs a yearly fee.** Signing for distribution outside the App Store and
notarizing need membership of the Apple Developer Program. There is no free signing service for
macOS as SignPath Foundation is for Windows.

Sources: [Homebrew 5.0.0](https://brew.sh/2025/11/12/homebrew-5.0.0),
[Homebrew 6.0.0](https://brew.sh/2026/06/11/homebrew-6.0.0/),
[Acceptable Casks](https://docs.brew.sh/Acceptable-Casks),
[Acceptable Formulae](https://docs.brew.sh/Acceptable-Formulae),
[How to Create and Maintain a Tap](https://docs.brew.sh/How-to-Create-and-Maintain-a-Tap),
[Bottles](https://docs.brew.sh/Bottles),
[GitHub-hosted runners](https://docs.github.com/en/actions/reference/runners/github-hosted-runners).

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0304 | macOS as a release platform: for which processors, from which version of macOS, and what moya renders on | [1](#step-1--the-record-macos-as-a-release-platform) |
| 0305 | The Vulkan driver the apps run on under macOS | [2](#step-2--the-record-the-portability-driver) |
| 0309 | How Homebrew installs a release, the shape of what it installs, and whether it is signed and notarized | [3](#step-3--the-record-how-homebrew-installs-it) |
| 0310 | What builds and tests on a macOS runner, and on which events | [4](#step-4--the-record-macos-in-ci) |

Each record step researches how established projects make the choice, and the owner chooses among
the options before the record is drafted. Projects worth reading:

* **For the shape of a release**: Blender, Godot, Inkscape, Krita and the Vulkan SDK's own apps.
* **For the portability driver**: Dolphin, PCSX2, RPCS3, Godot and the Vulkan SDK.
* **For Homebrew**: Blender, Krita, Inkscape, ffmpeg and neovim. Between them they use casks in
  `homebrew/cask`, formulae in `homebrew/core` and taps of their own.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-macos-as-a-release-platform) | The record: macOS as a release platform | `docs/adr` | **0304** | accepted |
| [2](#step-2--the-record-the-portability-driver) | The record: the portability driver | `docs/adr` | **0305** | accepted |
| [3](#step-3--the-record-how-homebrew-installs-it) | The record: how Homebrew installs it | `docs/adr` | **0309** | accepted |
| [4](#step-4--the-record-macos-in-ci) | The record: macOS in CI | `docs/adr` | **0310** | accepted |
| [5](#step-5--the-dependencies-on-arm64-osx) | The dependencies on `arm64-osx` | `vcpkg.json`, `ports`, `triplets` | 0304 | done |
| [6](#step-6--the-platform-free-libraries-with-apple-clang) | The platform-free libraries with Apple Clang | `api`, `CMakeLists.txt` | 0310 | done |
| [7](#step-7--moyas-cpu-device-on-arm64) | moya's CPU device on arm64 | `moya/libmoya/device` | — | done |
| [8](#step-8--the-whole-tree-on-macos) | The whole tree on macOS | all of the tree | 0304 | done |
| [9](#step-9--the-renderer-on-the-portability-driver) | The renderer on the portability driver | `api/render/realtime` | 0305 | done |
| [10](#step-10--the-macos-job-in-ci) | The macOS job in CI | `.github/workflows` | 0310 | done |
| [11](#step-11--the-apps-from-a-bundle) | The apps from a bundle | `cmake/v3dInstall.cmake`, `api/engine`, `vertical3d` | 0309 | done |
| [12](#step-12--the-macos-release-in-the-workflow) | The macOS release in the workflow | `.github/workflows/release.yml` | 0304 | passes on macOS 26; left to run on macOS 27 and on GitHub |
| [13](#step-13--signing-ad-hoc) | Signing ad hoc | `scripts/portable`, `Releasing.md` | 0309 | done |
| [14](#step-14--the-homebrew-package) | The Homebrew package | `homebrew`, `scripts`, `release.yml`, the tap | 0309 | passes on a Mac, left for the first release |
| [15](#step-15--the-documents) | The documents | `docs` | — | done |

## What blocks what

```
1 ADR ──┬──> 5 Dependencies ──┬──> 8 Whole tree ──┬──> 9 Driver ──┐
2 ADR ──┤                     │                   └──> 11 Bundle ─┼──> 12 Release ──> 13 Signing ──> 14 Homebrew
4 ADR ──┼──> 6 Apple Clang ───┤                                   │
        │    7 moya arm64 ────┘                                   │
        └──────────────────────────────> 10 CI job <── 8 ─────────┘
3 ADR ─────────────────────────────────────────────────────────────────────> 13, 14
                                                                  (all) ──> 15 Documents
```

Steps 1 to 4 and step 7 depend on nothing. Step 5 needs to know which processors and which
version of macOS step 1 chose. Step 6 needs step 4's record of what CI holds it to. Step 8 needs
the dependencies and the two ports beneath it. Step 9 needs a tree that builds and step 2's
driver. Step 10 runs what step 8 builds, on the events step 4 names. Step 11 needs the apps
running before it packs them. Step 12 needs the bundle and the job. Step 13 signs ad hoc, as step 3
decides. Step 14 needs a release with a macOS file attached.

## How every step is verified

* **On a Mac.** The owner has one, from 2026-12-23: a MacBook Pro with an M1 Pro, 8 CPU cores,
  16 GB of memory, 245 GB of free disk and Metal 4, on macOS 26.6.2. That meets step 2's floor
  of macOS 26. A step builds and runs its work there first. The macOS job of its pull request
  verifies it once step 10 lands, and before then a workflow the step adds does. A step that
  needs a person at a Mac, such as running the apps on KosmicKrisp or opening the installed app
  past Gatekeeper, says so in its state note and names who checked it.
* **Nothing else breaks.** Each step builds the whole tree on Windows in x64-Debug, and passes
  the Linux jobs and the Flatpak in its pull request.
* **The gates and the analysers.** A step that changes C++ or TypeScript is clean at every gate
  and at `/W4 /WX`. It builds the objects of the files it changes in the `verify` tree, and the
  whole tree is analysed before the branch is pushed, as
  [Linting.md](../contributing/Linting.md#analysing-a-change) has it. Boost.Test cases a step adds
  are checked by `failsfirst.ts` on the branch before it is pushed.
* **The changelog.** Each step that changes what a release ships adds its entry under Unreleased.

---

### Step 1 — The record: macOS as a release platform

Amends ADR-0166. ADR-0304 is accepted.

* **The processors.** Apple Silicon alone. Apple's last macOS for Intel Macs is 26, Homebrew
  drops them in September 2027, and a universal binary ships an Intel half no runner tests.
* **The oldest macOS.** The oldest version Apple still patches, rising when Apple stops
  patching it. The tree's floating-point `std::to_chars` needs 13.4, so the code sets no higher
  floor. Step 2's driver raises it to macOS 26, and step 5 finds out whether a dependency does.
* **What moya renders on.** The CPU. A Metal device is section 16 of
  [the moya rebuild roadmap](../roadmap/MoyaRebuild.md).
* **The shape** of what is installed depends on whether Homebrew installs a cask or a formula,
  so step 3 decides it.

[Releasing.md](../contributing/Releasing.md#what-a-release-is) states the rule.

### Step 2 — The record: the portability driver

Amends ADR-0304. ADR-0305 is accepted.

* **The driver.** KosmicKrisp alone. It conforms to Vulkan 1.4, Khronos recommends it and has
  deprecated MoltenVK, and GPU-assisted validation and debug printf work on it. It is built on
  Metal 4, so the release's floor is the later of the oldest patched macOS and macOS 26: 26
  today, since Apple patches 27, 26 and 15. MoltenVK for macOS 15 alone was weighed and
  rejected: two drivers to test for one version Apple stops patching in about a year.
* **The loader.** Each bundle carries the Khronos loader and the driver, with the driver's
  manifest pointing into `Contents/Frameworks`, so the apps load Vulkan as on the other
  platforms and the validation layers work.

[Device.md](../internals/realtime/Device.md#macos) and
[Releasing.md](../contributing/Releasing.md#what-a-release-is) state the rule.

### Step 3 — The record: how Homebrew installs it

ADR-0309 is accepted.

* **Signing.** Ad hoc, not notarized: the project has no Apple developer membership. A notarized
  cask, as Blender, Krita, Inkscape and Godot ship, was weighed and rejected for that cost alone.
* **How Homebrew installs it.** A formula, `vertical3d`, in the existing tap
  [farrcraft/homebrew-tap](https://github.com/farrcraft/homebrew-tap), which installs the
  release's archive by its checksum, as the tap's spyglass formula does. Homebrew does not
  quarantine what a formula downloads, so the apps open without a prompt. A cask that strips the
  quarantine, a cask the user allows by hand, and a formula built from source against
  Homebrew's packages were rejected. The project is below the notability bar of Homebrew's own
  repositories.
* **The shape.** The archive holds an app bundle for the editor, with moya and imagetool inside
  it, and one for each demo. The formula links each app's command into Homebrew's path. The
  apps live under Homebrew's prefix, not in /Applications.
* **Updating it.** The release workflow generates the formula from a template in this repository
  and pushes it to the tap with a deploy key of its own, as the tap's README says.

[Releasing.md](../contributing/Releasing.md#what-a-release-is) states the rule.

### Step 4 — The record: macOS in CI

Amends ADR-0107. ADR-0310 is accepted.

* **The runner.** GitHub's standard `macos-26` alone: 3 cores, free to a public repository, at
  most five macOS jobs at once. The larger runner is billed by the minute, and a self-hosted Mac
  has no machine to run on.
* **The device tests.** On lavapipe from Homebrew's `mesa`, against the same references as the
  other platforms. The runner's virtual GPU lacks Metal 4, and KosmicKrisp finds no device on it.
  MoltenVK finds one but is not the driver the release ships. CI never renders through
  KosmicKrisp, so a person on a Mac checks that a release draws correctly.
* **The tiers.** The core checks build the libraries that need neither a window nor a device
  with Apple's Clang and libc++, on every push. The long checks build the whole tree, run every
  suite and the device tests, install the bundles, run each app from them, and check that the
  loader finds the bundled driver.
* **The packages.** The macOS jobs read the feed, and packages.yml builds the macOS sets. A
  release restores nothing.

[CI.md](../contributing/CI.md#macos) states the rule.

### Step 5 — The dependencies on `arm64-osx`

Every dependency the release ships builds with vcpkg for the triplet step 1 chose, at the
deployment target it chose. An overlay port that fails on macOS is fixed in `ports/`, and the
fix is sent upstream where it belongs there. The ISPC tool that oidn needs is fetched for macOS.
A workflow the step adds builds the dependencies on a macOS runner, and its time is recorded in
the state note. If the cold build does not fit in 6 hours, the step records it. A release then
builds the packages in a job of their own that hands them on, as ctest's `release-packages` job
does on Windows.

**State, 2026-12-23.** Done. Both macOS sets build on the runner.

* **The triplets.** `arm64-osx` and `arm64-osx-release` name the compilers by their versions as
  `x64-linux` does, build static libraries, and set the deployment target to macOS 26.
* **The ports.** ISPC's port installs its macOS arm64 release. OIDN and OSL support macOS on
  arm64. OSL's LLVM is built with the AArch64 target on arm64 and x86 on x64, and with NVPTX
  everywhere but macOS. On Windows the OSL set asks LLVM for the same features as before, so
  LLVM's package is unchanged there.
* **The workflow.** packages.yml's `macos` job builds two sets on `macos-26`: the default
  features on `arm64-osx`, and moya's with OSL in Release alone on `arm64-osx-release`. Homebrew
  gives it Mono for nuget.exe, and the Bison and Flex OSL needs.
* **Checked locally.** vcpkg's install plans for both macOS sets pass every port's `supports`.
  The whole Windows Debug tree builds with the changed ports, and moya's 14 suites pass. No C++
  changed, so the verify tree has nothing new to analyse.
* **Run on pull request 39, 2026-12-18.** The default set built cold in 1 h 51 min. The OSL set
  built LLVM in 1.2 h and OpenUSD in 42 min, and stopped after 2 h 16 min at OSL's bitcode:
  LLVM's clang++ found no `<cstddef>`. OSL passes `-isysroot` to it only when
  `CMAKE_OSX_SYSROOT` is set, and vcpkg leaves it empty, so OSL's port now sets it to the SDK
  that `xcrun` names on macOS. On the other platforms the port configures as before.
* **The OSL set with the fix, 2026-12-18 to 2026-12-23, read from the logs.** With LLVM and the
  other packages restored from the feed, OSL built in 3 min on 2026-12-18 and the job passed
  (packages run 50396881835). With the 2 h 16 min before it, a cold OSL set takes about 2 h 20 min,
  which fits in 6 hours. No single run has built the whole set cold with the fix. Pull request 40
  rebuilt OpenUSD in 42 min and OIDN in 1.1 min, with the job at 46 min (run 51394393619). Its last
  run restored all 120 packages, OSL's among them, in under 3 min (run 51459794907).
* **Left.** Nothing.

### Step 6 — The platform-free libraries with Apple Clang

The libraries that the portable job builds with Clang on Linux also build and pass their suites
with Apple's Clang and libc++. Each fault found is fixed in the library, not by a guard for
Apple. ADR-0160's oldest Clang is checked against the version Apple's toolchain on the runner
matches.

**State, 2026-12-26. Done.** Every suite passes on the runner.

* **The job.** portable.yml's `macos` job runs build.sh's `libraries` stage on `macos-26`,
  with Apple's Clang and libc++, under both sanitizers, from the `arm64-osx` packages that step
  5's job builds. Homebrew gives it bash, Mono and Ninja.
* **The script.** build.sh and vcpkg.sh run outside the image: `V3D_SRC` and `V3D_WORK` stand
  for `/src` and `/work`, build.sh sources vcpkg.sh from beside itself, and the core count
  comes from `getconf` in place of `nproc`, which macOS lacks.
* **The oldest Clang.** Xcode 26.4 and later ship Apple Clang 21, which libc++ treats as newer
  than Clang 20, so ADR-0160's floor holds. The job prints the version it builds with.
* **Run on pull request 40, 2026-12-23.** The packages came from the feed, and the build took
  about 10 minutes with Apple Clang 21.0.0 (clang-2100.1.1.101), from Xcode 26.6. 20 suites
  passed. `material_materialx` hung in both runs whose logs were read, until the job's
  60-minute limit, with `atos` running beside it. `atos` is what a sanitizer's report is
  symbolized with, so a report is likely, but none reached the log. build.sh now gives ctest a
  timeout, so a suite that hangs fails in minutes.
* **The hang, read on the owner's Mac, 2026-12-23.** AddressSanitizer reported a
  container-overflow where `readLibraries()` walks a directory: a false report on a vector that
  Boost.Filesystem's uninstrumented code changes. The suite passes with that check off, and
  hung after the report with it on, with no `atos` running. build.sh and mac.sh now turn the
  check off and have a report exit rather than abort.
* **Passed on pull request 42, 2026-12-26.** All 22 suites pass, in 14 seconds, and the whole job
  took 11 minutes 25 seconds, with Apple Clang 21.0.0 (clang-2100.1.1.101).
* **Left.** Nothing.

### Step 7 — moya's CPU device on arm64

moya's CPU device builds and renders on arm64. Choosing a kernel library reads the CPU's
features only on x86-64. On arm64 the device has one kernel library, built from the branch of
`Boxes.h` without x86 intrinsics or from one written with NEON, whichever the benchmark shows
faster. The libraries' extension follows the platform. The step checks the arm64 kernels against
the x86 ones with moya's statistical oracle, on GitHub's arm64 Linux runner, which costs a public
repository nothing.

**State, 2026-12-25. Done.** Built and tested on the arm64 runner, with the faster box test kept.

* **The instruction sets.** `cpu::Isa` holds each architecture's own sets: SSE4.2, AVX2 and
  AVX-512 on x86-64, and `Neon` alone on arm64. `cpu::kIsas`, `kOldestIsa` and `kNewestIsa`
  name them, and the tests, the bench and the device's default use those in place of SSE4.2 and
  AVX-512. On arm64, `newestIsa()` reads no feature and gives `Neon`. The CMake property
  `V3D_MOYA_CPU_ISAS` lists the libraries to build, copy and install, `neon` on arm64.
* **The box test.** The arm64 library builds `Boxes.h`'s new branch without intrinsics. Each
  maximum and minimum keeps its second operand as SSE's does. Over two million random nodes, with
  zero and negative-zero directions, origins on planes and empty children, it gives the same mask
  and bit-identical distances as the SSE4.2 and AVX2 branches. Its arm64 build gives the same
  results under qemu, and Clang vectorises it to four-wide Advanced SIMD. A profiled render
  reads the virtual counter on arm64 in place of `rdtsc`.
* **The extension.** The CPU libraries and `moya_osl` are loaded as `.dylib` on macOS.
* **CI.** portable.yml's `arm64` job runs build.sh's moya stage on `ubuntu-26.04-arm`, as a
  core check. packages.yml's `linux-arm64` job builds moya's packages on the new `arm64-linux`
  triplet through build.sh's `moya-packages` stage. ISPC's port installs its Linux arm64
  release, and OIDN supports Linux on arm64.
* **Checked locally.** Both arm64 sources compile with Clang 20 for `aarch64-linux-gnu` at
  `-Wall -Wextra -Werror`. moya and its bench build on Windows, its 14 suites pass, and the
  verify tree is clean.
* **Run on pull request 39, 2026-12-18.** packages.yml's `linux-arm64` job built moya's
  packages cold in 1 h 25 min.
* **Run on pull request 40, 2026-12-23, read from the logs.** portable's `arm64` job passed twice,
  from the feed's packages, with Clang 20.1.8 and under both sanitizers. All 14 of moya's suites
  passed, against the references the x86-64 jobs check. The job took 26 min 40 s, of which the
  suites took 11 min 32 s (portable run 51459794796, and run 51443267238 before it). The packages
  job took under 4 min with everything restored.
* **The two box tests, 2026-12-23.** `Boxes.h` has a second arm64 branch, written with NEON
  intrinsics, which only `MOYA_CPU_NEON_INTRINSICS` builds. moya still ships the branch without
  intrinsics. `moya_bench_boxes` (`moya/bench/boxes`) times builds of the CPU library against
  one another over three scenes, and `scripts/portable/boxes.sh` builds both branches and runs
  it. It stands in for moya_bench, which needs all of libmoya and OpenUSD.
* **Checked locally.** Under qemu, with Clang 23, the two branches give the same children at equal
  distances over two million random nodes, with zero and negative-zero directions, origins on
  planes and empty children. boxes.sh ran whole there on fewer rays, and every library found the
  same hits. Its rates under qemu mean nothing.
* **Run on the owner's M1 Pro, 2026-12-24**, with Apple Clang 21.0.0 (clang-2100.4.1.1). The
  intrinsics run at 1.066 times the rate of the branch without them, over every row, and are faster
  in all six. The second copy of that branch runs at 1.000 times, and strays by 0.5% at most in one
  row. Every library finds the same hits. The intrinsics are kept.
* **The branch kept, 2026-12-25.** `Boxes.h` has one arm64 branch, the one with intrinsics, built by
  `MOYA_CPU_NEON`. The branch without them, `MOYA_CPU_NEON_INTRINSICS`, `moya/bench/boxes` and
  `scripts/portable/boxes.sh` are deleted, and Traversal.md states the branch kept.
* **Checked locally, 2026-12-25.** moya's 14 suites pass on Windows. Both arm64 sources compile with
  Clang 20 for `aarch64-linux-gnu` at `-Wall -Wextra -Werror`. Under qemu the branch kept gives the
  same children at equal distances as the one deleted, over two million random nodes. moya's
  suites pass with this branch on the owner's M1 Pro, in step 8's third run.

### Step 8 — The whole tree on macOS

Every target builds and every suite passes on macOS. Each `_WIN32` branch whose other side
assumes Linux is read and made right for macOS. They are in the log's append sink, the
engine's application, the editor's render process and controller, and moya's executable. moya's
device and OSL libraries load through `dlopen` and its search path. The editor finds moya, and
moya its USD plugins and `moya_osl`.

**State, 2026-12-25. Done.** The whole tree builds on the owner's M1 Pro, and no suite fails there.

* **The executable's directory.** `executableDirectory()` asks macOS through
  `_NSGetExecutablePath()` and follows a link to the program. moya finds `hdMoya` through it. It
  found it through OpenUSD's `ArchGetExecutablePath()`, which follows no link on macOS. A new case
  of moya's `tools` part, built everywhere but on Windows, runs moya through a link.
* **The render process.** `runProgram()` takes the environment from `_NSGetEnviron()`, since no
  header of macOS's declares `environ`.
* **Read, and right as they are.** The log's append sink, since `O_APPEND` holds on macOS too. The
  engine's application, whose directories SDL gives. The controller's name for moya. The loaders of
  the CPU's libraries and of `moya_osl`, which already take `.dylib`.
* **The deployment target.** The root CMakeLists.txt sets `CMAKE_OSX_DEPLOYMENT_TARGET` to 26.0 on
  a Mac, as the triplets do. libc++'s `from_chars` for floating point, which the tree uses, needs
  macOS 26.0 by LLVM's own table.
* **The script.** `whole.sh` runs on a Mac, outside the image. It has been rehearsed under bash
  3.2 with stand-in tools, through a pass, a missing tool, and a failed configure, build and suite.
* **Checked against libc++.** Every C++ source of the Windows build but the add-on for Blender
  passes a syntax check on Linux, by Clang 20 with libc++. vcpkg's headers came from the Windows
  install, and `int64_t` was made `long long`, as macOS has it. The two macOS branches pass with
  stand-ins for Apple's headers. Nothing was linked.
* **The stack of a thread.** macOS gives a new thread 512 KB, where Windows gives 1 MB. On Windows,
  `moya_hydra` and `vertical3d` pass with that limit set in their executables.
* **On Windows**, moya's 13 tests, `log`, `engine` and `vertical3d` pass. The verify tree has not
  analysed the changed sources.
* **oneTBB is shared on macOS.** Both macOS triplets build the `tbb` port as a shared library, and
  every other package as before.
  [Dependencies.md](../contributing/Dependencies.md#onetbb-on-macos) says why. The sources of
  oneTBB 2023.2, OpenUSD 26.08, OIDN, OpenVDB, vcpkg and CMake bear it out: oneTBB calls a static
  build unsupported, and its thread limit is held by each copy. About twenty of OpenUSD's
  libraries link it, not `hdMoya` and moya alone. macOS binds each to the copy its own link found,
  so some may share one and others not, by the order they were linked in.
* **What was checked of it.** vcpkg's install plans for both macOS sets are the same as before the
  change, and the triplets give `tbb` alone a shared build. `usd`, `openvdb` and `oidn` are the only
  ports in either set that link oneTBB. Each finds it through its CMake package, as in the Windows
  build, where it is shared too. By the sources, a built program finds it through its run path.
  Nothing has been built for macOS with it.
* **Every macOS package is built again**, not only those that use oneTBB, since a triplet's hash is
  in the ABI of each. By step 5's times that is about 1 h 51 min for the default set and 2 h
  20 min for OSL's in packages.yml. portable's `macos` job fails until that run has filled the
  feed, and is then run again.
* **Run on the owner's M1 Pro, 2026-12-24.** `whole.sh` stopped at its packages. `tbb` was built
  as a shared library, and then `oidn` failed as it configured, after 6 seconds. Nothing of the
  tree was built. The error is OIDN's "Need at least version 1.30.0" of ISPC. The port installs
  1.32.0, so OIDN read no version from `ispc --version`.
* **The cause, confirmed on the Mac.** The installed `ispc` is killed as it starts, with exit code
  137, and `codesign` calls its signature invalid. ISPC's release is signed with its maker's
  certificate. vcpkg adds a run path to every macOS executable a port installs, which breaks that
  signature, and macOS then kills the program as it starts. ISPC links only the system's libraries,
  so it needs no run path. A port turns the edit off with `VCPKG_FIXUP_MACHO_RPATH`, as vcpkg's own
  ports of Node.js and CastXML do. Why the CI runner's copy ran is not known.
* **The fix, not yet run on a Mac.** `ports/vcpkg-tool-ispc` turns the edit off on macOS and on
  Linux, so vcpkg changes no file once the port has run, and then runs the `ispc` it installed. In
  the Linux image the installed compiler is the release's, byte for byte, and compiles a kernel. A
  stand-in that is killed as it starts fails the port, which names the command. On Windows the
  changed port installs, OIDN builds with it, and moya's `transport`, `volumes`, `scene`, `tools`
  and `stages` tests pass.
* **The logs of a failed package.** `whole.sh` prints them when the configure fails: a log of up to
  200 lines whole, and the first errors and the last 200 lines of a longer one. It was rehearsed
  under bash 3.2 with stand-in tools, through a failed package, a failed configure with no package
  at fault, a failed build and a pass. As the image it was rehearsed through a failed package and
  a pass.
* **Second run on the owner's M1 Pro, 2026-12-25, at `42a1fc37c`.** ISPC starts, every package
  builds, and the whole tree builds and links. Of 59 suites, 52 pass, two fail and five skip.
  * **OpenEXR stops a USD render.** moya reports "Cannot register image file attribute type "box2f".
    The type has already been registered". It stops `volumes-glass` and `textured` in
    `moya_stages`, and the robot's USD render in `vertical3d`. The likely cause, not yet confirmed,
    is two static copies of OpenEXR in one process, moya's and `hdMoya`'s.
  * **Two USD pictures differ from their RIB ones** by more than the noise, `materials-surfaces`
    and `volumes-fire` in `moya_stages`. The cause is not known. It may be the same one.
  * **The robot's USD export holds -180 where the committed file has 180**, at line 330. The two are
    the same turn. The rounding on arm64 decides the sign.
  * **The five suites that need Vulkan skip**: `render_device`, `render_window`, `ui_device`,
    `ui_window` and `vertical3d_device`. lavapipe's driver file was found. ctest prints no reason
    for a skip, so why is not known.
* **One cause explains the first two faults, and it is shown on Linux.** moya and `hdMoya` each
  hold libmoya, OpenEXR and OpenVDB. macOS binds a strong symbol within its image and a weak one,
  such as a template's function, to the first image that exports it. `hdMoya` then runs partly in
  moya's copies. In the Linux image, moya and `hdMoya` were linked with lld to bind the same way,
  with OpenEXR, MaterialX and OpenVDB built without inlining, as a Debug build is.
  * `volumes-glass` and `textured` stop with the Mac's own message about "box2f". Each copy of
    OpenEXR registers its types once, through a weak function that reaches moya's table both
    times.
  * `materials-surfaces` differs by 14.7645941 and 45.497818, the Mac's numbers exactly. The log
    says `blocks.png` cannot be read as a texture, for the same "box2f". Only a run with no made
    texture in its cache gives a picture. With one, it stops as the other two do.
  * `volumes-fire` differs by 17.2485371 and 299.331482, where the Mac has 17.2485313 and
    299.331421. The log says the grid cannot be read, because its "Grid type is not registered".
  * The two pictures appear only when the module's own templates also bind within it. With those in
    moya's copy as well, `materials-surfaces` stops and `volumes-fire` passes. Why the Mac bound
    them so is not known. Its numbers say that it did.
* **The fix.** `v3d_private_symbols()` makes `hdMoya` export no symbol on Linux and macOS. Linked
  as above with the fix, moya's suites pass in the image, those four scenes with an empty and a
  full texture cache. lld's Mach-O linker shows the macOS option takes the weak function out of
  the module's exports and its weak binding. A new case of `moya_hydra` holds the module to it off
  Windows. No tolerance changed, and no triplet or package did, so the Mac builds no package
  again.
* **What is not shown.** `moya_osl` holds static copies too, on a macOS build with
  OSL, which no run builds yet.
* **The robot's sign.** The USD writer gives half a turn as 180 in every order, never as -180.
  `robot.usda` and `blender_robot.usda` are made again. A new case of `interchange_usd` holds it.
* **The skips.** `whole.sh` prints what each skipped suite wrote, which is the reason it gives. On
  a Mac it also asks Vulkan's loader for its errors and warnings. It was rehearsed under bash 3.2
  with stand-in tools, through skipped suites, a failure and a pass.
* **Third run on the owner's M1 Pro, read 2026-12-25.** The whole tree builds and links. Of 59
  suites, 54 pass, none fails and five skip. `moya_stages`, `moya_hydra` and `vertical3d` pass, so
  the fix of `hdMoya` and the robot's sign hold with Apple's linker and dyld.
* **Left.** Nothing. The five skipped suites belong to step 9.

### Step 9 — The renderer on the portability driver

Every app opens a window and renders on step 2's driver. The device chooser accepts the
portability driver and asks for nothing it does not offer. A feature the renderer needs that the
driver lacks is either made optional with what the app does without it, or recorded as a reason
step 2's record was wrong. The device tests run on lavapipe in CI, as step 4's record says, and
match the references the other platforms use. A person on a Mac runs every app on KosmicKrisp,
and the state note names who checked it.

**State, 2026-12-26. Done.** The device and window suites pass on a Mac, with lavapipe and with
KosmicKrisp. The owner ran every app on KosmicKrisp, and each looked right.

* **The validation layer.** The layer's manifest names `libVkLayer_khronos_validation.dylib` without
  a directory, and macOS does not search Homebrew's directories for it. `whole.sh` names the
  directory in `DYLD_FALLBACK_LIBRARY_PATH`. Without that the layer is not loaded, and the suites
  that need validation fail.
* **Run on the owner's M1 Pro, 2026-12-25.** `whole.sh test` without moya's suites: all 46 pass and
  none skips. `render_device`, `render_window`, `ui_device`, `ui_window` and `vertical3d_device`
  draw with lavapipe under the validation layer. The run used the programs step 8's third run
  built.
* **KosmicKrisp, the same day and programs.** `whole.sh test` again without moya's suites, with
  `VK_DRIVER_FILES` naming Homebrew's `kosmickrisp_mesa_icd.aarch64.json`: all 46 pass and none
  skips. The device chooser accepts the driver as it is, and no feature had to become optional.
* **The apps, run by the owner on the M1 Pro, 2026-12-26.** `scripts/portable/apps.sh` starts each
  app on KosmicKrisp in turn, asks whether it looked right, and reports its device and what the
  validation layer said. pong, tetris, voxel, odyssey, diorama and the editor all looked right and
  exited with 0, on macOS 26.6.2 and Mesa 26.3.3. The validation layer reported nothing.
* **What the driver lacks.** The editor warns that line and point fill are not supported, since
  the driver does not offer `fillModeNonSolid`. The renderer already asks for that feature only
  where it is offered, and the editor draws those faces filled.
* **The suites on that build.** The owner ran them on the Mac again on 2026-12-26, after the apps
  were built again, and reports that they pass.
* **Left.** Nothing.

### Step 10 — The macOS job in CI

The workflows build and test what step 4's record names, on the events it names. Each job's time
is recorded in the state note.

**State, 2026-12-27: done.** The fourth run to reach the suites on pull request 42 passed in every
part.

* **The core check** is portable.yml's `macos` job, from step 6.
* **The long check** is a new `macos` job in whole.yml, on `macos-26`. long.yml and scheduled.yml
  call whole.yml already, so it runs with the label, on a push to main and on Monday's schedule. It
  runs `whole.sh` as on the owner's Mac: the whole tree, and every suite, with lavapipe. Its
  packages come from the feed. Its limit is 120 minutes.
* **A skip fails it.** `V3D_WHOLE_SKIPS=0` makes `whole.sh` fail when a suite is skipped, and name
  it at the end. The Linux jobs do not set it. The Mac's last runs skipped nothing.
* **Checked locally.** `whole.sh` was rehearsed under bash 3.2 with stand-in tools, through a skip
  with the variable at 0 and at 1, a pass and a failure. actionlint, zizmor and the review gates
  pass on the changed files.
* **The bundles were left to step 11**, which adds their check to whole.yml's `macos` job.
* **Files.** `whole.yml`, `long.yml`, `portable.yml`, `whole.sh`, CI.md, Build.md and Testing.md.
* **The first run, on pull request 42, 2026-12-26.** packages.yml filled the feed with `arm64-osx`
  in 2 hours 12 minutes, and portable.yml's job passed. GitHub had no macOS runner free for
  whole.yml's job, and cancelled it after 15 minutes, before it started.
* **The four runs that reached the suites, 2026-12-27.** The build fits in the runner's memory, and
  the window suites open their windows on its desktop. 80 GB of disk is free at the end.
  * The first stopped `moya_paths` at its 30-minute limit. moya's CPU libraries are optimised in a
    Debug build since then, and `moya_paths` is four suites.
  * The second took 58 minutes. Every suite passed, and `bundles.sh` misread its own log.
  * The third took 41 minutes. The bundles passed, and `engine` failed in one case, which assumed
    that a 10 ms wait takes no longer than 33 ms. The case now measures the wait.
  * The fourth passed in 64 minutes, with every suite and the bundles. 34 of them were the build.
* **Left**: nothing.

### Step 11 — The apps from a bundle

The install rules build the bundles step 3 chose. Each app finds its data in
`Contents/Resources`, its libraries in `Contents/Frameworks` through its rpath, and the driver
and its ICD file inside the bundle. The user's files go where `SDL_GetPrefPath()` puts them. Each
bundle has an `Info.plist` holding the release's version, an icon, and the third-party notices.
An app also runs from a command linked to it from outside its bundle, as the formula links
them. The step's test installs the tree and runs every app from it, as the Windows release does.

`Contents/Frameworks` carries oneTBB's two libraries, under the names
[Dependencies.md](../contributing/Dependencies.md#onetbb-on-macos) gives. Nothing imports the
allocator, `libtbbmalloc`, so a scan of the apps' imports misses it, and oneTBB runs without it and
reports nothing. The install rule names it, and the test checks that it is there. An editor's
bundle holds one copy of each, which moya, `hdMoya` and OpenUSD's libraries all load.

**State, 2026-12-27: done.** `bundles.sh` passes on the owner's M1 Pro, with the driver the bundles
carry, and in whole.yml's `macos` job.

* **The bundles.** One for each windowed app. The editor's also holds moya, imagetool and
  `vertical3d-headless`. [Build.md](../contributing/Build.md#on-macos) gives the layout and the
  rules, and [Dependencies.md](../contributing/Dependencies.md#the-vulkan-driver-on-macos) the
  driver, which is LunarG's build.
* **The apps.** The engine finds `Contents/Resources` from the executable's own path, and names
  the bundle's driver to Vulkan's loader. The editor finds moya through the engine's
  `programsPath()`, which leads from a bundle's resources to its programs.
* **The check** is `scripts/portable/bundles.sh`. whole.yml's `macos` job runs it with lavapipe
  after the suites, and fetches the driver with `driver.sh` before the build.
* **Checked on Windows.** The generated install rules are the same as before the change. The
  bundle rules ran in the Linux image on a stand-in project that Clang built for arm64 macOS, and
  `bundles.sh` under bash 3.2 with stand-in tools, through a pass and through each failure.
  Only the download of `driver.sh`, its hash and the place of the installer in it were checked.
* **Files.** `cmake/v3dInstall.cmake`, `v3dInstallBundle.cmake`, `Info.plist.in`,
  `v3dHelpers.cmake`, the two `CMakeLists.txt` of moya and its OSL library, `api/engine/Bundle.*`
  and `Application.*`, `Controller.cxx`, `scripts/icns.ts`, `notices.ts`, `precommit.ts`,
  `driver.sh`, `bundles.sh`, `whole.sh` and `whole.yml`.
* **Run on the owner's M1 Pro, 2026-12-27.** `bundles.sh` passed the bundles, their signatures,
  the apps' own driver, moya's two renders, imagetool and the batch. The six windowed apps stopped
  with "Unable to create vulkan instance - layer not present". The loader listed Homebrew's
  validation layer and could not load its library, as step 9's note on the layer says.
* **The fix.** `Instance` makes the instance without the layer when its library cannot be loaded,
  and logs a warning. `a_validation_layer_that_cannot_be_loaded_is_left_out` in `render_device`
  covers it. Where the layer cannot be loaded, the suites that require it now fail, where they were
  skipped. `ui_window` does not require it, and runs. Files:
  `api/render/realtime/vulkan/device/Instance.*` and `api/render/tests/`.
* **Run again on the owner's M1 Pro, 2026-12-27.** Everything passed, the six windowed apps among
  it.
* **For step 12**: it checks that `oslc` starts from the bundle, since the check's build has no OSL.

### Step 12 — The macOS release in the workflow

`release.yml` builds the macOS release from the tag with the release options, runs every app from
the install, and attaches the archive of the bundles step 3 chose, named
`vertical3d-<version>-macos-arm64.<extension>`. The release job attests it with the others.

**State, 2027-01-01: `release.sh` passes on the owner's Mac, and has not run on GitHub.** The owner
reports that it passed without errors after the corrections below, and then `formula.sh` did. The
suite `colour` therefore holds on arm64 within its new tolerances. No time was noted. That was on
macOS 26.

**On macOS 27.3.1 `release.sh` fails**, on the same Mac after its upgrade. The suite `render`
stopped with SIGTRAP after 0.28 seconds and wrote nothing. The other 65 suites passed,
`render_device` and `render_window` among them. The script stops at a failed suite, so `check` and
`archive` did not run. The crash report says that a freed block of memory had been written to. The
case `no_preference_takes_unorm` met it, and the write came before.

* **The cause is a fault in the suite's own case `only_what_is_due_is_collected`.** It declared the
  vector its callbacks write to after the `Retirement`. The vector was therefore freed first, and
  the `Retirement`'s destructor then ran the callback still held, which appended the number 3 to
  freed memory. The vector is declared first now. The library is not at fault.
* **The evidence.** AddressSanitizer with GCC in the Linux image stops the suite in that case, two
  cases before the one that crashed on the Mac. In the crash report, a register of the allocator
  holds a word whose low half is the number 3.
* **Why CI did not find it.** Its sanitizers run the libraries that need neither a window nor a
  device, and `render` is not among them.
* **Left.** `bash scripts/portable/release.sh` on the Mac with macOS 27. The fix has not run there.
* **Files of this correction.** `api/render/tests/vulkan/frame/RetirementTest.cpp`.

**The runs on macOS 26, and what they corrected:**

* **The first run, on the M1 Pro at e079ad136.** `release.sh` built the packages and the tree, with
  OSL. Two suites failed, `colour` and `vertical3d`, and it stopped there. `archive`, step 14's
  `formula.sh` and `check` were then run by hand, in that order.
* **What it settled.** The tree builds in Release with Apple's Clang and OSL. `check` passed
  everything but the batch: every app from its bundle, its own driver, moya's three renders, `oslc`
  and `oslinfo`.
* **What it did not.** `archive` packed the bundles of an older build, 0.3.0-dev, since `check` had
  not run yet. It stopped at its comparison, before it verified a signature. No archive of
  0.4.0-dev has been packed, and no time was noted for CI.md.
* **The suite `vertical3d`** failed in one case. A layer's image such as `C:/art/hat.png` was taken
  for a path within the project, since Boost reads a drive on Windows alone. `File::inProject()` now
  gives one answer on every platform, for a backslash too. A project's manifest had a check of its
  own with the same fault, and took `/main.v3d` on Windows. It uses the same function now.
* **The suite `colour`** failed in one case. OpenColorIO finds each gamma of the gamut's upper hull
  by a search that the last bit of a colour decides. arm64's fused multiply-adds give other gammas.
  OpenColorIO 2.6.0's own code for the tables, built for arm64 and run in an emulator, differs first
  at the entry the Mac named, by 2.7e-5 of its size. At most it differs by 1.7e-4. A thousand random
  roundings reached 6.6e-4. The gammas may now differ by 1e-3 and the reach table by one step of its
  search. The rest keeps 1e-5. A failure prints both numbers.
* **The batch of `check`** failed on `~/Repos/vert/libusd_ar.dylib`, which does not
  exist. It is the start and the end of one path in the bundle, without the 64 characters between.
  dyld writes in pieces of 32, and two moyas printed at once. The batch now renders one frame at a
  time, and a path with no file at it is logged and not reported.
* **`archive`** failed on a `.DS_Store` beside the bundles. It now passes over Finder's files there,
  and fails on one inside a bundle. `codesign` passes over such a file in a bundle's resources.
* **The comparison** is `scripts/portable/compare.sh`'s now. macOS's `diff -r` had compared
  `Resources/materialx` and `Resources/usd`, by the links to them from `MacOS` and `Frameworks`, and
  reported the second visit. FreeBSD's source, which macOS's is made from, says so. It could not
  tell a link from a copy. The new one follows no link.
* **Checked on Windows.** The three scripts ran under bash 3.2 with stand-in tools, as they were and
  as they are. The old ones failed with the Mac's own messages, but for the directory loops, which
  the `diff` there does not report. The new ones pass there. They still fail for a real stray
  library, for a file changed under a link and for a link that became a copy. They fail for a Finder
  file in a bundle too, and for anything else beside the bundles.
* **Left.** A whole run on macOS 27. A run of `macos.yml` on GitHub, once
  it is on `main`, and its time in CI.md.
* **Files of this part.** `vertical3d/src/scene/image/File.*`, `vertical3d/src/store/Project.cxx`,
  `FiguresTest.cxx`, `ProjectTest.cxx`, `api/colour/tests/DisplayLightTest.cxx`, `compare.sh`,
  `release.sh`, `bundles.sh`, `formula.sh`, Releasing.md and editor/Files.md.

**As it was written, 2026-12-31:**

* **The workflow.** `release.yml` calls a new `macos.yml`, with `cache-mode: none`, and the release
  job waits for it. Its one job runs `scripts/portable/release.sh`, a stage a step: the packages,
  the build, every suite, the apps from their bundles, and the archive. It uploads the archive as
  `release-macos`, which the release job takes with the others.
* **The build** is `whole.sh`'s with `V3D_WHOLE_RELEASE` set: Release, the release options, OSL on,
  and every package from `arm64-osx-release`. Without the variable `whole.sh` and `bundles.sh` do
  what they did before.
* **One job, by step 5's times.** OSL's set took about 2 h 20 min cold, and the release adds the
  window's and the base packages in Release. The tree and its suites took about an hour in
  whole.yml. That is an estimate of four hours, and the limit is six. If a run does not fit, the
  packages move to a job of their own that hands their archives on.
* **The archive is a `.tar.gz`**, which Homebrew and Finder both open.
* **`oslc` from the bundle**, which step 11 left to this step. On a release's build, `bundles.sh`
  runs `oslc` and `oslinfo`, and moya renders OSL shaders. It fails when one of them loads a library
  from outside the bundle.
* **Checked on Windows.** The three scripts were rehearsed under bash 3.2 with stand-in tools:
  every stage as a development build and as 0.4.0-rc.1, and the failures. Those of the build were
  a wrong or malformed version, a missing tool, a failed package, build and suite, and a skipped
  suite. Those of the bundles were an `oslc` that fails or loads a stray library, no OSL, and
  another version. actionlint, zizmor and the review gates pass.
* **Monday's run builds it too.** `scheduled.yml` calls `macos.yml` beside the Windows and Flatpak
  builds, and its report names the result. That is 15 jobs at once of the 20 the Free plan runs, and
  two macOS jobs of its five, or four while `packages.yml`'s daily run is still going.
* **`moya_osl` exports its table alone** on Linux and macOS, as `hdMoya` exports nothing. It holds
  static copies of OpenEXR and OpenImageIO, and macOS bound `hdMoya`'s copies to moya's in step 8.
  `v3d_private_symbols()` takes the functions a module exports, and does nothing on Windows. A case
  of OSL's suite, `moya_osl_library_exports_its_table_alone_test`, holds it, except on Windows.
* **Checked in the Linux image**, with OSL built static over Ubuntu's LLVM 21. `moya_osl.so`
  exported 88,410 symbols before the change, and one after it. The new case failed before and passes
  after, and the other cases that build there pass both times. Four files of cases were left out,
  since they need MaterialX's OSL generator, `moya` or `moya_bench`, and the image's packages have
  neither the generator nor OpenUSD. The warnings were not errors there, since GCC 15 finds one in
  `Shading.cxx`, a file this step did not change.
* **Not run.** The cold packages in one run and their time, and the archive of this build. On
  GitHub, once `macos.yml` is on `main`:
  `gh workflow run macos.yml --ref main`. The step of its job that runs the suites is the only one
  in CI that runs the new case. `osl.yml` is on Windows, and the Flatpak builds `moya_osl` and no
  suite.
* **For step 13.** `bundles.sh` already signs the bundles ad hoc before it runs the apps, and the
  archive holds those bundles. Nothing verifies them again after the apps have run.
* **Files.** `release.yml`, `macos.yml`, `scheduled.yml`, `release.sh`, `whole.sh`, `bundles.sh`,
  `cmake/v3dHelpers.cmake`, `moya/libmoya/osl/library/CMakeLists.txt`,
  `moya/tests/osl/ShadingSystemTest.cxx`, Releasing.md, CI.md and Build.md.

### Step 13 — Signing ad hoc

The workflow signs each bundle ad hoc, as a whole, after the last change to any file in it, as
arm64 requires. The release is not notarized. The step checks that each bundle passes
`codesign --verify --deep --strict`, and that each app still runs once the formula has
installed it, since Homebrew may rewrite and re-sign a library it installs.

**State, 2027-01-01: done.** `release.sh` and `formula.sh` both passed on the owner's Mac, so each
bundle verifies as it comes out of the archive and once Homebrew has installed it. In step 12's
first run each bundle of 0.4.0-dev verified after its signing and again after its programs had run,
so no app writes into its bundle. `archive` stopped before its `codesign`. The bundles that Homebrew
unpacked from an archive and installed did verify, in step 14's run, and were of 0.3.0-dev.

* **The signing** is `bundles.sh`'s from step 11, which signs each bundle after the install and
  before the apps run. The install is the last thing that changes a file in one.
* **Verified twice more.** `bundles.sh` has `codesign` verify each bundle again after every program
  has run. `release.sh`'s archive stage verifies each bundle it unpacks from the archive.
  `macos.yml` runs both and `whole.yml` runs `bundles.sh`, so neither workflow has a new step.
* **Checked on Windows.** `release.sh`'s `check` and `archive` stages were rehearsed under bash 3.2
  with stand-in tools, as a development build and as 0.4.0-rc.1. Each fault failed
  the stage it should:
  * `check`, for a program that adds a file to its bundle or changes one there, a signing that
    fails, and a missing bundle.
  * `archive`, for a file changed between the two stages, and for a data file beside the code, whose
    signature the archive leaves out.

  The stand-in for `codesign` was written for the rehearsal. It shows what the scripts do with an
  answer, and not what `codesign` answers. actionlint, zizmor and the review gates pass.
* **For step 14.** Check that each app still runs, and that its bundle still passes
  `codesign --verify --deep --strict`, once the formula has installed it. Step 14's `formula.sh`
  does both.
* **Files.** `bundles.sh`, `release.sh`, a comment in `macos.yml`, Releasing.md, CI.md and Build.md.

### Step 14 — The Homebrew package

The formula `vertical3d` is generated from a template in this repository, and passes
`brew audit --strict` and `brew style`, as the tap's check workflow runs them. It installs on a
macOS runner, and its test runs an app with `--version`. A release pushes the formula to the
tap with its version and checksum, with a deploy key of this repository's own, after rebasing on
the tap's main as the tap's README says. The tap's README lists the formula. The step installs
the first release with `brew install farrcraft/tap/vertical3d` on a runner and records it.

**State, 2027-01-01: `formula.sh` passes on the owner's Mac, and nothing has run on GitHub.** The
owner reports that it passed without errors after step 12's whole `release.sh`. An earlier run also
passed, with an old archive. That archive was of 0.3.0-dev, from bundles of an older build. The
formula passed its style, its audit and its test, and `codesign` verified each installed bundle.
moya and the six apps drew. The comparisons before and after printed no difference, and could not
have shown a link that became a copy, as step 12's note says.

* **The formula** is `homebrew/vertical3d.rb.in`. `scripts/formula.ts` fills in the URL and the
  checksum, and `scripts/tap.ts` pushes it. Releasing.md's "The Homebrew formula" describes all
  three. A candidate is not pushed, and an earlier version never replaces a later one.
* **The workflow.** `release.yml` has two new jobs after the release. `formula` writes the formula
  from the published archive and pushes it to the tap. `installed` runs
  `brew install farrcraft/tap/vertical3d` on a macOS runner and checks it.
* **The check step 13 left** is `scripts/portable/formula.sh`. It needs no release: `macos.yml` ends
  with it, on the archive it packed, so it also runs each Monday. It compares every installed file
  with the archive's, has `codesign` verify each bundle, and runs every command.
* **Homebrew does rename libraries**, by its source, which was read on 2027-01-01. It gives each
  library a new name unless the formula sets `preserve_rpath` and the name begins with `@rpath/`. It
  then re-signs that library alone, and the bundle's signature no longer holds. The formula sets it,
  and `bundles.sh` now renames a library that is named otherwise before it signs. Whether LunarG's
  KosmicKrisp is one is not known here. Homebrew also drops a run path that names the same
  directory as another in the file, which the comparison would show.
* **Checked on Windows.** In Homebrew 7.0.25's Linux image, the formula passes `brew style` and
  `brew audit --strict`. `formula.sh` ran whole there on stand-in bundles, with a stand-in
  `codesign` and the formula's two requirements taken out. Both modes passed. It failed for a
  wrong version, a file changed by the install and a signature that does not verify. It also
  failed for an app that fails and one that writes into its bundle. Each time it took away what it
  had installed. Homebrew's renaming runs on macOS alone, so none of this shows it. `bundles.sh`'s
  renaming ran under bash 3.2 with stand-in tools. `scripts/tests/formula.test.ts` covers
  `formula.ts`, and `tap.ts` against repositories on the machine.
* **Left for the owner, before the first release with a macOS file.** The tap's deploy key and the
  environment `homebrew-tap`, as Releasing.md's "Setting up the tap's key" says. In the tap: its
  README's table and list name `vertical3d`, and its check workflow runs `brew trust farrcraft/tap`
  before the audit. Homebrew 7 refuses to audit a formula of a tap that is not trusted.
* **Left.** The first release's jobs `formula` and `installed`, and a record here of that install.
* **Files.** `homebrew/`, `scripts/formula.ts`, `tap.ts`, `precommit.ts`, `README.md`,
  `tests/formula.test.ts`, `portable/formula.sh`, `portable/bundles.sh`, `release.yml`, `macos.yml`,
  Releasing.md and CI.md.

### Step 15 — The documents

[Releasing.md](../contributing/Releasing.md) says what the macOS release is and how it is made.
[Install.md](../manual/Install.md) gains "On macOS", with the `brew` commands, and how to allow
each app in System Settings when the archive is downloaded directly.
[Build.md](../contributing/Build.md) says how to build on macOS. [CI.md](../contributing/CI.md)
lists the macOS jobs. CLAUDE.md's description of the platforms moves with the tree.
The CHANGELOG has its entry.

**State, 2027-01-01: done.** Each document says what holds before the first macOS release.

* **Install.md** has "On macOS": Homebrew, the archive with Apple's steps in System Settings, where
  the apps keep their files, and a build from source. It says that no release has a macOS file yet.
* **Build.md** has "Building on macOS", which gathers the scripts for a Mac from "Building off
  MSVC".
* **Releasing.md** asks for the tap's key before the first release with a macOS file, and for a look
  at a candidate's apps on a Mac. **CI.md** had the jobs already, and gained two details.
* **CLAUDE.md** says that the whole tree builds on Linux and macOS too.
* **Not checked on a Mac.** The steps for a downloaded archive are from Apple's support pages.
  Nobody has opened a quarantined archive of the apps.
* **Left to steps 12 and 14.** The time of `macos.yml` in CI.md. Once a release has a macOS file,
  Install.md and Releasing.md each lose the sentence that none has one.
* **Files.** Releasing.md, Build.md, CI.md, `docs/manual/Install.md` and CLAUDE.md.
