# The Review Gates

This document is for contributors. It lists the review gates, says how they run and where their
code lives, and says how to add one. A gate is a script that checks a rule a compiler cannot,
and CI runs it on every pull request. The rule each gate checks is stated in full in the
document for its subject, which the table links to.

- [The gates](#the-gates)
- [In CI](#in-ci)
- [Before a commit](#before-a-commit)
- [Running them](#running-them)
- [What a gate prints](#what-a-gate-prints)
- [The environment](#the-environment)
- [Where the code is](#where-the-code-is)
- [Writing a gate](#writing-a-gate)

## The gates

| Gate | Checks | Reads | The rule |
|---|---|---|---|
| `linkrule.ts` | Each app, app library and suite links what it includes, at the right visibility | The tree | [Build.md](Build.md#linking-rules) |
| `librarytable.ts` | The table of libraries has one row for each library in the manifest, in order, and the table of dependencies one row for each, naming what the manifest lists, below the rows of what it links | The tree | [Build.md](Build.md#the-manifest-is-checked-on-every-configure) |
| `readmes.ts` | Each component has a README with a heading, and a library's README describes it as the table does | The tree | [Conventions.md](Conventions.md#readmes) |
| `summary.ts` | `docs/SUMMARY.md` lists each page under `docs/` once, and none of the project record | The tree | [Conventions.md](Conventions.md#the-documentation-site) |
| `links.ts` | Each relative link in a Markdown file names a file and a heading that exist, outside the frozen records | The tree | [Conventions.md](Conventions.md#links) |
| `adr.ts` | Each decision record is in its area's folder, numbered, tagged and linked both ways, and the indexes made from the records are current. `--write` writes the indexes | The tree | [adr/README.md](../adr/README.md#how-the-records-are-kept) |
| `filelocal.ts` | What a source file keeps to itself, and one class per header | The tree | [Conventions.md](Conventions.md#what-a-source-file-keeps-to-itself), [Conventions.md](Conventions.md#one-class-per-header) |
| `filelength.ts` | No C++ or TypeScript file is over 1000 lines | The tree | [Conventions.md](Conventions.md#size) |
| `dirsize.ts` | No directory holds more than 15 headers, or 15 sources under `tests/`, unless it is listed as one family | The tree | [Conventions.md](Conventions.md#directories) |
| `namespaces.ts` | Each C++ file is in its directory's namespace, and each namespace of the API reference is described once | The tree | [Conventions.md](Conventions.md#language), [Conventions.md](Conventions.md#doc-comments-in-a-public-header) |
| `kernel.ts` | moya's kernel code has no virtual function, allocation, exception, RTTI, include a device compiler lacks or standard function nvcc builds for the host alone, and every kernel header is compiled by the kernel target | The tree | [Kernel.md](../offline/Kernel.md#the-rules) |
| `threads.ts` | The thread sanitizer's project lists every source of the editor that its listed sources call into | The tree | [Testing.md](Testing.md#sanitizers) |
| `npm.ts` | npm brings only pinned development tools, and no script imports a package | The tree | [Dependencies.md](Dependencies.md#typescript-tooling-from-npm) |
| `notices.ts` | Every package that ships code has a copyright file, every font has a licence, and an install that holds moya's HIP back end or the macOS Vulkan driver has the notices of each. `--out` writes the notices file | A vcpkg install | [Dependencies.md](Dependencies.md#third-party-notices) |
| `install.ts` | A Windows install tree holds every file moya denoises with and, with `--hip`, every file of its HIP back end, or without it none. It holds no file of AMD's HIP runtime. moya, asked for the GPU, renders and denoises from it, and says that no GPU opened only for the machine's reasons | An install tree | [Releasing.md](Releasing.md#the-check-of-the-install) |
| `flatpak.ts` | The Flatpak holds every file of moya's HIP back end and of AMD's HIP runtime, with the notices of the runtime and of moya's data tables, and not ROCm's compiler. moya, asked for the GPU, loads that runtime, finds no GPU and renders | A Flatpak's build directory | [Releasing.md](Releasing.md#amds-hip-runtime-in-the-flatpak) |
| `changelog.ts` | A change to what a release ships adds its entry to `CHANGELOG.md` | Changed files | [Releasing.md](Releasing.md#the-changelog) |
| `prose.ts` | The writing rules, in documents, comments and log messages | Added lines | [Conventions.md](Conventions.md#writing), [Linting.md](Linting.md#prose) |
| `boundary.ts` | Boundary input converted without a check | Added lines | [Conventions.md](Conventions.md#boundary-input) |
| `failures.ts` | A failure reported outside the value the call returns: a string out-parameter that carries a problem, or a false or null returned where an error is logged | Added lines | [Conventions.md](Conventions.md#failures) |
| `failsfirst.ts` | Each test case a change adds fails without the change | Added cases | [Testing.md](Testing.md#checking-that-a-new-test-fails-first) |
| `commentsonly.ts` | A change meant to touch only comments moved no code | Changed files | [Linting.md](Linting.md#comments-only) |

`commentsonly.ts` is not a CI gate, because most changes move code. It is run by hand after a
sweep of comments. [Review.md](Review.md) says which class of review finding each gate answers.

## In CI

[review-gates.yml](../../.github/workflows/review-gates.yml) runs on an Ubuntu runner with Node.
It installs the TypeScript tooling with `npm ci`, then type-checks, lints and checks the layout of
every TypeScript file, as [Linting.md](Linting.md#typescript) describes. Then it runs the gates'
own tests, and then each gate as a step of its own. Every step runs even when one before it
failed, so each gate reports.

The gates that read added lines compare against a base:

- on a pull request, the base is the branch the pull request merges into;
- on a push to `main`, the base is the previous tip of `main`. When the push names no previous
  tip, as on a new branch, or names one the checkout does not have, as after some force pushes,
  the base is the pushed commit's parent. A pushed root commit has no parent, and the step fails
  with a message.

The same workflow's job `workflows` audits the workflows with zizmor and actionlint, as
[CI.md](CI.md#how-the-workflows-are-checked) describes.

`notices.ts` runs in [ctest.yml](../../.github/workflows/ctest.yml) instead, after the Debug
build's configure, because it reads that build's vcpkg install.

`install.ts` runs in the same workflow's Release build, on the install tree and again on what the
installer installed. It runs moya from the tree, so it runs on Windows alone. To check an install by
hand, name the tree:

```
node scripts/install.ts --tree <dir> --hip
```

`flatpak.ts` runs in [flatpak.yml](../../.github/workflows/flatpak.yml), on the directory
flatpak-builder built in. It runs moya through `flatpak build`, so it runs on Linux alone.

`failsfirst.ts` runs in [ctest.yml](../../.github/workflows/ctest.yml) too, on each pull
request that changes more than documents. It runs in the job's part `beside`, on a runner of
its own. That part sets up the Debug build's compiler, packages and software Vulkan driver, and
builds nothing else of the tree. Its scratch directory is under `RUNNER_TEMP`, which the job
excludes from Defender. A link that a scan broke would mark
every new case as failing to build, and the gate would pass them.

## Before a commit

[.pre-commit-config.yaml](../../.pre-commit-config.yaml) runs cpplint, zizmor and actionlint, and
every gate but `failsfirst.ts`, `notices.ts`, `install.ts`, `flatpak.ts` and `commentsonly.ts`,
before each commit, through [pre-commit](https://pre-commit.com/). Install it once, and turn it on
in each clone:

```
pip install pre-commit
pre-commit install
```

pre-commit sets unstaged changes aside while the hooks run, and puts them back after, so each
check reads what is being committed. Untracked files stay on disk, and the gates that read added
lines count them. A failing hook stops the commit, and its findings print under its name.

The gates run from one hook, [scripts/precommit.ts](../../scripts/precommit.ts), which starts
them all at once and waits for the last. A commit takes as long as its slowest gate, a few
seconds, so every gate runs on every commit. The hook prints each gate's name, whether it passed
and how long it took, then the findings of any that failed. A gate added to `scripts/` is listed
in `precommit.ts`, either among the gates a commit runs or among those it does not. cpplint reads
only the staged C++ files, with the version and the options CI uses.

The hooks are the way to run the gates on a change. Commit, and fix what the hooks report. Run
a gate by hand only to check that a finding is fixed, or to run one the hooks leave out.

The type check, the lint, the format check, the gates' own tests, `failsfirst.ts` and the
documentation build stay in CI. They need `npm ci`, a build or a download. CI runs every check
again whatever ran locally.

`pre-commit run --all-files` runs every hook on the whole tree, and `node scripts/precommit.ts`
runs only the gates. `SKIP=prose git commit` leaves out one gate or hook, for a commit that has
to land in a state a gate rejects, such as one step of a refactor.

**Agents sharing one working tree:** while the hooks run, every unstaged edit is off the disk. An
agent that builds or edits in that time sees files without them, and an edit it makes is lost
when pre-commit puts the set-aside changes back. Commit from one agent at a time, while no other
is building or editing.

Background: [ADR-0164](../adr/project/0164-tooling-commits-are-checked-locally-through-pre-commit.md)

## Running them

From the repository root:

```
npm ci                       # once, for the type checker, the linter and the formatter
npm run typecheck            # every TypeScript file
npm run lint                 # and npm run format, as Linting.md describes
npm test                     # the gates' own tests
node scripts/linkrule.ts     # any gate, by its file
node scripts/prose.ts --base main
```

A gate that reads the whole tree takes no options. One that reads added lines compares the
working tree, staged or not, with the merge base of `HEAD` and `origin/main`, or `main` when
there is no `origin/main`. `--base REF` names another branch or commit. Untracked files count as
added. [Testing.md](Testing.md#checking-that-a-new-test-fails-first) covers the options of
`failsfirst.ts`, which builds the affected suites. Its first run takes several minutes, and a
later one compiles only what differs from the run before.

Running a gate needs only Node. `npm ci` is needed only for the type check, the lint and
the formatter.

## What a gate prints

Each finding is one line on standard output, `path:line: rule: message`, or `path: rule: message`
when it has no line. After the findings comes one line starting `::error::` that says what each
breaks, which GitHub Actions shows on the run.

| Exit status | Means |
|---|---|
| 0 | Nothing found |
| 1 | At least one finding |
| 2 | The gate could not run: an option it does not take, a base that is not a commit, a failed git command, or a Node before 24. One line on standard error says why. |

`failsfirst.ts` prints a table of cases and their results instead, and exits 2 when a case was
not run.

## The environment

The gates support one environment:

- Node 24 or later. An earlier Node that can run TypeScript stops a gate with exit 2 and a
  message. A Node too old to run TypeScript fails to load the gate at all.
- A checkout of this repository with its full history, so a gate can find a merge base.
- The repository root as the working directory, as CI and these documents run them.
- For `failsfirst.ts` only, the Windows developer environment that `scripts\vcvars.cmd` enters.

[Review.md](Review.md) grades a fault in the gates by whether it arises in this environment.

## Where the code is

| Path | Holds |
|---|---|
| `scripts/<gate>.ts` | Each gate's command line: its header, its options and `main`. Node runs it directly. |
| `scripts/<gate>/` | The modules of a gate too large for one file: `failsfirst/`, `prose/`, `linkrule/` |
| `scripts/docs.ts`, `scripts/docs/` | Building the documentation site: the pinned tools, the book's configuration, and the preprocessor that rewrites links |
| `scripts/lib/cli.ts` | Running a gate, reading its options, printing its findings, and the exit status |
| `scripts/lib/git.ts` | Running git, and naming a commit and a merge base |
| `scripts/lib/diff.ts` | The lines a change adds |
| `scripts/lib/tree.ts` | The repository root, and which paths are third-party, generated or tests |
| `scripts/lib/lexer.ts` | The C++ lexer: the code, comments and literals of a C++ file |
| `scripts/lib/markdown.ts` | The links and the anchors of a Markdown file, for `links.ts` and the documentation site |
| `scripts/lib/script.ts` | The comments and literals of a TypeScript file |
| `scripts/lib/entry.ts` | Whether a gate runs, and the version of Node it needs |
| `scripts/tests/` | One test file for each gate and for each module of `lib/`, in a directory by what it tests: `lib/` for the modules of `lib/` and `gates.test.ts`, `docs/` for the documentation site and its pictures, `tree/` for the gates that read the tree, and `changes/` for those that read a change. The tests of the scripts that are neither, such as `precommit.ts`, are at the top. |
| `scripts/portable/changed.ts` | Listing the C++ files a change touches, for `scripts\portable.cmd syntax`. It is not a gate |
| `scripts/lock.ts` | Running a command under the lock on the build trees, as [Agents.md](Agents.md) describes. It is not a gate |
| `scripts/watchagent.ts` | Waiting until an agent falls silent, as [Agents.md](Agents.md#a-silent-agent) describes. It is not a gate |
| `scripts/vcvars.cmd` | Entering the developer environment, for `build.cmd`, `test.cmd` and `failsfirst.ts` |

The gates are held to the tree's rules. They are type-checked, no file is over 1000 lines, and
they use only Node's own modules when they run.

## Writing a gate

1. **State the rule first,** in the reference document for its subject. The gate checks the
   rule; the document is where a reader learns it.
2. **Add `scripts/<name>.ts`.** Its header comment says what it reports, rule by rule, and how
   it is run. Its `main` reads options through `options()`, and returns `report()` with its
   findings. The file ends with `runGate(import.meta.url, main)`, so that a test can import it.
3. **Keep the checking pure.** Export functions that take text and return findings, and read
   the tree only in `main`. Use `tracked()`, `changeSince()` and the paths in `lib/tree.ts`
   instead of running git or listing directories again.
4. **Test every rule** in `scripts/tests/tree/<name>.test.ts`, or `changes/` for a gate that reads
   a change, with a case that reports and one that does not. Break each rule by hand and check
   that a test fails. `lib/gates.test.ts` starts every gate as a process without being told
   about a new one.
5. **Add a step** to [review-gates.yml](../../.github/workflows/review-gates.yml), with
   `if: ${{ !cancelled() }}`, its file to the list of gates a commit runs in
   [precommit.ts](../../scripts/precommit.ts), and a row to the table above.
6. **Run it on the tree.** The tree is clean at every gate, so a new gate starts clean too: fix
   what it finds in the same change, or list an exception in the gate with its reason.
