# Iteration Speed — Shorter Loops From an Edit to a Checked Change

Drafted 2026-12-01 against `9b4f26d2`. When this plan closes, the loop from an edit to a built,
tested and committed change is shorter on this machine. Each step removes one measured cost. The
checks a change passes stay the same unless a step's decision says otherwise.

The steps are taken one at a time. Each step opens with the measurement and the question it
answers. The owner and the agent compare the options on merit, the owner chooses, and only then
does the step change anything. A choice that qualifies as an ADR is recorded as one before the
code lands.

---

## What the survey found

The survey read the coding agent's 130 sessions on this repository from 2026-10-27 to
2026-12-01: 555 requests, and 96 sessions of subagents. Each tool call was timed from its request
to its result, and each command was sorted by what it ran. Time spent waiting for the owner is
left out.

| Where the agent's time went | Hours |
|---|---|
| Builds, tests and moya renders in the foreground | 65 |
| Waiting on builds, tests and renders run in the background | 90 |
| Gates, cpplint, commits through their hooks, and `failsfirst.ts` | 21 |
| The model reading results and writing the next step | 65 |
| Edits, reads, searches and everything else | 55 |

The agent worked about 295 hours. Builds, tests and renders took more than half of them.

**moya's suite in Debug is the largest cost.** The parts took these times on average in the
ctest output of the sessions: `moya_lights` 16 minutes, `moya_paths` 16, `moya_scattering` 7,
`moya_volumes` 7 and `moya_scene` 4. Step 5 of [CiWorkflows](../CiWorkflows.md) measured the
whole suite at 2975 s in Debug and 233 s in Release. Four at a time, all 44 suites took 1424 s
locally, and `moya_lights` alone took 1423 s. A command the agent runs stops at 10 minutes. 86
commands reached that limit, which cost 14.4 hours.

**`failsfirst.ts` builds from nothing on every run.** It adds a worktree, configures it and
builds the affected suites cold. It ran 364 times, for about 7 hours.

**Builds of the whole tree.** 484 builds named no target. Their median was 54 s, against 31 s
for every build.

**The gates run twice.** The agent ran a gate script, pre-commit or cpplint by hand about 2,000
times, for 12.6 hours. Each of the 602 commits then ran the hooks again, with a median of 24 s.
Only 16 commits failed a hook. Timed alone, the hooks take about 21 s one after another.
`linkrule.ts` takes 9.0 s of that and `prose.ts` 3.8 s.

**The analysis builds.** The `verify`, `tidy` and `analyze` trees took 6.9 hours in the
foreground and 16 hours of waiting.

**Failed links.** 32 builds failed with LNK1235 or LNK1163. The library is sound and a second
build passes. The cause is not known.

**Long sessions.** The median session reached 353,000 tokens of context, and 55 of the 130 passed
400,000. The model's median step took 3.1 s at 50,000 to 100,000 tokens and 4.4 s past 600,000.
An edit through the Edit tool took 3.2 s at the median, over 2,724 edits.

---

## The steps

