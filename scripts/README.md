# scripts

The tree's own tooling.

- `build.cmd` and `test.cmd` enter the MSVC developer environment and run ninja or ctest on
  `out/build/x64-Debug`. [docs/contributing/Build.md](../docs/contributing/Build.md) covers them.
- Each `.ts` file at this level but `docs.ts`, `pictures.ts`, `icns.ts`, `formula.ts`, `tap.ts`,
  `lock.ts`, `treepart.ts` and `watchagent.ts` is a review gate, run as `node scripts/<gate>.ts`.
  `lib/` holds what the gates share, and `tests/` holds their tests.
  [docs/contributing/Gates.md](../docs/contributing/Gates.md) lists the gates and what each checks.
- `docs.ts` builds the documentation site into `out/docs/`, with the configuration and the
  preprocessor in `docs/`.
- `pictures.ts` makes the pictures the documents show: moya renders from scenes under `docs/`,
  and each app's own capture of its window, with the editor's scene built by a script.
- `icns.ts` writes the icon of a macOS app bundle from the `.ico` the build draws. The build runs
  it.
- `formula.ts` writes the Homebrew formula of a macOS release, and `tap.ts` pushes it to the tap.
  [docs/contributing/Releasing.md](../docs/contributing/Releasing.md#the-homebrew-formula) covers
  both.
- `lock.ts` runs a command while it holds the lock on the build trees, so agents sharing one
  working tree take turns at ninja and ctest.
  [docs/contributing/Agents.md](../docs/contributing/Agents.md) covers it.
- `treepart.ts` builds the editor's part of a tree, or the rest of it, and runs that part's suites.
  [docs/contributing/CI.md](../docs/contributing/CI.md#the-jobs) says which job runs which part.
- `watchagent.ts` waits until an agent has done nothing for 15 minutes, so the session that started
  the agent learns that it is stuck.
  [docs/contributing/Agents.md](../docs/contributing/Agents.md#a-silent-agent) covers it.
- `portable.cmd` and `portable/` run the Linux Clang build in a container, locally as in CI.
  [docs/contributing/Build.md](../docs/contributing/Build.md#building-off-msvc) covers it.

A gate runs with Node alone. `npm ci` installs only the type checker.
