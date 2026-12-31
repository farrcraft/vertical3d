# CI Packages and Tiers — Packages From a Feed, Long Checks on a Label

Drafted 2026-12-16 against `f702e160`. When this plan closes, no pull request's run builds a vcpkg
package, and a push of a pull request runs only the core checks unless it carries the label for
the long ones. A pull request learns of a failure in about an hour whatever state the packages
are in, and a new runner image costs one background build rather than a day of cancelled runs.

The repository is public and owned by a user, on GitHub's Free plan. Every step fits that plan:

* **Runners.** 20 jobs run at once. A job runs for at most 6 hours. A Windows or Linux runner has 4
  cores, 16 GB of memory and 14 GB of disk.
* **The Actions cache.** 10 GB, an entry dropped after 7 days unread, and a pull request's entries
  read only by that pull request. Paying for more is not an option.
* **GitHub Packages.** Free for a public repository. A NuGet package is capped at about 2.1 GB,
  and every read needs a token, which a job's own token provides.
* **No merge queue.** A merge queue needs a repository owned by an organisation.

The plan follows two new records and the records they leave in force:

* **ADR-0306**: vcpkg's packages come from a NuGet feed on GitHub Packages, which one workflow
  fills and every other job only reads.
* **ADR-0307**: a pull request runs the core checks, and the long ones on a label. It supersedes
  ADR-0257.
* [ADR-0259](../adr/project/0259-releases-a-release-build-restores-nothing-from-the-cache.md): a
  release builds every dependency from source, and reads neither the cache nor the feed.
* [ADR-0258](../adr/project/0258-ci-workflows-are-audited-by-zizmor-and-actionlint.md): zizmor
  and actionlint audit every workflow, the new ones included.

It takes over the open steps of [CI Workflows](completed/CiWorkflows.md): the cache within its
size, the scheduled run verified on main, the required checks and the documents.

---

## What the survey found

Measured on pull request 36 from 2026-12-15 to 2026-12-16, nine pushes of `feat/moya-rebuild-pt-2`.

**Only the short workflows passed reliably.** The review gates, cpplint, the documentation and
CodeQL passed on all nine. ctest was cancelled seven times and failed once. portable was cancelled
seven times, blender six, hip six and osl five. Seven of the week's commits changed CI.

**The packages are built inside the jobs that test the tree.** ctest, osl and portable's two
compilers each have a packages job, hip and cuda a Linux one, and the Windows jobs of hip, cuda and
blender build whatever they cannot restore. A cold build takes two to four hours. A job can wait
only for a job in its own workflow. On a cold key, the Windows jobs of blender, cuda and hip ran out
their 90 or 120 minutes building what ctest's packages job was building beside them.

**The compiler's hash splits the packages during an image rollout.** vcpkg hashes cl.exe into each
package's ABI, and the cache key names its hash. Runner images 20261207.335 and 20261213.340 carry
the same tools version, 14.52.37025, with different cl.exe files, and on 2026-12-17 both took jobs.
ctest's packages job saved the 120 packages on the older image. The Debug job landed on the same
image, restored all 120 and passed. The `beside` job landed on the newer one, found no entry, and
ran out its 45 minutes building them.

**A push cancels the run before it.** A push that fixes one job cancels the package builds of every
other workflow, so a cold cache is never filled while a branch is being fixed.

