# Dependencies

This document is for contributors. It lists the third-party packages the tree uses, says where
each one comes from, and explains how to add or update one. [Build.md](Build.md) covers what the
build does with them. A project in another repository that uses the api manages its own
packages, as described in [UsingTheApi.md](../api/UsingTheApi.md#2-the-vcpkg-manifest).

- [Packages from vcpkg](#packages-from-vcpkg)
- [The Vulkan SDK](#the-vulkan-sdk)
- [ROCm](#rocm)
- [The CUDA toolkit](#the-cuda-toolkit)
- [TypeScript tooling from npm](#typescript-tooling-from-npm)
- [Setting up vcpkg](#setting-up-vcpkg)
- [Third-party notices](#third-party-notices)
- [The Flatpak's packages](#the-flatpaks-packages)
- [Adding a package](#adding-a-package)
- [Updating versions](#updating-versions)

## Packages from vcpkg

vcpkg installs these in manifest mode, from [vcpkg.json](../../vcpkg.json), during the first
configure. [Build.md](Build.md#traps) says where they go, and why that directory is kept.
[Build.md](Build.md#packages-from-cis-feed) says how to read the packages CI built instead.

**A change to what a package is built from waits for CI's package build.** That is the manifest,
its baseline, `vcpkg-configuration.json`, a port in [ports/](../../ports/), a triplet in
[triplets/](../../triplets/) or the portable image. CI's jobs read the packages from a feed and
build none, so until packages.yml has built and pushed the new packages, every other workflow's
configure fails on the first one missing. Once packages.yml passes, run the failed workflows again.
[CI.md](CI.md#the-caches) says how the feed is filled.

SDL3, SDL3_mixer, Vulkan, the Vulkan loader on Linux and vulkan-memory-allocator are in the
manifest's `platform` feature, which is a default feature, so a configure installs them unless
it is given `-DVCPKG_MANIFEST_NO_DEFAULT_FEATURES=ON`. Only a build of the libraries that need
neither a window nor a device leaves it out, as the Linux CI job does. A new port that only the
window, the device or the audio needs goes in that feature.

OpenUSD is in the manifest's `usd` feature, also a default one, for the same reason: of the api
libraries only `v3dlib_interchange_usd` uses it, and it is the largest package in the tree. Its
first install builds TBB and OpenUSD from source, which takes a long time. That feature builds
OpenUSD without its imaging and with its MaterialX support, and brings MaterialX, which
`v3dlib_material_materialx` and the glTF and USD readers translate materials with. The `moya`
feature asks for `usd[imaging,materialx]`, so a build of moya installs OpenUSD with Hydra, and a
cold install of the port takes about 33 minutes against 15. moya.exe, its Hydra render delegate
and the delegate's suite take OpenUSD through that feature.

What moya alone uses is in the manifest's `moya` feature, also a default one: oneTBB, OpenEXR,
Imath, OpenSubdiv, OIDN, OpenVDB, and OpenUSD with its imaging. `cmake/v3dDependencies.cmake` looks
for them only when moya is built. The feature also holds the packages of three api libraries:
OpenColorIO for `v3dlib_colour`, OpenImageIO and zlib for `v3dlib_image_production`, and MaterialX
for `v3dlib_material_materialx`. `v3dlib_material_textures` uses the first two of those libraries. A
consumer of the api that builds none of the four leaves the feature out. A build of the api
libraries with moya, as the Linux clang job is, names the feature with
`-DVCPKG_MANIFEST_FEATURES=moya`.

| Port | Notes |
|---|---|
| boost-filesystem, boost-foreach, boost-headers, boost-json, boost-lexical-cast, boost-optional, boost-program-options, boost-smart-ptr, boost-system, boost-test, boost-unordered | One port per boost library the tree uses. The manifest does not use the `boost` metapackage. See [Adding a boost library](#adding-a-boost-library) |
| cdt | CDT, which cuts an area into triangles by constrained Delaunay triangulation. `v3dlib_brep` cuts flat meshes through it, as the `CDT::CDT` target of the `CDT` config package, linked PRIVATE because no public header includes it. It is headers alone, with none of its features, so it is compiled into the library. It is under the MPL 2.0, so its notice says where its source is. The Flatpak builds it as a module |
| cgltf | A single header with no CMake config. [Build.md](Build.md#traps) says how it is found and where its implementation is compiled |
| entt | |
| freetype | |
| glm | |
| harfbuzz | `v3dlib_font` shapes text through it, over the faces FreeType holds open. **It must have its `freetype` feature**, which builds the integration with FreeType. It is the `harfbuzz::harfbuzz` target of the `harfbuzz` config package, linked PRIVATE because no public header includes it |
| hiprt | AMD's HIP RT, in the `hip` feature, which `V3D_MOYA_HIP` asks for. moya's HIP device traverses scenes through it. It comes from the tree's [overlay port](#the-hip-rt-overlay-port), which builds the host library alone. It is the `hiprt::hiprt` target of the `hiprt` config package, linked PRIVATE by the HIP library |
| imath | Imath, in the `moya` feature. OpenEXR's `half` type and its vectors come from it, and OpenEXR and OpenColorIO both depend on it. It is the `Imath::Imath` target |
| icu | `v3dlib_font` finds grapheme clusters, words and line breaks through it. It comes from the tree's [overlay port](#the-icu-overlay-port), not vcpkg's own. It is the `ICU::uc` and `ICU::data` targets of `find_package(ICU COMPONENTS uc data)`, linked PRIVATE because no public header includes it |
| libjpeg-turbo | |
| libpng | |
| llvm | LLVM with Clang's libraries, its tools, and the x86 and NVPTX targets, in the `osl` feature, which `V3D_MOYA_OSL` asks for. **The manifest names it with `default-features: false` itself**, since a port's own dependency does not turn LLVM's default features off, and they add lld, libxml2, zstd and the bindings. vcpkg builds it static, and OSL links it into its own DLLs, so nothing in the tree links it. The Flatpak takes LLVM from the SDK's `llvm23` extension, which is shared, and carries its `libLLVM` and `libclang-cpp`, since the runtime has no LLVM |
| materialx | MaterialX, in the `moya` and `usd` features, with none of its features, so no shader generator or renderer of its own. moya reads material documents through it, as the `MaterialXCore` and `MaterialXFormat` targets, linked PRIVATE because only the material library's source and its internal header include it. Its standard libraries of node definitions are copied into `materialx/` beside moya and its suite, and installed there, without the shader generators' `gen*` folders and `targets`. moya reads them from there alone, not from MaterialX's install or its search path in the environment. Its `open_pbr_surface` is OpenPBR Surface 1.1.1. The Flatpak builds it as a module |
| nanosvg | `v3dlib_image` rasterises SVG through it, as the `NanoSVG::nanosvg` and `NanoSVG::nanosvgrast` targets of the `NanoSVG` config package, linked PRIVATE because no public header includes it. vcpkg builds it static on Windows |
| oidn | Intel Open Image Denoise, in the `moya` feature, with its CPU device, in the `hip` feature with its HIP device as well, and in the `cuda` feature with its CUDA device. It comes from the tree's [overlay port](#the-oidn-and-ispc-overlay-ports), which builds it as the triplet links, so shared on Windows. It is the `OpenImageDenoise` target of the `OpenImageDenoise` config package. The Flatpak builds it as a module |
| opencolorio | OpenColorIO, in the `moya` feature. `v3dlib_colour` converts between colour spaces through it, for moya and the editor. It is the `OpenColorIO::OpenColorIO` target, linked PRIVATE because no public header includes it. It brings expat, minizip-ng, pystring, yaml-cpp and zlib, which the Flatpak builds as modules, except expat and zlib from the runtime |
| opensubdiv | OpenSubdiv, in the `moya` feature, with none of its features, so it has no OpenGL or GPU backend. moya evaluates subdivision surfaces through it. vcpkg builds it static on Windows, and it is linked as the `OpenSubdiv::osdCPU_static` target on every platform, PRIVATE because only the subdivision surface's source includes it. Its scheme headers use `M_PI`, so that source is compiled with `_USE_MATH_DEFINES` on MSVC. The Flatpak builds it as a module |
| openexr | OpenEXR, in the `moya` feature. moya writes its pictures through it. It is the `OpenEXR::OpenEXR` target. It brings libdeflate and OpenJPH, which the Flatpak builds as modules, and zstd, which it takes from the runtime |
| openimageio | OpenImageIO, in the `moya` feature, with none of its features. `v3dlib_image_production` reads and writes production image formats through it, for moya's texture maker and imagetool, as [ProductionImages.md](../api/ProductionImages.md) says. It is the `OpenImageIO::OpenImageIO` target, linked PRIVATE because no public header includes it. OSL's shading system is made with one of its texture systems, so `moya_osl` links it too. moya reads its own tiled textures through OpenEXR. It brings libtiff and robin-map. The Flatpak builds it and robin-map as modules, with each optional format it would find turned off by name |
| openshadinglanguage | Open Shading Language, in the `osl` feature. It comes from the tree's [overlay port](#the-osl-overlay-port). `moya_osl` links it as the `OSL::oslexec`, `OSL::oslcomp` and `OSL::oslquery` targets of the `OSL` config package, and nothing else in the tree does. moya runs `oslc` and `oslinfo` from the `OSL::oslc` and `OSL::oslinfo` executables the package names, and finds the standard headers in `share/OSL/shaders` below the prefix that holds OSL's headers, which is where vcpkg and OSL's own install both put them. It brings pugixml. The Flatpak builds OSL and pugixml as modules, OSL with the port's options and patch |
| openvdb | OpenVDB 12, in the `moya` feature, with NanoVDB. moya reads grids through OpenVDB and converts them to NanoVDB, whose headers kernel code reads them through. It comes from the tree's [overlay port](#the-openvdb-overlay-port), which builds NanoVDB without CUDA. It is the `OpenVDB::openvdb` and `OpenVDB::nanovdb` targets of `find_package(OpenVDB COMPONENTS openvdb nanovdb)`. OpenVDB installs a find module and no package configuration, so the search is in module mode. vcpkg's wrapper puts that module on the module path, and any other install, such as the Flatpak's, is found through the module it installs under `lib/cmake/OpenVDB`. A source that includes NanoVDB's headers is compiled with `/Zc:__cplusplus` on MSVC, since NanoVDB chooses its type traits by `__cplusplus`, and switches off C4702 around them, which MSVC reports from them once inlined. It brings Blosc and boost's iostreams, which the Flatpak builds as modules |
| optix | NVIDIA's OptiX headers, in the `cuda` feature, which `V3D_MOYA_CUDA` asks for. moya's CUDA back end compiles its programs and its library against them. It comes from the tree's [overlay port](#the-optix-overlay-port), which builds nothing. It is the `optix::headers` target of the `optix` config package, which also gives their directory as `optix_INCLUDE_DIR` |
| quickjs-ng | `v3dlib_script` runs scripts on it, as the `qjs` target of the `qjs` config package, linked PRIVATE because no public header includes it. vcpkg builds it static on Windows |
| sdl3 | The window, input, events and platform paths. There is no SDL2 in the tree. **It must have its `vulkan` feature.** Without it SDL is built without Vulkan support, and `SDL_Vulkan_LoadLibrary` fails at startup with "No dynamic Vulkan support in current SDL video driver (windows)" |
| sdl3-mixer | `v3dlib_audio` plays sound through it. It needs SDL 3.4.0 or newer |
| spdlog | |
| sqlite3 | `v3dlib_database` reaches it, as the `unofficial::sqlite3::sqlite3` target of the `unofficial-sqlite3` config package. It is linked PRIVATE because no public header includes it. Its JSON functions are built in |
| tbb | oneTBB, in the `moya` feature. moya's CPU device schedules its work on it, through the `TBB::tbb` target, linked PRIVATE by `v3dlib_moya` because only the device's source includes it. moya.exe also links it, to limit its threads to `--threads`. OpenUSD needs it too, and the Flatpak builds it as a module for both. It is [shared on macOS](#onetbb-on-macos), where the other packages are static |
| thorvg | `v3dlib_font` reads the SVG glyphs of colour fonts through it. It comes from the tree's [overlay port](#the-thorvg-overlay-port), not vcpkg's own. The port installs pkg-config files and no CMake config, so `v3d_find_packages` finds its header and library by name and makes the `thorvg::thorvg` target, linked PRIVATE because no public header includes it. vcpkg builds it as a DLL |
| usd | OpenUSD. `v3dlib_interchange_usd` reaches it through the `pxr` config package, as the `usd`, `usdGeom`, `usdLux` and `usdShade` targets, linked PRIVATE because no public header includes it. The `usd` feature builds it without its imaging, and both features build it with MaterialX, so a stage can refer to a `.mtlx` file. The `moya` feature builds it with Hydra and no OpenGL, Metal or Vulkan, and `cmake/v3dDependencies.cmake` fails the configure of a build of moya whose OpenUSD has no `hd`, `hdsi` or `usdImaging`. A release installs every library of OpenUSD's with its plugins, since Plug loads them by name. The Flatpak builds it as a module, with Hydra and no OpenGL or Vulkan |
| vcpkg-tool-ispc | The ISPC compiler, a host tool OIDN's port compiles its CPU device with. It comes from the tree's [overlay port](#the-oidn-and-ispc-overlay-ports), and nothing ships it |
| vulkan | |
| vulkan-loader | Linux only. On Windows the loader comes with the GPU driver. **It must have its `wayland`, `xcb` and `xlib` features.** Without them the loader has no surface for a window, and no app can present |
| vulkan-memory-allocator | Used by `memory::Allocator`, which suballocates unless an app asks for one allocation per resource. It is a single header. Its implementation is compiled once, in `api/render/realtime/vulkan/memory/VmaImpl.cxx`, and it is linked PRIVATE because no public header includes it |
| zlib | zlib, in the `moya` feature. `v3dlib_image_production` inflates the ZIP channels of a layered PSD through it, as the `ZLIB::ZLIB` target, linked PRIVATE because no public header includes it. libpng, OpenImageIO and other packages bring it too. The Flatpak takes it from the runtime |

The configure looks only for the packages that the selected api libraries need. A build of this
repository always selects every library, so it needs all of them. Boost is always looked for,
because every api library links `Boost::headers`.

**boost::json has no `error_code` or `system_error` of its own** in the boost version the tree
uses. Include `<boost/system/error_code.hpp>` and `<boost/system/system_error.hpp>` and use the
`boost::system` types. [api/asset/loader/Json.cpp](../../api/asset/loader/Json.cpp) parses with a
`boost::system::error_code` and is the example to copy.

There is no OpenGL, and no package for it.

### The triplets

vcpkg's packages are built through the tree's own triplets in [triplets/](../../triplets/), which
both `vcpkg-configuration.json` files name in `overlay-triplets`. They replace vcpkg's
`x64-windows`, `x64-windows-release`, `x64-linux`, `arm64-linux`, `arm64-osx` and
`arm64-osx-release` triplets, and set the same options. The one exception is
[oneTBB on macOS](#onetbb-on-macos).

**A package's ABI names the compiler by its version, not by a hash of its binary.** By default
vcpkg hashes the compiler's binary into every package's ABI, so a runner image that rebuilds
`cl.exe` under the same tools version leaves every package unread. The tree's triplets turn that
tracking off and put the version into the ABI instead:

- **On Windows, the MSVC tools version** that `VCToolsVersion` names. A developer prompt and
  vcvars set it. The triplet also pins vcpkg's toolset to it, so the version in the ABI is the
  version that builds.
- **On Linux and macOS, the version each compiler reports**: the first line of `CC --version`
  and of `CXX --version`, joined by `; `, in `V3D_COMPILER_VERSION`. The portable image's
  `scripts/portable/vcpkg.sh` sets it, and so does packages.yml's macOS job. The triplet runs
  both compilers and stops the install when the value names others.

With the variable unset, the triplet leaves tracking on, and vcpkg hashes the compiler's binary as
its own triplet does. The packages are then correct, but none of them matches a package CI built.

**A package's ABI also names the CMake and PowerShell that vcpkg runs.** vcpkg pins a version of
each, and the baseline's commit fixes which. On Windows it takes an installed copy instead when
the installed one is newer, so a runner image or a developer's machine with a newer CMake or
PowerShell gets other ABIs. Every Windows CI job sets `VCPKG_FORCE_DOWNLOADED_BINARIES`, so vcpkg
always downloads its pinned versions. In the portable image vcpkg already runs its own.

**The macOS triplets build for Apple Silicon alone, at the release's oldest macOS.** That is the
later of the oldest version Apple still patches and macOS 26, the first that KosmicKrisp runs
on, and it is set in both triplets as `VCPKG_OSX_DEPLOYMENT_TARGET`. When Apple stops patching
it, both rise to the next version, and every macOS package is built again.

**No package holds objects built with `/GL` or for link-time optimisation.** MSVC keeps binary
compatibility within a tools version except for objects built with `/GL`, which only the linker of
the same version can read. A port that puts such objects in a static library breaks the rule above
without any error, so review holds it. A port may use link-time optimisation inside a shared
library, whose objects are already linked. oneTBB does.

Background: [ADR-0308](../adr/project/0308-build-vcpkg-packages-are-keyed-by-compiler-version.md)

### oneTBB on macOS

The macOS triplets build static libraries, but both build the `tbb` port as a shared one. **A
process must hold one copy of oneTBB.** Its threads and the limit on them belong to the copy, and a
task started in one copy must not run in another.

- **A static oneTBB gives several copies on macOS.** OpenUSD's port builds shared libraries under
  every triplet, and about twenty of them link oneTBB, as hdMoya, moya and moya_osl do. On Linux
  the dynamic linker binds every library to the first copy loaded. macOS binds each library to
  the one its own link found, which depends on the order its libraries were linked in. oneTBB's
  build warns that a static build is not supported.
- **The triplet sets it for the one port**, by testing `PORT`, which vcpkg sets for each port it
  reads the triplet for. The ports that link oneTBB, which are `usd`, `openvdb` and `oidn`, keep the
  triplet's linkage. They find oneTBB through its CMake package, whose `TBB::tbb` target is the same
  for either kind.
- **A build finds it in vcpkg's install.** vcpkg names the library `@rpath/libtbb.12.20.dylib`, by
  the file's full version. CMake gives each program that links `TBB::tbb` a run path to vcpkg's
  `lib`, and vcpkg gives OpenUSD's libraries one to their own directory. No file is copied.
- **An install carries two libraries, side by side**: `libtbb.12.20.dylib`, under the name its
  users load, and `libtbbmalloc.2.dylib`, its allocator. oneTBB opens the allocator by that name
  from its own directory while running, so no library's imports name it. Without it oneTBB uses the
  system's allocator and reports nothing. A Debug build's are `libtbb_debug.12.20.dylib` and
  `libtbbmalloc_debug.2.dylib`. The numbers move with oneTBB's version.

### The Vulkan driver on macOS

macOS has no Vulkan driver of its own, so each app bundle carries KosmicKrisp and Vulkan's loader.
vcpkg's `vulkan-loader` gives the loader, and no vcpkg package gives the driver.

- **The driver is the build in LunarG's Vulkan SDK.** It is made to go inside a bundle: it loads
  only macOS's own libraries, and its name for the linker is relative to the run path. Homebrew's
  build, in `mesa`, loads others of Homebrew's by their full paths.
- **[scripts/portable/driver.sh](../../scripts/portable/driver.sh) fetches it** from the SDK's
  download, whose version and SHA-256 the script pins. The two change together, with the tag that
  `scripts/notices/KosmicKrisp.txt` names. A new version may link other code, whose notices go in
  the same file.
- **`V3D_VULKAN_DRIVER` names the library to the build.** Only the install rules read it, and
  `whole.sh` sets it when the driver has been fetched.

Background: [ADR-0305](../adr/rendering/0305-vulkan-kosmickrisp-is-the-driver-on-macos.md)

### The ICU overlay port

ICU's data holds every locale's formats, collations and conversions, and is about 30 MB. The
font library reads only the break rules, the character properties they read, the word
dictionaries and the normalization tables, and every app that draws text ships the data. The
tree therefore builds ICU through its own port, in [ports/icu/](../../ports/icu/), which both
[vcpkg-configuration.json](../../vcpkg-configuration.json) files name in `overlay-ports`.

- The port is vcpkg's own, from the baseline commit, with one change to its portfile. It
  downloads ICU's data sources beside the source archive and builds the data from them, filtered
  by [data-filter.json](../../ports/icu/data-filter.json). The source archive's prebuilt data is
  deleted, because ICU uses a prebuilt archive whatever filter it is given.
- The filter is additive: a category ICU's data build names is left out unless the filter
  includes it. Reading a new kind of ICU data, such as collation, means adding its category.
- When the baseline moves ICU to a new version, copy the new port over `ports/icu/`, apply the
  change again, and update the data archive's SHA512 from the release's `SHASUM512.txt`.

### The thorvg overlay port

thorvg replaces the global `operator new` and the unsized `operator delete` with its own
allocator. Where vcpkg links it statically, as on Linux, the replacement covers every program
that links the font library. Clang calls the sized `operator delete`, which thorvg does not
replace. AddressSanitizer then reports a mismatch on every allocation, and a replacement
`operator new` that returns null, as thorvg's can, breaks the standard's rule that it throws.

- The port in [ports/thorvg/](../../ports/thorvg/) is vcpkg's own, from the baseline commit,
  with one patch. [no-global-operator-new.patch](../../ports/thorvg/no-global-operator-new.patch)
  deletes the four replacements from thorvg's `tvgInitializer.cpp`. thorvg's allocator calls
  `std::malloc` and `std::free`, so nothing it allocates changes where its memory comes from.
- When the baseline moves thorvg to a new version, copy the new port over `ports/thorvg/`,
  add the patch to its `PATCHES` again, and remake the patch if the file has moved. Drop the
  port once thorvg no longer replaces the operators.

### The OpenUSD overlay port

The port in [ports/usd/](../../ports/usd/) is vcpkg's own, from the baseline commit, with three
changes.

**Hydra without OpenGL.** vcpkg's `imaging` feature builds OpenGL, and its `vulkan` feature builds
Storm's Vulkan back end, which needs OpenGL too. Nothing in the tree draws through OpenUSD, and
moya's render delegate needs only Hydra.

- `imaging` asks for OpenSubdiv with no features, and not for `opengl`. The portfile sets
  `PXR_ENABLE_GL_SUPPORT`, `PXR_ENABLE_METAL_SUPPORT` and `PXR_ENABLE_VULKAN_SUPPORT` off.
  OpenUSD then builds no GPU support at all: it skips Storm, `hdx`, `usdImagingGL`,
  `usdAppUtils` and usdrecord, and builds `hd`, `hdsi`, `usdImaging` and the rest of Hydra.
  The Flatpak's OpenUSD module sets the same options.
- The `vulkan` feature is deleted, with its hunks of `003-fix-dep.patch` and the portfile's removal
  of `vk_mem_alloc`.
- When the baseline moves OpenUSD to a new version and the new port is copied over `ports/usd/`,
  make these changes to it again.

**MaterialX without its shader generators.** vcpkg's `materialx` feature asks for MaterialX with its
GLSL generator and its renderer, which only Storm uses. They need OpenGL.

- The port's `materialx` feature asks for `materialx` with no features. It sets
  `PXR_ENABLE_MATERIALX_SUPPORT`, which builds `usdMtlx` and `hdMtlx`. Both need MaterialX's core
  and format libraries alone. The Flatpak's OpenUSD module sets the same option.
- `usdMtlx` is the plugin that opens a `.mtlx` file as a layer. It is copied beside each program
  with OpenUSD's other plugins.
- When the baseline moves OpenUSD to a new version, make the change to the new port again.

**A header Clang cannot build.** OpenUSD's `schemaRegistry.h` holds maps whose values own a
`unique_ptr` to `UsdPrimDefinition`, a type the header only declares, and looks them up in
inline functions.
libstdc++ 15 checks whether such a map's value can be default-constructed, which needs the
complete type. Clang then fails on any file that includes the header, so the Linux build with
Clang cannot build the editor's USD reader. MSVC and GCC accept it.

- One patch is added to vcpkg's.
  [fix-schema-registry-incomplete-type.patch](../../ports/usd/fix-schema-registry-incomplete-type.patch)
  moves the three lookups out of the class body into `schemaRegistry.cpp`, as OpenUSD's open pull
  request #4212 does for its development branch.
- When the baseline moves OpenUSD to a new version, add the patch to the new port's `PATCHES`
  again, and remake it if the header has changed. Drop the patch once OpenUSD's release holds the
  fix.

### The OpenVDB overlay port

vcpkg's port builds NanoVDB only behind a feature that depends on CUDA, though NanoVDB's headers
need none. moya reads grids through NanoVDB's headers on every device, and builds no CUDA.

- The port in [ports/openvdb/](../../ports/openvdb/) is vcpkg's own, from the baseline commit,
  with its features removed. It always builds NanoVDB, with CUDA off and its conversion from
  OpenVDB on, and builds none of OpenVDB's or NanoVDB's tools.
- **A static OpenVDB must name Blosc and zlib as its own dependencies.** The `FindOpenVDB.cmake`
  that vcpkg's port installs names them only for a shared library. The Linux triplet builds it
  static, and every program that links it then fails on blosc's symbols. The portfile edits that
  module so that a static `OpenVDB::openvdb` links `blosc_static` and `ZLIB::ZLIB`.
- When the baseline moves OpenVDB to a new version, copy the new port's patch and its other files
  over `ports/openvdb/`, and set the new version and hash in the portfile. Keep the edit for a
  static library. Change the Flatpak's
  module to the same archive. Drop the port once vcpkg's builds NanoVDB without CUDA.

### The HIP RT overlay port

vcpkg's registry holds no port for HIP RT. [ports/hiprt/](../../ports/hiprt/) builds it from the
commit of its release tag.

- **The port builds the host library alone.** It reaches the GPU through Orochi, which loads HIP's
  runtime while running, so it needs no ROCm to build. It is built to load its kernels from
  code objects beside it, never to compile them while running.
- **moya's HIP build compiles HIP RT's device code**, from the sources the port installs, with the
  ROCm that compiles moya's kernels. HIP RT's bitcode links only with code from the same
  compiler, so one ROCm for both is a property of the build. It compiles three things, as HIP
  RT's own scripts do, with fast math as they have it:
  - HIP RT's device code, as bitcode for each target, which moya's kernels link with.
  - The kernels that build HIP RT's hierarchies, as one code object for every target.
  - Orochi's sort, which those builders use, as one code object for every target.
- **The builders and the sort are loaded by name, from beside HIP RT's library**, and
  `v3d_moya_hip_libraries` copies all three beside an executable. The builders' file name holds a
  HIP version, which a port built without ROCm gives as `HIP_SDK_NOT_FOUND`. moya's build reads
  the name from the installed `hiprt.h`.
- **The port patches HIP RT's inverse of a moving frame.** HIP RT 3.2 moves a ray into a moving
  instance's space with the world's z where the instance's own is meant, wherever a frame's
  shear has a last column. The patch uses the instance's own z.
- **The port adds `hiprtSetHipRuntime(path)`**, which names the HIP runtime HIP RT loads. HIP RT
  otherwise looks under `HIP_PATH` and `ROCM_PATH` and then by name, and may find another runtime
  than the one moya runs on. HIP RT loads a runtime once in a process, as it makes its first
  context, so the call comes before that.
- **The package is in the manifest's `hip` feature**, which the top-level CMakeLists.txt asks
  for when `V3D_MOYA_HIP` is on. A build that borrows another's install with
  `VCPKG_MANIFEST_INSTALL` off installs the port into a root of its own and names it with
  `-Dhiprt_DIR=<root>/x64-windows/share/hiprt`.
- To update it, change the port's `version`, the commit and the archive's hash. Compare HIP RT's
  `scripts/bitcodes/compile.py` with the commands in `moya/libmoya/device/hip/CMakeLists.txt`,
  which repeat it. Change the Flatpak's module to the same commit, and check its options against the
  port's.

Background: [ADR-0271](../adr/offline/0271-offline-moyas-build-compiles-hip-rts-device-code.md)

### The OIDN and ISPC overlay ports

vcpkg's registry holds no port for OIDN or for ISPC, the compiler OIDN's CPU device is written
for.

- [ports/vcpkg-tool-ispc/](../../ports/vcpkg-tool-ispc/) installs ISPC's own release for Windows
  on x64, for Linux on x64 and arm64, and for macOS on arm64, as vcpkg's other tool ports
  install a tool's release. ISPC builds with its own LLVM, which no port provides. The port keeps
  the release's `bin`, `include` and `lib` folders under `tools/vcpkg-tool-ispc`, since the
  compiler finds its standard headers and, on Linux, its libraries beside its own folder.
- **ISPC's port installs the release's files unchanged.** vcpkg adds a run path to every program and
  shared library a port installs on macOS and Linux. On macOS that breaks the signature the release
  carries, and macOS kills the compiler as it starts. The compiler links only the system's
  libraries and needs no run path, so the port turns the edit off on both platforms. The port then
  runs `ispc --version`, and fails if the compiler does not start. Keep both when updating it.
- [ports/oidn/](../../ports/oidn/) builds OIDN from its release's source archive, which holds the
  trained weights that GitHub's archive of a tag leaves out. It builds the CPU device alone and
  the RT filter's weights, against the tree's oneTBB, with ISPC from the tool port. On arm64,
  Linux and Apple Silicon alike, ISPC compiles the CPU device for NEON. OIDN's Metal device is
  not built.
- **OIDN is linked as the triplet asks**, so it is shared on Windows and static on Linux and macOS.
  The Flatpak's module builds it shared. A shared OIDN is three libraries: `OpenImageDenoise`, the
  API that moya imports, `OpenImageDenoise_core`, which holds the 46 MB of trained weights, and
  `OpenImageDenoise_device_cpu`. moya, the editor and hdMoya then load one copy of the weights
  rather than each holding its own. A static OIDN links all three into each of them.
- **OIDN's core loads the CPU device from beside itself**, a file no import names, so vcpkg does not
  copy it. `v3d_moya_denoiser_libraries` copies it beside an executable or module that denoises,
  and `v3d_moya_cpu_libraries` calls it. It copies the API and the core too, since a build may take
  OIDN from an install of its own. `v3d_install_moya_denoiser` installs the device beside the apps.
- **The port's `hip` feature adds OIDN's HIP device**, which the manifest's `hip` feature asks
  for when `V3D_MOYA_HIP` is on. The device is a module that OIDN's core loads from beside itself.
  With the feature on, the core is therefore shared under a static triplet too, while the API and
  the CPU device stay static there. `v3d_moya_hip_libraries` copies the module beside an
  executable.
- **The port compiles the HIP device with the ROCm the build names.** The top-level
  CMakeLists.txt sets the environment variable `V3D_HIP_PATH` from the cache's `V3D_HIP_PATH`,
  or from `HIP_PATH`, and adds it to `VCPKG_KEEP_ENV_VARS`. vcpkg passes it to the port without
  tracking it, so a change of ROCm does not rebuild OIDN.
- **The port patches OIDN's HIP device to be optimised in every configuration.** Its debug build
  compiles the device's kernels without optimisation, and they then fail on the GPU.
- **The device reaches the HIP runtime moya's HIP library loaded**, by the runtime's file name,
  which holds HIP's major version. moya does not ask for the device on a runtime of another major
  version, such as a driver's HIP 6. The port installs `OpenImageDenoiseHip.cmake` beside OIDN's
  config, which gives the major version it was built against. moya's configure stops when the
  ROCm at `V3D_HIP_PATH` holds another. Remove `oidn` and install it again after such a change
  of ROCm.
- **The port's `cuda` feature adds OIDN's CUDA device**, which the manifest's `cuda` feature
  asks for when `V3D_MOYA_CUDA` is on. It is a module beside OIDN's core, as the HIP device is,
  and `v3d_moya_cuda_libraries` copies it beside an executable. nvcc from the toolkit at
  `V3D_CUDA_PATH` compiles it, passed to the port untracked as `V3D_HIP_PATH` is. The device
  reaches CUDA through the driver, so it needs no check of the toolkit's version. The port installs
  `OpenImageDenoiseCuda.cmake` beside OIDN's config, which names the module, and moya's configure
  stops when it is missing.
- **A build that borrows another's install** installs `oidn[hip]` or `oidn[cuda]` into a root
  of its own, as it does HIP RT. The install's environment sets `V3D_HIP_PATH` or
  `V3D_CUDA_PATH`, and names it in `VCPKG_KEEP_ENV_VARS`. The build names the root with
  `-DOpenImageDenoise_DIR=<root>/x64-windows/share/OpenImageDenoise`.
- To update either, change the port's `version` and the hashes of its archives. vcpkg prints the
  hash it found when one does not match. Change the Flatpak's two modules to the same archives.

Background: [ADR-0273](../adr/offline/0273-offline-oidns-hip-device-is-built-by-its-port.md),
[ADR-0021](../adr/engine/0021-audio-use-sdl3-mixer.md),
[ADR-0091](../adr/engine/0091-platform-sdl3-replaces-sdl2.md),
[ADR-0053](../adr/rendering/0053-memory-optional-vma-suballocation.md)

### The OptiX overlay port

vcpkg's registry holds no port for OptiX. [ports/optix/](../../ports/optix/) installs its headers
from NVIDIA's `NVIDIA/optix-dev` repository, at the commit of a release tag.

- **The port installs headers alone.** OptiX itself is in NVIDIA's driver, which a program loads
  while running, so nothing is built or linked.
- **The headers are never committed to the tree.** NVIDIA's licence allows them to be
  distributed in binary form only, and forbids use that would put them under an open-source
  licence such as this repository's. Whoever distributes a built CUDA library must bind its
  recipients to terms consistent with NVIDIA's.
- **The headers are installed under `include/optix`**, so that only a target that links
  `optix::headers`, or a compile given `optix_INCLUDE_DIR`, sees them.
- **The package is in the manifest's `cuda` feature**, which the top-level CMakeLists.txt asks
  for when `V3D_MOYA_CUDA` is on. A build that borrows another's install with
  `VCPKG_MANIFEST_INSTALL` off installs the port into a root of its own and names it with
  `-Doptix_DIR=<root>/x64-windows/share/optix`.
- To update it, change the port's `version`, the commit and the archive's hash. A new OptiX may
  need a newer driver than the last, which its release notes name.

Background:
[ADR-0274](../adr/offline/0274-offline-cuda-kernels-are-compiled-ahead-of-time-by-nvcc.md)

### The OSL overlay port

vcpkg's registry holds no port for Open Shading Language.
[ports/openshadinglanguage/](../../ports/openshadinglanguage/) builds it from the archive of a
release tag, over vcpkg's LLVM and OpenImageIO.

- **The package is in the manifest's `osl` feature**, which the top-level CMakeLists.txt asks
  for when `V3D_MOYA_OSL` is on. It is off by default. A build without it installs no LLVM, and
  builds and links nothing of OSL's.
- **LLVM is the largest package in the tree.** A cold install of the feature builds LLVM for
  about two hours on Windows, with a build tree of about 141 GB, and installs about 23 GB. Its
  archive in the binary cache is about 3.9 GB. A machine short of space gives vcpkg's build
  trees, packages and downloads to another disk through `VCPKG_INSTALL_OPTIONS`, as
  [Build.md](Build.md#configure-and-build) shows.
- **LLVM is built with the target of the processor OSL runs on**, x86 on x64 and AArch64 on
  arm64, since OSL compiles each group for the machine it shades on. NVPTX is added for OptiX
  everywhere but macOS, which has no CUDA.
- **OSL links LLVM into its own DLLs.** vcpkg builds LLVM static, so `oslexec` and `oslcomp`
  hold all of it, with Clang's libraries, which `oslc` preprocesses with. Nothing else links
  LLVM, and a release ships OSL's DLLs alone.
- **OSL is built without a texture system of its own**, with `OSL_NO_DEFAULT_TEXTURESYSTEM`.
  `moya_osl` makes each shading system with one of OpenImageIO's.
- **The port builds no tests, plugins, Python bindings, osltoy or documents.** It installs the
  shading system's libraries, `oslc` and `oslinfo` among vcpkg's tools, and the standard headers
  and example shaders under `share/OSL/shaders`.
- **Flex and Bison** come from `vcpkg_find_acquire_program`, which downloads winflexbison on
  Windows and takes the system's elsewhere. A Linux machine that builds the port needs `flex`
  and `bison` installed. macOS's own Bison is too old for OSL, so a Mac needs Homebrew's
  `bison` and `flex` first on the path.
- **OSL's operations are compiled to LLVM bitcode in every build**, with `USE_LLVM_BITCODE`, on
  every platform. OSL inlines them into each group it compiles, for the CPU as for OptiX, so the
  CPU's OSL is the same build in every tree. The bitcode is compiled by LLVM's own `clang++`,
  `llvm-as` and `llvm-link`, which the port names among vcpkg's tools. OSL embeds it in its
  libraries with scripts of its own, run by a Python that `vcpkg_find_acquire_program` gives the
  port.
- **The port's `optix` feature** builds OSL's OptiX support, which compiles a group to PTX, with
  nvcc from the toolkit at `V3D_CUDA_PATH`, passed to the port untracked as OIDN's CUDA device
  takes it. The manifest's `osl-cuda` feature asks for it, and the top-level CMakeLists.txt asks
  for that when `V3D_MOYA_OSL` and `V3D_MOYA_CUDA` are both on.
- **The port's `batched` feature** builds batched execution, as modules for 8 points with AVX2
  and 16 with AVX-512 that the shading system loads while running. No manifest feature asks for
  it.

The port carries these changes to OSL's build:

- **Each configuration is given its own `llvm-config`**, the Release one under `tools/llvm` and
  the Debug one under `debug/tools/llvm`. OSL finds LLVM's libraries through it, and a Debug
  build that finds the Release one links Release LLVM and fails on `_ITERATOR_DEBUG_LEVEL`.
- **The standard shaders are compiled in Release alone.** `oslc` compiles them while OSL
  builds, and runs only with vcpkg's `bin` on its path, which vcpkg gives a Release build. The
  shaders are the same in either configuration.
- **`OSLConfig.cmake` finds its prefix two directories above itself**, where vcpkg moves it, not
  the three OSL computes for `lib/cmake/OSL`.
- **A patch gives the optimiser's services the shading system's texture system.** OSL's
  `RuntimeOptimizer` holds services of its own made with none. Built without a default texture
  system, a Release OSL prints "RendererServices was not passed a working TextureSystem" for
  every group it optimises, and a Debug OSL stops there.
- **OSL parses its bitcode whole**, with `OSL_FORCE_BITCODE_PARSE`. Read lazily, OSL erases what
  a group does not use and then reads the rest, and LLVM 23's reader then gives a GUID to a value
  at the address of one erased. A Debug LLVM stops on its assertion there.
- **OSL's choice of Python bindings is pybind11.** With Python found, OSL otherwise picks
  nanobind, and then requires Python's development files for bindings the port does not build.
- **The port names the robin-map vcpkg installs**, and turns off OSL's download of its own, and
  its search for partio and Qt.

To update OSL, change the port's `version-string` and the archive's hash, which vcpkg prints
when it does not match. Then check each change above against the new release:

- whether `FindLLVM.cmake` still takes `LLVM_CONFIG`, and the LLVM versions OSL accepts, which
  bound the LLVM a new baseline may bring;
- whether the shaders still need `oslc` to run while building;
- whether `Config.cmake.in` still computes its prefix three directories up;
- whether `RuntimeOptimizer` still makes its `RendererServices` with no texture system, and
  whether the patch still applies;
- what `OSL_USE_OPTIX` needs on Windows, and whether it still needs `USE_LLVM_BITCODE`;
- whether a Debug build still stops in LLVM's reader without `OSL_FORCE_BITCODE_PARSE`, and
  whether `OSL_llvm_macros.cmake` and `cuda_macros.cmake` still look for LLVM's tools by the
  variables the port sets;
- the options the port turns off, against OSL's top-level `CMakeLists.txt`.

Change the Flatpak's module to the same archive, and check its options against the port's. Then
build moya's OSL suite, `v3dtest_moya_osl`, in a tree with `V3D_MOYA_OSL` on.

Background:
[ADR-0284](../adr/offline/0284-offline-osl-comes-from-an-overlay-port-off-by-default.md),
[ADR-0293](../adr/offline/0293-offline-osl-is-built-with-its-operations-as-bitcode.md)

## The Vulkan SDK

The [Vulkan SDK](https://vulkan.lunarg.com/) is installed separately, not through vcpkg. Its
installer sets `VULKAN_SDK`, and the build uses that variable to find it.

**Building this repository needs the SDK.** Two parts of the configure use it:

- `find_package(Vulkan)` runs when the selected libraries include `render`. A build of this
  repository selects every library, so it always runs.
- `glslc`, the SDK's shader compiler, compiles shaders at build time. `v3d_add_shader` looks for
  it on its first call and stops the configure if it is missing. `api/render`, the render device
  tests and voxel call it.

A project in another repository needs the SDK only if the api libraries it selects include
`render`, directly or through `engine` or `ui`. See
[UsingTheApi.md](../api/UsingTheApi.md#selecting-libraries).

The SDK also provides the Khronos validation layer, which the renderer turns on when it is
installed. [Testing.md](Testing.md#verifying-a-rendering-change) explains how to use it.

## ROCm

ROCm compiles moya's HIP kernels, and its HIP runtime runs them in a build tree. It is needed
only with `V3D_MOYA_HIP` on, and is installed separately, not through vcpkg.

**The ROCm is 10.2, from AMD's Python wheels.** The HIP SDK's installer ships an older clang,
which MSVC's standard library refuses. Install it into a virtual environment, with no admin
rights:

```
python -m venv rocm
rocm\Scripts\pip install --index-url https://stable.repo.amd.com/rocm/whl-next/ "rocm[devel]==10.2.0"
rocm\Scripts\rocm-sdk path --root
```

The last command names the ROCm, the directory `rocm\Lib\site-packages\_rocm_sdk_devel`. The
devel wheel holds its files packed, and that command unpacks them the first time it runs, so the
directory is empty of the compiler until it has. It may then be copied out of the environment and
used without Python. Its clang is under `lib\llvm\bin`, and its HIP runtime,
`amdhip64_7.dll`, under `bin`. Configure with `-DV3D_HIP_PATH=<that directory>`, or set
`HIP_PATH` to it. The HIP SDK's installer sets `HIP_PATH` to its own directory, which the
configure refuses.

On Linux the same wheels install with `pip`, and `rocm-sdk path --root` names and unpacks the
ROCm in the same way.

Each CI job that compiles for HIP installs them on every run.
[hip.yml](../../.github/workflows/hip.yml), packages.yml, ctest.yml and `scripts/portable/build.sh`
each name the version, and it is moved in all of them and here at once.

**The Flatpak's manifest names it too**, as the address and SHA-256 of two wheels,
`rocm_sdk_core` and `rocm_sdk_devel`. flatpak-builder has no network while it builds, so it
unpacks the wheels itself, and takes from them only what compiles HIP. A test in
`scripts/tests/flatpak.test.ts` fails when its version is not hip.yml's. A new ROCm may add a
library to those HIP's runtime links, which the module `hip-runtime` then has to carry with its
notice, as [Releasing.md](Releasing.md#amds-hip-runtime-in-the-flatpak) describes.

## The CUDA toolkit

The CUDA toolkit's nvcc compiles moya's OptiX programs. It is needed only with `V3D_MOYA_CUDA`
on, and is installed separately, not through vcpkg. Nothing of it ships with moya: the CUDA
library reaches the GPU through NVIDIA's driver.

**The toolkit is CUDA 13.5.0, from NVIDIA's redistributable archives.** They unpack with no admin
rights and no driver, and nvcc runs on a machine with no NVIDIA GPU. The release's manifest,
[redistrib_13.5.0.json](https://developer.download.nvidia.com/compute/cuda/redist/redistrib_13.5.0.json),
names an archive and its sha256 for each component and platform. The build needs five components:
`cuda_nvcc`, `cuda_cudart`, `cuda_crt`, `libnvvm` and `cccl`.

1. For each component, download the archive the manifest gives for `windows-x86_64` or
   `linux-x86_64`, and check its sha256.
2. Unpack every archive into one directory, without the archive's own top folder:
   `tar -xf <archive> -C <directory> --strip-components=1`. On Windows, run the system's
   `tar.exe`, since Git's reads a drive letter as a remote host.
3. On Linux, link `lib64` to `lib` in the directory: `ln -s lib <directory>/lib64`. nvcc links
   from `lib64`, which NVIDIA's installer makes and the archives lack.
4. Configure with `-DV3D_CUDA_PATH=<directory>`, or set `CUDA_PATH` to it. The directory holds
   `bin/nvcc`.

NVIDIA's installer sets `CUDA_PATH` to its own toolkit, which serves as well when its nvcc accepts
the build's compiler. NVIDIA's Python wheels do not serve on Linux. They hold no
`lib/stubs/libcuda.so`, which OIDN's CUDA device links against, and no unversioned
`libcudart.so`.

On Linux, nvcc takes Clang as its host compiler.
[cuda.yml](../../.github/workflows/cuda.yml) installs the toolkit this way on each run, as
build.sh's `cuda` stage does. They name the same release and components in `CUDA_RELEASE` and
`CUDA_COMPONENTS`, which are moved with the release above.

**nvcc accepts only the host compilers its release names.** On Windows that is MSVC, and an
update of Visual Studio can bring an MSVC that nvcc does not yet accept. The configure compiles a
probe with nvcc, and stops with nvcc's reason when it fails.

## Blender's libraries

moya's add-on for Blender builds its module against the libraries a Blender release ships, so
that it loads in that release. It is needed only with `V3D_BLENDER_LIBRARIES` set, and only on
Windows.

**The release is Blender 5.3.0.** Its OpenUSD is 26.08, built as one library, `usd_ms`, in the
namespace `pxrBlender_v26_08__pxrReserved__`, with Python. Its TBB is 2022.3, its MaterialX
1.39.4 and its OpenVDB 13.0, where the tree's are TBB 2023.2, MaterialX 1.39.5 and OpenVDB 12.0.
Blender's own libraries load from its `blender.shared` directory.

**The libraries are Blender's `lib-windows_x64` repository at the release's tag**, `v5.3.0`, whose
files are served through Git LFS. The build reads `usd/`, `tbb/`, and `python/313/`'s `include/`
and `libs/`, about 614 MB. Fetch only those:

```
git clone --filter=blob:none --no-checkout --depth 1 --branch v5.3.0 https://projects.blender.org/blender/lib-windows_x64.git <directory>
git -C <directory> sparse-checkout set --no-cone /usd/ /tbb/ /python/313/include/ /python/313/libs/
git -C <directory> checkout v5.3.0
```

From Git Bash, set `MSYS_NO_PATHCONV=1` first, since it turns each pattern into a Windows path.
Configure with `-DV3D_BLENDER_LIBRARIES=<directory>`, or with the `blender` preset and the
environment variable of that name. The suite's Blender case also needs the release's Blender, as
`V3D_BLENDER`. [blender.yml](../../.github/workflows/blender.yml) fetches both on each run, and
names the release in `BLENDER_VERSION`, which moves with the release above.

**A new release is a new build of the add-on.** Its OpenUSD's namespace names its version, and
the module links its Python, so a module built for one release loads in no other.

## FMOD Studio

FMOD Studio backs `api/audio`'s event interface. It is optional, and the tree builds without it:
CI does, and so does any machine without the SDK. Without it, an app that plays events gets the
null backend, which plays nothing.

**The SDK is never committed and never downloaded by the build.** Its licence forbids
redistributing it, and its downloads need an account on fmod.com. To build the FMOD backend:

1. Install the FMOD Studio API for Windows. It installs to
   `C:/Program Files (x86)/FMOD SoundSystem/FMOD Studio API Windows` by default.
2. Configure with `-DV3D_FMOD_ROOT=<that directory>`. The configure stops if the directory holds
   no `api/studio/inc/fmod_studio.hpp`.
3. An executable that plays events needs `fmod.dll` and `fmodstudio.dll` beside it at run time.
   `v3dlib_audio` delay-loads FMOD, so an executable without them still starts, and `events()`
   returns the null backend. The audio test suite copies them. An app that plays events copies
   them itself, from `$<TARGET_FILE:v3d_fmod_core>` and `$<TARGET_FILE:v3d_fmod_studio>`.

Setting `V3D_FMOD_ROOT` back to empty builds the null backend alone again.

With the SDK configured, the audio suite plays an event from the example banks the SDK ships.
CI has no SDK, so that case never runs there.

## TypeScript tooling from npm

The tree's TypeScript runs on Node 24 or later, which erases the types and checks none of them.
That covers the review gates in `scripts/`, the fixture and asset generators, and the editor's
scripts. The type checker, the linter and the formatter come from npm through
[package.json](../../package.json):

```
npm ci              # install exactly what package-lock.json names
npm run typecheck   # check every TypeScript file in the tree
npm run lint        # lint it, and npm run format to lay it out (Linting.md)
npm test            # the review gates' own tests
```

The rules for `package.json`:

- **It holds development dependencies only.** No gate or generator imports a package, so either
  runs with `node <file>.ts` and no install. A package that a gate would import at run time is
  not added.
- **A test may import one.** A TypeScript file under a `tests` directory runs where the tree is
  built and its suites run, after `npm ci`. A fixture generator in a tests directory's `data`
  is a generator, not a test. The Khronos glTF validator, `gltf-validator`, is imported this
  way, and since it ships no declarations, `api/interchange/tests/gltf-validator.d.ts` declares
  what the test uses of it.
- **Every version is exact,** and [package-lock.json](../../package-lock.json) is committed.
  [.npmrc](../../.npmrc) saves exact versions and never runs a package's install scripts.
- **Every locked package comes from the npm registry** with an integrity hash.
- **CI installs with `npm ci`** and type-checks in
  [review-gates.yml](../../.github/workflows/review-gates.yml), next to the gates. ctest.yml
  installs with it too, for the tests that import a package.

`scripts/npm.ts` checks these rules, and that no TypeScript file but a test imports a package
at run time. An `import type` statement is erased before the file runs, so it may name a
package.

Two projects divide the files. [tsconfig.json](../../tsconfig.json) at the root checks every
`.ts` file that runs on Node, with Node's declarations. It names the directories it leaves out
rather than the ones it reads, so a new generator is checked without being listed.
[vertical3d/data/scripts/tsconfig.json](../../vertical3d/data/scripts/tsconfig.json) checks the
editor's scripts against `editor.d.ts`, with no Node declarations, because the editor runs them
on QuickJS. Both extend [tsconfig.base.json](../../tsconfig.base.json), which holds the strict
options and allows only syntax that can be erased.

To update a tool, run `npm install --save-dev <package>@<version>` with a version released at
least two weeks earlier. Then run `npm run typecheck` and `npm run lint` and commit `package.json`
with the lockfile. `oxlint-tsgolint` is built for one TypeScript version, so it moves with
`typescript`. An update to oxfmt is followed by `npm run format`, in the same commit.

Background:
[ADR-0158](../adr/project/0158-tooling-typescript-is-type-checked-through-a-package-json.md),
[ADR-0311](../adr/project/0311-tooling-a-test-may-import-a-development-dependency.md)

## Setting up vcpkg

`vendor/vcpkg/` is listed in `.gitignore`, so a clone of this repository does not include
vcpkg. Clone and bootstrap it once:

```
git clone https://github.com/Microsoft/vcpkg.git vendor/vcpkg
.\vendor\vcpkg\bootstrap-vcpkg.bat
```

For Visual Studio's CMake integration, also run:

```
.\vendor\vcpkg\vcpkg.exe integrate install
```

You do not need to run `vcpkg install` yourself. The first configure installs the manifest's
packages into the build directory. A `vcpkg install` run from the repository root installs a
second copy into `vcpkg_installed/` at the root, which the build does not use.

The baseline is a commit of microsoft/vcpkg, read from your clone's history, so the clone has
to hold it. A clone older than the baseline fails to find it: `git -C vendor/vcpkg pull`, then
configure again.

CI does not use `vendor/vcpkg` or the runner image's vcpkg. Each job checks out the baseline
commit alone, at depth one, bootstraps it, and installs from that.

## Third-party notices

A release shows a licence for everything it ships, in one notices file.
[scripts/notices.ts](../../scripts/notices.ts) writes it with `--out <file>`, and holds:

1. the project's [LICENSE](../../LICENSE);
2. each font family's licence from `data/fonts/`;
3. the notice of each third-party data table the tree carries in its source, from the file
   `DATA` in `notices.ts` names for it;
4. the copyright file of each vcpkg package that ships code. Where a licence asks a release to
   say where the source is, as the MPL does, `SOURCES` in `notices.ts` gives it and the notice
   starts with it;
5. when the install holds moya's HIP back end, the notices in `scripts/notices/` of what is
   compiled into it: ROCm's device libraries, HIP, Clang's wrapper headers, Orochi and HIPEW;
6. when the install holds KosmicKrisp, its notice, `scripts/notices/KosmicKrisp.txt`.

On macOS each app bundle holds a notices file of its own.

The Flatpak has no notices file. flatpak-builder installs each module's licences under
`share/licenses/`, and the manifest names those of the data tables, of the HIP back end and of AMD's
HIP runtime.
`HIP_RUNTIME` in `notices.ts` gives each library of that runtime with its notices, which are in
`scripts/notices/hip-runtime/`.

Without `--out` the script is a check, and CI runs it on the Debug build's install. It fails
when:

- **a package installs code and has no copyright file.** A package that installs files only
  under `share/` ships no code: vcpkg's build helpers and meta-packages are such packages.
- **a notice of the HIP back end or the Vulkan driver is missing.** `HIP_BACK_END` and
  `VULKAN_DRIVER` in `notices.ts` name them.
- **an install holds the HIP back end and no `hiprt` package is found.**
- **a data table's notice is missing.** Each entry in `DATA` names a notice file, which has to
  be in the tree. The CIE's tables in `moya/libmoya/kernel/spectrum/` are the only entry.
  [Spectra.md](../offline/Spectra.md#the-cies-tables) says why they are kept apart.
- **a font has no licence.** A font's licence is the `<Family>-OFL.txt` file beside it whose
  family its name starts with. `Inter-OFL.txt` covers `Inter-Regular.ttf`. When two families
  match, the longer one wins.

The demos' own assets are the project's work, under its licence.
[Demos.md](../Demos.md#where-the-demo-assets-come-from) lists them.

## The Flatpak's packages

The Flatpak does not use vcpkg. Its manifest,
[flatpak/com.farrcraft.Vertical3D.yml](../../flatpak/com.farrcraft.Vertical3D.yml), takes each
package from one of two places:

- **the Freedesktop runtime**, for a package it holds at a version the tree accepts. The
  manifest's first comment lists them;
- **a module of the manifest** for every other package, pinned by URL and SHA-256 to the version
  vcpkg's baseline builds.

A package the runtime supplies is installed as its own project installs it, not as vcpkg does.
[cmake/v3dDependencies.cmake](../../cmake/v3dDependencies.cmake) finds SQLite, libjpeg and
quickjs-ng both ways, and gives each the target name vcpkg's config package uses, so the link
lines are the same in both builds.

The thorvg, OpenUSD, OSL, HIP RT and OIDN modules apply the patches in `ports/` by path, so a remade
patch applies to both builds.

Background:
[ADR-0182](../adr/project/0182-releases-the-flatpak-takes-the-runtimes-libraries-and-builds-the-rest.md)

## Adding a package

From a developer command prompt:

```
.\vendor\vcpkg\vcpkg.exe add port libpng
```

The package is installed at the next configure. Then:

1. Add the `find_package` call to [cmake/v3dDependencies.cmake](../../cmake/v3dDependencies.cmake),
   inside `v3d_find_packages` if the package needs anything other than a plain
   `find_package(<name> REQUIRED)`.
2. Link it from the api library that uses it, PUBLIC or PRIVATE as
   [Build.md](Build.md#linking-rules) describes.
3. Add it to that library's `PACKAGES` list in
   [cmake/v3dApiLibraries.cmake](../../cmake/v3dApiLibraries.cmake). If the package provides an
   imported target, add the target to `V3D_PACKAGE_TARGETS` as well. The configure fails if the
   manifest and the link lines disagree.
4. Add the port to [examples/starter/vcpkg.json](../../examples/starter/vcpkg.json). That file is
   kept identical to the root one.
5. Add it to the Flatpak, from the runtime or as a module, as
   [The Flatpak's packages](#the-flatpaks-packages) describes. If the runtime supplies it, check
   that `find_package` finds the runtime's install. flatpak.yml builds the Flatpak on a pull
   request with the label `long-checks`, so a package it cannot find fails there. Add the label.

### Adding a boost library

The manifest lists one `boost-*` port per boost library, so a boost header with no port in the
manifest does not compile. To include `<boost/signals2.hpp>`, add `boost-signals2` to
[vcpkg.json](../../vcpkg.json) and to
[examples/starter/vcpkg.json](../../examples/starter/vcpkg.json).

A compiled boost library needs one more step. Add it to the `COMPONENTS` list of the
`find_package(Boost ...)` call in [cmake/v3dDependencies.cmake](../../cmake/v3dDependencies.cmake).
That creates the `Boost::<component>` target that `target_link_libraries` can name. All the
components are found in that one call.

A header-only boost library needs no component. Every api library links `Boost::headers`, which
carries the include directory for all of boost.

Boost is resolved in config mode, using the `BoostConfig.cmake` that vcpkg installs. FindBoost's
input variables, such as `Boost_USE_STATIC_LIBS`, have no effect. The `x64-windows` triplet
builds boost as shared libraries.

## Updating versions

To move every package to newer versions, update the baseline and configure again:

```
.\vendor\vcpkg\vcpkg.exe x-update-baseline
```

**The baseline is the `builtin-baseline` in [vcpkg.json](../../vcpkg.json).** It names a commit
of the microsoft/vcpkg repository, which vcpkg reads from your clone's history, not from the
ports checked out in `vendor/vcpkg`. A port that the baseline commit does not contain fails with
"the baseline does not contain an entry for port X", even when `vendor/vcpkg/ports/X` exists.
[vcpkg-configuration.json](../../vcpkg-configuration.json) names no default registry, because
one there would replace the builtin baseline.

Copy the new baseline into [examples/starter/vcpkg.json](../../examples/starter/vcpkg.json) as
well.

A new baseline usually reinstalls most packages, including boost. See [Build.md](Build.md#traps)
for the cost.

**Dependabot opens pull requests for these updates**, as
[.github/dependabot.yml](../../.github/dependabot.yml) configures. Each waits until a release is
seven days old.

- the vcpkg baseline, weekly. One pull request moves it in `vcpkg.json` and in
  `examples/starter/vcpkg.json` together;
- the GitHub actions the workflows use, weekly and in one group. It moves each pinned sha and the
  release in its comment together;
- the development container's base image in `.devcontainer/Dockerfile`, monthly.

Each pull request runs CI like any other, so an update that breaks the build is found there.

**A new baseline moves the Flatpak's modules too.** Dependabot's pull request changes only the
vcpkg files. Before it merges, update the URL and SHA-256 of each module whose package the
baseline moved, in the same pull request. Nothing checks that the versions match.
