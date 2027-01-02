# Continuous Integration

This document is for contributors. It says what CI runs on each event and how long each job
takes, what each cache holds and which runs may read it, and how the workflows themselves are
checked. The checks a job runs are described in the document for their subject, which each
section links to.

- [What runs when](#what-runs-when)
- [The required checks](#the-required-checks)
- [The jobs](#the-jobs)
- [macOS](#macos)
- [The caches](#the-caches)
- [The scheduled run](#the-scheduled-run)
- [How the workflows are checked](#how-the-workflows-are-checked)

## What runs when

**A pull request runs the core checks on every push, and the long checks only while it carries
the label `long-checks`.** A push to `main` runs both, and so does Monday's scheduled run.

- **The core checks** are the review gates, cpplint, the documentation, CodeQL, ctest's Windows
  Debug and Release builds with their suites, and portable's Clang stages under the sanitizers,
  with brief fuzzing. portable runs moya's stage on an arm64 runner too, and the libraries stage
  on macOS with Apple's Clang. A push of a pull request without the label takes 19 jobs that
  check, which fit the 20 that run at once, and six short ones that [the required
  checks](#the-required-checks) need. packages.yml adds eleven when the push changes what a
  package is built from.
- **The long checks** are the GPU back ends, the Blender add-on, OSL, the Flatpak and the
  whole-tree builds on Linux and macOS. [long.yml](../../.github/workflows/long.yml) runs them,
  by calling hip.yml, cuda.yml, osl.yml, blender.yml, flatpak.yml and whole.yml, which run on no
  event of their own. They take 10 more jobs.
- **Add the label to a pull request that changes what a long check reads**: a GPU back end, the
  add-on or the Hydra delegate, OSL or the Flatpak's manifest. Add it too for code that only
  the Linux or macOS apps build. Adding the label starts the long checks, and each later push runs
  them again. Removing it stops them from the next push. Another label added starts nothing.
- **A defect a long check finds after the merge is fixed on `main`.** The push's run names the
  merge that caused it.

| Workflow | Pull request | Push to `main` | Tag `v*` | Schedule | By hand |
|---|---|---|---|---|---|
| [packages.yml](../../.github/workflows/packages.yml) | when it changes what a package is built from | the same | | daily | yes |
| [ctest.yml](../../.github/workflows/ctest.yml) | yes | yes | through release.yml | through scheduled.yml | |
| [portable.yml](../../.github/workflows/portable.yml) | yes | yes | | | |
| [long.yml](../../.github/workflows/long.yml) | with the label | yes | | | |
| [hip.yml](../../.github/workflows/hip.yml), [cuda.yml](../../.github/workflows/cuda.yml), [osl.yml](../../.github/workflows/osl.yml), [blender.yml](../../.github/workflows/blender.yml), [whole.yml](../../.github/workflows/whole.yml) | through long.yml | through long.yml | | through scheduled.yml | |
| [flatpak.yml](../../.github/workflows/flatpak.yml) | through long.yml | through long.yml | through release.yml | through scheduled.yml | |
| [macos.yml](../../.github/workflows/macos.yml) | | | through release.yml | through scheduled.yml | yes |
| [metal.yml](../../.github/workflows/metal.yml) | | | | | by [a tag](#macos) `metal-trial-*` |
| [cpplint.yml](../../.github/workflows/cpplint.yml) | yes | yes | | | |
| [codeql.yml](../../.github/workflows/codeql.yml) | yes | yes | | Monday | |
| [review-gates.yml](../../.github/workflows/review-gates.yml) | every change | every change | | | |
| [docs.yml](../../.github/workflows/docs.yml) | every change | every change, and publishes | | | |
| [release.yml](../../.github/workflows/release.yml) | | | yes | | |
| [scheduled.yml](../../.github/workflows/scheduled.yml) | | | | Monday and Thursday | yes |
| [cache.yml](../../.github/workflows/cache.yml) | when it closes | | | | |

- **A change to documents alone builds and tests nothing**, since no build or test reads `docs/` or
  a Markdown file. A push of one to `main` runs the review gates and the documentation build. A pull
  request of one runs cpplint too, and the short jobs that report
  [the required checks](#the-required-checks).
- **A push to a branch with no pull request runs nothing.** A branch in this repository fires
  both a push and a pull request, so each workflow filters pushes to `main`. Open a pull request
  to run CI on a branch.
- **A push that supersedes an earlier one cancels its run** in ctest, portable, long and codeql.
  A run of long.yml that checks nothing, on a pull request without the label or for another label
  added, is grouped on its own and cancels nothing. A run called by another workflow is grouped
  under its caller's name, so a push to `main` never cancels the scheduled run. A release, a
  scheduled run and a run of packages.yml are never cancelled.
- **A tag publishes a release**, as [Releasing.md](Releasing.md#what-the-workflow-does)
  describes. release.yml calls ctest.yml, flatpak.yml and macos.yml, and publishes once all
  three pass. Then it pushes the release's Homebrew formula to the tap and installs it from there,
  unless the tag is a candidate's.

## The required checks

**A pull request merges into `main` once its core checks pass.** The repository's ruleset for
`main` requires these checks, each from GitHub Actions:

- `gates` and `workflows`, from review-gates.yml;
- `build`, from docs.yml;
- `cpplint`;
- `ctest passed`, `portable passed` and `codeql passed`.

The last three are each their workflow's job `passed`, which fails unless the jobs it needs passed.

- **A required check is reported on every pull request.** One that is never reported blocks the
  merge, so none of these workflows filters its pull requests by path. ctest, portable and codeql
  call [changes.yml](../../.github/workflows/changes.yml) instead, and leave out their jobs when a
  pull request changes documents alone. `passed` then passes.
- **A required check's name holds no detail that changes**, such as a time limit. A new job in
  ctest, portable or codeql is added to what `passed` needs, and the ruleset stays as it is. A
  check that is renamed is renamed in the ruleset too.
- **portable's `macos` job is not required.** GitHub cancels it when no macOS runner is free, which
  would block the merge. Read its result before merging.
- **The long checks are not required**, since a pull request runs them only with the label.

## The jobs

The times are from a pull request's run with the caches warm. Every job but packages.yml's reads
vcpkg's packages from the feed and builds none, as [the caches](#the-caches) describes, so its
limit has no room for a package build. packages.yml's times are of a run that finds every package
in the feed. Its jobs build what the feed lacks from source, and each has six hours, the longest a
hosted job may run.

| Job | Runner | What it does | Time | Limit |
|---|---|---|---|---|
| packages `windows` | Windows | The manifest's default features | 2 min | 360 |
| packages `windows-gpu (hip)`, `windows-gpu (cuda)` | Windows | moya's packages with each GPU back end's | 3 and 2 min | 360 |
| packages `windows-osl` | Windows | moya's packages with OSL's, LLVM among them, in Release alone | 4 min | 360 |
| packages `linux (clang)`, `linux (gcc)` | Ubuntu | The manifest's default features, in the portable image, with each compiler | 6 and 7 min | 360 |
| packages `linux-gpu (hip)`, `linux-gpu (cuda)` | Ubuntu | moya's packages with each GPU back end's, with Clang | 6 min each | 360 |
| packages `linux-arm64` | Ubuntu on arm64 | moya's packages on `arm64-linux`, with Clang | 4 min | 360 |
| packages `macos (default)` | macOS | The manifest's default features on `arm64-osx` | 2 min | 360 |
| packages `macos (osl)` | macOS | moya's packages with OSL's, LLVM among them, in Release alone | 3 min | 360 |
| ctest `test (ci, build)` | Windows | The Debug build of everything but the editor, and its suites | not run yet | 120 |
| ctest `test (ci, editor)` | Windows | The Debug build of the editor with all it needs, and the editor's suites | not run yet | 120 |
| ctest `test (ci-release, build)` | Windows | The Release build, every suite, the install and the installer | 67 to 112 min | 120 |
| ctest `test (ci, beside)` | Windows | The starter example, and on a pull request the fails-first harness | 52 to 79 min | 90 |
| portable `clang (libraries)` | Ubuntu | The libraries without a window or a device, their suites under both sanitizers | 14 min | 45 |
| portable `clang (render)` | Ubuntu | The suite `render`, whose cases need no window or device, under both sanitizers | not run yet | 30 |
| portable `clang (moya)` | Ubuntu | moya and its suite under both sanitizers | 39 min | 75 |
| portable `clang (rgb)` | Ubuntu | moya's RGB build and its suite under both sanitizers | 38 min | 75 |
| portable `clang (fuzz)` | Ubuntu | Each fuzz target, fuzzed for 60 seconds | 8 min | 20 |
| portable `clang (threads)` | Ubuntu | The editor's evaluator and its cases, under the thread sanitizer | 6 min | 20 |
| portable `arm64` | Ubuntu on arm64 | moya and its suite under both sanitizers, with the CPU device's Advanced SIMD library | 29 min | 75 |
| portable `macos` | macOS | The libraries without a window or a device, with Apple's Clang and libc++, their suites under both sanitizers | 13 min | 60 |
| long `whole / whole (gcc)` | Ubuntu | The whole tree with GCC, and every suite | 45 min | 90 |
| long `whole / whole (clang)` | Ubuntu | The whole tree with Clang, and every suite but moya's | 51 min | 90 |
| long `whole / macos` | macOS | The whole tree with Apple's Clang and libc++, every suite, moya's included, and every app from its bundle | 66 min | 120 |
| long `hip / windows` | Windows | moya with its HIP back end for three GPUs, the HIP suite's skip and a render asked of the GPU | 36 min | 120 |
| long `hip / linux` | Ubuntu | The same with Clang under both sanitizers, through build.sh's `hip` stage | 32 min | 90 |
| long `blender / windows` | Windows | moya's add-on for Blender against Blender's libraries, the delegate's suite, and Blender rendering through the add-on | 25 min | 90 |
| long `cuda / windows` | Windows | moya with its CUDA back end, the CUDA suite's skip and a render asked of the GPU | 19 min | 120 |
| long `cuda / linux` | Ubuntu | The same with Clang under both sanitizers, through build.sh's `cuda` stage | 17 min | 90 |
| long `osl / windows` | Windows | moya with OSL in Release, and the suites it builds, OSL's among them | 29 min | 120 |
| long `flatpak / build` | Ubuntu | The Flatpak, as Flathub builds it | 59 min, or 151 with no module cached | 240 |
| macos `release` | macOS | The macOS release: every package from source, the Release build with OSL, every suite, the bundles and their archive, and Homebrew's install of the archive | not run yet | 360 |
| metal `trial` | macOS | Tries moya's kernel on the runner's GPU, through metal.sh | 2 min | 75 |
| release `formula` | Ubuntu | Writes the Homebrew formula of a release and pushes it to the tap | not run yet | 15 |
| release `installed` | macOS | Installs the published release from the tap with Homebrew, and runs its apps | not run yet | 30 |
| codeql `analyze` | Ubuntu | CodeQL over the C++, the TypeScript and the workflows | 9 min | 60 |
| `changes`, `passed` | Ubuntu | Whether a pull request changes more than documents, and the check a merge requires, in ctest, portable and codeql | — | 10, 5 |
| cpplint, review gates, docs | Ubuntu | cpplint, the gates and the workflows' audit, the documentation site | 1 min each | |

- **The suites are documented in [Testing.md](Testing.md)**, the sanitizers in
  [Testing.md](Testing.md#sanitizers), and the Linux build in
  [Build.md](Build.md#building-off-msvc).
- **The gates and what each compares against** are in [Gates.md](Gates.md#in-ci), and cpplint and
  CodeQL in [Linting.md](Linting.md).
- **Every job that builds moya builds hdMoya**, its Hydra render delegate, and the OpenUSD with
  Hydra that it needs, since the manifest's `moya` feature asks for both. The delegate's suite
  runs with moya's. The Release build's job renders a USD file through it from the install, and
  checks the installer ships it. The Flatpak builds OpenUSD's imaging and ships it too.
- **A run takes its longest job's time**, and one of ctest's jobs sets it. A job that grows past its
  limit is made faster or split. The clang job runs a stage per runner, and moya's suite runs in
  parts at once.
- **GitHub's slowest Windows runners take almost twice as long as its fastest.** A Windows job's
  limit has to fit a slow one. A time in the table that is a range is from a fast runner to a slow
  one.
- **The Debug build is split between two runners.** The part `editor` builds what is in
  `vertical3d/`, with the libraries and the moya it needs, and runs the editor's suites. The part
  `build` builds everything else and runs every other suite. Both build the libraries they share,
  since a runner has nothing of another's.
- **No part has a list of targets or suites.** [scripts/treepart.ts](../../scripts/treepart.ts)
  reads both from the configured tree, and `build` has all that `editor` leaves. A new directory or
  suite is therefore in one of the two. The script's tests, which the check `gates` runs, fail when
  ctest.yml leaves a part out.
- **The Release build is not split.** Its install and its installer hold every app, so its job
  needs the editor built too.
- **A release's or a scheduled run's Windows job has six hours**, the longest a hosted job may
  run, since it builds every package from source.
- **A release's or a scheduled run's Release build ships moya with OSL and its HIP back end.** It
  is configured with `V3D_MOYA_OSL` and `V3D_MOYA_HIP`, and every package is built in Release
  alone, through the `x64-windows-release` triplet. The build then renders a scene of OSL shaders
  from the install. A pull request's Release build has neither, and osl.yml and hip.yml check them
  there.
- **Its packages are built by a job of their own**, ctest's `release-packages`, which runs only
  then. LLVM and OpenUSD take three of a job's six hours. The job hands the packages' archives to
  the Release build as an artifact, and ctest's other jobs wait for it. Its install asks for the
  manifest's default features, `osl` and `hip`, as the full tree's configure does, so the archives
  are the ones that configure looks for. The configure builds no package. It stops when an archive
  is missing, as it does when the two jobs' runners have different compilers. Run the failed job
  again then, for another runner, within the day the artifact is kept.
- **The Release build checks its install for moya's GPU rendering**, with
  [scripts/install.ts](../../scripts/install.ts), and checks what the installer installed the same
  way. On a release's or a scheduled run the HIP back end has to be there whole, and on any other
  run none of it. A runner has no GPU, so no picture is rendered on one.
  [Releasing.md](Releasing.md#the-check-of-the-install) says what the check reads.
- **The Release build compiles the HIP kernels for all 17 GPUs a release names.** On a runner's four
  cores that is an estimated 80 to 115 minutes beside the hour the job takes without them.
  hip.yml's Windows job compiles them for one GPU of each RDNA generation, which the `ci-hip` preset
  names, since all 17 would pass its limit.
- **The Flatpak ships moya with OSL on every run.** It builds OpenImageIO and OSL as modules
  against the LLVM of the SDK's `llvm23` extension, which takes no LLVM build, and renders a scene
  of OSL shaders from its build.
- **The Flatpak ships moya's HIP back end on every run**, with AMD's HIP runtime. Its build compiles
  the kernels for four targets, RDNA 2 and 3 as generic ones and RDNA 4's two GPUs. A runner has no
  GPU, so [scripts/flatpak.ts](../../scripts/flatpak.ts) checks that the runtime loads from the
  Flatpak and finds none. [Releasing.md](Releasing.md#amds-hip-runtime-in-the-flatpak) says how.

## macOS

packages.yml builds the macOS packages, portable's `macos` job is the core check, and whole.yml's
`macos` job is the long one. macos.yml builds the release.

- **Every macOS job but metal.yml's runs on GitHub's standard `macos-26` runner**, an arm64 VM with
  3 cores. The Free plan runs at most five macOS jobs at once, across every workflow.
- **A pull request's core checks build the api libraries that need neither a window nor a
  device with Apple's Clang and libc++**, and run their suites, as portable's `clang (libraries)`
  stage does on Linux. The Linux job uses libstdc++, so it misses what Apple's library lacks.
  portable's `macos` job runs build.sh's `libraries` stage on the runner itself, since no image
  runs on macOS.
- **The long checks build the whole tree on macOS and run every suite**, moya's included.
  whole.yml's `macos` job runs [scripts/portable/whole.sh](../../scripts/portable/whole.sh) on
  the runner itself, as a person does on a Mac, and takes its tools from Homebrew. The build goes
  on past a source that fails, so one run reports every fault.
- **A skipped suite fails the `macos` job of whole.yml.** The device suites skip where Vulkan finds
  no driver or no validation layer, and the window suites where no window opens. The runner has
  all three, so a skip there means the renderer was not checked. The job sets `V3D_WHOLE_SKIPS=0`,
  and the log says why each suite skipped.
- **The long checks also cover the app bundles.** whole.yml's `macos` job runs
  [scripts/portable/bundles.sh](../../scripts/portable/bundles.sh) after the suites. It installs
  the bundles, signs them ad hoc, and runs each app from its own with lavapipe. It runs each once
  more without lavapipe, and checks that the Vulkan loader opens the driver inside the bundle. Last,
  it verifies each bundle's signature again.
  [driver.sh](../../scripts/portable/driver.sh) downloads that driver in each run. When the job
  fails it uploads what the apps drew, in the artifact below.
- **The device tests run on lavapipe**, installed from Homebrew's `mesa`, against the same
  reference images as the other platforms. When a suite fails, the job uploads what the suites
  drew as the artifact `data-out-macos`. The runner's GPU is a virtual device without Metal 4,
  on which KosmicKrisp, the driver the release ships, finds no device. CI never renders through
  KosmicKrisp, so a person on a Mac checks that a release draws correctly.
- **The macOS jobs read vcpkg's packages from the feed**, and packages.yml builds the macOS sets
  on a macOS runner, as for the other platforms. macos.yml reads neither the feed nor the cache on
  any event, as [the caches](#the-caches) says for every release.
- **macos.yml builds the release's packages and its tree in one job.** By the times packages.yml
  took from source, its packages need about two and a half of the job's six hours, and the tree and
  its suites about one and a half. One job also has one compiler for both. Its stages are
  [release.sh](../../scripts/portable/release.sh)'s, and [Releasing.md](Releasing.md#the-macos-archive)
  describes them. No other run builds moya with OSL on macOS, or the tree in Release there. When the
  job fails it uploads what the suites and the apps drew, as the artifact `data-out-macos-release`.
- **metal.yml tries moya's kernel on GitHub's `xcode-27` runner**, through
  [metal.sh](../../scripts/portable/metal.sh). That runner has macOS 27 and Xcode 27, and compiles
  Metal 4.1, which `macos-26` refuses. Its virtual GPU traces no rays. The workflow runs only when
  a tag whose name begins with `metal-trial` is pushed. A run started by hand needs its workflow on
  `main`, and one started by a tag reads the workflow at the commit the tag names, so a branch can
  start it before it is merged. The command names the branch, here `some-branch`, and leaves no tag
  in the checkout:

  ```
  git push origin some-branch:refs/tags/metal-trial-1
  git push origin --delete refs/tags/metal-trial-1
  ```

  The second command deletes the tag once the run has started, since a build names its version by
  the newest tag it finds. What the GPU lacks or refuses is a finding, and does not fail the job.
  The findings are in the log, and in the artifact `metal-trial` with every compiler's output.
- **macos.yml ends by installing the archive with Homebrew**, through
  [formula.sh](../../scripts/portable/formula.sh), so a formula that fails stops the release before
  it is published. [Releasing.md](Releasing.md#how-the-formula-is-checked) describes the check.

Background: [ADR-0310](../adr/project/0310-ci-macos-builds-on-the-standard-runner-renders-on-lavapipe.md)

## The caches

vcpkg's packages are kept in a NuGet feed on the repository's GitHub Packages. The Actions cache
holds the rest of what a job would otherwise build or download on every run.

- **packages.yml alone writes the feed.** It builds every set of packages a job reads, and pushes
  each package to the feed. On Windows those are the manifest's default features, moya's with
  each GPU back end's, and moya's with OSL's in Release alone. On Linux, in the portable image,
  they are the default features with Clang and with GCC, and moya's with each GPU back end's with
  Clang. On macOS they are the default features, and moya's with OSL's in Release alone. A
  package the feed already holds is downloaded rather than built, so a run that changes
  nothing builds nothing. Its jobs are the only ones with `packages: write`. A pull request from a
  fork cannot write to the feed and runs none of its jobs, and the push to `main` that merges it
  builds what it changed.
- **packages.yml deletes the versions no set uses.** Each of its jobs keeps vcpkg's record of what
  it installed, in which every package carries its ABI, and a version in the feed names its ABI.
  Its `prune` job runs on `main`'s daily run and a run by hand, once every Windows and Linux set
  has installed. GitHub cancels a macOS job when it has no runner free, and that set leaves no
  record. `prune` then deletes nothing on the macOS triplets, and still deletes on the others.
  It deletes each version whose ABI no set holds and that is more than 14 days old, through
  [scripts/prunefeed.ts](../../scripts/prunefeed.ts). A branch that changes the manifest, and a
  runner image still being rolled out, keep their packages for those 14 days. GitHub's Packages API
  does not say when a version was last read, so the rule cannot be the time since a read.
- **Every other job reads the feed and builds no package.** Its configure installs with
  `--only-binarycaching`, so a package the feed lacks stops the configure within minutes and
  names itself. Its token reads the feed through `packages: read`. On Windows a step points
  vcpkg at the feed, and in the portable image
  [scripts/portable/vcpkg.sh](../../scripts/portable/vcpkg.sh) does when `V3D_FEED` is set.
- **A change to what a package is built from waits for packages.yml.** That is the manifest,
  `vcpkg-configuration.json`, a port, a triplet or the portable image. Until its run has pushed
  the new packages, the configure of every other workflow fails on the first one missing. Once it
  passes, run the failed workflows again.
- **A package is found by its ABI**, which the tree's triplets compute from the compiler's
  version rather than its binary, as [Dependencies.md](Dependencies.md#the-triplets) describes.
  Two runner images with the same compilers read the same packages. A new compiler needs every
  package built again, and packages.yml's daily run builds them.
- **Clang's packages take more than two hours from source.** OpenUSD alone took an hour and a
  half under Clang, where GCC built every package in 72 minutes.
- **osl's packages took 3 hours 46 minutes from source**, LLVM 1.9 hours of them. LLVM's archive
  in Release alone is about 1.9 GB, near the feed's cap of about 2.1 GB a package. Debug and
  Release together would be 3.9 GB, so OSL's packages are built in Release alone. Only
  packages.yml's `windows-osl` job and ctest's `release-packages` job build OSL through vcpkg.
  The Flatpak's module cache holds its own OSL.

| What the Actions cache holds | Saved by | Key |
|---|---|---|
| The Vulkan SDK, lavapipe and NSIS | ctest's job, after the first run that installs each | the version of each |
| The Flatpak's modules, without ROCm's wheels | flatpak.yml, after a run that built any | the manifest, and the ports and notices its modules read |
| The fuzz corpus | the scheduled run's `fuzz` job | run |

An entry is read only by runs on its own branch and on `main`.

- **A key that ends in the run never matches exactly.** A restore takes the newest entry under the
  key's prefix, and each run saves a new one.
- **A save deletes the entries it replaced.** [scripts/prunecache.ts](../../scripts/prunecache.ts)
  deletes every older entry under the prefix, and never fails the job.
- **A pull request's entries are deleted when it closes**, merged or not, since only its own runs
  read them. cache.yml runs `prunecache.ts --closed` with the pull request's number, which
  deletes every entry on that pull request's merge ref and no other, so it never deletes what
  `main` saved. The closing run's own ref is `main` once the pull request is merged. Without it, the
  entries would stay until the cache evicted them a week later, while `main` saved its own.
- **The Flatpak takes about two and a half hours when its module cache misses**, as it does when the
  manifest, or a port or notice its modules read, changes. OpenUSD is over an hour of that. A run
  with the cache still builds the tree and the HIP kernels, about half an hour, and exports the
  bundle, about seven minutes.
- **The Flatpak downloads its sources on every run.** flatpak-builder fetches each one before it
  looks at its cache. flatpak.yml deletes ROCm's two wheels, 1.3 GB, before it saves the cache.
- **ROCm is not cached.** It is over 4 GB unpacked, and takes a minute to install from AMD's
  wheels. Each job that compiles for HIP installs it on every run. The Windows jobs share
  [an action](../../.github/actions/install-rocm/action.yml) for it, and the Linux ones install it
  in [build.sh](../../scripts/portable/build.sh). The Flatpak's manifest unpacks two of its
  wheels in a module. hip.yml, packages.yml, ctest.yml, build.sh, the manifest and
  [Dependencies.md](Dependencies.md#rocm) each name its version, which is moved in all of them at
  once.
- **Blender and its libraries are not cached.** The blender job fetches the libraries the build
  reads, about 614 MB through Git LFS, and Blender's archive on every run, at the release
  blender.yml names. An entry would hold over 1 GB of the cache's 10 GB.
- **The CUDA toolkit is not cached.** The five archives the build needs download in seconds from
  NVIDIA, so an entry would save no time. Each cuda job installs them on every run, at the
  release cuda.yml names, and checks each against its sha256.
- **A release reads neither the feed nor the cache, and saves nothing**, and neither does the
  scheduled run's build. Each of their jobs that calls a workflow sets `cache-mode: none`, which
  GitHub enforces with the job's cache token, whichever action asks. Any run on `main` can write
  the cache, so a release that restored it would ship whatever that run wrote. ctest.yml's `cold`
  input points vcpkg at no feed, so every package is built from source, and gives such a run its
  six hours.

## The scheduled run

[scheduled.yml](../../.github/workflows/scheduled.yml) runs at 04:00 UTC each Monday and
Thursday, and can be started by hand once it is on `main`.

- **Its `fuzz` job fuzzes each target for 90 minutes**, from the corpus the last run kept, and
  saves what it finds. GitHub evicts an entry nobody reads for seven days, so the corpus is read
  twice a week. [Testing.md](Testing.md#fuzz-targets) describes the targets.
- **Monday's run, and a run by hand, also build and test as a release does**: ctest.yml,
  flatpak.yml and macos.yml with nothing restored from the cache. A package that stops building from
  source is then found before a release is. The other long checks run too, with the packages from
  the feed, as a push to `main` runs them.
- **Monday's run has 16 jobs at once at most**, of the 20 the Free plan runs, and CodeQL's run that
  morning has three more. Two of the 16 are macOS jobs, of the five that run at once: macos.yml's,
  which may take six hours, and whole.yml's. packages.yml's daily run starts 37 minutes before, and
  its two macOS jobs make four while they last. A job past either limit waits for one to end.
- **A run that fails opens an issue**, "The scheduled run failed", or comments on it while it is
  open. The issue names each job's result, and holds each input a fuzz target failed on, in
  base64.

## How the workflows are checked

**Every action a workflow uses is pinned to a full commit sha**, with the release it came from in
a comment:

```yaml
- uses: actions/checkout@11d5960a326750d5838078e36cf38b85af677262 # v4.4.0
```

A tag can be moved to other code after it was reviewed, and a sha cannot. A workflow or an action
in this repository, named by its path, needs no sha. To find the sha for a release, read the
commit its tag points at: `gh api repos/<owner>/<repo>/git/ref/tags/<tag>`, followed by
`git/tags/<sha>` when the tag is annotated. Updating an action means changing both the sha and the
comment. A container image is pinned by its digest, after its tag. Dependabot moves the pins each
week, as [Dependencies.md](Dependencies.md) describes.

**Every workflow states the permissions of its token.** A workflow that states none gets the
repository's defaults, which can write. A workflow that only reads the checkout says so at the
top:

```yaml
permissions:
  contents: read
```

A job that needs more names it in a `permissions:` block of its own, as a job that deletes cache
entries does for `actions: write`, `codeql.yml` does to write its findings and `docs.yml` does to
publish.

**A checkout leaves no token on disk**, since every one sets `persist-credentials: false`, and
**an expression reaches a script through `env:`**, never expanded into the script's text.

**A secret is kept in an environment, never in the repository's own secrets**, and the environment
names the branches or tags whose runs may use it. The one secret is the
[tap's key](Releasing.md#setting-up-the-taps-key), which only a run on a `v*` tag reads.

**zizmor and actionlint check every workflow**, before each commit through
[.pre-commit-config.yaml](../../.pre-commit-config.yaml) and in review-gates.yml's job
`workflows`. A finding from either fails the commit and the job.

- **zizmor checks them for security**, with Dependabot's configuration and
  `.pre-commit-config.yaml`. It finds a token a checkout leaves on disk, an expression expanded
  into a script, a cache a release could restore, and an action or an image that is not pinned.
  Its policy for pins is a full sha for every action, whoever publishes it. Its online audits,
  which read each action's own repository, run only in CI, with the job's token.
- **actionlint checks them for correctness**: their syntax, a job `needs:` cannot find, an
  expression of the wrong type, and each step's shell script through shellcheck. A machine
  without shellcheck checks no script, so the CI job fails when shellcheck is missing.
- **A finding is fixed in the workflow.** One that is wrong is ignored on its line with the
  reason beside it, as ctest.yml does for each step that runs in `cmd`.
- **Each tool is pinned** to one release, in `.pre-commit-config.yaml` and in the job, and the two
  are moved together. Their configuration is in [.github/zizmor.yml](../../.github/zizmor.yml)
  and [.github/actionlint.yaml](../../.github/actionlint.yaml), and each entry there says why it
  is needed.

**CodeQL reads the workflows too**, with its queries for GitHub Actions, as
[Linting.md](Linting.md#codeql) describes.

Background: [ADR-0307](../adr/project/0307-ci-a-pull-request-runs-the-long-checks-on-a-label.md),
[ADR-0258](../adr/project/0258-ci-workflows-are-audited-by-zizmor-and-actionlint.md),
[ADR-0259](../adr/project/0259-releases-a-release-build-restores-nothing-from-the-cache.md)