**A push takes about thirty jobs**, more than the 20 that run at once, so a push queues behind
itself.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0306 | Where vcpkg's packages are built and kept | [1](#step-1--the-records) |
| 0307 | What a pull request runs, and what waits for a label | [1](#step-1--the-records) |
| 0308 | What a package's ABI takes from the compiler | [2](#step-2--the-record-the-compiler-in-the-abi) |

The owner chose ADR-0306 and ADR-0307 on 2026-12-16 from the options their records list, and
ADR-0308 on the same day from the options step 2 weighed.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-records) | The records | `docs/adr` | **0306**, **0307** | done |
| [2](#step-2--the-record-the-compiler-in-the-abi) | The record: the compiler in the ABI | `docs/adr` | **0308** | done |
| [3](#step-3--the-package-workflow) | The package workflow | `.github/workflows/packages.yml` | 0306 | done |
| [4](#step-4--the-jobs-read-the-feed) | The jobs read the feed | `.github/workflows`, `scripts/portable` | 0306 | done |
| [5](#step-5--the-feed-kept-within-bounds) | The feed kept within bounds | `.github/workflows`, `scripts` | 0306 | in part; a deletion is not verified yet |
| [6](#step-6--the-long-checks-on-a-label) | The long checks on a label | `.github/workflows` | 0307 | done |
| [7](#step-7--the-actions-cache-within-its-size) | The Actions cache within its size | `.github/workflows` | — | done; 7.06 GB on 2026-12-30, and a second Flatpak entry would take it over its size |
| [8](#step-8--the-scheduled-run-on-main) | The scheduled run on main | `.github/workflows/scheduled.yml` | 0307 | a full run passed on 2026-12-28; a fuzz crash that opens its issue is not verified yet |
| [9](#step-9--required-checks) | Required checks | `.github/workflows`, the repository's settings | 0307 | in part; the ruleset moves to the new names with the next pull request |
| [10](#step-10--the-documents) | The documents | `docs` | — | in part; Build.md's steps are not checked again yet |

## What blocks what

```
1 ADRs ──┬──> 3 Package workflow ──> 4 Jobs read the feed ──┬──> 5 Feed bounds
2 ADR  ──┘                                                  ├──> 7 Actions cache
1 ADRs ───────────────────────────> 6 Label ────────────────┼──> 8 Scheduled ──> 9 Required
                                                            │
                                                  (all) ──> 10 Documents
```

Steps 1 and 2 depend on nothing. The package workflow needs both records, since step 2 decides the
triplets it builds. The jobs cannot read the feed until it holds their packages. The label can land
beside steps 3 and 4, since it moves jobs rather than their packages. The feed's bounds and the
Actions cache are measured once the jobs read the feed. The scheduled run is verified on main,
after the merge. The required checks name the core checks step 6 leaves on a pull request.

## How every step is verified

* **A run on a pull request.** A step that changes a workflow is verified by the run of the pull
  request that carries it. Its jobs pass, and each job's time is recorded in its state note.
* **The long checks are verified with the label.** A step that changes a long check runs on a pull
  request that carries the label.
* **A cold feed is shown once.** Step 3 is verified by a run that starts from a feed with none of
  the packages, and step 4 by a run after it in which every package comes from the feed.
* **Nothing is checked less without a record saying so.** Each suite, build and gate that ran on a
  pull request before the plan runs afterwards, on the event ADR-0307 names.
* **The audit.** Every workflow is clean at zizmor and actionlint.

---

### Step 1 — The records

* **ADR-0306** keeps vcpkg's packages in a NuGet feed on GitHub Packages. One workflow builds and
  pushes them, and every other job reads the feed and fails at once when a package is missing.
* **ADR-0307** runs the core checks on every push of a pull request, and the long ones on a label,
  on main, on the schedule and before a release. It supersedes ADR-0257, and amends ADR-0174.

**Done.** The owner accepted both records on 2026-12-16.

### Step 2 — The record: the compiler in the ABI

**The question.** What a package's ABI hash takes from the compiler. vcpkg hashes cl.exe by default,
so an image that rebuilds cl.exe under the same tools version needs every package built again, and
during a rollout both images' packages are needed at once. The feed keeps both side by side, so
the question is how often the package workflow rebuilds everything, and whether a package built
by one cl.exe may be linked by another of the same version.

**The options to weigh:**

* **The default: cl.exe's hash.** Nothing is assumed about compatibility. Each new cl.exe is a full
  build, and a rollout needs the package workflow to run on each image.
* **The tools version alone**, through `VCPKG_DISABLE_COMPILER_TRACKING` in the repository's own
  triplets, with the tools version named in each triplet so a new version still changes the
  hash. vcpkg's documentation advises against turning tracking off. MSVC keeps binary
  compatibility across a tools version, so the risk is a cl.exe that changed codegen under one.
* **The tools version and the image's release**, named in the triplet. A rollout still splits the
  packages, but the hash names what changed.

The record also settles how Linux's compilers are named, since the portable image pins its
compilers, and the hip and cuda jobs use the runner's.

**Done.** ADR-0308 turns compiler tracking off in the repository's own triplets and names the
compiler's full version in each, the MSVC tools version on Windows and the version each compiler
reports on Linux. No package in the feed is built with `/GL` or link-time optimisation. Step 3
adds the triplets, and step 10 states the rule in CI.md and Build.md.

### Step 3 — The package workflow

* **The repository gains its own triplets**, per ADR-0308: each overlays vcpkg's, turns compiler
  tracking off and names the compiler's version. Every job and preset builds through them.
* **`packages.yml` builds every set of packages a job reads**, and pushes each to the feed.
  * Windows with the default features and each GPU back end's.
  * Windows in Release alone, for OSL.
  * Linux for each compiler of the portable image, and for the hip and cuda jobs.
* **It runs** on a pull request that changes `vcpkg.json`, `vcpkg-configuration.json`, `ports/`, a
  triplet or the workflow itself, on a push to main, on a schedule that finds a new runner image,
  and by hand.
* **A push never cancels it**, so a cold build finishes and its packages are kept.
* **Each set is a job of its own** with six hours, so osl's LLVM build does not hold the rest.
* **It is the only job with `packages: write`.**
* **Linux runs nuget.exe under mono.** The portable image gains mono. The hip and cuda jobs
  install their packages in the same image.

**Tests:** a run from an empty feed pushes every package, and a second run pushes nothing.

**State, 2026-12-16.** Written and committed, and not yet run. The triplets, `packages.yml`, mono in
the portable image and the feed's setup in `scripts/portable/vcpkg.sh` are in place, and zizmor,
actionlint and the review gates pass.

* **Checked locally.** On Windows, `VCToolsVersion` reaches the ABI, and a pin to a tools version
  that is not installed stops the install, so the pin is honoured. In the portable image,
  `V3D_COMPILER_VERSION` reaches the ABI, an unset value leaves compiler tracking on, and a value
  CC and CXX do not report stops the install. nuget.exe runs under Ubuntu 26.04's mono and
  installs a package from nuget.org.
* **Ubuntu 26.04 has no `mono-complete`.** `mono-runtime` alone cannot load nuget.exe, which
  needs `mono-devel`'s assemblies. Mono's certificate store is empty, so the image links it to
  `/etc/ssl/certs`.
* **Push with step 4.** The triplets change every package's ABI, so until the jobs read the feed
  they find nothing in the Actions cache and build every package from source. The commit that
  carries this step is pushed together with step 4's, which is written.
* **Verified on pull request 36, 2026-12-17.** Run 49967232402, on `f190b4ad`, built every set
  with `VCPKG_FORCE_DOWNLOADED_BINARIES` and pushed it with the job's own token. Run 50104769331,
  on `12aad694`, restored every package of every set from the feed and built nothing, in 18
  minutes.

  | Job | Cold | From the feed |
  |---|---|---|
  | windows | 99 min | 2 min |
  | windows-osl | 169 min | 4 min |
  | windows-gpu (hip) | 49 min | 3 min |
  | windows-gpu (cuda) | 5 min | 2 min |
  | linux (clang) | 71 min | 10 min |
  | linux (gcc) | 68 min | 6 min |
  | linux-gpu (hip) | 36 min | 8 min |
  | linux-gpu (cuda) | 10 min | 8 min |

* **A pull request runs it only if it changes one of the paths.** The `paths` filter reads the
  whole pull request's diff.
* **Main's first push, 2026-12-18.** Run 50189709419, on the merge `87b8c393`, restored every set
  from the feed and built nothing. Each set took 2 to 7 minutes.

**Done.**

### Step 4 — The jobs read the feed

* **Every job that builds the tree reads the feed alone**, through `VCPKG_BINARY_SOURCES` with
  `read` access, and installs with `--only-binarycaching`, so a missing package fails the configure
  in minutes and names itself.
* **The packages jobs of ctest, osl, portable, hip and cuda are deleted**, with their Actions cache
  entries for vcpkg, and `scripts/vcpkgdelta.ts`, whose base and delta the feed replaces.
* **`prunecache.ts` keeps the entries it still prunes**: the fuzz corpus and the tools.
* **A pull request that changes the manifest** waits for its package run, then its other runs are
  started again by hand.

**Tests:** a run in which every job's configure restores every package from the feed, with each
job's time recorded beside its time before the plan.

**State, 2026-12-16.** Written, and not yet run. It is pushed together with step 3.

* **The packages jobs are gone**: ctest's `windows-packages`, osl's `windows-packages`, portable's
  `packages`, and the `linux-packages` jobs of hip and cuda, with every restore, save and prune of
  vcpkg's entries. `scripts/vcpkgdelta.ts` and its tests are deleted. The scheduled `fuzz` job
  reads the feed in place of portable's entry.
* **Each job that builds the tree reads the feed**, with `packages: read`. On Windows a step after
  the vcpkg checkout adds the feed to nuget.exe, sets `VCPKG_BINARY_SOURCES` to read it alone,
  and sets `V3D_VCPKG_OPTIONS`, which the configure passes. In the portable image `vcpkg.sh` sets
  `vcpkg_options` when the feed is only read, and every configure in `build.sh` and `whole.sh`
  passes it.
* **A cold run reads no feed.** ctest's feed step is skipped when `cold` is set, so a release
  and the scheduled build still build every package. release.yml and scheduled.yml give the
  called jobs `packages: read`, which a called job's permissions cannot exceed, in place of the
  `actions: write` the deleted job needed.
* **The Windows jobs no longer hash cl.exe.** ctest's `release-packages` output and the Release
  build's warning compare the tools version alone. The triplets put only that version in the ABI.
* **CI.md states the feed** in its cache section and lists packages.yml's jobs. The rest of its
  rewrite is step 10's.
* **Checked locally.** actionlint, zizmor, the review gates, the script tests, oxlint and oxfmt
  pass.
* **The core checks are verified, 2026-12-17.** On run 50104769369 and 50104769238, on
  `12aad694`, every job of ctest and portable restored every package from the feed with
  `--only-binarycaching`, through another workflow's token, and passed. That includes build.sh's
  stages, which ask for moya's features without the defaults. The slowest core check, ctest's
  Debug build, ended 51 minutes after the push.

  | Job | Before, 2026-12-13 and 16 | From the feed |
  |---|---|---|
  | ctest `build` (Debug) | 44 min | 51 min |
  | ctest `beside` | 34 min | 28 min |
  | ctest `ci-release` | 42 min | 43 min |
  | portable `rgb` | 34 min | 27 min |
  | portable `moya` | 32 min | 35 min |
  | portable `libraries` | 11 min | 10 min |
  | portable `fuzz` | 6 min | 7 min |
  | portable `packages` (2) | 4 and 7 min | deleted |

  The times before are of the last runs that passed, which restored a warm Actions cache. A job's
  time no longer depends on whether that cache holds its packages.
* **The long checks are verified, 2026-12-18.** On run 50189709424, the push of the merge
  `87b8c393` to main, every long check that builds the tree restored every package from the feed
  with `--only-binarycaching` and passed. The blender job asks for moya's features without the
  defaults, and found every package in the sets packages.yml installs, so no set is added for it.

  | Job | Before, 2026-12-16 | From the feed |
  |---|---|---|
  | hip `windows` | 74 min | 34 min |
  | hip `linux` | 20 min, and 5 for its packages | 25 min |
  | cuda `windows` | 19 min | 29 min |
  | cuda `linux` | 23 min, and 3 for its packages | 23 min |
  | osl `windows` | 19 min, and 2 for its packages | 22 min |
  | blender `windows` | 22 min | 16 min |
  | whole (gcc) | 76 min | 56 min |
  | whole (clang) | 19 min | 27 min |

  The Flatpak reads no feed. Its module cache is its own, and main held no entry of it, since the
  pull request's entries were deleted when it closed and main's last run was on 2026-12-05. Its
  run here is a cold build of every module, about two hours, so its time is not compared. A run on
  main after it restores the entry this one saves.

**Done.**

### Step 5 — The feed kept within bounds

* **The versions no current set uses are deleted**, by a scheduled job through the Packages API,
  once they are older than a grace period. GitHub's Packages API gives a version's creation and
  update but not its last download, so "unread for a set time" cannot be measured. Each set's
  install records the ABI of every package it holds, and a version names its ABI.
* **The feed's size is measured** after a month of runs.
* **The packages near the size cap are listed**, LLVM's Release archive first.

**Tests:** a version the manifest no longer names is deleted, and one it names is not.

**State, 2026-12-16.** Written, and not yet run. The owner chose on 2026-12-16 to keep what the
current sets use, over keeping the newest versions of each package, deleting by age, and pruning
nothing.

* **Each job of packages.yml keeps vcpkg's record of its install** as an artifact for a day: the
  status file and the updates after it, in which every installed package carries its ABI.
* **packages.yml's `prune` job deletes the rest.** It runs on main's daily run and a run by hand,
  once every set has installed, and runs `scripts/prunefeed.ts`. That deletes each version whose
  ABI no set holds and that is older than 14 days, and a package whose every version goes. A
  record that holds no package stops it before anything is deleted. A deletion GitHub refuses is
  a warning.
* **Checked locally.** The script's tests pass, with zizmor, actionlint, the type check, oxlint and
  oxfmt.
* **Checked against the feed, 2026-12-17.** The feed holds 372 packages, one for each port and
  triplet. A version is named for the port's version, `-vcpkg` and the ABI, as the script reads
  it: zlib_x64-windows holds `1.3.2-vcpkg1663e541…` and `1.3.2-vcpkgc8b91d06…`. A dry run here
  over run 50104769331's records read all eight sets. The ABIs of zlib's current versions are in
  the records, and those of the Windows versions pushed before `VCPKG_FORCE_DOWNLOADED_BINARIES`
  are in none, so those are what the prune deletes. They were less than a day old, so the dry run
  listed nothing.
* **`prune` runs on main, 2026-12-19 and 20.** Main's daily runs 50470743042 and 50608262947
  installed every set and ran `prune`, which passed in under a minute. Each reported "0 of 0
  versions unused for 14 days deleted". The oldest versions were pushed on 2026-12-17, so none is
  old enough to delete before 2026-12-31.
* **A missing macOS runner skipped `prune`, 2026-12-22 to 27.** Five of those six daily runs
  failed, all but the one on 2026-12-26. In each, GitHub had no macOS runner free and cancelled a
  macOS job after 15 minutes, and `prune` needed every set.
* **`prune` no longer needs the macOS sets, 2026-12-27.** When one is missing, the job passes
  `--keep arm64-osx,arm64-osx-release`, and `scripts/prunefeed.ts` deletes nothing on those
  triplets. It still needs every Windows and Linux set. The daily run itself still fails when a
  macOS job is cancelled.
* **`prune` was skipped again, 2026-12-27 to 30.** All four daily runs were on `a68cff23`, which
  lacks the change, and each lost at least one macOS job after 15 minutes. The change reached main
  on 2026-12-30 with pull request 42, after that day's run.
* **Left to verify:** that `prune` runs on main without a macOS set, and that the job's token can
  delete a version its workflow pushed. The daily run of 2026-12-31 is the first that has the
  change, and the first with versions old enough to delete. The feed's size and the packages near
  the cap wait for a month of runs.

### Step 6 — The long checks on a label

* **The core checks run on every push of a pull request**: review gates, cpplint, docs, CodeQL,
  ctest's three test jobs, and the clang stages of portable.
* **The long checks run on a pull request with the label**: hip, cuda, osl, blender, the Flatpak and
  portable's `whole` jobs. Adding the label starts them, and each later push runs them again.
* **Every check runs on a push to main** and on the scheduled run.
* **A push of a pull request takes 20 jobs or fewer** without the label.

**Tests:** a push without the label runs only the core checks, and adding the label starts the long
ones.

**State, 2026-12-16.** Written, and not yet run. The label is `long-checks`.

* **long.yml calls the long checks**, each with the same condition: a push to main, or a pull
  request that carries the label, unless the event is another label added to it. hip.yml,
  cuda.yml, osl.yml, blender.yml and flatpak.yml run only when called, and portable.yml's `whole`
  job moves to whole.yml, called the same way. The condition is in one file rather than six, and
  portable's clang stages are not run again when the label is added.
* **A run that checks nothing cancels nothing.** long.yml's concurrency group ends in the run's id
  when the run checks nothing, so another label added does not cancel a run of the long checks.
* **Monday's scheduled run and a run by hand call the long checks too**, with the packages from
  the feed, and the issue a failure opens names each one's result.
* **A push without the label takes 14 jobs.** packages.yml adds eight when the push changes what
  a package is built from, which is more than 20, though its GPU jobs wait for the others in
  their workflow.
* **CI.md, Build.md, Dependencies.md and Releasing.md** state when each runs.
* **Checked locally.** zizmor and actionlint pass.
* **The label exists** in the repository, created on 2026-12-17.
* **A push without the label runs only the core checks.** On `12aad694` every job of long.yml was
  skipped.
* **A push to main runs every long check.** The push of the merge `87b8c393` ran all of long.yml's
  jobs, in run 50189709424. The Flatpak's was a cold build of its modules.
* **Adding the label starts the long checks.** The label was added to pull request 39 at
  17:43:56 on 2026-12-18. Run 50352608075 started two seconds later and ran every job of long.yml:
  hip, cuda, osl, blender, the Flatpak and both `whole` jobs. Run 50352604627, from the push of
  `dfb5bd77` just before, skipped them all. Some of the long checks failed on the pull request's
  own change. The label started them as intended.
* **A release.** ADR-0307 also names a release. A release still calls only ctest.yml and
  flatpak.yml, and its tag is on a commit whose push to main ran the long checks.

**Done.**

### Step 7 — The Actions cache within its size

* **The cache holds only the Flatpak's modules, the tools and the fuzz corpus** once the jobs read
  the feed.
* **Its size is recorded** after a week of runs, with the hit rate of each restore.

**Tests:** the cache's size after a week of runs, against its 10 GB.

**State, 2026-12-20.** Over its size three days after the jobs began reading the feed. The cache
held 10.12 GB in 7 entries:

| Entry | Ref | Size |
|---|---|---|
| `flatpak-builder-a4bec23b…` | pull request 39 | 4.60 GB |
| `flatpak-builder-d1c05c65…` | pull request 39 | 4.59 GB |
| `codeql-trap-…` | main | 0.39 GB |
| `vulkan-sdk-Windows-1.4.370.0` | main | 0.32 GB |
| `mesa-Windows-26.2.0` | main | 0.21 GB |
| `fuzz-corpus-50202282648` | main | 4 MB |
| `nsis-Windows-3.13` | main | 2 MB |

* **The Flatpak's modules are 9.19 GB of it.** Each Flatpak module entry is about 4.6 GB, and one
  pull request holds two under different keys. A third would push main's tools out.
* **CodeQL's trap cache is in it too.** The list above leaves it out.
* **Within its size, 2026-12-27.** The cache holds 6.1 GB in 7 entries, all on main. The Flatpak's
  modules are one entry of 4.7 GB, and CodeQL's trap cache is two, 0.9 GB together. A pull request
  that saves its own Flatpak entry would take it over 10 GB again.
* **The hit rates, 2026-12-17 to 24**, counted from the logs of the runs:

  | Restore | Hits | Misses |
  |---|---|---|
  | The Vulkan SDK | 89 of 94 | on 2026-12-18, before main had saved its entry |
  | lavapipe | 90 of 94 | the same |
  | NSIS | 18 of 21 | one before the entry was first saved, two before main had saved its own |
  | The fuzz corpus | 3 of 3 | none |
  | CodeQL's trap cache for C++ | 28 of 28 | none; a run on main does not restore it |
  | The Flatpak's modules | 15 of 25 | 7 on pull requests, 3 on main |

* **What the counts leave out.** A release and the scheduled run's build may not read the cache, so
  their 37 refused restores are not misses. Two runs of code from before the plan, and two cancelled
  runs whose logs GitHub did not keep whole, are not counted either.
* **A Flatpak miss is a new key or a push to main.** Each miss on a pull request was for a key with
  no entry yet. All three pushes to main missed, because main cannot read a pull request's
  entries, and rebuilt modules the pull request had built. Those runs took 95 to 173 minutes.
* **The Flatpak's restores have all hit since.** Main saved its entry on 2026-12-24, and the six
  runs on 2026-12-26 and 27 restored it and took 37 to 47 minutes.
* **Its size, 2026-12-30.** The cache holds 7.06 GB in 8 entries, all on main: the Flatpak's modules
  4.70 GB, CodeQL's trap cache 1.82 GB in three entries, and the tools and the corpus 0.54 GB.
* **The next Flatpak entry is likely to take it over 10 GB.** `plan/images-in` changes the Flatpak's
  manifest, so its pull request gets a new key, and its long checks would save an entry of about
  4.7 GB beside main's. GitHub then evicts the entries read longest ago.

**Done.**

### Step 8 — The scheduled run on main

`scheduled.yml` fuzzes in long batches and builds as a release does. The step carries the
verification CI Workflows left open.

* **A run by hand on main passes**, and a run that crashes a fuzz target opens its issue.
* **The cold build's time is recorded**, since it is the time a release takes.

**State, 2026-12-30.** A full run on main has passed with the fix. A fuzz crash that opens its issue
is left to verify.

* **Run 50202282648, 2026-12-18, on `87b8c393`.** It ran the fuzz job, ctest's cold build and
  every long check, and opened issue 38. Every job passed but ctest's `ci-release`. Every suite and
  the install passed there. Then the step that renders an OSL scene from the install named
  `data\osl-surfaces.rib`, but the fixture is now in `data\osl\`. Only a cold run takes that step.
* **The fix is `c14e4b74`**, on main since pull request 39 merged on 2026-12-21.
* **The scheduled runs since.** Monday's run 50789647263, 2026-12-21, was on `87b8c393`, before the
  fix, and failed at the same step. Thursday's run 51570786463, 2026-12-24, was on `a68cff23` and
  passed, but a Thursday run only fuzzes.
* **A full run passed, 2026-12-28.** Monday's run 52296973907, on `a68cff23`, passed every job:
  the fuzz job, ctest's cold build with `ci-release`, and every long check it calls.
* **The cold build's time on that run.** `release-packages` took 3 hours 5 minutes, 12:40 to 15:45
  UTC. The slowest test job after it, `ci, build`, ended at 18:51, 6 hours 11 minutes after the
  start. The fuzz job ran 4 hours 35 minutes beside them.
* **The cold build's time on 2026-12-18.** `release-packages` built every package from source in 2
  hours 30 minutes, 01:34 to 04:04 UTC. The slowest test job after it, `ci, build`, ended at
  07:16, 5 hours 42 minutes after the start. The fuzz job ran 4 hours 35 minutes beside them.
* **Left to verify:** a fuzz crash that opens its issue. Issue 38 was opened by the failed OSL step,
  not by a crash.

### Step 9 — Required checks

* **Branch protection on main names the core checks** that must pass before a merge.

**State, 2026-12-30.** In part. The owner created a ruleset for main, which requires 16 checks by
the names pull request 42 reported. The workflows then changed so that the list can be shorter.

* **What was wrong.** cpplint, CodeQL, ctest and portable ignored pull requests of documents alone,
  so their checks were never reported and such a pull request could not merge. The names of ctest's
  and portable's matrix jobs held each job's time limit, so a new limit renamed a required check.
* **The workflows are changed, and have not run in CI.** ctest, portable and codeql each report one
  check, `ctest passed`, `portable passed` and `codeql passed`, on every pull request.
  `changes.yml` finds a pull request of documents alone, whose builds and tests are left out.
  cpplint runs on every pull request. The matrix jobs' names hold no time limit.
* **Checked locally.** actionlint and zizmor pass. The two scripts gave the right answer for
  changes to documents, to code and to both, and for each result a job can have.
* **portable's `macos` job is not required.** GitHub often has no macOS runner free and cancels the
  job, and a required check that was cancelled blocks the merge.
* **Left to do:** the owner changes the ruleset to the seven checks
  [CI.md](../contributing/CI.md#the-required-checks) lists, when the pull request with this change
  is opened. Its run does not report eight of the old names, so it cannot merge before that. A pull
  request opened earlier has to be rebased once this is on main.
* **Left to verify:** that a pull request with a failing core check cannot merge, and that one of
  documents alone can.

**Tests:** a pull request with a failing core check cannot merge, and one of documents alone can.

### Step 10 — The documents

* **[CI.md](../contributing/CI.md)** states what runs on each event, the label, the feed and who
  writes it, each job's time and limit, and what the Actions cache still holds.
* **[Build.md](../contributing/Build.md)** says how a developer reads the feed, so a cold install
  on a new machine restores what CI built.
* **[Dependencies.md](../contributing/Dependencies.md)** says that a change to the manifest or a
  port runs the package workflow before its other checks can pass.
* **Each record's `Documented in` line** names the page that states its rule.

**State, 2026-12-30.** In part.

* **Done.** CI.md states what runs on each event, the label, the feed and who writes it, each job's
  time and limit, and what the Actions cache holds.
  Build.md's "Packages from CI's feed" says how a developer reads the feed with a token that has
  `read:packages`. A package is found only with `vendor/vcpkg` at the baseline and the runner
  image's tools version. Dependencies.md says a change to what a package is built from
  waits for packages.yml. ADR-0306 names all three pages, and ADR-0307 and ADR-0308 already named
  theirs.
* **Left to do:** check Build.md's steps again on a developer's machine, now that packages.yml has
  run with `VCPKG_FORCE_DOWNLOADED_BINARIES`.
* **Found by reading the feed from here, 2026-12-17.** A fresh install of zlib through the tree's
  triplets, reading the feed alone, restored nothing. Every ABI entry of vcpkg-cmake-config
  matched CI's package, the triplet and `VCToolsVersion` among them, but for CMake and
  PowerShell. CI's had 4.5.0 and 7.6.10, the runner's own, and this machine had vcpkg's pinned
  4.4.4 and 7.6.9. vcpkg on Windows takes an installed tool that is newer than its pin, so every
  new runner image with a newer CMake or PowerShell would have split the feed. Every Windows job
  now sets `VCPKG_FORCE_DOWNLOADED_BINARIES`, and Dependencies.md and Build.md state it. The
  portable image's packages already named vcpkg's CMake 4.4.4. The Windows packages of the first
  run, pushed before the change, are never read, and step 5's prune deletes them.
