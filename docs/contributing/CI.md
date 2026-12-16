# Continuous Integration

This document is for contributors. It says what CI runs on each event and how long each job
takes, what each cache holds and which runs may read it, and how the workflows themselves are
checked. The checks a job runs are described in the document for their subject, which each
section links to.

- [What runs when](#what-runs-when)
- [The jobs](#the-jobs)
- [The caches](#the-caches)
- [The scheduled run](#the-scheduled-run)
- [How the workflows are checked](#how-the-workflows-are-checked)

## What runs when

**Every check runs on every pull request that changes more than documents, and again on each
push to `main`.** A check that grows too long is made faster or split across runners. It is never
moved off pull requests, so a pull request that passes has passed everything CI checks.

| Workflow | Pull request | Push to `main` | Tag `v*` | Schedule | By hand |
|---|---|---|---|---|---|
| [ctest.yml](../../.github/workflows/ctest.yml) | yes | yes | through release.yml | through scheduled.yml | |
| [portable.yml](../../.github/workflows/portable.yml) | yes | yes | | | |
| [hip.yml](../../.github/workflows/hip.yml) | yes | yes | | | |
| [cuda.yml](../../.github/workflows/cuda.yml) | yes | yes | | | |
| [osl.yml](../../.github/workflows/osl.yml) | yes | yes | | | |
| [blender.yml](../../.github/workflows/blender.yml) | yes | yes | | | |
| [flatpak.yml](../../.github/workflows/flatpak.yml) | yes | yes | through release.yml | through scheduled.yml | |
| [cpplint.yml](../../.github/workflows/cpplint.yml) | yes | yes | | | |
| [codeql.yml](../../.github/workflows/codeql.yml) | yes | yes | | Monday | |
| [review-gates.yml](../../.github/workflows/review-gates.yml) | every change | every change | | | |
| [docs.yml](../../.github/workflows/docs.yml) | every change | every change, and publishes | | | |
| [release.yml](../../.github/workflows/release.yml) | | | yes | | |
| [scheduled.yml](../../.github/workflows/scheduled.yml) | | | | Monday and Thursday | yes |
| [cache.yml](../../.github/workflows/cache.yml) | when it closes | | | | |

- **A change to documents alone runs only the review gates and the documentation build.** Every
  other workflow ignores `docs/` and Markdown files, since no build or test reads them.
- **A push to a branch with no pull request runs nothing.** A branch in this repository fires
  both a push and a pull request, so each workflow filters pushes to `main`. Open a pull request
  to run CI on a branch.
- **A push that supersedes an earlier one cancels its run** in the long workflows: ctest,
  portable, hip, cuda, osl, blender, flatpak and codeql. A run called by another workflow is grouped
  under its caller's name, so a push to `main` never cancels the scheduled run. A release and a
  scheduled run are never cancelled.
- **A tag publishes a release**, as [Releasing.md](Releasing.md#what-the-workflow-does)
  describes. release.yml calls ctest.yml and flatpak.yml, and publishes once both pass.

## The jobs

The times are from a pull request's run with the caches warm. A run that builds its packages
from source takes longer, and each limit leaves room for one. A job that runs out of time is
cancelled and saves nothing, so a limit with no room for that build would fail every run after a
change to the cache's key. portable's packages job builds the packages for the rest of that
workflow, which wait for it, so only its limit needs that room. ctest's test jobs wait in the
same way for its `windows-packages` job, the Linux jobs of hip and cuda for a `linux-packages`
job of their own, and osl's `windows` job for its `windows-packages` job.

| Job | Runner | What it does | Time | Limit |
|---|---|---|---|---|
| ctest `windows-packages` | Windows | vcpkg's packages for the test jobs, built from source when the cache lacks them | — | 330 |
| ctest `test (ci, build)` | Windows | The Debug build and every suite | 66 min | 120 |
| ctest `test (ci-release, build)` | Windows | The Release build, every suite, the install and the installer | 41 min | 90 |
| ctest `test (ci, beside)` | Windows | The starter example, and on a pull request the fails-first harness | 21 min | 45 |
| portable `packages (clang)`, `packages (gcc)` | Ubuntu | vcpkg's packages for each compiler, built from source when the cache lacks them | — | 240 |
| portable `clang (libraries)` | Ubuntu | The libraries without a window or a device, their suites under both sanitizers | 9 min | 45 |
| portable `clang (moya)` | Ubuntu | moya and its suite under both sanitizers | 14 min | 75 |
| portable `clang (rgb)` | Ubuntu | moya's RGB build and its suite under both sanitizers | 16 min | 75 |
| portable `clang (fuzz)` | Ubuntu | Each fuzz target, fuzzed for 60 seconds | 6 min | 20 |
| portable `whole (gcc)` | Ubuntu | The whole tree with GCC, and every suite | 57 min | 90 |
| portable `whole (clang)` | Ubuntu | The whole tree with Clang, and every suite but moya's | — | 90 |
| hip `windows` | Windows | moya with its HIP back end, the HIP suite's skip and a render asked of the GPU | 23 min | 120 |
| hip `linux-packages` | Ubuntu | ROCm, and the packages of the `linux` job, built from source when the cache lacks them | — | 240 |
| hip `linux` | Ubuntu | The same with Clang under both sanitizers, through build.sh's `hip` stage | 16 min | 90 |
| blender `windows` | Windows | moya's add-on for Blender against Blender's libraries, the delegate's suite, and Blender rendering through the add-on | — | 90 |
| cuda `windows` | Windows | moya with its CUDA back end, the CUDA suite's skip and a render asked of the GPU | — | 120 |
| cuda `linux-packages` | Ubuntu | The CUDA toolkit, and the packages of the `linux` job, built from source when the cache lacks them | — | 120 |
| cuda `linux` | Ubuntu | The same with Clang under both sanitizers, through build.sh's `cuda` stage | — | 90 |
| osl `windows-packages` | Windows | The packages of the `windows` job, LLVM among them, in Release alone, built from source when the cache lacks them | — | 330 |
| osl `windows` | Windows | moya with OSL in Release, and the suites it builds, OSL's among them | 25 min | 120 |
| flatpak `build` | Ubuntu | The Flatpak, as Flathub builds it | 13 min | 240 |
| codeql `analyze` | Ubuntu | CodeQL over the C++, the TypeScript and the workflows | 9 min | 60 |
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
- **A run of a dozen jobs takes its longest job's time.** The Windows Debug build sets it. A
  job that grows past its limit is made faster or split. The clang job runs a stage per runner,
  and moya's suite runs in parts at once.
- **A release's or a scheduled run's Windows job has six hours**, the longest a hosted job may
  run, since it builds every package from source.
- **A release's or a scheduled run's Release build ships moya with OSL.** Every package is built
  in Release alone, through vcpkg's `x64-windows-release` triplet, and moya with `V3D_MOYA_OSL`.
  LLVM takes most of a job's six hours, so ctest's `release-packages` job, which runs only then,
  installs the Release build's packages and hands their archives to it as an artifact. ctest's
  jobs wait for it. Its install asks for the manifest's default features and `osl`, as the full
  tree's configure does, so the archives are the ones that configure looks for. The Release build
  then renders a scene of OSL shaders from the install. A pull request's Release build has no OSL,
  and osl.yml checks OSL there.
- **The Flatpak ships moya with OSL on every run.** It builds OpenImageIO and OSL as modules
  against the LLVM of the SDK's `llvm23` extension, which takes no LLVM build, and renders a scene
  of OSL shaders from its build.

## The caches

The Actions cache holds what a job would otherwise build or download on every run. An entry is
read only by runs on its own branch and on `main`.

| What | Saved by | Key |
|---|---|---|
| vcpkg's packages for Windows | ctest's `windows-packages` job, when it built a package | toolset and cl.exe, manifest, ports, run |
| vcpkg's packages for portable's jobs | the packages job, for each compiler, when it built a package | compiler, manifest, ports, image, run |
| The packages the hip jobs add to their base | the Windows job and the `linux-packages` job, when those changed | toolset and cl.exe, or image, manifest, ports, run |
| The packages the cuda jobs add to their base | the Windows job and the `linux-packages` job, when those changed | toolset and cl.exe, or image, manifest, ports, run |
| vcpkg's packages for osl's jobs, in Release alone | the `windows-packages` job, when they changed | toolset and cl.exe, manifest, ports, run |
| The Vulkan SDK, lavapipe and NSIS | ctest's job, after the first run that installs each | the version of each |
| The Flatpak's modules | flatpak-builder | the manifest and the ports it builds |
| The fuzz corpus | the scheduled run's `fuzz` job | run |

- **A key that ends in the run never matches exactly.** A restore takes the newest entry under the
  key's prefix, and a run that built anything saves a new one. The key cannot name everything
  vcpkg hashes into a package's ABI, such as the tools on the runner's image, so an exact key
  would keep serving packages the configure can no longer use.
- **A Windows key names the compiler by its tools version and its cl.exe.** vcpkg hashes cl.exe
  into every package's ABI, and an image update can replace cl.exe while the tools version stays
  the same. The key therefore holds the first 12 hex digits of cl.exe's SHA-256 after the
  version, and a runner whose cl.exe differs restores no entry rather than one whose every
  package misses. Each image then keeps its own entry while runners on both are in use.
- **A save deletes the entries it replaced.** [scripts/prunecache.ts](../../scripts/prunecache.ts)
  deletes every older entry under the prefix, and never fails the job, so the cache holds one set
  of packages for each build rather than every set an image update has left behind.
- **A pull request's entries are deleted when it closes**, merged or not, since only its own runs
  read them. cache.yml runs `prunecache.ts --closed` with the pull request's number, which
  deletes every entry on that pull request's merge ref and no other, so it never deletes what
  `main` saved. The closing run's own ref is `main` once the pull request is merged. Without it, the
  entries would stay until the cache evicted them a week later, while `main` saved its own.
- **ctest's `windows-packages` job deletes the packages its install did not use** before it saves,
  so an entry holds only what the test jobs need. Its install has a limit below the job's, so an
  install that runs out of time still saves what it built, and the next run builds only the rest.
  portable's packages job deletes the same after an install that succeeded, through
  `vcpkgdelta.ts keep`.
- **A Linux packages job falls back to any entry for its compiler.** When no entry matches the
  manifest, ports and image, portable's packages job and hip's `linux-packages` job restore the
  newest entry under their prefix, as ctest's jobs restore the newest for their toolset. vcpkg
  names each archive by its own package's ABI, so after a change to one port only that package
  and those that depend on it are built again. The archives no package uses are not saved.
- **Clang's packages take more than two hours from source.** OpenUSD alone took an hour and a
  half under Clang, where GCC built every package in 72 minutes. portable's packages job and hip's
  `linux-packages` job therefore have a limit of 240 minutes.
- **A hip or cuda job saves only what it adds to a base.** Its base is the packages of another
  job: on Windows ctest's, and on Linux Clang's from portable's packages job. The base holds all
  of moya's packages but those the back end's feature adds: HIP RT and OIDN's HIP device for hip,
  and OptiX's headers and OIDN's CUDA device for cuda. Each job restores the base and its own
  entry, and saves an entry that holds only the archives its install used that the base lacks.
  [scripts/vcpkgdelta.ts](../../scripts/vcpkgdelta.ts) merges the two and stages what is saved.
  The cache then holds one copy of each base rather than three. With no base to restore, a job
  builds every package and saves them all, and the next run that has a base saves the smaller
  entry. When neither entry restores, as on a branch's first run, the merge makes the empty
  binary cache directory, which vcpkg requires to exist. Each workflow saves under its own
  prefix, `vcpkg-hip-` or `vcpkg-cuda-`, which no other workflow prunes.
- **osl's entry has no base.** Its packages are built in Release alone, through vcpkg's
  `x64-windows-release` triplet, and vcpkg hashes the triplet into every package's ABI, so no
  other entry holds any of them. `vcpkgdelta.ts`, given no base, stages every archive the install
  used. LLVM's archive in Release alone is about 1.9 GB, where Debug and Release together are
  3.9 GB, and the cache holds 10 GB. Only osl's jobs and ctest's `release-packages` job build
  OSL through vcpkg. The Flatpak's module cache holds its own OSL.
- **osl's packages job takes nearly four hours cold.** On its first run it built every package in
  3 hours 46 minutes, LLVM in 1.9 hours of them, and the drive vcpkg builds on had 147 GB free
  before it started. With the cache it restores them in 3 minutes.
- **The Flatpak takes about two hours when its module cache misses**, as it does when a module or
  the OSL port changes. Its first run with OSL took 1 hour 55 minutes, and a run with the cache
  takes 13.
- **ROCm is not cached.** It is over 4 GB unpacked, and each hip job installs it from AMD's
  wheels, at the version hip.yml names, on every run.
- **Blender and its libraries are not cached.** The blender job fetches the libraries the build
  reads, about 614 MB through Git LFS, and Blender's archive on every run, at the release
  blender.yml names. An entry would hold over 1 GB of the cache's 10 GB. The job restores
  ctest's packages and saves nothing, since it adds none.
- **The CUDA toolkit is not cached.** The five archives the build needs download in seconds from
  NVIDIA, so an entry would save no time and take room from the packages. Each cuda job installs
  them on every run, at the release cuda.yml names, and checks each against its sha256.
- **A release restores nothing and saves nothing**, and neither does the scheduled run's build.
  Each of their jobs that calls a workflow sets `cache-mode: none`, which GitHub enforces with
  the job's cache token, whichever action asks. Any run on `main` can write the cache, so a
  release that restored it would ship whatever that run wrote. ctest.yml's `cold` input gives
  such a run its six hours, and skips its save and the deletion after it.

## The scheduled run

[scheduled.yml](../../.github/workflows/scheduled.yml) runs at 04:00 UTC each Monday and
Thursday, and can be started by hand once it is on `main`.

- **Its `fuzz` job fuzzes each target for 90 minutes**, from the corpus the last run kept, and
  saves what it finds. GitHub evicts an entry nobody reads for seven days, so the corpus is read
  twice a week. [Testing.md](Testing.md#fuzz-targets) describes the targets.
- **Monday's run, and a run by hand, also build and test as a release does**: ctest.yml and
  flatpak.yml with nothing restored from the cache. A package that stops building from source is
  then found before a release is.
- **A run that fails opens an issue**, "The scheduled run failed", or comments on it while it is
  open. The issue names each job's result, and holds each input a fuzz target failed on, in
  base64.

## How the workflows are checked

**Every action a workflow uses is pinned to a full commit sha**, with the release it came from in
a comment:

```yaml
- uses: actions/checkout@11d5960a326750d5838078e36cf38b85af677262 # v4.4.0
```

A tag can be moved to other code after it was reviewed, and a sha cannot. A workflow in this
repository, named by its path, needs no sha. To find the sha for a release, read the commit its
tag points at: `gh api repos/<owner>/<repo>/git/ref/tags/<tag>`, followed by `git/tags/<sha>`
when the tag is annotated. Updating an action means changing both the sha and the comment. A
container image is pinned by its digest, after its tag. Dependabot moves the pins each week, as
[Dependencies.md](Dependencies.md) describes.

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

Background: [ADR-0257](../adr/project/0257-ci-every-check-runs-on-every-pull-request.md),
[ADR-0258](../adr/project/0258-ci-workflows-are-audited-by-zizmor-and-actionlint.md),
[ADR-0259](../adr/project/0259-releases-a-release-build-restores-nothing-from-the-cache.md)
