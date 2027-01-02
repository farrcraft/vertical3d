# Releasing

This document is for the maintainer who makes a release, and for a contributor whose change has
to reach one. It says what a release is, how its version and notes are kept, and how one is made.

- [What a release is](#what-a-release-is)
- [The version](#the-version)
- [The changelog](#the-changelog)
- [Making a release](#making-a-release)
- [A fix to a release](#a-fix-to-a-release)
- [What the workflow does](#what-the-workflow-does)
- [The check of the install](#the-check-of-the-install)
- [The macOS archive](#the-macos-archive)
- [The Homebrew formula](#the-homebrew-formula)
- [Signing](#signing)
- [The Flatpak](#the-flatpak)

## What a release is

A release is one version of every app: the editor, moya, imagetool and the five demos. They are
built from one commit, and ship together.

- **Windows** gets an installer, and the install tree as a zip.
  [Build.md](Build.md#the-installer) describes both. They are unsigned until SignPath
  Foundation accepts the project, and then signed through it.
- **Linux** gets a Flatpak, [described below](#the-flatpak). It is attached to the GitHub
  release, and is not published on Flathub.
- **macOS** is a release platform for Apple Silicon alone, not Intel Macs. A release runs on
  the later of the oldest version of macOS that Apple still patches and macOS 26, the first
  that KosmicKrisp, the Vulkan driver the apps ship with, runs on. That is macOS 26 today.
  When Apple stops patching the floor's version, the next release's floor rises to the next
  one. moya renders on the CPU there. The release is an archive of the app bundles, signed ad
  hoc and not notarized. Homebrew installs it through the formula `vertical3d` in the tap
  [farrcraft/homebrew-tap](https://github.com/farrcraft/homebrew-tap), as
  `brew install farrcraft/tap/vertical3d`. The formula downloads the release's archive, checks
  its checksum, and links each app's command into Homebrew's path. Homebrew does not quarantine
  what a formula downloads, so the apps open without a Gatekeeper prompt. An archive downloaded
  directly is quarantined, and the user allows each app once in System Settings.
  [Install.md](../manual/Install.md#on-macos) gives users the steps for both. The release
  workflow generates [the formula](#the-homebrew-formula) and pushes it to the tap with each
  release. No release has a macOS file yet.
- **The api is not shipped as a binary.** A release's tag gives a project that uses the api a
  named commit to pin, as [UsingTheApi.md](../api/UsingTheApi.md#keeping-up-with-the-tree)
  says.

Background: [ADR-0165](../adr/project/0165-releases-the-apps-ship-as-one-versioned-product.md),
[ADR-0166](../adr/project/0166-releases-a-windows-installer-and-a-flatpak-on-linux.md),
[ADR-0304](../adr/project/0304-releases-macos-on-apple-silicon-from-the-oldest-patched-version.md),
[ADR-0305](../adr/rendering/0305-vulkan-kosmickrisp-is-the-driver-on-macos.md),
[ADR-0309](../adr/project/0309-releases-an-unnotarized-macos-release-installed-by-a-homebrew-formula.md),
[ADR-0180](../adr/project/0180-releases-signpath-foundation-signs-the-windows-release.md)

## The version

A release's version is a semantic version. The root's `project()` holds the number of the release
the tree builds toward, and [api/engine/README.md](../api/engine/README.md#the-version) says how
it reaches the apps.

- **While the major version is 0, a minor release may break the api, and a patch release never
  does.**
- **1.0.0 means feature completeness**: the reference film and the reference game can both be made
  from start to finish with it. It does not promise that the api is stable.
  [ReleaseTargets.md](../roadmap/ReleaseTargets.md) lists what it needs, and what each release
  before it aims for.
- **A release candidate** adds `-rc.N` to the number it is a candidate for, such as `0.1.0-rc.1`.
- **After a release, the next change moves the number** to the release it builds toward: the
  minor number for new features or a break, the patch number for fixes alone.

Background: [ADR-0175](../adr/project/0175-releases-semantic-versions-from-0-1-0.md),
[ADR-0353](../adr/project/0353-releases-1-0-0-means-feature-completeness.md)

## The changelog

[CHANGELOG.md](../../CHANGELOG.md) is written by hand, in the
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/) form.

- **A change that a user of the apps, or a project that uses the api, would notice adds its
  entry under Unreleased**, in the same pull request as the code. The entry says what changed for
  that reader, not how the code changed.
- **A break in the api says what to change**, so a project that pins the api can update.
- **`scripts/changelog.ts` fails a pull request** that changes what a release ships and adds no
  entry. What a release ships is the sources under `api/`, the apps, the demos and the shared
  data, but not their tests or READMEs. [Gates.md](Gates.md) lists it.
- The changelog describes change, so the writing rules' ban on history does not apply to it.

Background: [ADR-0177](../adr/project/0177-releases-a-hand-written-changelog.md)

## Making a release

A release is made from `main`, after the pull request that holds its last change has merged.

1. On a branch, rename the changelog's `## [Unreleased]` heading to `## [X.Y.Z] - <date>`, and
   add an empty `## [Unreleased]` above it. Check that `project()` in the root `CMakeLists.txt`
   names `X.Y.Z`, and add a `<release>` for it to the Flatpak's metainfo. Merge the branch.
2. For a candidate, push the tag `vX.Y.Z-rc.N` on that commit of `main`. The workflow publishes it
   as a pre-release. Check on a Mac that the apps in its macOS archive draw correctly, since
   [CI does not render through their driver](CI.md#macos).
3. When a candidate is good, or with no candidate, push the tag `vX.Y.Z` on the commit to release.
4. On the next branch, move `project()`'s number to the next release.

**Set up [the tap's key](#setting-up-the-taps-key) before the first release with a macOS file.**
Without the key, the release is published and its job `formula` then fails.

A tag starts the workflow, and only the maintainer pushes one. A published release cannot be
changed: a mistake is fixed by the next patch release.

Background: [ADR-0178](../adr/project/0178-releases-a-tag-on-main-starts-a-release.md)

## A fix to a release

A fix lands on `main` first, through a pull request, as any change does.

- **When `main` holds nothing that should not ship yet**, the next patch release is tagged on
  `main`.
- **When it does**, a branch `release/X.Y` is cut from the release's tag, and the fix is
  cherry-picked onto it from `main`. Its changelog section and its patch number are set on that
  branch, and the patch release is tagged there. The changelog on `main` gets the same section.

## What the workflow does

[release.yml](../../.github/workflows/release.yml) runs on a pushed `v*` tag. It calls
[ctest.yml](../../.github/workflows/ctest.yml) and
[flatpak.yml](../../.github/workflows/flatpak.yml), which build and test as they do on a push to
`main`, and [macos.yml](../../.github/workflows/macos.yml), which builds [the macOS
archive](#the-macos-archive). For a release they do this:

1. It checks that the tag is `vX.Y.Z` or `vX.Y.Z-rc.N`, that `X.Y.Z` is the number `project()`
   holds, and that the changelog has a section for it.
2. It configures every build with `V3D_RELEASE=ON`, and a candidate's `V3D_PRERELEASE`, so the
   apps show the release's version.
3. The Release build has moya with OSL and with its HIP back end, whose kernels are compiled by the
   ROCm that ctest.yml names. It installs, runs every app from the install,
   [checks moya's GPU rendering in it](#the-check-of-the-install), and zips the install
   tree as `vertical3d-<version>-windows-x64.zip`. It builds the installer,
   `vertical3d-<version>-windows-x64-setup.exe`, and checks that it installs the same and
   uninstalls every file.
4. flatpak.yml builds the Flatpak with the same release options, as
   `vertical3d-<version>-linux-x86_64.flatpak`.
5. macos.yml builds the app bundles with the same release options, runs every suite and every app,
   and packs the bundles as `vertical3d-<version>-macos-arm64.tar.gz`. Then Homebrew installs that
   archive through [the formula](#the-homebrew-formula).
6. Once every job has passed, the release job attests the four files, and publishes a GitHub
   release from the tag. Its notes are the changelog's section, and a candidate is marked as a
   pre-release.
7. For a release that is not a candidate, the job `formula` pushes the Homebrew formula to the tap,
   and the job `installed` installs the release from there.

**A release restores nothing from the cache, and saves nothing to it.** Every package is built
from source and every tool fetched from its release, so a release takes hours. The scheduled run
builds the same way each Monday, so a package that stops building from source is found before a
release is. [CI.md](CI.md#the-caches) says why, and how it is enforced.

## The check of the install

moya renders on the CPU when no GPU opens, and writes a noisy picture when the denoiser fails. It
exits with status 0 in both cases, so a release that lacks a file still renders.
[scripts/install.ts](../../scripts/install.ts) therefore checks the Windows install, and again what
the installer installed:

- **Every file of the HIP back end is there.** `moya_hip.dll` names its code objects and HIP RT's
  library, so the check needs no list of the GPUs. It also asks for HIP RT's two files of kernels,
  and for OIDN's core, its CPU device and its HIP device.
- **No file of AMD's HIP runtime is there**, and neither is the list of runtimes that a build tree
  tries.
- **The HIP back end loads.** The check renders a scene with `--device gpu --denoise`, and reads
  moya's log. No GPU may open only because a HIP runtime does not load, does not start or finds no
  GPU. A HIP library that does not load, or a GPU that runs none of the kernels, fails the check.
- **moya denoises.** An error of the denoiser's in the log fails the check.
- **An install built without the back end holds none of it.** `--hip` tells the check that the back
  end was built.

A CI runner has no GPU, so the check does not show that the kernels render. On a machine with an AMD
GPU, the same command renders on it.

## The macOS archive

[scripts/portable/release.sh](../../scripts/portable/release.sh) builds the macOS release, on the
runner and on a Mac alike. macos.yml runs each of its stages as a step:

1. **`packages`** fetches the Vulkan driver and builds every vcpkg package from source, in Release
   alone. LLVM is among them, for OSL.
2. **`build`** builds the tree in Release, with moya's support for OSL.
3. **`test`** runs every suite. On the runner a skipped suite fails the job.
4. **`check`** installs the bundles and runs every program from them, through
   [bundles.sh](../../scripts/portable/bundles.sh). A release's bundle holds OSL, so `oslc` compiles
   a shader, `oslinfo` reads it, and moya renders a scene of OSL shaders. The stage signs the
   bundles before those runs, and verifies them [before and after](#the-macos-signature).
5. **`archive`** packs the bundles the check ran from into one archive. It unpacks the archive
   again, compares the two, and verifies the signature of each bundle it unpacked. It fails when the
   bundles show another version than the release's, and when the install put anything beside them.

- **The archive is a tar compressed with gzip**, with each bundle at its top level. A tar keeps the
  links and the permissions in a bundle. Homebrew and Finder both open it with what macOS has.
- **`V3D_WHOLE_RELEASE` names the version**, such as `0.4.0-rc.1`, and has to be the tree's.
  macos.yml takes it from the tag. Without it the archive is a development build's, such as
  `vertical3d-0.4.0-dev-macos-arm64.tar.gz`.
- **The comparison is [compare.sh](../../scripts/portable/compare.sh)'s**, for the archive and for
  what Homebrew installed. It follows no link. macOS's `diff -r` follows them, and so passes a copy
  in the place of a link.
- **Finder's own files**, such as `.DS_Store`, may lie beside the bundles, and stay out of the
  archive. The stage fails when one is inside a bundle. Run `release.sh check` again then, which
  installs the bundles afresh.
- **The batch of the check renders one frame at a time.** dyld writes each path it loads in pieces,
  and two moyas that print at once mix theirs. A path with no file at it is such a mixture. It is
  logged, and is not reported as a library from outside the bundle.
- **To try it without a release**, take the archive of Monday's scheduled run, or run the workflow
  by hand once it is on `main`: `gh workflow run macos.yml --ref main`. Each keeps the archive with
  the run for seven days, as `release-macos`. On a Mac, `bash scripts/portable/release.sh` runs
  every stage.
- **The runner draws with lavapipe**, since its GPU has no device for the driver in the bundles. A
  person checks on a Mac that the apps in the archive draw correctly.
- **GitHub cancels a macOS job when no runner is free for it.** The release then publishes nothing.
  Run the failed jobs again, which keeps the results of those that passed.

### The macOS signature

An arm64 Mac runs no unsigned code, so each bundle is signed ad hoc, with no identity. The release
is not notarized. An ad hoc signature shows that a bundle has not changed since it was signed, and
not who made it.

- **A bundle is signed as a whole, after the last change to any file in it.** The libraries and
  programs inside are signed first, and the bundle last. Nothing may change a file in a bundle after
  that, and a step that has to change one goes before the signing in
  [bundles.sh](../../scripts/portable/bundles.sh).
- **`codesign --verify --deep --strict` passes four times**: once the bundle is signed, after every
  program has run from it, on the bundle unpacked from the archive, and on the one Homebrew
  installed. A failure of any of them fails the job, and the release publishes nothing.
- **An app never writes into its own bundle**, since that breaks the signature. The user's files go
  elsewhere.
- **A bundle keeps only code in `MacOS/` and `Frameworks/`.** `codesign` keeps the signature of any
  other file there in an extended attribute, which the archive leaves out. The bundle then verifies
  where it was signed, and fails once it is unpacked.
- **Each library's own name begins with `@rpath/`.** Homebrew gives any other library it installs a
  new name, which changes the file. bundles.sh renames a library that is named otherwise, before the
  signing.

## The Homebrew formula

[homebrew/vertical3d.rb.in](../../homebrew/vertical3d.rb.in) is the template of the formula
`vertical3d`. [scripts/formula.ts](../../scripts/formula.ts) fills in the URL and the checksum of a
release's archive, and [scripts/tap.ts](../../scripts/tap.ts) pushes the result to the tap. Change
the formula in the template, since each release replaces the tap's copy.

- **The bundles are installed in the formula's `libexec`**, as they are in the archive. Each app has
  a link in Homebrew's `bin`, `vertical3d-headless` among them. `oslc` and `oslinfo` have none, as
  in the Flatpak, and run from the editor's bundle.
- **No file of a bundle may change on the way**, or the bundle's signature does not hold. The
  formula sets `preserve_rpath`, so that Homebrew leaves [the libraries'
  names](#the-macos-signature) as they are.
- **It asks for Apple Silicon and macOS 26.** When a release's oldest macOS rises, the template's
  `depends_on macos:` moves with the triplets' deployment target.
- **Its test** runs every command with `--version`, and has `codesign` verify each bundle.

### How the formula is checked

[scripts/portable/formula.sh](../../scripts/portable/formula.sh) installs the release with Homebrew
on a Mac. It compares everything installed with the archive's, runs the formula's test, renders with
moya, and has each windowed app write a picture of its window. Then it compares the files again.

- **Before a release is published**, macos.yml runs it on the archive release.sh packed. It writes
  the formula into a tap of its own on the machine, and runs `brew style` and
  `brew audit --strict` on it too. A failure stops the release. Monday's scheduled run does the same
  with a development build.
- **After it is published**, release.yml runs `formula.sh published`, which installs
  `farrcraft/tap/vertical3d` as a user does.
- **On a Mac**, run `bash scripts/portable/formula.sh` after release.sh. It takes away what it
  installed. `formula.sh published` leaves the release installed. Each refuses to run where Homebrew
  has a `vertical3d` already.

### How it reaches the tap

- **The checksum is of the archive the release published**, which the job downloads.
- **A candidate is not pushed**, since `brew upgrade` would move every user to it.
- **A formula never replaces one of a later version.** A fix to an earlier release can be published
  after a later release, and the tap then keeps the later one.
- **The commit changes `Formula/vertical3d.rb` alone**, on a new clone of the tap. Other projects
  push to the same tap, so a push that fails is tried again on another clone, twice.
- **A failure comes after the release is published.** Run the failed job again once its cause is
  fixed. It reads only the published release, so it can be run again for as long as GitHub allows,
  which is 30 days.

### Setting up the tap's key

The job pushes with a deploy key of this repository's own. It is set up once:

1. Make a key pair with no passphrase:
   `ssh-keygen -t ed25519 -N "" -C vertical3d-release -f tap-key`.
2. In the tap's settings on GitHub, under **Deploy keys**, add `tap-key.pub` and allow write access.
3. In this repository's settings, under **Environments**, make the environment `homebrew-tap`. Under
   its deployment branches and tags, choose the selected ones, and add a rule for tags with the
   pattern `v*`. No run on a branch or a pull request can then read the key.
4. In that environment, add the content of `tap-key` as the secret `HOMEBREW_TAP_KEY`.
5. Delete both files.

Background: [ADR-0309](../adr/project/0309-releases-an-unnotarized-macos-release-installed-by-a-homebrew-formula.md)

## Signing

The Windows release is signed through SignPath Foundation, which signs open-source projects at
no cost and is named as the publisher. Until SignPath accepts the project, the release is
unsigned and the workflow has no signing step.

### What SignPath requires

SignPath's terms are at https://signpath.org/terms. The project already meets these:

- **Every component has an OSI licence**, provided the release is built without FMOD. A build
  with FMOD is never signed. [The licences of the HIP back
  end](#the-licences-of-the-hip-back-end) lists what moya's GPU rendering adds.
- **The project is released** in the form to be signed: the installer and the zip.
- **The installer has an uninstaller.**
- **Each app's ProductName is "Vertical3D"** and its version is the release's, as SignPath's
  metadata rules ask. [v3dInstall.cmake](../../cmake/v3dInstall.cmake) writes both.
- **No app sends anything over the network.**
- **[README.md](../../README.md) has a "Code signing policy" section**, under that exact heading.
  It names SignPath.io and SignPath Foundation, lists the roles and who holds each, and states
  that the apps send nothing over the network. When someone gains or loses write access, or a
  role changes hands, its table changes in the same step.
- **Each release's page links the policy.** The release job appends the link to the notes it
  takes from the changelog.
- **Every account with write access has two-factor login on GitHub.** SignPath requires it for
  everyone on the team, and on SignPath's own site as well. A new collaborator turns it on
  before they are given access.

To check two-factor login on an account, open GitHub's **Settings > Password and
authentication** while signed in to it. The "Two-factor authentication" section reads
**Enabled**, and lists at least one method, an authenticator app or a security key, with
recovery codes saved. From a terminal, `gh auth refresh -s user` gives the CLI's token the
`user` scope, and `gh api user --jq .two_factor_authentication` then prints `true`.

### The licences of the HIP back end

SignPath's terms ask for "an OSI-approved Open Source license without commercial dual-licensing for
all components", and bar "any proprietary, non open-source component". A package may include system
libraries, as section 1 of the GPL version 3 defines them. A release built with `V3D_MOYA_HIP` adds
these components, and each has an OSI licence:

| Component | What ships of it | Licence |
|---|---|---|
| HIP RT 3.2 | Its library, its kernels, and its traversal in each code object | MIT |
| Orochi | Part of HIP RT's library, and its sort's kernels | MIT |
| HIPEW | Part of HIP RT's library | Apache 2.0 |
| OIDN 2.5's HIP device | `OpenImageDenoise_device_hip.dll` | Apache 2.0 |
| Composable Kernel | Part of OIDN's HIP device | MIT |
| ROCm's device libraries | Linked into each code object | University of Illinois/NCSA |
| HIP's headers | Compiled into each code object and `moya_hip.dll` | MIT |
| Clang's headers | Compiled into each code object | Apache 2.0 with LLVM exceptions, and MIT for the wrappers |

The licences were read in each project's source: ROCm's and HIP's at the tag `therock-10.2`, and HIP
RT's at the commit its port names.

- **The driver's HIP runtime is a system library, and the release does not hold it.** moya loads
  `amdhip64_7.dll` or `amdhip64_6.dll` from the system's directory, where the GPU's driver installs
  it. The release holds no `amdhip64` or `amd_comgr` file, and so no notice for one.
- **HIP RT's source holds code that the release leaves out.** Its port turns CUDA off, so CUEW,
  whose licence file is a modified Apache 2.0, compiles to nothing. AMD's prebuilt libraries,
  Embree and tinyobjloader serve its tests alone.
- **ROCm's `lgamma` carries a notice of Sun's**, which is not an OSI licence. No kernel calls the
  function, so none of it is linked. A kernel that calls it adds the notice, and this list is
  checked again.
- **`NOTICES.txt` shows each licence.** HIP RT's and OIDN's come from their ports, and OIDN's covers
  Composable Kernel. ROCm's, HIP's, Clang's wrappers', Orochi's and HIPEW's are in
  `scripts/notices/`, since no package gives their text. Clang's other headers need no notice in
  compiled code, by the LLVM exception. The install fails when it holds a file of the back end and
  one of these notices is missing.
- **The list and those texts are checked again when ROCm, HIP RT or OIDN moves to another version.**

### Applying and setting up

1. **Apply at https://signpath.org/apply**, naming the repository and the installer the release
   publishes. Acceptance is at SignPath Foundation's discretion.
2. **Once accepted, in SignPath's web app:**
   - Add the predefined trusted build system **GitHub.com** to the organization, and link it
     to the project.
   - Make a signing policy for releases, with yourself as its approver, so each request waits
     for your approval.
   - Make an artifact configuration that signs the project's own executables (the apps' `.exe`
     files) and the installer, and nothing else. The DLLs vcpkg builds belong to other projects
     and ship unsigned. Restrict the product name to "Vertical3D".
   - Make a user with submitter rights on the project and the policy, and an API token for it.
3. **In the repository's settings on GitHub**, under Secrets and variables > Actions:
   - Add the token as the secret `SIGNPATH_API_TOKEN`.
   - Add the organization ID, the project slug and the signing policy slug as the variables
     `SIGNPATH_ORGANIZATION_ID`, `SIGNPATH_PROJECT_SLUG` and `SIGNPATH_POLICY_SLUG`.
4. Optionally, install the SignPath GitHub app on the repository. SignPath uses it only to read
   the audit log.

### The workflow's signing step

With those in place, a change to [ctest.yml](../../.github/workflows/ctest.yml) adds signing to
the Release job on a tag. It uploads the files to sign as an artifact with
`actions/upload-artifact`, and submits it with `signpath/github-action-submit-signing-request`,
waiting for the signed files.

- **The apps are signed before the installer is built**, because the installer holds copies of
  them. The job signs the executables, puts the signed copies in the install tree, builds the
  zip and the installer from it, and then signs the installer in a second request.
- **Each request waits for the approver.** A release's job sits at the signing step until the
  approver approves it on SignPath's site. The action's `wait-for-completion-timeout-in-seconds`
  is 600 by default, so the maintainer pushes a tag only when they can approve within it, or the
  step sets a longer one.

## The Flatpak

[flatpak/com.farrcraft.Vertical3D.yml](../../flatpak/com.farrcraft.Vertical3D.yml) builds every
app on the Freedesktop runtime, from source and with no network once its sources are fetched.
Its app ID is `com.farrcraft.Vertical3D`.

- **The runtime supplies the libraries it has**, where its version is one the tree accepts. The
  manifest's first comment lists them.
- **Each other dependency is a module**, pinned by URL and SHA-256 to the version vcpkg's
  baseline builds. thorvg, OpenUSD, OSL, HIP RT and OIDN apply the patches of their overlay ports in
  `ports/`.
  When the baseline moves a package, its module moves with it, in the same change.
- **LLVM comes from the SDK's `llvm23` extension**, of the major version vcpkg's baseline builds,
  and is not built. OSL links its shared `libLLVM` and `libclang-cpp`, which the runtime does not
  have, so a module copies them into `/app/lib` with LLVM's licence. A baseline that moves LLVM to
  another major version moves the manifest to that version's extension.
- **The runtime is the newest Freedesktop branch.** Flathub's linter warns when a newer one is out,
  and the manifest moves to it.
- **The apps are installed in `/app/lib/vertical3d`**, with `data/` beside them, and each has a
  link in `/app/bin`. [Build.md](Build.md#on-linux) gives the layout.
- **The editor is the Flatpak's command**, and the editor and each demo have a desktop entry and
  an icon. moya and imagetool run with `flatpak run --command=moya` or `--command=imagetool`.
- **moya renders OSL shaders.** `moya_osl`, `oslc`, `oslinfo` and the standard headers in `osl/`
  are beside moya in `/app/lib/vertical3d`, as on Windows, and `oslc` runs with
  `flatpak run --command=/app/lib/vertical3d/oslc`.
- **moya renders on AMD GPUs**, through its HIP back end and [AMD's HIP
  runtime](#amds-hip-runtime-in-the-flatpak). ROCm's compiler builds the kernels, and the Flatpak
  does not carry it. No GPU has rendered on Linux, and the changelog and the manual say so.
- **The sandbox gets** a Wayland or X11 window, the GPU, PulseAudio, and the user's documents
  folder, where the editor keeps its projects. The GPU is `--device=dri`. From Flatpak 1.18 it also
  gives the sandbox `/dev/kfd`, which HIP's runtime opens. Under an older Flatpak moya finds no GPU
  and renders on the CPU. A user can add `--device=all` to `flatpak run` there.

[flatpak/com.farrcraft.Vertical3D.metainfo.xml](../../flatpak/com.farrcraft.Vertical3D.metainfo.xml)
is what software centres show. It holds a `<release>` for each version, so a release adds one in
its first step, beside the changelog's heading.

flatpak.yml builds the Flatpak on a pull request with the label `long-checks` and on every push to
`main`, and keeps the bundle with the run. To build it locally, run flatpak-builder in Flathub's
image under Docker:

```
docker run --rm --privileged -v C:\code\vertical3d:/src:ro -v v3d-flatpak:/work ^
  ghcr.io/flathub-infra/flatpak-github-actions:freedesktop-26.08 bash -c ^
  "cd /work && flatpak-builder --disable-rofiles-fuse --state-dir=/work/state --force-clean /work/build /src/flatpak/com.farrcraft.Vertical3D.yml"
```

The `v3d-flatpak` volume keeps each module's build, so a second run rebuilds only what changed.
`flatpak build /work/build vertical3d --version` in the same image runs an app from the build.
`flatpak-builder-lint manifest` and `appstreamcli validate` check the manifest and the metainfo.
ROCm's wheels take 6 GB of the volume while their module is built, and most of it is freed after.

The `rocm` module unpacks part of ROCm, from the core wheel and the devel wheel, as one tree in
`/app/tools/rocm`. clang finds its device libraries and HIP's version from the directory its own
program is in, so both have to be in that tree. The module's last command compiles and links a
kernel, and fails when a new version of ROCm needs a file the module does not name.

### AMD's HIP runtime in the Flatpak

The sandbox hides the machine's own HIP runtime, so the manifest's module `hip-runtime` takes AMD's
from the ROCm wheel that compiles the kernels. It is every library `libamdhip64` links, directly or
through another, as AMD built it. Each licence allows it to be distributed:

| Library | What it is | Licence |
|---|---|---|
| `libamdhip64.so.7` | HIP's runtime, with ELFIO | MIT |
| `libhsa-runtime64.so.1` | ROCr, which reaches the GPU's driver | University of Illinois/NCSA, with MIT and BSD parts |
| `libamd_comgr.so.3` | AMD's code object manager, with LLVM, Clang and lld | Apache 2.0 with LLVM exceptions |
| `librocm_kpack.so.0` | AMD's reader of packed kernels, with MessagePack | MIT, and Boost |
| `librocprofiler-register.so.0` | What a profiler attaches through, with fmt and glog | MIT, and BSD |
| `librocm_sysdeps_drm`, `_drm_amdgpu` | libdrm 2.4.134 | MIT |
| `librocm_sysdeps_elf` | libelf, of elfutils 0.195 | LGPL 3 |
| `librocm_sysdeps_numa` | libnuma, of numactl 2.0.19 | LGPL 2.1 |
| `librocm_sysdeps_z`, `_zstd`, `_liblzma`, `_bz2` | zlib 1.3.2, zstd 1.5.7, xz 5.8.1's library, bzip2 1.0.8 | zlib, BSD, 0BSD, bzip2 |

- **They add 186 MB installed**, 169 MB of it `libamd_comgr`, and about 45 MB to the bundle.
- **They are beside moya in `/app/lib/vertical3d`**, where [the HIP
  library](../offline/Devices.md#the-hip-runtime) looks first. The `librocm_sysdeps` libraries
  are in `rocm_sysdeps/lib` there, where AMD's look for them.
- **The Flatpak carries the source of elfutils and numactl**, 12.5 MB, in `rocm_sysdeps/source`,
  with the scripts AMD builds both by. The LGPL asks for the source of each library as it is
  shipped, and AMD renames the two. A user may put a library of their own in place of either.
- **Libraries the runtime opens only when they are present are left out.** They serve AMD's
  profiler, WSL and GPUs that are not sold.
- **The list and the licences are checked again when ROCm moves to another version.** `HIP_RUNTIME`
  in [scripts/notices.ts](../../scripts/notices.ts) gives each library with its notices. A test
  holds the manifest to it.

flatpak.yml checks the build with [scripts/flatpak.ts](../../scripts/flatpak.ts):

- **Every library of the runtime is there with its notices**, as is every file of the HIP back end
  and of the denoiser. ROCm's compiler is not.
- **The notice of each data table in moya's source is there**, such as the CIE's.
- **moya loads the runtime from the Flatpak.** Asked for the GPU, it renders on the CPU. The one
  reason accepted is that this runtime started and found no GPU. A library missing from the
  Flatpak gives another.

A runner has no GPU, so the check does not show that moya renders on one. To run it by hand after a
local build, use `node scripts/flatpak.ts --build <dir>` in the image, with the build's directory.

### How it ships

The bundle is the whole of the Linux release, as the installer is of the Windows one.

- **Each release attaches the bundle**, `vertical3d-<version>-linux-x86_64.flatpak`, and the
  project publishes no Flatpak repository. A user installs it from the download, and installs
  the next release the same way, because an installed bundle does not update itself.
- **The runtime comes from Flathub.** A user adds the Flathub remote once, and Flatpak takes
  `org.freedesktop.Platform` from it. [Install.md](../manual/Install.md#on-linux) gives users the
  commands.
- **The app is not on Flathub.** Flathub does not accept a manifest written with an AI
  assistant, and this one is.

Background: [ADR-0183](../adr/project/0183-releases-the-flatpak-ships-only-as-a-release-bundle.md),
[ADR-0182](../adr/project/0182-releases-the-flatpak-takes-the-runtimes-libraries-and-builds-the-rest.md)