| | What | Where | State |
|---|---|---|---|
| [1](#step-1--moyas-suite-in-the-local-loop) | moya's suite in the local loop | `CMakeLists.txt`, `CMakePresets.json`, `scripts/test.cmd` | done, ADR-0272 |
| [2](#step-2--failsfirst-keeps-its-build) | failsfirst keeps its build | `scripts/failsfirst.ts` | done |
| [3](#step-3--builds-of-the-targets-a-change-touches) | Builds of the targets a change touches | `scripts`, `CLAUDE.md` | done |
| [4](#step-4--the-gates-once-per-change) | The gates once per change | `.pre-commit-config.yaml`, `scripts` | done |
| [5](#step-5--analysis-builds-of-the-touched-targets) | Analysis builds of the touched targets | `docs/contributing/Linting.md`, `scripts` | done |
| [6](#step-6--the-cause-of-lnk1235-and-lnk1163) | The cause of LNK1235 and LNK1163 | `CMakePresets.json`, `cmake` | done |
| [7](#step-7--the-agents-working-habits) | The agent's working habits | `CLAUDE.md`, the agent's settings | done |

## What blocks what

```
1 moya's suite ──────────────────────────────┐
2 failsfirst ────────────────────────────────┤
3 Touched targets ──> 5 Analysis builds ─────┼──> 7 Habits
4 Gates once ────────────────────────────────┤
6 LNK1235 ───────────────────────────────────┘
```

Steps 1 to 4 and 6 depend on nothing. Step 5 scopes the analysis builds with the list of targets
that step 3 produces. Step 7 writes the habits the other steps leave behind: what to build, what
to run in the background and which gates to run by hand.

## How every step is verified

* **Before and after.** A step times the command it changes on this machine, before the change
  and after it. Its state note records both times.
* **Nothing is checked less without saying so.** A suite, build or gate that ran before a step
  still runs afterwards at the same point, unless the step's decision moves it. The state note
  names anything that moved.
* **The usual checks.** A step that changes C++ or TypeScript is clean at every gate, at
  `/W4 /WX`, at `/analyze` and at clang-tidy. A step that adds Boost.Test cases runs
  `failsfirst.ts` on them.

---

### Step 1 — moya's suite in the local loop

**The question.** How does a local run of moya's suite get close to its Release time while it
still checks Debug builds?

**Options to compare:**

* **moya's libraries optimised in the Debug tree.** The kernel libraries compile with `/O2` and
  keep the Debug runtime and iterator checks, so they still link with the rest of the tree.
* **A tree of its own for moya's suite.** A RelWithDebInfo preset runs the renders. The Debug
  tree still builds every suite and runs the ones that do not render.
* **A quick label for the local loop.** The renders run at a smaller size or with fewer samples
  under the label. The full renders run before a commit and in CI.
* **ctest runs the suites at once by default.** `scripts/test.cmd` passes a parallel level equal
  to the machine's cores.

Research first: how renderers with large test suites run them locally, such as pbrt, Cycles,
Mitsuba and OSPRay.

**Done when** a run of `scripts\test.cmd -L moya`, or what the decision replaces it with, is
timed before and after. The decision also records what it checks that the Debug run did not,
and what it no longer checks.

**Decided.** [ADR-0272](../../adr/project/0272-build-debug-builds-compile-optimised.md): an MSVC
Debug build compiles with `/O2 /Ob2` and keeps the Debug runtime, the iterator checks and the
asserts. The everyday tree adds `/dynamicdeopt` for the debugger. `scripts\test.cmd` also runs
the suites at once. Three trees built from one vcpkg install were timed on 2026-12-02. One was
plain Debug, one optimised, and one optimised with `/dynamicdeopt`:

| | Debug | Optimised | With `/dynamicdeopt` | Release |
|---|---|---|---|---|
| `moya_materials` | 39 s | 19 s | — | 4 s |
| `moya_geometry` | 93 s | 24 s | — | 5 s |
| `moya_scattering` | 327 s | 52 s | 51 s | 38 s |
| Cold build of `v3dtest_moya` | 212 s | 279 s | 267 s | — |
| One source touched | 6 s | 9 s | 9 s | — |
| `Surfaces.h` touched, 116 edges | 152 s | 147 s | 164 s | — |

The Release binary was built on 2026-11-22 and runs a few cases fewer. A static library needs
`/DYNAMICDEOPT` at the librarian as well, or the link fails with LNK1422.

**Landed.** `CMakeLists.txt` optimises every MSVC Debug build, and `V3D_DYNAMIC_DEBUGGING`, which
`x64-Debug` turns on, adds `/dynamicdeopt`. `scripts\test.cmd` runs as many suites at once as
the machine has cores. The whole of `x64-Debug` rebuilt clean at `/W4 /WX` in 25 minutes. All
50 suites then passed in 200 s on 16 cores. `moya_lights` took 199 s, against 1423 s alone
before. The `verify` build rebuilt clean at `/analyze` and clang-tidy. Stepping into the
unoptimised copies in Visual Studio's debugger is still to be tried.

### Step 2 — failsfirst keeps its build

**The question.** Can `failsfirst.ts` keep its worktree and build directory between runs, so that
ninja rebuilds only the sources that changed?

The harness resets the worktree's sources to the base and the head on each run. A kept build
directory must give the same results as a cold one. A changed CMakeLists.txt, a changed package
or a changed toolchain must reconfigure it.

**Done when** two runs in a row on one commit are timed, and the second takes the time of an
incremental build. The harness's own tests pass. A run after a change to a CMakeLists.txt still
finds every case that a cold run finds.

**Done.** The worktree and its build stay in a scratch directory for each main build, under a
lock that keeps a second run out. A run resets the worktree to its head and removes
`CMakeCache.txt` before it configures. A file whose bytes match the last run keeps its time. The
executable of a suite is the one ninja's query names, so one left by an earlier run is never
run. `--fresh` replaces `--keep`. On 2026-12-02, `c522b925` adds two cases to moya's suite:

| Run of `failsfirst.ts` | Time | Edges built |
|---|---|---|
| `c522b925`, the harness before this step | 282 s | all |
| `c522b925`, cold | 256 s | all |
| `c522b925` again | 37 s | none compiled |
| `66640f64` after `c522b925` | 109 s | 103 |
| `66640f64`, cold | 249 s | 322 |

Each warm run reported the same results as the cold run of its commit. `66640f64` changes
`moya/libmoya/CMakeLists.txt`, and its warm run found the five cases its cold run found.
### Step 3 — Builds of the targets a change touches

**The question.** How does a build in the inner loop name the targets a change touches, instead
of the whole tree?

**Options to compare:**

* **A rule in `CLAUDE.md`** to build the suite and the app being worked on by name.
* **A script that lists the targets** whose sources a diff touches, from the build's own graph.
  `ninja -t query` and `ninja -t inputs` give the graph. `scripts\build.cmd` builds them when
  it is given no target.

A build of the whole tree still runs before a commit.

**Done when** a typical edit to one moya source is built both ways and timed.

**Done.** The rule is in `CLAUDE.md` and in [Build.md](../../contributing/Build.md#what-to-build-while-working):
build the suite and the app a change is tested through by name, and the whole tree before a
commit. A script was not written. Building every target a change affects builds the same edges
as a build of the whole tree, because ninja already rebuilds only what depends on a change. The
saving comes from leaving out the dependents a change is not yet tested through. On 2026-12-02,
with one header touched:

| Header | The suite alone | The whole tree |
|---|---|---|
| `moya/libmoya/kernel/surface/Surfaces.h` | 143 s, 116 edges | 151 s, 130 edges |
| `api/image/Image.h` | 13 s, 29 edges | 129 s, 234 edges |

A build of the whole tree with nothing changed takes 4 s. The first one after a commit takes
22 s, because the version changes and everything that links it is linked again.

### Step 4 — The gates once per change

**The question.** How do the gates run once for each change, quickly enough that nobody runs them
by hand first?

**Options to compare:**

* **One gate runner.** One Node process loads the gates and runs them concurrently. pre-commit
  calls the runner once.
* **Faster slow gates.** `linkrule.ts` and `prose.ts` are profiled, and each keeps its findings
  identical.
* **A rule for the agent.** The commit runs the hooks, so a gate runs by hand only to check a
  finding.

**Done when** a commit through the hooks is timed before and after, on the same change. Every
gate's tests pass, and a seeded finding still fails the commit for each gate.

**Done.** All three were taken. [scripts/precommit.ts](../../../scripts/precommit.ts) starts every
gate a commit runs at once, from one hook, and `SKIP` still leaves out a gate by name. Every
gate now runs on every commit, since the commit waits only for the slowest. `linkrule.ts` keeps
the answer for each path it looks for, and `prose.ts` checks a file once. `CLAUDE.md` and
[Gates.md](../../contributing/Gates.md#before-a-commit) say to commit and fix what the hooks report,
and to run a gate by hand only to check a finding is fixed. On 2026-12-02, on a change that
touches C++, CMake, a document, a script and a workflow:

| | Before | After |
|---|---|---|
| Every hook | 27.1 s | 6.9 s |
| `linkrule.ts` alone | 7.7 s | 2.6 s |

Each gate was made to fail in turn, and each failed the runner and was named. A seeded long
line in a document failed the hook through pre-commit.

### Step 5 — Analysis builds of the touched targets

**The question.** Can the `verify`, `tidy` and `analyze` builds in the inner loop build only the
targets a change touches?

Step 3's rule names the targets here too: the suite and the app a change is tested through. The
rule to build `verify` after each step stays, over fewer targets. The whole tree is still built
at those presets at the point the decision names.

**Done when** the `verify` build of one moya source change is timed both ways. A seeded `/analyze`
finding and a seeded clang-tidy finding in a touched target are still reported.

**Done.** [Linting.md](../../contributing/Linting.md#analysing-a-change) states the rule. While a
change is in progress, build the suite and the app it is tested through at the `verify` preset.
To check the fix for one finding, build only the object of the file it is in, with ninja's
`<source>^`. Build the whole `verify` tree before a commit. A script was not written. The
analysers run as part of compiling each object, so ninja already analyses only what a change
compiles again. On 2026-12-02, in an up-to-date `verify` tree:

| Touched | The suite | The whole tree |
|---|---|---|
| `moya/libmoya/geometry/Motion.cxx` | 12 s | 12 s |
| `moya/libmoya/kernel/surface/Surfaces.h` | 537 s | 558 s |
| `api/image/Image.h` | 71 s | 440 s |

A null dereference and a comparison of a value with itself, planted in `Motion.cxx`, were
reported by building only its object. In `verify`, clang-tidy reported both in 6 s. In `analyze`,
`/analyze` reported the null dereference as C6011. The `verify` tree took 858 s to catch up
after step 1 changed the Debug flags.

### Step 6 — The cause of LNK1235 and LNK1163

**The question.** What makes a link fail with LNK1235 or LNK1163 when the library is sound?

Root-cause first, with the method in the `systematic-debugging` skill. Candidates to rule in or
out: a build of one tree from two processes at once, an antivirus scan of a fresh library, the
link job pool, and incremental linking.

**Done when** the cause is shown, fixed, and a build that reproduced it no longer does. If no
reproduction is found, the step records what was ruled out.

**Done, without a reproduction.** Every MSVC Debug link is now full, not incremental, as
[Build.md](../../contributing/Build.md#compiler-settings) states. The evidence, from every session
up to 2026-12-02:

* All 35 failures came from trees that linked incrementally: `x64-Debug` before step 1,
  `verify` and `hip`.
* None of the 31 failures that could be tied to their build overlapped another build of the same
  tree. Of the 166 `x64-Debug` builds that did overlap one, none failed. Two builds at once is
  ruled out.
* `failsfirst.ts` made 624 builds, each in a tree with no incremental state, and none failed.
  At `x64-Debug`'s rate of 29 in 2,058, about nine were expected. `x64-Release` made 23 and
  none failed.
* A failure always cleared on the next build. Consumers that did link kept running the
  library's old code until their `.ilk` was deleted.

The failure did not reproduce in the `rgb` tree, which linked incrementally. Twelve rounds
changed a value in a header most of `v3dlib_moya` includes. Ten rounds moved a function between
inline in that header and out of line in a library source. Every round rebuilt the library and
linked its five consumers in one run. A full link costs little: `moya.exe` and `v3dtest_moya`
link in 5.9 s after one source changes, against 3.7 s incrementally.

### Step 7 — The agent's working habits

**The question.** Which habits of the agent cost time that the tree cannot remove?

* **Session length.** A session that moves on to a new plan step starts with a clear context.
* **Long runs in the background.** A command expected to run past a few minutes runs in the
  background, after step 1 sets what "a few minutes" is.
* **Edit latency.** The 3.2 s median of an edit is measured with and without the editor's diff
  view, to find whether the diff view causes it.

**Done when** each habit that is kept is written in `CLAUDE.md` or in the agent's settings. A
habit that changes nothing measurable is dropped and the state note says so.

**Done.** Measured over every session up to 2026-12-02:

* **Session length is kept.** The model's median step took 3.0 s below 100,000 tokens of
  context, 3.9 s at 300,000 to 400,000 and 4.1 s past 400,000. Steps above 100,000 cost about
  5.5 hours more than at the smaller size. `CLAUDE.md` says to offer a new session when a step
  of a plan is committed.
* **Long runs in the background is kept.** Since step 1 the whole suite takes 200 s. The
  commands that still reached the 10-minute limit were whole analysis trees, cold builds, and
  loops that polled another process with `sleep`. `CLAUDE.md` names what runs in the
  background and says to wait for its notification.
* **Edit latency is dropped.** An edit took 3.5 s at the median with an editor attached and 1.9 s
  without, so the diff view causes the difference. Over 2,208 edits that is about an hour, and the
  diff view is where the person sees each edit.
