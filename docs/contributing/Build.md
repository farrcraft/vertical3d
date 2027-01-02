# Building

This document is for contributors who build this repository. It covers the configure and build
commands, the CMake layout and options, the helper functions, shaders, the linking rules and the
traps. [GettingStarted.md](GettingStarted.md) walks through a first build from a fresh clone, and
[Dependencies.md](Dependencies.md) covers what has to be installed first. Building an app in
another repository against the api is covered in [UsingTheApi.md](../api/UsingTheApi.md).

- [Configure and build](#configure-and-build)
- [The CMake layout](#the-cmake-layout)
- [The options](#the-options)
- [The helper functions](#the-helper-functions)
- [The install tree](#the-install-tree)
- [Shaders](#shaders)
- [Linking rules](#linking-rules)
- [The starter example](#the-starter-example)
- [Traps](#traps)

## Configure and build

Everyday work is done on Windows, where the tree builds with MSVC, CMake and Ninja. It also builds
[on Linux](#building-off-msvc) and [on macOS](#building-on-macos), through scripts of their own.
[CMakePresets.json](../../CMakePresets.json) names every build directory and the options it is
configured with. Each preset builds into `out/build/<preset name>`:

| Preset | Configured with | For |
|---|---|---|
| `x64-Debug` | `V3D_DYNAMIC_DEBUGGING=ON` | everyday work, and the build every script and document uses |
| `x64-Release` | Release, with `x64-Debug`'s vcpkg install | the build a release ships |
| `analyze` | `V3D_ANALYZE=ON` | MSVC's `/analyze` ([Linting.md](Linting.md#msvc-analyze)) |
| `tidy` | `V3D_CLANG_TIDY=ON` | clang-tidy ([Linting.md](Linting.md#clang-tidy)) |
| `verify` | both | both analysers in one build |
| `asan` | `V3D_SANITIZE=ON` | AddressSanitizer ([Testing.md](Testing.md#sanitizers)) |
| `ci` | the vcpkg that `VCPKG_INSTALLATION_ROOT` names, and one link at a time | the Windows CI job |
| `ci-release` | `ci`, in Release | the Windows CI job's Release build |
| `ci-hip` | `ci`, with moya alone and `V3D_MOYA_HIP=ON` for one GPU of each RDNA generation | the Windows half of the hip CI job |
| `ci-cuda` | `ci`, with moya alone and `V3D_MOYA_CUDA=ON` | the Windows half of the cuda CI job |
| `blender` | `x64-Release`, with moya alone and Blender's libraries and executable from the environment | moya's add-on for Blender ([Hydra.md](../offline/Hydra.md#blender)) |
| `ci-blender` | `ci`, in Release, with moya alone and Blender's libraries and executable from the environment | the blender CI job |

Every preset but `x64-Release`, `ci-release`, `blender` and `ci-blender` is Debug. `blender` and
`ci-blender` set `V3D_BLENDER_LIBRARIES` and `V3D_BLENDER` from the environment variables of
those names. Every one uses the `x64-windows`
triplet, which holds the Debug and the Release libraries, and generates for Ninja.
`x64-Release` installs its packages into `x64-Debug`'s `vcpkg_installed` rather than a second
copy. Every preset but the three `ci` ones uses the vcpkg in `vendor/vcpkg`. The `ci` presets
are listed only when `VCPKG_INSTALLATION_ROOT` is set, which the CI job does after it checks
vcpkg out at the manifest's baseline. Visual Studio and VS Code list the presets when they open
the folder.

From a shell, enter a developer environment first (run `vcvars64.bat`), then configure and build:

```
cmake --preset x64-Debug                  # configure
ninja -C out/build/x64-Debug              # everything
ninja -C out/build/x64-Debug pong         # one target
cmake --build --preset tidy               # build another preset's directory
```

Each build directory installs its own copy of every vcpkg package into
`out/build/<preset name>/vcpkg_installed/` at its first configure. See [Traps](#traps) for how
long that takes and why that directory must be kept.

An option given on the command line after `--preset`, such as `-DV3D_WARNINGS_AS_ERRORS=OFF`,
overrides the preset. It stays in that directory's cache until it is named again.

A tree with `V3D_MOYA_OSL` on builds LLVM, which needs about 141 GB of build tree and installs
about 23 GB ([Dependencies.md](Dependencies.md#the-osl-overlay-port)). On a machine short of space,
configure such a tree on another disk, and give vcpkg's build trees, packages and downloads to that
disk too. This configures moya alone, with OSL, under `E:\v3d-osl`:

```
cmake -S . -B E:\v3d-osl\build -G Ninja ^
  -DCMAKE_TOOLCHAIN_FILE=vendor\vcpkg\scripts\buildsystems\vcpkg.cmake ^
  -DVCPKG_TARGET_TRIPLET=x64-windows -DCMAKE_BUILD_TYPE=Debug ^
  -DV3D_BUILD_APPS=OFF -DV3D_BUILD_MOYA=ON -DV3D_LIBRARIES=log -DV3D_MOYA_OSL=ON ^
  -DVCPKG_MANIFEST_NO_DEFAULT_FEATURES=ON -DVCPKG_MANIFEST_FEATURES=moya ^
  "-DVCPKG_INSTALL_OPTIONS=--x-buildtrees-root=E:/v3d-osl/buildtrees;--x-packages-root=E:/v3d-osl/packages;--downloads-root=E:/v3d-osl/downloads;--clean-buildtrees-after-build"
```

vcpkg's archives still go to its binary cache, wherever that is.

`ninja`, `cmake` and `ctest` are on the PATH only inside a developer environment. Two scripts
enter one for you:

```
scripts\build.cmd                         # ninja: everything, or one target by name
scripts\test.cmd -R input                 # ctest, with any arguments passed through
```

- [scripts/build.cmd](../../scripts/build.cmd) runs `ninja -C out/build/x64-Debug` and passes its
  arguments on.
- [scripts/test.cmd](../../scripts/test.cmd) runs `ctest --test-dir out/build/x64-Debug
  --output-on-failure` and passes its arguments on.
- Neither one configures. Both stop with a message if the tree has not been configured yet.
- Both look for `vcvars64.bat` under Visual Studio 18 and then Visual Studio 2022 (Community
  edition). For any other install, set `V3D_VCVARS` to the full path of `vcvars64.bat`.

Every target in the tree compiles and links.

### Packages from CI's feed

CI keeps the packages it builds in a NuGet feed on the repository's GitHub Packages, as
[CI.md](CI.md#the-caches) describes. A configure can read them from there, so a cold install on a
new machine downloads what CI built rather than building it. Every read needs a token, even
though the repository is public.

**A package is found only when its ABI matches the one CI built.** Three things decide that here:

- **`vendor/vcpkg` is checked out at the manifest's `builtin-baseline`**, the commit CI checks out
  and bootstraps. A newer clone has other helper scripts, and every ABI differs.
- **The developer prompt's `VCToolsVersion` is the runner image's.** The tree's triplets put the
  MSVC tools version in every ABI, as [Dependencies.md](Dependencies.md#the-triplets) describes.
- **`VCPKG_FORCE_DOWNLOADED_BINARIES` is set**, as CI sets it. vcpkg then runs the CMake and
  PowerShell its release pins, whose versions are in every ABI, rather than newer installed ones.

A package whose ABI the feed lacks is built from source, as it would be without the feed. The
configure does not fail.

To set it up once:

1. Make a classic personal access token on GitHub with only the `read:packages` scope. GitHub
   Packages' NuGet registry does not accept a fine-grained token.
2. Give it to nuget.exe, which vcpkg fetches. From PowerShell at the repository root:

   ```
   $nuget = (.\vendor\vcpkg\vcpkg.exe fetch nuget | Select-Object -Last 1).Trim()
   & $nuget sources add -Name v3d-feed -Source https://nuget.pkg.github.com/farrcraft/index.json `
     -UserName <your GitHub login> -Password <the token> -StorePasswordInClearText
   ```

   nuget.exe keeps the token in clear text in `%APPDATA%\NuGet\NuGet.Config`, and matches it to
   the feed by its address.
3. Point vcpkg at the feed for reading, after its own archives:

   ```
   setx VCPKG_BINARY_SOURCES "default,readwrite;nuget,https://nuget.pkg.github.com/farrcraft/index.json,read"
   setx VCPKG_FORCE_DOWNLOADED_BINARIES 1
   ```

   Open a new prompt, so the variable is set, and configure as usual.

vcpkg's own archives stay first, so a package already built here is never downloaded. Only
packages.yml writes the feed: the token reads it and nothing more.

### What to build while working

While a change is in progress, build the targets it is tested through by name: the suite of the
library being changed, `v3dtest_<suite>`, and the app being changed, if any. Run that suite with
`scripts\test.cmd -R <suite>`. Build the whole tree before a commit, so that every app and suite
that depends on the change compiles too. MSVC accepts some code that GCC or Clang refuses, so
[check the changed files with both](#building-off-msvc) before a commit as well.

A build of the whole tree rebuilds everything that depends on a changed file. After a change to
a header in `api/`, that is most of the apps and suites. Building only the suite skips them until
the commit. A change inside moya gains little from this, because moya's suite is most of what
depends on it.

A change to hdMoya, moya's Hydra render delegate, is tested through `v3dtest_moya_hydra`, which
builds the module and copies it beside the suite. moya's suite holds the cases that render a USD
file through moya.exe, so build `v3dtest_moya` too. The add-on for Blender builds only where
`V3D_BLENDER_LIBRARIES` names Blender's libraries, as the `blender` preset sets it.

Background: [ADR-0172](../adr/project/0172-build-each-build-directory-is-a-cmake-preset.md)

## The CMake layout

The build is defined by four files at the root:

| File | Contents |
|---|---|
| [CMakeLists.txt](../../CMakeLists.txt) | The options, the compiler flags, and the list of app subdirectories |
| [cmake/v3dApiLibraries.cmake](../../cmake/v3dApiLibraries.cmake) | The manifest: for each api library, the other api libraries it links (`REQUIRES`) and the third-party packages it uses (`PACKAGES`) |
| [cmake/v3dDependencies.cmake](../../cmake/v3dDependencies.cmake) | The `find_package` calls |
| [cmake/v3dHelpers.cmake](../../cmake/v3dHelpers.cmake) | The `v3d_add_*` helper functions |

[api/CMakeLists.txt](../../api/CMakeLists.txt) loops over the api libraries the root selected and
adds each one's directory. The selection comes from `V3D_LIBRARIES` (see
[the options](#the-options)).

**Name paths into this repository with `V3D_ROOT`, never `CMAKE_SOURCE_DIR`.** When another
project nests this repository with `add_subdirectory`, `CMAKE_SOURCE_DIR` is that project's root.
`V3D_ROOT` is always the root of this repository.

### Compiler settings

- The root sets `CMAKE_CXX_STANDARD 23`, which CMake maps to `/std:c++latest` for MSVC. Do not
  add `/std:c++latest` as a flag. glm and EnTT require `cxx_std_17` through their targets, so
  CMake adds `/std:c++17`, and MSVC reports warning D9025 when a command line names two
  standards.
- **Every flag is spelled for the compiler that reads it.** MSVC's spelling of a flag is a file
  name to Clang and GCC, so a flag given to every compiler stops every compiler but MSVC. Put an
  MSVC flag under `if(MSVC)`, which clang-cl also sets, with what means the same to Clang and GCC
  under `else()`, or a comment saying they need nothing.
- Under MSVC, `/permissive-`, `/W4` and `/w14062` apply to every target, and `/WX` when
  `V3D_WARNINGS_AS_ERRORS` is on. [Linting.md](Linting.md#the-compiler) explains `/w14062` and
  `/WX`. Under Clang and GCC they are `-Wall -Wextra`, which carries `-Wswitch`, and `-Werror`.
  Clang and GCC conform to the standard without being asked.
- **No multiply and add is fused.** Clang and GCC build every target with `-ffp-contract=off`,
  and clang-cl with `/clang:-ffp-contract=off`. MSVC fuses only under `/fp:contract` or
  `/fp:fast`, which the tree never gives. A fused multiply and add rounds once where the two
  operations round twice, so Clang on arm64, which fuses by default, would give results that
  differ from every other build's in the last bits. A test that expects an exact value would then
  pass on one platform and fail on another.
- Under MSVC, `v3d_add_api_library` gives each library `/EHsc` and `/utf-8` PUBLIC, so the
  library and anything linking it get both. An app takes them from the libraries it links, and
  sets neither itself. Clang and GCC enable exceptions, and read and write UTF-8, by default.
- **`/utf-8` is required under MSVC.** spdlog's bundled fmt has a `static_assert` that fails
  without it.
- `V3D_ANALYZE` is MSVC's `/analyze`, and the configure stops if another compiler is asked for
  it. `V3D_CLANG_TIDY` works with any compiler.
- **A Debug build is optimised under MSVC.** It compiles with `/O2 /Ob2` in place of CMake's
  `/Od /Ob0`. MSVC does not accept `/RTC1` beside `/O2`, so the run-time checks are off. The
  Debug runtime, the iterator checks and the asserts stay on.
- **moya's CPU libraries are optimised in Debug under GCC and Clang.** The `moya_cpu_*` libraries
  compile with `-O2` there, because every ray of a render runs in them. The rest of a Debug build
  is unoptimised under those compilers. A build under the sanitizers compiles everything with
  `-O1` instead.
- **A Debug link is not incremental under MSVC**, in any build directory. An incremental link
  against a static library the same build has just rebuilt can fail with LNK1235 or LNK1163
  although the library is sound. A consumer it does link can keep running the library's old
  code, and one can be written with part of its import table zeroed, so that it crashes before
  `main`. A full link of moya and its suite takes about two seconds longer.
- **`V3D_DYNAMIC_DEBUGGING` lets the debugger step through optimised code.** It gives
  `/dynamicdeopt` to the compiler, the librarian and the linker, and `x64-Debug` turns it on.
  Each source then has a second, unoptimised object beside its own, named `.alt.obj`. Each
  program has a second executable, named `.alt.exe`. Visual Studio's debugger runs the
  unoptimised copy of each function it steps into. Another debugger sees the optimised code.
  Only cl.exe has the flag, so the
  configure stops if another compiler is asked for it.

Background: [ADR-0272](../adr/project/0272-build-debug-builds-compile-optimised.md)

### Building off MSVC

The whole tree, every api library and every app, builds and passes its suites on Linux with Clang
and with GCC, and on macOS with Apple's Clang. Two workflows check that, so a change can pass
every gate on Windows and fail there.
[.github/workflows/portable.yml](../../.github/workflows/portable.yml) runs the `clang` job on
every pull request that changes more than documents.
[.github/workflows/whole.yml](../../.github/workflows/whole.yml) runs the `whole` job, one of the
long checks, on a pull request with the label `long-checks` and on every push to `main`, as
[CI.md](CI.md#what-runs-when) describes. Each job is a matrix, and both build in the same Ubuntu
26.04 image, [scripts/portable/Dockerfile](../../scripts/portable/Dockerfile). Each workflow also
has a `macos` job, which runs on macOS, outside the image. [Building on macOS](#building-on-macos)
says how to build on a Mac.

- **The `whole` job builds the whole tree, once with Clang and once with GCC.**
  [scripts/portable/whole.sh](../../scripts/portable/whole.sh) configures, builds and runs every
  suite with the compiler `CC` and `CXX` name, the build and the suites as a step each. The
  device suites draw with lavapipe, Mesa's
  software Vulkan driver, with the validation layer on. The window suites open their windows on a
  virtual X display, Xvfb, with the Openbox window manager, which carries out a request to go full
  screen. SDL plays sound into its dummy driver. GCC is the compiler the Flatpak builds with.
  The parts of moya's suite, the tests labelled `moya`, run as many at once as the runner has
  cores. They open no window, and one at a time they take longer than the job's limit. The other
  suites then run one at a time on the virtual display. The Clang build leaves moya's suites out,
  with `V3D_WHOLE_MOYA=0`, since the `clang` job runs them with Clang under the sanitizers.
- **The `clang` job builds the libraries that need neither a window nor a device, and moya**, under
  `V3D_SANITIZE`, so their suites run under both sanitizers. See
  [Testing.md](Testing.md#sanitizers). [scripts/portable/build.sh](../../scripts/portable/build.sh)
  holds the list: asset, asset_media, brep, curve, database, ecs, event, font, grid, image,
  interchange, interchange_gltf, interchange_rig, log, material, material_materialx, rib and type.
  It configures with `-DVCPKG_MANIFEST_NO_DEFAULT_FEATURES=ON`, which leaves out the manifest's
  `platform` and `usd` features. The script has six stages, and the job runs each on a runner of its
  own. `libraries` builds the libraries and runs their suites. `render` builds `v3dlib_render` and
  runs the suite `render`, whose cases need neither a window nor a device. Its library links SDL3
  and Vulkan, so the stage installs the `platform` feature and no other. `moya` builds moya and runs
  its suite, `rgb` does the same for moya's RGB build, and `fuzz` builds the fuzz targets alone and
  fuzzes each. `threads` runs the editor's evaluator [under the thread
  sanitizer](Testing.md#sanitizers). A suite that hangs is stopped and fails, after 5 minutes in
  `libraries` and `render`, and 30 in `moya` and `rgb`. Each stage reads its packages from [the
  feed](CI.md#the-caches). [CI.md](CI.md#the-jobs) lists each job's time.
- **whole.yml's `macos` job builds the whole tree on macOS** and runs every suite, moya's included,
  through the same whole.sh. The device suites draw with Homebrew's lavapipe, and the window suites
  open their windows on the runner's desktop. The job sets `V3D_WHOLE_SKIPS=0`, with which whole.sh
  fails when a suite is skipped. Without it a skipped suite is reported and fails nothing.
- **portable.yml's `macos` job runs the `libraries` stage on macOS, with Apple's Clang and
  libc++.** The Linux jobs compile against libstdc++, so they miss what libc++ lacks. No image
  runs on macOS, so build.sh runs on the runner itself: `V3D_SRC` names the tree and `V3D_WORK`
  the directory the build writes to, in place of the image's `/src` and `/work`. Its packages are
  those of `arm64-osx`. A fault the job finds is fixed in the library, not hidden behind a check
  for Apple.
- **The Clang jobs on Linux build with Clang 20, the oldest Clang the tree supports.** A newer
  Clang accepts code an older one rejects, so the oldest catches a feature that a consumer's
  compiler lacks. Apple's Clang trails the LLVM releases, but the Clang of Xcode 26.4 and later,
  which the `macos` jobs build with, is newer than Clang 20. The floor stays at Clang 20 while
  Apple's is newer. Clang 18 fails on `std::expected` against libstdc++. The version is the
  `CLANG` argument in the Dockerfile, and nothing else names it. GCC is the image's own.
- **The warnings differ from MSVC's.** `-Wall -Wextra` with `-Werror` reports what `/W4` does not,
  such as a missing `override`, an unused private field, and constructor initializers out of
  declaration order. Neither compiler reports a call whose arguments change the same state, and
  the order they are evaluated in differs between them, so each change goes in its own statement.
  Each compiler's report of a field left out of an initializer is off, because the tree leaves
  out fields that have a default.
- **A test that needs a device or a window starts in two ways.** Boost.Test is a DLL on Windows,
  where the suite's `main` probes and then calls `unit_test_main`. On Linux it is static and
  brings its own `main`, and the probe runs in `init_unit_test_suite`, which that `main` calls.
- **`scripts\portable.cmd` runs a job locally**, with Docker Desktop running. With no argument it
  runs every stage of the `clang` job but `threads`. `libraries`, `render`, `moya`, `rgb`, `fuzz` or
  `threads` runs one. `whole` builds the whole tree with Clang, and `whole gcc` with GCC. It builds
  the same image and runs the same script, with the tree mounted read-only. The builds, the vcpkg
  checkout and the binary cache live in the Docker volume `v3d-portable`, apart from the Windows
  build, so a second run reuses them. The first run of each compiler builds every dependency from
  source. `docker volume rm v3d-portable` starts again from cold. The container is given 10 GB of
  memory and no swap, and builds and runs suites with 6 jobs at once. `V3D_PORTABLE_MEMORY`, such as
  `20g`, and `V3D_PORTABLE_JOBS` set others. A compiler that needs more memory than there is left is
  killed, and the build fails, so raise the one or lower the other.
- **`scripts\portable.cmd syntax` checks the C++ files a branch changes with GCC and Clang**,
  without building them. Under `-Werror` each refuses code that MSVC and the other accept. GCC
  refuses a loop over string literals by reference to a `std::string`, and Clang a lambda that
  captures `this` and does not use it. A second argument names the branch or commit to compare
  against, `origin/main` by default.
  - **Before a commit that changes C++**, run `scripts\portable.cmd syntax HEAD`, which checks what
    is not committed yet, new files included.
  - **Before a push**, run `scripts\portable.cmd syntax "@{u}"`, which checks everything that is
    not pushed yet. On a branch that was never pushed, leave the argument out.
- **[scripts/portable/syntax.sh](../../scripts/portable/syntax.sh) parses each file under the
  tree's own flags**, 68 files in 90 seconds. It installs the manifest's packages without
  OpenUSD, built by GCC, and Clang reads the same ones. The first run builds those it has not built
  before. OpenUSD's headers, and those the build generates from the shaders, come from the Windows
  build in `out\build\x64-Debug`. `V3D_PORTABLE_BUILD` names another build directory. Without a
  Windows build, the files that need those headers are not checked, and the rest are.
- **The syntax check ends by naming each file it could not check.** Such a file needs a header of
  Windows, of OSL or of a GPU's toolkit, or it is code for a GPU's compiler. It does not find what a
  compiler warns of only while it optimises, or an include whose case differs from its file's. A
  changed header is checked, and the unchanged files that include it are not.
- Clang's GNU driver on Windows is no substitute. It rejects MSVC's flag spellings, but it
  compiles against MSVC's standard library and the Windows headers, so it misses what only Linux
  shows.

Background: [ADR-0107](../adr/project/0107-build-the-api-libraries-build-with-clang-off-windows.md),
[ADR-0159](../adr/project/0159-build-the-portable-job-runs-in-an-image-built-locally-too.md),
[ADR-0160](../adr/project/0160-build-the-portable-job-uses-the-oldest-supported-clang.md),
[ADR-0181](../adr/project/0181-build-linux-builds-with-clang-and-gcc.md)

### Building on macOS

The tree builds on a Mac with Apple Silicon and macOS 26 or later, with Apple's Clang. No preset is
for macOS. [scripts/portable/whole.sh](../../scripts/portable/whole.sh) configures the tree, builds
it and runs every suite.

1. Install Xcode's command line tools, with `xcode-select --install`, and
   [Homebrew](https://brew.sh).
2. Install the tools the build needs:

   ```
   brew install autoconf autoconf-archive automake cmake jq libtool mesa ninja node pkgconf \
     python shaderc vulkan-validationlayers
   ```

   `release.sh` also needs `bison` and `flex`. whole.sh names each package it lacks.
3. Build the tree and run every suite:

   ```
   bash scripts/portable/whole.sh
   ```

`build` or `test` as an argument runs that stage alone.

- **Everything is written under `out/mac`**, and the build directory is `out/mac/whole-cc`. vcpkg is
  cloned there too, at the manifest's baseline, so `vendor/vcpkg` is not needed.
- **The first build takes hours**, since vcpkg builds every package from source. The packages are
  kept in `out/mac/vcpkg-cache`, and a later build takes them from there.
- **Build again with `whole.sh build`, not with `ninja`.** It compiles only what changed. It also
  gives vcpkg the compilers' versions. A configure without them builds every package again.
- **The build goes on past a source that fails**, and the script ends by printing what failed. It
  prints what each skipped suite wrote, which says why it was skipped. The full output is in
  `out/mac/whole.log`.
- **The device suites draw with Homebrew's lavapipe**, and `VK_DRIVER_FILES` names another driver.
  The window suites open their windows on the desktop, so leave the Mac unlocked while they run.
- **The tree is built for macOS 26 or later.** The root CMakeLists.txt sets
  `CMAKE_OSX_DEPLOYMENT_TARGET` to the version the macOS triplets build for, and the three change
  together.

The other scripts for a Mac are beside whole.sh:

- **`scripts/portable/apps.sh` starts each app on a Mac** for a person to look at, once `whole.sh`
  has built them: `bash scripts/portable/apps.sh`. They draw with KosmicKrisp, from Homebrew's
  `mesa`, under the validation layer. The script starts the next app when one is quit, asks whether
  each looked right, and ends by printing that with each app's exit code, device and warnings. The
  names of apps as arguments run those alone. The report is kept in `out/mac/apps.log`.
- **`scripts/portable/bundles.sh` builds the app bundles on a Mac and runs every app from its
  own**: `bash scripts/portable/bundles.sh`. It fetches the Vulkan driver with `driver.sh`, builds
  the tree with `whole.sh`, and installs it into `out/mac/bundles`. It checks what each bundle
  holds, signs it ad hoc and has `codesign` verify it. Each program is run through a link outside
  its bundle, and may load no library from outside it but macOS's own. Each windowed app is also
  opened as Finder does. moya denoises a RIB file and a USD file, and the headless editor renders a
  batch. `codesign` then verifies each bundle again. It needs Node, and ends by listing what passed
  and failed. The pictures the apps drew are in `out/mac/bundles-pictures`, and the full output in
  `out/mac/bundles.log`. `check` as an argument checks the last build again.
  `V3D_BUNDLES_LAVAPIPE=1` draws with lavapipe, on a machine whose GPU KosmicKrisp does not run on.
- **`scripts/portable/release.sh` builds the macOS release on a Mac**:
  `bash scripts/portable/release.sh`. It builds the tree in Release with moya's support for OSL,
  in a build directory of its own, `out/mac/release-cc`. It then runs every suite and every app,
  and writes the archive to `out/mac/package`. Its packages are built in Release alone, apart from
  those of the Debug build, and take more than two hours the first time. `V3D_WHOLE_RELEASE` names
  the version, and `whole.sh` and `bundles.sh` read it too.
  [Releasing.md](Releasing.md#the-macos-archive) describes the stages.
- **`scripts/portable/metal.sh` tries moya's kernel on an Apple GPU**:
  `bash scripts/portable/metal.sh`. It asks what Metal's compiler takes of the kernel's C++, runs
  one BSDF on the GPU against the CPU's values, and traces through Metal's own structures. It
  builds only the sources in `scripts/portable/metal`, and opens no window. It takes glm and
  NanoVDB from a build of the tree or from Homebrew, and fetches them where there is neither. It
  names each tool it lacks and goes on without it. The findings are in
  `out/mac/metal/findings.txt`, beside every compiler's full output. The run before is kept in
  `out/mac/metal-previous`.
- **`scripts/portable/mac.sh` runs one library's suite on a Mac**, under the same sanitizers as
  portable.yml's `macos` job. It builds the packages the suite needs on the Mac, so it needs no
  account, no feed and no particular version of Xcode. Name the library, then the vcpkg ports it
  needs besides Boost and glm: `bash scripts/portable/mac.sh material_materialx materialx`. It
  needs Homebrew's `cmake` and `ninja`, writes under `out/mac`, and ends by printing what the
  sanitizers reported, with the functions named.

Background: [ADR-0304](../adr/project/0304-releases-macos-on-apple-silicon-from-the-oldest-patched-version.md),
[ADR-0310](../adr/project/0310-ci-macos-builds-on-the-standard-runner-renders-on-lavapipe.md)

### The manifest is checked on every configure

The manifest in `cmake/v3dApiLibraries.cmake` repeats what each library's `target_link_libraries`
says. It has to exist because the configure needs each library's dependencies before any library
has been added. Two checks run after every library is added, and either one stops the configure:

- **`v3d_api_verify_manifest`** compares the manifest with the link lines. It fails on a
  difference in either direction and prints the line that is wrong. When you add a package or an
  api library to a library's `CMakeLists.txt`, add it to the manifest too.
- **`v3d_api_verify_visibility`** reads every header of every api library but those under an
  `internal/` directory. It fails when a header includes another api library that its own
  library links PRIVATE or not at all. It also fails when a PUBLIC link to another api library is
  not needed by any header. See [Linking rules](#linking-rules).

The checks run at configure time, so a header edited afterwards is checked at the next configure.
CI configures on every run.

**A library added to the manifest gets a row in each of the two tables of libraries** in
[docs/api/README.md](../api/README.md#the-libraries). The table of libraries is in the
manifest's order, and each row links the library's directory. The table of dependencies names
what the manifest's `REQUIRES` and `PACKAGES` list for the library, and each row comes after the
rows of the libraries it links. A change to either list changes the row too.
`scripts/librarytable.ts` checks both tables against the manifest, and the review gates run it.
A package new to the manifest is given the name the table shows it by in the gate's
`PACKAGE_NAMES`.

`cgltf` is the one manifest entry these checks cannot confirm. It adds an include directory rather
than an imported target, so it never appears in a link line.

## The options

| Option | Default | Controls |
|---|---|---|
| `V3D_BUILD_APPS` | top level | Everything outside `api/` |
| `V3D_BUILD_TESTS` | top level | The Boost.Test suites and their ctest entries |
| `V3D_BUILD_MOYA` | `OFF` | moya and its suite in a build whose `V3D_BUILD_APPS` is off. See [Kernel.md](../offline/Kernel.md#building-moya-without-the-apps) |
| `V3D_MOYA_RGB` | `OFF` | moya's colour as three ACEScg channels rather than four wavelengths. See [Spectra.md](../offline/Spectra.md#the-rgb-build) |
| `V3D_MOYA_HIP` | `OFF` | moya's HIP back end, which needs ROCm at `V3D_HIP_PATH`. `V3D_MOYA_HIP_TARGETS` lists the GPUs its kernels are compiled for. See [Devices.md](../offline/Devices.md#the-hip-back-end) |
| `V3D_MOYA_CUDA` | `OFF` | moya's CUDA back end, which needs the CUDA toolkit at `V3D_CUDA_PATH`. See [Devices.md](../offline/Devices.md#the-cuda-back-end) |
| `V3D_MOYA_OSL` | `OFF` | moya's support for shaders written in Open Shading Language, which installs OSL and LLVM through the manifest's `osl` feature. With `V3D_MOYA_CUDA` on too, it asks for the `osl-cuda` feature, which builds OSL's OptiX support. See [Dependencies.md](Dependencies.md#the-osl-overlay-port) |
| `V3D_BLENDER_LIBRARIES` | empty | A checkout of Blender's prebuilt libraries for Windows, which moya's add-on for Blender is built against. Release only. See [Dependencies.md](Dependencies.md#blenders-libraries) |
| `V3D_BLENDER` | empty | Blender's executable, which moya's suite renders through with the add-on. See [Hydra.md](../offline/Hydra.md#testing) |
| `V3D_RELEASE` | `OFF` | A release build, whose version is the bare number. See [api/engine/README.md](../api/engine/README.md#the-version) |
| `V3D_WARNINGS_AS_ERRORS` | top level | `/WX`, and whether an analyser finding stops the build |
| `V3D_DYNAMIC_DEBUGGING` | `OFF` | MSVC's dynamic debugging, which `x64-Debug` turns on. See [Compiler settings](#compiler-settings) |
| `V3D_ANALYZE` | `OFF` | MSVC `/analyze`. See [Linting.md](Linting.md) |
| `V3D_CLANG_TIDY` | `OFF` | clang-tidy. See [Linting.md](Linting.md) |
| `V3D_SANITIZE` | `OFF` | AddressSanitizer, and the undefined behaviour sanitizer off MSVC. See [Testing.md](Testing.md#sanitizers) |
| `V3D_FUZZ` | `OFF` | libFuzzer for the fuzz targets. Clang only. See [Testing.md](Testing.md#fuzz-targets) |
| `V3D_LIBRARIES` | `all` | Which api libraries to build. See [UsingTheApi.md](../api/UsingTheApi.md#selecting-libraries) |
| `V3D_FMOD_ROOT` | empty | An FMOD Studio API install to build the FMOD audio event backend against. See [Dependencies.md](Dependencies.md#fmod-studio) |

"Top level" means the value of `PROJECT_IS_TOP_LEVEL`. It is on for every build of this
repository and off when another project nests it.

`V3D_LIBRARIES` must be `all` whenever `V3D_BUILD_APPS` is on, and the configure stops if it is
not, because the apps link every api library between them. `V3D_BUILD_TESTS` with a narrowed
`V3D_LIBRARIES` builds the suites of the libraries selected: each library's suite links only that
library's closure, and must keep doing so.

Each `tests/` subdirectory is added under its own `if(V3D_BUILD_TESTS)`, not inside
`v3d_add_test`. A `tests/CMakeLists.txt` names its test target again after creating it, so the
guard has to cover the whole file.

## The helper functions

| Function | What it does |
|---|---|
| `v3d_add_api_library(<name> <sources>)` | Declares `v3dlib_<name>` and its alias `v3d::<name>`. Adds the repository root as a PUBLIC include directory, gives it `/EHsc` and `/utf-8` PUBLIC under MSVC, and links `Boost::headers` PUBLIC |
| `v3d_add_shared_data(<target>)` | Copies the root [data/](../../data) directory into `data/` beside the executable |
| `v3d_add_app_data(<target>)` | Copies `<app>/data` into `data/<executable>/` beside the executable, and installs it there. See [The install tree](#the-install-tree) |
| `v3d_install_app(<target> <name>)` | Installs an app's executable into the install root, gives it a version resource, and names its Start menu entry. On macOS it names the app's bundle. See [The install tree](#the-install-tree) |
| `v3d_position_independent(<target>)` | Compiles every static library of the tree's that a shared library or a module links, directly or not, position independent, which Linux needs to link them into it. vcpkg's packages already are |
| `v3d_private_symbols(<target> [<function>...])` | Makes a module that is loaded by its path export no symbol but the functions named, so that it runs its own copies of the static libraries it links. `hdMoya` exports none, and `moya_osl` the function that gives its table. See [Hydra.md](../offline/Hydra.md#the-module) |
| `v3d_add_app_icon(<target> <svg>)` | On Windows, draws the SVG into an `.ico` with `appicon` and embeds it as the executable's icon. On macOS it is the bundle's icon. See [App icons](#app-icons) |
| `v3d_add_test(<lib> <sources>)` | Builds `v3dtest_<lib>` and registers it with ctest. See [Testing.md](Testing.md#writing-a-test) |
| `v3d_test_parts(<lib> PART <name> [RENDERS] CASES <pattern>... [PART ...])` | Declares, before `v3d_add_test`, the parts a suite runs as, each a ctest entry `<lib>_<name>`, and the entry `<lib>_parts` that checks each case is in one. See [Testing.md](Testing.md#writing-a-test) |
| `v3d_add_fuzzer(<name> <source> LIBRARIES <target>... CORPUS <directory>...)` | Builds `v3dfuzz_<name>` and registers it with ctest to run its corpus once. See [Testing.md](Testing.md#fuzz-targets) |
| `v3d_add_shader(<target> <source> [OUTPUT <name>] [DEFINES <define>...])` | Compiles a GLSL shader into the target. See [Shaders](#shaders) |

### Data directories

The engine resolves every asset relative to the executable, so assets are copied beside it.
Assets used by more than one app live in the root [data/](../../data) directory, and are copied
into `data/`. An app's own assets live in `<app>/data`, and are copied into
`data/<executable>/`, named for the executable without its extension. The engine reads the
app's directory first and `data/` after it, which is the layout an install has too.
[Assets.md](../api/Assets.md#the-asset-manager) has the rule.

The two data helpers call `v3d_copy_directory`, which test suites call for their fixtures too.
It adds a build rule whose inputs are the files in the source directory:

- Editing a file, or adding one, is copied at the next build. The file list is re-globbed at
  build time.
- **The copy mirrors the source.** A file deleted from the source is removed from the build tree
  at the next build. The rule keeps a manifest of what it copied, and removes only those files,
  so a copy made inside another is left alone.
- An app that calls both helpers gets its own directory copied inside the shared one, in the
  order it calls them.
- **Deleting a copy does not bring it back** on the next build, because the rule's manifest is
  still newer than every source file. Delete the manifest too: the `.files` file named for the
  copy, under the build's `<config>/` directory beside the target's `CMakeLists.txt`.
- A test suite that needs an app's documents calls `v3d_copy_data(<test> app <directory>)`,
  which copies them into `data/` itself. A test builds its engine with no program name, so it
  reads `data/` alone.

These apps call `v3d_add_app_data`: pong, tetris, voxel, odyssey, diorama, moya and
vertical3d. All of them but moya also call `v3d_add_shared_data`.

### App icons

Every app has an icon, drawn from one SVG. An app that opens a window keeps it at
`<app>/data/icon.svg`, and its `window.json` names it, so the window shows it at run time. moya
and imagetool open no window and keep theirs at `<app>/icon.svg`. Each app's CMakeLists calls
`v3d_add_app_icon` with its SVG, so its executable carries the same icon on Windows, and its
bundle on macOS. [scripts/icns.ts](../../scripts/icns.ts) puts the largest image of the `.ico` in
macOS's format.

- The SVG is a square with a size of its own, 256 by 256 in the tree. It is drawn at 16 to 256
  pixels, so it keeps its detail large enough to read at 16.
- The build draws the icon again when the SVG changes. The `.ico` is a build output and is
  not committed.
- Only the subset of SVG NanoSVG draws is used. A gradient's position and radius are written
  as percentages, since a bare fraction is read as pixels.

Background: [ADR-0170](../adr/project/0170-build-an-apps-icon-is-one-svg-drawn-at-build-and-run.md)

## The install tree

A release ships the install tree. `cmake --install out/build/x64-Release` writes it to
`out/install/x64-Release`, the preset's install directory. On Windows it is one flat directory:

- every app's executable, which `v3d_install_app` installs;
- `data/`, with the shared data and each app's own data in `data/<executable>/`, as the build
  lays it out;
- one copy of each DLL the apps load, and the MSVC runtime from `InstallRequiredSystemLibraries`;
- OpenUSD's plugins in `usd/`, beside its DLLs, where it looks for them, and every library of
  OpenUSD's that they name;
- hdMoya, moya's Hydra render delegate, with its `plugInfo.json` in `hdMoya/`, where moya
  registers it with Plug;
- MaterialX's standard libraries in `materialx/`, beside moya, where it reads them;
- OIDN's CPU device, `OpenImageDenoise_device_cpu.dll`, which OIDN's core loads from beside itself
  when moya, the editor or hdMoya denoises;
- with `V3D_MOYA_OSL` on, `moya_osl` beside moya, which moya loads while running, OSL's standard
  headers in `osl/`, where moya finds `stdosl.h` to compile a shader's source, and in a Release
  install `oslc` and `oslinfo`. A build copies `moya_osl` and the headers beside moya and its suites
  the same way;
- with `V3D_MOYA_HIP` on, `moya_hip`, a code object for each GPU it is compiled for, HIP RT's
  library and its two files of kernels, and OIDN's HIP device. moya, the editor and hdMoya load
  them from beside the apps. An install with the option off holds none of them;
- `NOTICES.txt`, which [scripts/notices.ts](../../scripts/notices.ts) writes as the tree is
  installed. Installing needs Node on the `PATH` for it.

The rules are in [cmake/v3dInstall.cmake](../../cmake/v3dInstall.cmake):

- **An app is installed by its own CMakeLists.txt** calling `v3d_install_app`. A new app that
  forgets it is missing from a release.
- **The DLLs are found from the installed apps**, by
  [cmake/v3dInstallDependencies.cmake](../../cmake/v3dInstallDependencies.cmake), once every app
  is in place. The scan reads the apps and modules this install put in place from a directory of
  the build's, `install-scan`, that holds nothing else. Each DLL therefore resolves to vcpkg's own
  copy, whatever the install directory held before. A module in a
  directory of its own, such as hdMoya, loads its DLLs from beside the apps, so they are found
  from it too. They are found too from each library beside the apps that is loaded while running,
  such as `moya_osl`, `moya_hip` and OIDN's devices.
- **Every library of OpenUSD's is installed with its plugins.** Plug loads a library when a plugin
  it holds is asked for. usdImaging loads each of its scene index plugins when a stage's scene
  index is made, so the libraries the apps link are not all it needs.
- **The system's DLLs, the Vulkan loader and AMD's HIP runtime are left out.** The loader and the
  runtime come with the GPU driver. A DLL the apps load that vcpkg does not hold stops the install.
- **An install over an earlier one replaces its files.** It removes none, so a file that only the
  earlier install had stays. Install into an empty directory to get exactly what a release ships.
- **`moya_hip_runtimes.txt` is never installed.** It names the ROCm a build tree was compiled with.
  An install without it uses [the driver's runtime](../offline/Devices.md#the-hip-runtime).
- The engine finds `data/` beside its executable, and the editor finds moya beside itself, so an
  app runs from the install as it does from the build. CI installs the Release build and runs
  every app from the install with `--capture`, and moya renders a RIB file and a USD file from
  it.

### The installer

`cpack -C Release` in the Release build directory writes the Windows installer into
`package/`, as `vertical3d-<version>-windows-x64-setup.exe`. CPack's NSIS generator builds it from
the same install rules, so it installs exactly the tree above. It needs
[NSIS](https://nsis.sourceforge.io/) 3.03 or later. The runner image has no NSIS, so CI installs
the version `ctest.yml` pins.

- **It installs into Program Files**, in a `Vertical3D` directory, and adds an uninstaller.
- **Each windowed app gets a Start menu entry**, named by the second argument of its
  `v3d_install_app`. moya and imagetool are run from a console, and get none.
- **It registers no file types.**
- **It ships hdMoya** in `hdMoya/`, as the install tree holds it.
- **It compresses every file as one stream**, with LZMA and a dictionary of 64 MB. moya's kernels
  are nearly the same file for each GPU, so each is stored as little more than its difference from
  the one before. The installer takes as much memory as the dictionary to unpack them.
- **Each app carries a version resource**, which `v3d_install_app` writes and Windows shows in
  the file's properties: its name, and the release's version as the configure knew it.

CI builds the installer on every run, installs it silently, checks the editor's Start menu entry
and that hdMoya and its `plugInfo.json` are installed, and checks the uninstaller removes every
app.

### On Linux

The install tree follows the install prefix's own layout. The Flatpak installs it into `/app`. It
holds:

- every app's executable in `lib/vertical3d/`, with `data/` and `hdMoya/` beside it, and with
  `V3D_MOYA_OSL` on, `moya_osl`, `oslc`, `oslinfo` and `osl/`, laid out as on Windows;
- with `V3D_MOYA_HIP` on, `moya_hip`, its code objects, and HIP RT's library and kernels in
  `lib/vertical3d/` too. `moya_hip` finds HIP RT's library beside itself. OIDN's HIP device is left
  out, since OIDN's own install holds it beside OIDN's core;
- a relative link to each executable in `bin/`, so the apps are on the `PATH`.

An app run through its link resolves it to the executable, so it reads `data/` from
`lib/vertical3d/`. The install gathers no libraries and writes no `NOTICES.txt`. The Flatpak
brings its own libraries and their licences, and [Releasing.md](Releasing.md#the-flatpak)
describes it.

### On macOS

The install tree holds app bundles. Each windowed app is one, named by the second argument of its
`v3d_install_app`: `Vertical3D Editor.app`, and `Pong.app` and the other demos'. moya, imagetool and
the headless editor open no window, and are in the editor's. In a bundle's `Contents`:

- **`MacOS/` holds the programs**, and in the editor's bundle the modules moya loads from beside
  itself: `moya_cpu_neon.dylib`, `hdMoya/hdMoya.so`, and with `V3D_MOYA_OSL` on, `moya_osl`, `oslc`
  and `oslinfo`.
- **`Frameworks/` holds the libraries they load**: oneTBB's two, every library of OpenUSD's,
  Vulkan's loader and KosmicKrisp, the Vulkan driver. Every program's run path is
  `@executable_path/../Frameworks`. The packages linked statically have no file.
- **`Resources/` holds every other file**: `data/`, laid out as on Windows, `materialx/`,
  OpenUSD's plugins in `usd/`, hdMoya's `plugInfo.json`, `osl/`, the driver's manifest in
  `vulkan/icd.d/`, the icon and `NOTICES.txt`. macOS signs a bundle only when it holds no data
  beside its code. moya and OpenUSD look beside their own files, so a relative link there leads
  to each of theirs. `v3d_install_beside_moya` installs a file of moya's so.
- **`Info.plist`** comes from [cmake/Info.plist.in](../../cmake/Info.plist.in), with the release's
  version and the app's identifier. The identifiers are the Flatpak's names.

The rules differ from the other platforms' in these ways:

- **The bundles are installed from the root**, by `v3d_install_release`, once every app is declared.
  `v3d_install_app`, `v3d_add_app_data` and `v3d_add_app_icon` only record what each app has.
- **The libraries are found from the build's programs**, by
  [cmake/v3dInstallBundle.cmake](../../cmake/v3dInstallBundle.cmake), since their run paths name
  vcpkg's directory. A library from anywhere else but macOS itself stops the install. Those opened
  by name while running are named in the script: Vulkan's loader, OpenUSD's libraries and oneTBB's
  allocator.
- **`V3D_VULKAN_DRIVER` names KosmicKrisp's library**, and an install without it stops.
  `scripts/portable/driver.sh` fetches the one a bundle carries, which
  [Dependencies.md](Dependencies.md#the-vulkan-driver-on-macos) describes.
- **An app finds its data from its executable's own path**, with every link followed, so it runs
  from a link outside its bundle. The engine reads `Contents/Resources` when the executable is in
  a bundle, and the executable's directory otherwise. The editor finds moya in the bundle's
  `Contents/MacOS`, from the same path.
- **An app names the driver in its bundle to Vulkan's loader**, through `VK_DRIVER_FILES`, before
  the engine starts. The loader finds it by itself only when macOS can say which bundle the app
  is in. An environment that already sets `VK_DRIVER_FILES` or `VK_ICD_FILENAMES` is left as it
  is.
- **The install signs nothing.** A bundle is signed as a whole once nothing in it will change, as
  [Releasing.md](Releasing.md#the-macos-signature) describes.

`bash scripts/portable/bundles.sh` installs the bundles on a Mac and checks them, as
[Building on macOS](#building-on-macos) describes.

Background: [ADR-0309](../adr/project/0309-releases-an-unnotarized-macos-release-installed-by-a-homebrew-formula.md),
[ADR-0176](../adr/project/0176-releases-the-windows-release-links-its-libraries-as-dlls.md),
[ADR-0179](../adr/project/0179-releases-an-nsis-installer-built-by-cpack.md)

## Shaders

Shaders are compiled at build time and embedded in the binary. They are not shipped as data
files.

`v3d_add_shader(<target> <source>)` runs the Vulkan SDK's `glslc` on a GLSL file. glslc writes
the SPIR-V as a C initialiser list to `<binary dir>/shaders/<name>.inc`, and the C++ source
`#include`s that file into a `uint32_t` array. The generated file is outside the source tree,
so its include stays quoted (see [Conventions.md](Conventions.md#includes)).

- The engine's shaders are in [api/render/shaders/](../../api/render/shaders).
- `OUTPUT` gives the compiled module a name other than the source file's name.
- `DEFINES` are passed to the preprocessor. One source compiled twice with different defines
  gives two shaders. For example, a skinned lit shader is the rigid one compiled with `SKINNED`.
- A shader can `#include` another file, beside it or by a relative path, after
  `#extension GL_GOOGLE_include_directive : require`. glslc writes a depfile listing the
  included files, so editing a shared include rebuilds every shader that uses it. The lit
  shaders share [shaders/lit/lit.glsl](../../api/render/shaders/lit/lit.glsl) this way, and
  [shaders/lit/pose.glsl](../../api/render/shaders/lit/pose.glsl) includes `skin.glsl` when
  `SKINNED` is defined.

`v3d_add_shader` looks for `glslc` the first time it is called, using `VULKAN_SDK`. If it is not
found, the configure stops with "glslc was not found". Only `api/render`, the render device tests
and voxel call it, so a configure that includes none of them does not need glslc.

## Linking rules

**An api library links everything it uses, including the other api libraries.** For example,
`v3dlib_engine` links asset, asset_media, config, event, input, render and the rest of its
manifest entry, so an app that links `v3dlib_engine` gets them too.

**An app names the `v3dlib_*` targets whose headers it includes, and nothing else.** An app that
uses a type from a library includes that library's header and names the library, even when
another header already brings the type in. A library whose headers the app never includes is left
out, even when another library links it. An app's test suite follows the same rule for every
source it compiles, including the app sources it shares.

**An app takes third-party packages through the `v3dlib_*` targets.** A library links a package
PUBLIC when its headers include it, so the package reaches every app that links the library. glm
comes through `v3dlib_type`, EnTT through `v3dlib_event`, Boost.Filesystem and Boost.JSON through
`v3dlib_asset`, and SDL3 through `v3dlib_engine`. The one exception is a package the app's own
sources include that none of the `v3dlib_*` targets it links carries. Examples are
`Boost::program_options` in the apps that parse a command line, and `Boost::filesystem` in the
moya suite. An app suite does not name `Boost::unit_test_framework`,
because `v3d_add_test` links it. A variable such as `${Boost_LIBRARIES}` counts as every target it
names, and config-mode Boost sets it to every component the tree finds, so an app names a Boost
component rather than the variable.

`scripts/linkrule.ts` checks these rules for every app, app library and test suite. Run it with
`node scripts/linkrule.ts` from the repository root. It prints each violation as
`path: rule: detail` and exits 1 when it finds one. It takes no arguments, and exits 2 when given
one. It does not check the api libraries, which the configure checks.

**PUBLIC or PRIVATE:** link a package or another api library PUBLIC when one of the library's
headers includes it, and PRIVATE when only its sources do. A header under the library's
`internal/` directory counts as a source here, because only the library's own sources and tests
include it. The configure enforces this for api
libraries (see [the manifest checks](#the-manifest-is-checked-on-every-configure)). A wrong
visibility can otherwise compile for as long as some other library happens to export the same
dependency.

Specific rules:

- **Apps do not name spdlog or fmt.** `v3dlib_log` links `spdlog::spdlog` PUBLIC so the
  `SPDLOG_COMPILED_LIB` definition reaches every user. Every api library whose sources include
  [Logger.h](../../api/log/Logger.h) must link `v3dlib_log` PUBLIC for the same reason. Without
  the definition, spdlog compiles header-only and defines symbols the compiled library also
  defines. The result is a duplicate-symbol link error in whichever app pulls in the wrong object
  first.
- **`v3dlib_log` carries the UTF-8 code page manifest.** Linking it embeds the manifest in
  the executable, so the executable reads every narrow path as UTF-8. An executable that opens
  files without linking `v3dlib_log` adds `api/log/Utf8.manifest` to its sources.
  [Files.md](../api/engine/Files.md#paths) states the path rule.
- **Only an app that plays sound links the mixer.** It names `v3dlib_audio`, which links
  `SDL3_mixer::SDL3_mixer` PRIVATE. That is enough because audio's headers declare the mixer's
  handles and do not include the mixer. Opening an `audio::Player` registers the sound loader
  on the app's asset manager. No other api library depends on audio.
- **An asset manager loads only the file types registered on it.** Every manager starts with
  JSON and text documents only, the one `engine::Engine` builds included. An app or a test
  that reads pictures or models links `v3dlib_asset_media` and calls
  `asset::media::registerLoaders()` on its manager.
- **There is no OpenGL in the tree.** A target that names `OpenGL::GL` or `GLEW::GLEW` fails
  to configure, because no package defines those targets. A target that names `v3dlib_gl`
  configures, because CMake treats a plain name that is not a target as a library file. The
  build then fails at link, when `v3dlib_gl.lib` cannot be opened.
- **glm and EnTT must be linked explicitly.** Each library whose headers use them names
  `glm::glm` or `EnTT::EnTT`. Do not rely on their headers being reachable through another
  package's include directory.

Background: [ADR-0027](../adr/project/0027-build-consume-the-api-as-source.md),
[ADR-0079](../adr/engine/0079-assets-loaders-are-registered.md)

## The starter example

[examples/starter/](../../examples/starter) is a small windowed app that consumes the api the way a
project in another repository would. It is a root CMake project of its own, so the root
`CMakeLists.txt` does not add it, and a normal build of this repository does not build it.

CI builds it on every run, after the main build. It is the only build that can catch an api
library that depends on something only this repository's root provides, such as a global flag or
an app that happens to link every library. It sets `V3D_LIBRARIES` to `engine log render`, so it
also checks that the manifest's dependency lists are complete.

[examples/README.md](../../examples/README.md#building-an-example) gives the commands that build
it locally against the packages your main build already installed.

## What a build error usually means

MSVC prints an error and then the chain of instantiations that led to it. The first error is
the one to fix, and later errors are usually caused by it. Redirect a build to a file and read
around the first `error` line, rather than reading the end of the output.

| Error | Usual cause here | Fix |
|---|---|---|
| `LNK2019` on a symbol that plainly exists | A source file missing from its target's `CMakeLists.txt`. Every source list is written by hand | Add the file to the list |
| `LNK2019` on `vk*` symbols | A library calls Vulkan without linking `Vulkan::Vulkan` | Link it on that library. `v3dlib_render` links it PUBLIC, so an app never names it |
| `C1083` cannot open include file | A header that does not exist, or a path not named from the repository root | Check that the header exists, then the include rule in [Conventions.md](Conventions.md#includes) |
| `C2039` is not a member | A member removed from a header while a use remains | Correct the use, or restore the member |
| `C2259` cannot instantiate abstract class | A pure virtual function whose override has a different signature | Mark the override `override`, and the compiler names the mismatch |
| `C2440` or `C4244` on a conversion | `size_t` to `int`, or `int` to `float` | A `static_cast` at the boundary, through the checked helpers for input from outside |
| A `static_assert` inside spdlog's bundled fmt | `/utf-8` missing from the target | Add it. The assert is correct |

`/permissive-` is on, so MSVC rejects code that it would otherwise accept: a dependent name
without `typename`, a name that two-phase lookup cannot find, and a non-const reference bound
to a temporary.

## Traps

- **Never delete `out/build/<config>/vcpkg_installed/`.** That directory holds every installed
  package. A cold install builds boost from source and takes about 45 minutes. When CMake needs
  a fresh cache, delete only these, then configure again:
  - `CMakeCache.txt`
  - `CMakeFiles/`
  - `build.ninja`
  - `cmake_install.cmake`
  - `.ninja_*`

  The usual reason is a Visual Studio toolset update, which leaves the cached
  `CMAKE_CXX_COMPILER` pointing at a compiler version that has been uninstalled.
- **Editing `vcpkg.json` re-runs the package install at the next configure.** Adding or removing
  a boost port can rebuild boost. Changing the `sdl3` feature list rebuilds SDL only, which takes
  about five minutes.
- **A new baseline does not rebuild the tree's objects.** The packages' headers are on an
  `/external:I` path, and ninja records no dependency on them, so an object compiled against an
  older package is linked as it stands. A mismatch can then show as LNK2038 between two versions
  of one package, as EnTT checks its own, or not at all. After the configure that installs the
  new packages, run `ninja -C out/build/<config> -t clean`, configure again and build. It
  deletes the build's outputs and leaves `vcpkg_installed/` alone.
- **cgltf has no CMake config.** It is a single header. `cmake/v3dDependencies.cmake` finds it with
  `find_path(V3D_CGLTF_INCLUDE_DIR ...)`, and `v3dlib_interchange`, `v3dlib_interchange_gltf`,
  `v3dlib_interchange_rig` and `v3dlib_asset_media` each add that directory to their own include
  path. Its implementation is compiled once for every program, in
  [api/interchange/CgltfImpl.cxx](../../api/interchange/CgltfImpl.cxx). That file is
  excluded from both static analysers.
- **A test fixture or reference image is copied only when its suite relinks.** See
  [Testing.md](Testing.md#traps).
- **LNK1235 or LNK1163 naming a static library the build has just written** does not mean the
  library is corrupt. Both came from incremental links, which a Debug build no longer makes. If
  one appears, the library on disk is still sound: build again before deleting anything, and keep
  the library and the consumer's files from the failed run, because the cause is then a new one.
- **`git status` can report files that `git diff` shows as unchanged.** After an edit to many
  files, git's cached file times can go stale, and refreshing the index does not clear them.
  Delete `.git/index` and run `git reset`. The working tree is not changed.
- **`Select-Object -First` stops a build.** In PowerShell, a build piped through
  `Select-Object -First N` is ended once N lines have passed. It exits with 255 and prints no
  error, which looks like a failed build. Redirect a build to a file and search the file.
- **A recursive search from the repository root reads the package installs.** Each build
  directory under `out/build/` holds its own `vcpkg_installed/`, so most of the tree is not
  source. Name the source directories to the search, or exclude `out/`, `vcpkg_installed/` and
  `vendor/`.
