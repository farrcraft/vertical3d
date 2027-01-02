# Devices

This page is for anyone changing how moya holds memory or runs kernel code. A device
is a processor moya renders on: the CPU, an AMD GPU through HIP, or an NVIDIA GPU through CUDA
and OptiX.
The device layer is host code, in `moya/libmoya/device/` and the namespace `v3d::moya::device`.
The GPU's host classes are in `device/gpu/` and `v3d::moya::device::gpu`.
[Kernel.md](Kernel.md) covers the kernel code a device runs.

## Memory

- **`Device` allocates, uploads and downloads.** `allocate(bytes)` returns a `Buffer` whose
  contents are undefined until something writes them. `upload` copies from host memory into the
  start of a buffer, and `download` copies out of it. A copy larger than its buffer throws
  `std::out_of_range`.
- **A `Buffer` belongs to the device that allocated it.** `address()` is where kernel code finds
  it, on that device. On a GPU the host cannot read through it.
- **Every buffer is aligned to `Buffer::kAlignment`, 64 bytes.** That is enough for any type
  kernel code reads, such as the hierarchy's 32-byte aligned nodes.
- **Kernel code sees a buffer as a `kernel::Array<T>`**: a pointer and a 32-bit count, which owns
  nothing and checks no index. `device::view<T>(buffer)` makes one, holding as many whole values
  as fit. A buffer of more values than a 32-bit index reaches throws `std::out_of_range`, and one
  whose address is not aligned throws `std::invalid_argument`. A type aligned more than a buffer
  does not compile.

## How host code reaches a device

Host code holds a `Device` and names no device of its own. What differs between devices stays
inside each one, behind these calls beside memory.

- **`traversal(prototypes, assembly)` builds the device's traversal** of an `accel::Assembly`,
  and `bruteForce(world)` its brute-force traversal of triangles placed in its memory. Each gives
  a `device::Traversal`, which host code holds and never looks inside. The CPU's is moya's
  hierarchy in its eight-wide layout, and a GPU's is the one its ray tracing library builds. A
  device's work takes only a traversal that device built. `traversal(prototypes, assembly,
  earlier)` builds the same traversal, keeping what it may of the one built before an edit. A
  render session passes it at each version after the first.
- **`building()` says what the traversals built from then on are for**: tracing fast, or building
  and updating fast. A session that takes edits asks for updating, and `render()` for tracing. Only
  the CUDA device builds differently for each. The CPU and the HIP device ignore it.
- **`work()` makes the work that runs kernel code**, a `device::Work`. `paths()` runs a pass of
  the integrator, `hits()` the hit view and `trace()` a list of rays. `resolve()` writes a
  picture of a film into the device's memory. Each runs once for a whole image, never per pixel.
  The CPU runs a pass as one launch of the fused path, and a GPU as a loop of kernels over queues
  of paths.
- **`denoising()` names the OIDN device that reads the device's memory**: OIDN's CPU device for
  the CPU, and its HIP or CUDA device, on the same GPU, for a GPU. The denoiser filters the
  pictures `resolve()` wrote there, as [Output.md](Output.md#denoised-channels) says.
- **`ready()` says whether the device can run kernel code**, or why not. Host code asks before a
  call, so a device that cannot run is found before anything is written to the film.
- **The work makes the device's texture access** from a `texture::Textures`: its catalog, in the
  device's memory, and the cache it reads tiles through.
- **A counted render** asks the work to `count()` the image's pixels, and `counts()` gives the
  rays traced and the shares of time a device measured. A device that runs a pass as one kernel
  gives the shares of traversal and the rest on every thread. One that runs a pass as kernels in
  turn gives each kernel's share.
- **Each device's parameter types and entry points are its own.** Host code never builds them.
- **Host work runs on the CPU**, whichever device renders: gathering geometry, building the
  hierarchies and the light tree, and displacing geometry. `host()` gives the `CpuDevice` that
  runs it, which is the device itself when the CPU renders. Host work that runs kernel code reads
  textures through `device::cpuTextures()`, the CPU's texture access.
- **`paths()` takes the scene's groups of OSL shaders**, which the CPU's texture access runs. A
  render gives them only when the device is its own host, and a GPU's work runs none of them. The
  CUDA device runs groups compiled for OptiX instead, and the HIP device runs none, so it renders
  a material whose surface is an OSL shader diffuse, as
  [Osl.md](Osl.md#making-and-running-a-group) says. Each build on a GPU names the materials whose
  OSL it left out, in its `withoutOsl` and in the log. The groups read textures through the CPU's
  access, so a render makes them after the textures.

Background: [ADR-0266](../adr/offline/0266-offline-each-device-brings-its-traversal-textures-and-schedule.md)

## Choosing a device

A render asks for a kind of device, `device::Kind`: `Cpu`, or `Gpu` for whichever GPU back end
the build and the machine have. `kindNamed()` reads the names `cpu` and `gpu`, which the scene's
options' `device` holds, and `nameOf()` gives them back.

- **`device::Devices` holds the devices of a process.** The CPU is always present, and runs host
  work for every device. `chosen(kind)` gives the device that renders what asks for a kind.
- **The GPU is opened the first time a render asks for it**, through its back end's library beside
  the running executable, and kept. A GPU that does not open is tried once. Every request for the
  GPU then gives the CPU, and `unopened()` says why.
- **`device::Choosing` says how the GPU is chosen**: the name of the GPU chosen, empty for none,
  and the library of each back end, absent for a back end the build lacks. `Choosing::machine()`
  takes the name from `MOYA_GPU` and the library of each back end the build has from beside the
  running executable. `Devices()` chooses as the machine does, and a test gives its own.
- **moya.exe renders each frame on the device its `--device` names**, or else on the one the
  frame's options name. The log names the device each frame renders on, and the first frame that
  asked for a GPU that did not open logs why.
- **The editor's render settings name the device** of the render view and the rendered views.
  The delegate holds a `Devices`, and settings that name another device end its session and start
  one on that device. Its status names the device and, when the GPU did not open, why.
- **A build without a GPU back end has no library of it.** A render asked of that back end's GPU
  renders on the CPU there, and says that the build has no such back end. A build copies the
  library of each back end it has beside moya.exe, the editor and the suites that render, with
  what the library loads. A build with both copies both.
- **A scene names only `cpu` or `gpu`, never a GPU back end.** Which back end, and which of its
  GPUs, opens for `gpu` is chosen on the machine, so a scene renders on any machine's GPU without
  an edit.
- **moya.exe's `--gpu` chooses the GPU**, as a back end, `cuda` or `hip`, with an optional index
  among that back end's GPUs after a colon, such as `cuda:1`. `gpuNamed()` reads the name, and
  moya.exe refuses one it does not read. The environment variable
  `MOYA_GPU` takes the same form, and is read by every host, the editor and a Hydra host
  included. `--gpu` wins over `MOYA_GPU`.
- **With no choice made, the first GPU of the first back end that opens renders**, trying CUDA
  and then HIP, and only those the build has. When none opens, `unopened()` gives each back end's
  reason. A chosen GPU that does not open renders on the CPU, and `unopened()` says why. No other
  GPU is tried in its place. A name that is not a GPU is a chosen GPU that does not open.
- **A back end opens the GPU of the index chosen** among the GPUs its runtime finds, and denoises
  on OIDN's device of that index. An index past the last GPU does not open. The HIP runtime acts
  on a thread's own GPU, so the HIP library makes its GPU the calling thread's in each call.
- **The log names the back end and the GPU** of each frame rendered on a GPU, since the scene
  does not say which rendered it.

Background: [ADR-0276](../adr/offline/0276-offline-a-scene-asks-for-a-gpu-the-machine-picks-which.md)

## Launching kernel code

A launch belongs to each device's own class, not to `Device`, because each device starts kernel
code its own way. The CPU calls a function directly, and a GPU starts an entry point it compiled.

`CpuDevice::launch(width, height, params, function)` runs a kernel function once for each pixel
of an image, and returns when every pixel has run. The function is a
`kernel::Function<Params>`: it takes the parameters, which it only reads, and the
`kernel::Item` it is run for, which holds the pixel's x and y from the upper left.

**A pixel's result depends only on its own inputs.** A kernel function writes only what is its
own pixel's, such as its slot in an output array. Pixels run in any order and on any thread, so
nothing else is safe, and a picture is then the same whatever order tiles finish in and however
many threads run them.

## A launch that stops

`CpuDevice::launch(width, height, params, function, stop)` runs a kernel function as a launch
does, and asks `stop` before each tile starts. Once `stop` has answered true, no tile starts, and
the launch returns when the tiles already running end. It gives whether every pixel ran. `stop`
is asked from any of the device's threads, and from several at once. A render session stops a
pass this way for an edit, as [Interactive.md](Interactive.md#stopping-and-resuming) says.

## The CPU device

- **Memory** is host memory.
- **A launch runs in tiles** of 32 by 32 pixels, smaller at the right and bottom edges. One
  thread runs a tile's pixels one after another, row by row.
- **Threads come from oneTBB.** Each `CpuDevice` has a TBB arena. It runs on at most the threads
  its constructor names, or on as many as TBB gives the process when it names 0. A host that
  limits TBB's threads, as a Hydra host may and moya.exe's `--threads` does, limits moya's too.
- **TBB is behind `device/internal/Arena.h`**, so only the device's source includes it, and
  libmoya links it PRIVATE.
- **An image with no pixels runs nothing.**

**The CPU's work is `CpuWork`, and its traversal `CpuTraversal`.** The work runs the
integrator, the hit view and traced rays through the entry points of the library for the device's
instruction set, and the brute-force traversal straight from libmoya, which needs no library. Its
`ready()` loads the library. A counted pass runs the library's `profiled` entry point, with a
`cpu::Tally` for each pixel.

**A texture lookup calls the host.** The CPU's texture access reads each texel through a function
of libmoya's, which loads the texel's tile into the texture cache when the cache does not hold it,
as [Textures.md](Textures.md#the-texture-access) says.

**Host work runs on the same threads.** `CpuDevice::each(count, task)` runs a task once for
each index below a count, in any order and on any thread, and returns when all have run. A task
may call `each()` again, and its work joins the same threads. Each task writes only what is its
own index's. The hierarchy builder runs on it, so a host that limits TBB limits the build too.

A suite that launches on the CPU device finalizes TBB in its global fixture, so that TBB's
worker threads end before the debug runtime looks for leaks. moya's suite does this in
`TestMain.cxx`.

Background: [ADR-0196](../adr/offline/0196-offline-the-cpu-device-runs-on-onetbb.md)

## The CPU's instruction sets

The CPU's fused path is built once for each instruction set of the processor's architecture. On
x86-64 those are SSE4.2, AVX2 and AVX-512, the x86-64 levels v2, v3 and v4. On arm64 there is one,
Advanced SIMD, which every arm64 processor has. Each build is a shared library of its own, named
after its set: `moya_cpu_sse42`, `moya_cpu_avx2` and `moya_cpu_avx512`, or `moya_cpu_neon`. Each
is compiled whole for its instruction set from `device/cpu/Entry.cxx`. What they share with
libmoya is `v3dlib_moya_cpu`, a target of headers alone in `device/cpu/`: the instruction sets,
the node layout, the traversal and the table of entry points.

- **`cpu::kIsas` lists the architecture's sets, oldest first**, and the CMake property
  `V3D_MOYA_CPU_ISAS` lists the same names. Whatever builds, copies or installs the libraries
  reads the property. `kOldestIsa` is the set every processor of the architecture runs, and
  `kNewestIsa` the last. Code that is not specific to one architecture names a set through these,
  never by its enumerator, so it builds on both.
- **Nothing compiled for one instruction set reaches another.** A library links only the shared
  headers, the kernel's and glm, never libmoya. Its symbols are hidden but for the one function
  it exports, `moya_cpu_module`, which gives a `cpu::Module`: a table of entry points, each a
  kernel function a launch runs. Two sources in one binary that compiled the same inline
  function for different instruction sets would leave the linker free to keep the newer copy
  for both.
- **The table's `nearest` entry traces one ray on the host** through the hierarchies, with every
  surface solid. `CpuTraversal::nearest()` gives it as a function, which an OSL shader's
  `trace()` traces through.
- **A table's parameters hold no instruction-specific type**, since libmoya and each library
  compile them from the same headers and have to agree on their layout. `cpu::Traversal`
  declares its functions in a header that libmoya sees, and only the libraries define them.
- **The device chooses when it is made.** `CpuDevice(threads, newest)` takes the older of
  `newest` and what the processor and its operating system run, which `newestIsa()` reports.
  On arm64 that is always Advanced SIMD. A test names each instruction set in turn. `isa()`
  gives the choice.
- **A profiled render times its work in the processor's own ticks**: the time-stamp counter on
  x86-64, and the virtual counter on arm64. Their rates differ, so only a ratio of two times is
  compared.
- **The library is loaded the first time it is needed**, by `module()` through
  `CpuLibrary::open()`, from the running executable's directory, with the platform's extension
  for a shared library: `.dll`, `.dylib` or `.so`. It stays loaded while the
  device lives. Both return `std::expected`. The library is refused when the platform cannot load
  it, it exports no table, or its table is of another version or instruction set. The failure
  names the file, and gives the platform's reason when it cannot load it. The device asks once,
  and gives the same failure to each later call.
- **Each executable that traces has the libraries beside it.** `v3d_moya_cpu_libraries(target)`
  copies them there on every build, and an install puts them beside the apps. It copies OIDN's
  libraries there too, each time the executable is linked.

An x86-64 processor older than SSE4.2 does not run moya.

Background: [ADR-0206](../adr/offline/0206-offline-the-cpu-path-is-built-per-instruction-set.md),
[ADR-0210](../adr/offline/0210-offline-each-cpu-instruction-set-is-a-library.md)

## The GPU layer

Every GPU back end runs the same schedule. The layer above the back ends holds the waves, the
arrays of paths, the slots each sample adds from and the pool of texture pages. It sorts by
material, runs a sample again when a page is missing, and runs the loop of waves. It is
named for a GPU, and names no vendor.

- **The layer is `device/gpu/`, in namespace `device::gpu`.** `GpuDevice` holds memory, copies,
  loaded code and launches in blocks. `GpuWork` runs a pass's schedule, and `GpuTextures` holds
  the pool of pages. A back end's device and work derive from them, and add only what its vendor
  makes different.
- **A back end gives the layer a table**: `gpu::Gpu`, which allocates and frees memory, copies,
  loads code and launches an entry over a `gpu::Region`. The layer reaches a GPU only through it.
  A back end's own GPU derives from it and adds the builds of its traversal, as `hip::Gpu` adds
  HIP RT's. Its library exports one function that gives a `gpu::Module`: the table's version,
  which the back end names, and the function that starts the GPU. `internal::GpuLibrary` loads
  any back end's library, and refuses one whose table is of another version.
- **A back end's traversal is its own.** HIP RT's is a function any kernel calls. OptiX's is
  called only from programs its pipeline launches, so a stage that traces is launched in the
  back end's own way. A back end's work gives `GpuWork` the traversal a pass traces through, and
  launches each stage with the parameters `GpuWork::params()` makes over that traversal.
- **Kernel code reaches a back end through `device/gpu/stages/Vendor.h`**, which names the
  atomics and the qualifier `MOYA_GPU_ENTRY`, which HIP's and CUDA's compilers name alike, and
  gives `launched()`, a thread's column and row in its launch. On HIP that is from the thread's
  block and its place in the block, and on CUDA it is OptiX's launch index. The stages, the wave,
  the arrays of paths and the pages are written once, in `device/gpu/stages/`, in namespace
  `device::gpu::stages`.
- **The entry points come from one list of stages**, `MOYA_GPU_STAGES` in
  `device/gpu/stages/Stages.h`, each with its counted twin, whose name ends in `_counted`. Each
  back end instantiates the list over its own traversal, so a stage added to the list reaches
  every GPU.
- **The surface stage has two entries**, `moya_shade_surface` and `moya_shade_blended`. The second
  runs in place of the first in a scene that holds a [blended
  surface](Integrator.md#blended-surfaces), which `Surfaces::blends` says. `shadeSurface()` takes
  it as a template argument, since a GPU runs the stage slower for a branch to blend that no path
  takes. The branch made a render of stacked opaque cards on an RX 6600 an eighth slower.
- **`v3dlib_moya_gpu` is the layer's headers that a back end's library and kernels share** with
  libmoya: the table and the stages. It is built whether or not any back end is.
- **The layer runs guiding, manifold walks and dispersion as the CPU does**, from the same kernel
  code. While the guiding field trains, `GpuWork` holds the points each path keeps in an array
  by path, and counts them in the paths a wave can hold. Otherwise it holds none. A GPU renders
  from its own copy of the guiding field, which the host uploads and reads back, as
  [Guiding.md](Guiding.md#the-field-on-each-device) says. A manifold walk runs within the surface
  stage, as [Integrator.md](Integrator.md#the-stages-on-a-gpu) says.
- **A change to the layer is tested on every GPU back end**, not only on the one at hand.
- **`Device::Denoising::Kind` names OIDN's device for each back end**: `Cpu`, `Hip` and `Cuda`.

Background: [ADR-0275](../adr/offline/0275-offline-gpu-back-ends-share-one-layer.md)

## The HIP back end

The HIP back end renders on AMD GPUs, and is built only when the CMake option `V3D_MOYA_HIP` is
on. The build finds ROCm at `V3D_HIP_PATH`, which is `HIP_PATH` unless it is set.
[Dependencies.md](../contributing/Dependencies.md#rocm) says which ROCm to install. A build
without the option, and a machine without HIP, render on the CPU as before.

- **The kernels are compiled ahead of time**, by ROCm's clang, for the GPU targets
  `V3D_MOYA_HIP_TARGETS` lists. By default the list holds each GPU by name on Windows: RDNA 2's
  `gfx1030` to `gfx1036`, RDNA 3's `gfx1100` to `gfx1103` and `gfx1150` to `gfx1153`, and RDNA 4's
  `gfx1200` and `gfx1201`. On Linux it holds `gfx10-3-generic` for RDNA 2, `gfx11-generic` for RDNA
  3, and RDNA 4's two GPUs by name. Each target's kernels are linked with HIP RT's bitcode into one
  code object. Nothing compiles kernel code at run time. A build tree
  keeps the list it was first configured with, so a tree older than a change of the default is
  configured with `-UV3D_MOYA_HIP_TARGETS`.
- **HIP RT traces in hardware only on a target that names its GPU.** Its device code tests boxes and
  triangles with the GPU's own instructions there. Under a generic target it runs the same tests
  as ordinary code. A GPU is added to the list once HIP RT's `hiprt_common.h` names it.
- **Only RDNA 2 is tested**, on an RX 6600. No RDNA 3 or RDNA 4 GPU has run the kernels.
- **HIP RT traces on RDNA 4 from HIP 6.4 on Windows.** RDNA 4 reads hierarchies of another layout.
  HIP RT's host library lays them out for RDNA 3 on an older HIP, and the kernels compiled for an
  RDNA 4 GPU do not read those. The HIP library refuses such a GPU there.
- **An RDNA 4 GPU is always named, never covered by `gfx12-generic`.** On Linux HIP RT's host
  library lays out its hierarchies for its hardware. HIP RT compiles the generic target for a GPU
  with no ray tracing hardware, whose kernels read RDNA 3's layout.
- **A ray given to HIP RT ends at the largest number, never at infinity.** The GPU's triangle test
  gives a miss a distance of infinity, which HIP RT takes for a hit on a ray that ends there.
- **The configure stops when ROCm's clang cannot compile HIP against the host's standard
  library.** It compiles a source that includes `<cmath>` for the first target, and gives the
  compiler's reason. MSVC's standard library refuses a clang older than the one it expects.
- **`v3d_moya_hip_kernels(name source variable)` compiles a source as HIP**, into
  `<name>_<target>.hsaco` for each target, and sets the variable to their paths. The source is a
  `.cxx` file that no C++ target lists, so MSVC never compiles it. Its flags are the kernel
  target's rules on the device: C++20, no exceptions, no RTTI and no fused multiply and add. They
  also have `-Wall` and `-Wextra`, and `-Werror` with `V3D_WARNINGS_AS_ERRORS`. Device code is
  always optimised, in a debug build too. A function a kernel reaches that is not marked
  `MOYA_KERNEL` fails the compile.
- **The device's kernels are `moya/libmoya/device/hip/Kernels.cxx`**, built by
  `moya_hip_kernels`. Its entries run the path tracer, the hit view and a list of traced rays.
  They trace through HIP RT, and the hit view and traced rays also through `BruteForce`, in
  entries whose names end in `_brute`. The path tracer's stages are the GPU layer's list, and read
  textures through `gpu::stages::Textures`.
- **A source that traces through HIP RT names `HIPRT`** to `v3d_moya_hip_kernels`. It is
  compiled to bitcode and linked with HIP RT's bitcode for each target, and includes
  `device/hip/Tracing.h`, which defines HIP RT's custom functions.
- **Every entry takes the device's address of its parameters and a `gpu::Region`**, the part of
  the image it runs, and runs one thread for each pixel. `device/gpu/stages/Entry.h` gives the
  thread its `kernel::Item`. A source of kernels includes it, and no C++ target does.
- **The host side is built by MSVC**, as the rest of the tree is. Only the kernels go through
  ROCm's clang.
- **The HIP device's library is loaded at run time**, as the CPU's instruction sets are, and
  loads the code object for the GPU present. A GPU outside the target list has no code object and
  renders on the CPU. [The HIP device](#the-hip-device) says how.
- **HIP RT's host library comes from an overlay port** in `ports/`, which builds it with no ROCm.
  The HIP build compiles HIP RT's device code, its builders' kernels and Orochi's sort with the
  ROCm that compiles moya's kernels. HIP RT's bitcode links only with code from its own ROCm's
  compiler. [Dependencies.md](../contributing/Dependencies.md#the-hip-rt-overlay-port) has the
  port.
- **OIDN's HIP device comes from OIDN's overlay port**, which compiles it with the same ROCm.
  It reaches HIP 7 by name, and finds the one the HIP library loaded, so OIDN reads the GPU's
  memory moya allocated. The configure stops when the port was built against another major
  version of HIP. [Dependencies.md](../contributing/Dependencies.md#the-oidn-and-ispc-overlay-ports)
  has the port.

Background: [ADR-0265](../adr/offline/0265-offline-hip-kernels-are-compiled-ahead-of-time.md),
[ADR-0271](../adr/offline/0271-offline-moyas-build-compiles-hip-rts-device-code.md),
[ADR-0273](../adr/offline/0273-offline-oidns-hip-device-is-built-by-its-port.md)

## The HIP runtime

AMD's HIP runtime loads the code objects and runs the kernels. moya runs on HIP 7 and on HIP 6.

- **HIP 6 loads no generic target.** It loads a code object that names the GPU. No Windows driver
  gives an RDNA 2 GPU HIP 7, and a newer GPU's driver may hold HIP 6 alone, so every GPU is named
  on Windows.
- **The HIP library takes the first runtime that serves.** On Windows it tries the driver's HIP 7
  and then its HIP 6. Elsewhere it tries HIP 7. It passes over a runtime that does not load, does
  not start, finds no GPU, or has no GPU that runs one of the device's code objects.
- **On Windows both are loaded from the system's directory**, where a driver installs them. A ROCm
  on the search path, or under `HIP_PATH`, is never taken for the driver's. Elsewhere the runtime is
  the file beside the HIP library, or else the one the platform finds by its name.
- **One runtime serves every GPU of a process**, since HIP RT loads one alone. `--gpu hip:1` counts
  among that runtime's GPUs.
- **HIP RT is given the runtime's file**, through `hiprtSetHipRuntime()`, which its port adds. HIP
  RT's own search looks under `HIP_PATH` and `ROCM_PATH`, and could find another.
- **OIDN's HIP device loads HIP 7 alone.** On HIP 6 it is not asked for, since it would load a
  second runtime. `Device::Denoising::refused` holds the reason. The denoiser logs it, and denoises
  copies of its pictures on the CPU.
- **A GPU's name holds the runtime's file and version**, such as
  `HIP on AMD Radeon RX 6600, gfx1032, amdhip64_6.dll 6.2.41512`. When no GPU opens, the reason
  names each runtime tried and why it was passed over. It says that a newer driver is needed where
  the driver's HIP is too old for the GPU.
- **A build tree tries the ROCm it was compiled with first.** The file `moya_hip_runtimes.txt`,
  which a build writes beside the HIP library, names the runtimes to try, one on each line. A line
  with no directory names a file as above. The list takes the place of the usual one, so a build
  writes the usual ones after its ROCm. The library itself holds no path, and a release holds no
  such file.
- **A Windows release holds no HIP runtime.** It uses the driver's HIP 7, or else its HIP 6. AMD's
  Windows runtime links closed libraries, which a signed release may not hold.
- **The Flatpak carries AMD's Linux runtime**, HIP 7, since its sandbox hides the machine's own. The
  runtime is beside the HIP library, which takes it from there.
  [Releasing.md](../contributing/Releasing.md#amds-hip-runtime-in-the-flatpak) lists its libraries.
- **No GPU has rendered on Linux.** CI compiles the kernels there, and checks that the Flatpak's
  runtime starts on a machine with no GPU.
- **A build with the back end on installs it** beside the apps, as
  [Build.md](../contributing/Build.md#the-install-tree) lists, and never installs a HIP runtime. The
  Flatpak's manifest adds AMD's as a module of its own.
- **A change to the back end is tested on both versions.** To run the suite on the driver's HIP 6,
  configure with `-DV3D_HIP_RUNTIME=C:/Windows/System32/amdhip64_6.dll`, and then with
  `-UV3D_HIP_RUNTIME` to return to ROCm's.

Background: [ADR-0329](../adr/project/0329-releases-windows-uses-the-drivers-hip-the-flatpak-carries-amds.md)

## The HIP device

`gpu::HipDevice` is libmoya's GPU layer's device over HIP, and is built whether or not the back
end is. It holds no HIP type. Every call into HIP is made by the HIP library, `moya_hip`, which
libmoya loads at run time. A build without the back end has no library, and a HIP device never
opens there.

- **`HipDevice::open(host)` opens the device on the first GPU**, or gives why it cannot. The
  library may not load from the running executable's directory, or its table may be missing or
  of another version. HIP's runtime may not load or may find no GPU, or the GPU may run none of
  the device's code objects. A caller renders on the CPU then, and logs the reason. `host` is the
  CPU device that runs host work, and outlives the HIP device.
- **The library exports one function, `moya_hip_module`**, which gives the layer's
  `gpu::Module`: a version and a function that starts the GPU. The GPU it starts is a
  `hip::Gpu`: the layer's table, which allocates, copies, loads code objects and launches, and
  HIP RT's builds. libmoya and the library are built by the same compiler, so libmoya uses and
  deletes the `Gpu` the library made. The table's version is `hip::kModuleVersion`, and a library
  of another version is refused.
- **The library loads HIP's runtime by name**, so it links nothing from HIP.
  [The HIP runtime](#the-hip-runtime) says which it takes.
- **The device's code objects lie beside the library.** It loads the first of them, in
  `V3D_MOYA_HIP_TARGETS` order, that the GPU runs. `name()` gives the GPU's name, the target
  loaded and the runtime.
- **Memory is the GPU's.** A buffer holds the library, so the library is unloaded only after the
  last buffer and code object are given back. The runtime aligns memory to 256 bytes. A copy
  that fails on the GPU throws `std::runtime_error` with HIP's reason.
- **A launch runs in blocks** of 256 by 256 pixels, smaller at the right and bottom edges, one
  after another, row by row. Each block is one launch of the kernel, which the host waits for.
  `HipDevice::launch(code, kernel, size, params)` copies the parameters to the GPU once, and
  runs the kernel over every block. With a stop, it asks before each block starts, and gives
  whether every pixel ran. An image with no pixels runs nothing.
- **`load(paths)` loads other code objects**, such as a suite's own kernels, and `kernels()`
  gives the device's own.
- **The HIP device traces through HIP RT.** `traversal()` builds HIP RT's hierarchies of the
  prototypes, as [Traversal.md](Traversal.md#hip-rts-traversal) says, and ignores the CPU's
  assembly. Given an earlier HIP traversal, it keeps each of its geometries and scenes that the
  edit did not touch. `bruteForce()` traces the triangles a `geometry::World` placed in the
  GPU's memory. Its work runs the hit view and traced rays through either, and the integrator
  through HIP RT's hierarchies alone. Its work is always ready, since the device opened on a GPU
  that runs its kernels.
- **The HIP device runs a pass as stage kernels over waves of paths**, as
  [Integrator.md](Integrator.md#the-stages-on-a-gpu) says. A wave's paths are sized from the GPU's
  free memory when the first pass runs: at most a quarter of it, and at most 2^18 paths. A launch
  over a list runs it as rows of 256 items. A path's slot of the film's channels is one more pixel
  of the film's layout, which the sizing counts when the pass records into the channels. The host
  lists the pixels still sampling from the film's flags before each pass. It asks the pass's stop
  before each wave, so a stop waits for the wave in progress. Its `paths()` throws
  `std::runtime_error` when one sample reads more pages of texture than the pool holds.
- **The HIP device sorts the paths it shades by material**, as
  [Integrator.md](Integrator.md#the-stages-on-a-gpu) says, in a scene of at least
  `GpuDevice::kLeastSorted` materials. `sorting(false)` turns the sort off, for a test or a
  measurement. The picture is the same either way.
- **Each of the GPU's threads has 16 KiB of stack.** HIP RT calls moya's intersection and filter
  through a table of functions, so the compiler cannot bound a kernel's stack, and HIP gives each
  thread the limit the library sets when it starts. Too small a limit stops a launch with a stack
  overflow.
- **What kernel code reads is in the GPU's memory.** A render builds the surfaces and volumes on the
  GPU for its kernels, and on the host as well for the lights' host work. The RGB-to-spectrum
  table and the albedo table are compiled into the library, so a GPU reads a copy of each.
- **The library builds HIP RT's hierarchies**, through `hip::Gpu::build()`, from a
  `hip::HierarchiesInput` libmoya fills: geometries, scenes of instances and their frames. A
  geometry or scene the input marks kept is taken from the earlier `hip::Hierarchies` passed
  with it, and shared: the last hierarchies to hold one destroys it. The `hip::Hierarchies` it
  gives hold the library, and are deleted before it.
- **HIP RT's context is made on the GPU's primary context** when the library starts. HIP RT
  loads the runtime the library loaded, by its file, and no other.
- **The HIP device's textures are a `GpuTextures`**: a pool of pages in the GPU's memory, filled
  from the host's tile cache between runs, as [Textures.md](Textures.md#textures-on-a-gpu) says.
  Its work makes the pool after a wave's paths, so the paths take their share of free memory first.
  `available()` gives the GPU's free memory, which caps the pool, and `upload(to, at, from,
  bytes)` copies into a buffer from a place part way into it.
- **A counted pass on the HIP device runs each stage's counted twin**, the kernel whose name ends
  in `_counted`. Its parameters hold `hip::Counted` in place of `hip::Traversal`, which traces
  through the same hierarchies and adds each ray to one of two counts in the GPU's memory, one for
  nearest hits and one for any. The threads of a wavefront that trace at once add their rays in
  one atomic add. The host times each launch, which returns when the GPU has finished, and
  `counts()` gives each stage's seconds as a share of the passes' by the stage's name, such as
  `intersect` or `shade_surface`, in `Counts::kernels`. The shares of traversal, programs and the
  rest are zero, since a stage's threads are not timed apart.
- **Each executable that opens a HIP device has the library and code objects beside it**, with
  HIP RT's library and the code objects HIP RT loads from beside itself.
  `v3d_moya_hip_libraries(target)` copies them there on every build.

Background: [ADR-0265](../adr/offline/0265-offline-hip-kernels-are-compiled-ahead-of-time.md),
[ADR-0266](../adr/offline/0266-offline-each-device-brings-its-traversal-textures-and-schedule.md)

## The CUDA back end

The CUDA back end renders on NVIDIA GPUs, and is built only when the CMake option
`V3D_MOYA_CUDA` is on. The build finds the CUDA toolkit at `V3D_CUDA_PATH`, which is `CUDA_PATH`
unless it is set. [Dependencies.md](../contributing/Dependencies.md#the-cuda-toolkit) says which
toolkit to install. A build without the option, and a machine without an NVIDIA driver, render on
the CPU as before.

- **The kernels are compiled ahead of time by nvcc**, through a custom command, with the host's
  compiler as nvcc's host compiler: MSVC on Windows. Nothing in the tree but that command is
  compiled by nvcc, and nothing compiles kernel code at run time.
- **The configure stops when nvcc cannot compile with the host's compiler**, or when the toolkit
  or OptiX's headers are missing. It compiles a source that includes `<cmath>` and `optix.h`,
  and gives nvcc's reason. nvcc accepts only the host compilers its release names.
- **`v3d_moya_cuda_programs(name source variable)` compiles a source of OptiX programs** into
  `<name>.optixir`, and sets the variable to its path. The source is a `.cxx` file that no C++
  target lists, so the host's compiler never compiles it. Its programs are compiled for
  `compute_75`, the oldest architecture CUDA 13 and OptiX take, and the driver compiles them for
  the GPU present. With `V3D_WARNINGS_AS_ERRORS`, every warning nvcc gives is an error.
- **The device's programs are `moya/libmoya/device/cuda/Kernels.cxx`**, built by
  `moya_cuda_programs` into one module. Its programs run the hit view and traced rays through
  OptiX's traversal, and by brute force in programs whose names end in `_brute`, and resolve a
  film. They also run the GPU layer's list of stages through OptiX's traversal. Each stage has a
  twin whose name ends in `_counted`, which traces through `cuda::Counted`. It counts the rays it
  traces, one atomic add for each ray.
- **A program is defined by `MOYA_CUDA_PROGRAM(entry)`**, from `device/cuda/Program.h`, which
  names the function `__raygen__` and then the entry's name, since a program's kind is given to
  OptiX by that prefix. A program reads its parameters with `cuda::launched<P>()` and its region
  with `cuda::region()`, and finds its item with the GPU layer's `item()` and `listed()`, as a
  HIP entry does. A source of programs includes `Program.h` once, since it defines the launch's
  variable.
- **Every entry is an OptiX program, compiled to OptiX-IR.** Each stage of a pass, the sort's
  launches, accumulate, the hit view and traced rays is a ray generation program, whether or not
  it traces, and no cubin is built. NVIDIA's driver compiles the programs for the GPU present
  when the device loads them, and keeps the result in OptiX's disk cache, so the first render on
  a machine waits for that compile.
- **The device's programs form one pipeline.** A launch runs one ray generation program over the
  same rows of items a HIP launch runs, as a grid of the region's own size. Its launch parameters
  are a `cuda::Launch`, in the constant variable `moya_launch` that every pipeline names. It holds
  the address of the entry's parameters in the GPU's memory and the region's four parts, as a HIP
  entry's arguments do. CUDA allows a constant variable no constructor, so `Launch` holds
  the region's parts rather than a `gpu::Region`, whose members have initializers.
- **A ray is traced by `optixTraverse`**, and its hit is read from the hit object, so the pipeline
  has no closest-hit program, and its miss program runs nothing. Any-hit and intersection
  programs run as [OptiX's traversal](Traversal.md#optixs-traversal) says. A pipeline has two
  hit groups: a mesh's, of the any-hit program, and a custom primitive's, of the intersection
  program. No program traces from another, so the pipeline's trace depth is one, and its stack
  is computed from its programs' own.
- **Kernel code on OptiX uses no shared memory, barriers or warp votes**, which OptiX's programs
  may not use. Atomics are allowed, and are how a stage appends to a list.
- **Paths are sorted by material as on HIP**, into buckets, on every NVIDIA GPU.
  `optixReorder` is not called: a stage stores its hit and ends, so no hit is held where shading
  starts.
- **A device compile has the kernel target's rules**: C++20, no exceptions, no RTTI and no fused
  multiply and add. A function a kernel reaches that is not marked `MOYA_KERNEL` fails the
  compile, since nvcc's warnings that a kernel calls a host function are made errors. Left as
  warnings, nvcc deletes the body of such a kernel.
- **The CUDA device is a library loaded at run time**, built by MSVC, as the HIP device is. It
  reaches CUDA through the driver API, which it loads by name, so no CUDA runtime ships with
  moya. It is the only binary that holds OptiX's code, and the rest of the tree never links it.
- **OptiX's headers come from an overlay port** in `ports/`, which fetches NVIDIA's
  `NVIDIA/optix-dev` repository at a pinned tag. They are never committed to the tree, since
  their licence allows distribution in binary form only. OptiX itself is in the driver, and
  nothing of it is linked.
- **Whoever distributes a built CUDA library** must bind its recipients to terms consistent with
  NVIDIA's licence for OptiX's headers.

Background: [ADR-0274](../adr/offline/0274-offline-cuda-kernels-are-compiled-ahead-of-time-by-nvcc.md),
[ADR-0279](../adr/offline/0279-offline-every-gpu-stage-is-an-optix-program.md)

## The CUDA device

`gpu::CudaDevice` is libmoya's GPU layer's device over CUDA and OptiX, and is built whether or not
the back end is. It holds no CUDA or OptiX type. Every call into either is made by the CUDA
library, `moya_cuda`, which libmoya loads at run time. A build without the back end has no
library, and a CUDA device never opens there.

- **`CudaDevice::open(host)` opens the device on the first GPU**, or gives why it cannot. The
  library may not load from the running executable's directory, or its table may be missing or
  of another version. CUDA's driver may not load or may find no GPU, OptiX may not load from the
  driver, or OptiX may not load the device's module. A caller renders on the CPU then, and logs
  the reason. `host` is the CPU device that runs host work, and outlives the CUDA device.
- **The library exports one function, `moya_cuda_module`**, which gives the layer's
  `gpu::Module`. The GPU it starts is the layer's table, `gpu::Gpu`. The table's version is
  `cuda::kModuleVersion`, and a library of another version is refused.
- **The library loads CUDA's driver by name**, `nvcuda.dll` or `libcuda.so.1`, and finds each
  call by the versioned name `cuda.h` gives it, such as `cuMemAlloc_v2`. OptiX is loaded from the
  driver by `optixInit()`. Neither is linked. The library works in the GPU's primary context, and
  makes it current around every call, so a call may come from any thread.
- **Code is a module of OptiX programs**, loaded from a file of OptiX-IR. The device's module,
  `moya_cuda.optixir`, lies beside the library. `name()` gives the GPU's name and architecture,
  such as `CUDA on NVIDIA GeForce RTX 4070, sm_89`.
- **An entry has a pipeline of its own**, made the first time it is launched and kept with its
  module. The pipeline holds the entry's ray generation program, and the miss program and two
  hit groups its module shares among its entries, and the GPU's direct callables, with a table of
  one record for each. Its stack is computed from its programs, with a callable called no deeper
  than one call from the entry. A launch of an entry the module does not hold fails with the
  program's name.
- **`callables()` gives every pipeline the GPU's direct callables**, from modules of PTX, which
  a program calls by their place in the order given. A function a module calls is found in
  another module when the pipeline is linked, so each module holds at least one callable that
  keeps it in the pipeline. Each pipeline made before is linked again at its next launch. A
  module whose text the GPU already holds is not compiled again. A module that does not compile,
  or a callable no module defines, is refused with the reason and leaves the callables as they
  were. OSL's groups are the callables the device's own programs call, as
  [A group compiled for OptiX](Osl.md#a-group-compiled-for-optix) says.
- **A launch runs in blocks**, as on HIP: 256 by 256 pixels, row by row, each one OptiX launch
  of the block's size, which the host waits for. Its region is copied to the GPU's one launch
  variable before it starts, so launches take a lock and run one at a time. With a stop, a launch
  asks before each block starts. An image with no pixels runs nothing.
- **Memory is the GPU's**, allocated by the driver, which aligns it to 256 bytes. A copy that
  fails on the GPU throws `std::runtime_error` with the driver's reason.
- **`traversal()` builds OptiX's structures** of the prototypes, as
  [OptiX's traversal](Traversal.md#optixs-traversal) says, and the work runs the hit view and
  traced rays through them. `bruteForce()` traces the triangles a `geometry::World` placed in the
  GPU's memory, and the work runs the same through it.
- **A pass of the integrator runs the GPU layer's schedule** through OptiX's structures, as
  [the GPU layer](#the-gpu-layer) says, each stage a program of the device's module. It records
  into the film's channels and its deep samples, lists the pixels still sampling, and sorts by
  material as the HIP device does, since the layer does all three. A pass given the brute-force
  traversal throws `std::logic_error`, as the HIP device's does.
- **`building()` sets what the next traversal is built for**: fast tracing, which compacts each
  structure, or fast updating, which lets a mesh whose points alone moved be refit. It is fast
  tracing until set, and a session sets it as it starts. The library builds under the launch
  lock, so a build and a launch never overlap.
- **The CUDA device's textures are a `GpuTextures`**, as the HIP device's are: a pool of pages in
  the GPU's memory, filled from the host's tile cache between runs, as
  [Textures.md](Textures.md#textures-on-a-gpu) says. `available()` gives the GPU's free memory,
  which caps the pool. A program reads the pool through `gpu::stages::Textures`, with no
  texture object of CUDA's.
- **It denoises with OIDN's CUDA device**, on the GPU the library opened, in the driver's primary
  context, which the library's memory is in. Where OIDN cannot make the device, the denoiser
  copies the pictures to the host and denoises them on the CPU.
- **OIDN's CUDA device comes from OIDN's overlay port**, which compiles it with the toolkit at
  `V3D_CUDA_PATH`. It reaches CUDA through the driver, as the library does, so it ties moya to no
  version of CUDA's runtime.
  [Dependencies.md](../contributing/Dependencies.md#the-oidn-and-ispc-overlay-ports) has the port.
- **Each executable that opens a CUDA device has the library and its module beside it**, with
  OIDN's CUDA device, which OIDN's core loads from beside itself.
  `v3d_moya_cuda_libraries(target)` copies them there on every build.

Background: [ADR-0266](../adr/offline/0266-offline-each-device-brings-its-traversal-textures-and-schedule.md),
[ADR-0274](../adr/offline/0274-offline-cuda-kernels-are-compiled-ahead-of-time-by-nvcc.md)

## The Metal back end

moya has no Metal back end yet. The tree has no `V3D_MOYA_METAL` option, no `moya_metal` library
and no kernel compiled for Metal, and moya renders on the CPU on every Mac. The rest of this section
gives the rules the back end is to be built under.

The back end renders on the GPU of an Apple Silicon Mac, and is built only when the CMake option
`V3D_MOYA_METAL` is on. A build without the option, and a Mac on macOS 26, render on the CPU.

- **The kernels are compiled ahead of time**, by the Metal compiler of Xcode 27 or later, as Metal
  4.1 for macOS 27. They form one Metal library, which names no GPU. macOS compiles it for the GPU
  present the first time a kernel is used. [Kernel.md](Kernel.md#the-rules-for-metal) has the rules
  the kernel code follows.
- **Warnings are errors, fast maths is off and contraction is off.** With fast maths off, the
  compiler may still fuse a multiply and an add within a statement. Contraction has an option of its
  own, `-ffp-contract=off`.
- **The compiler is part of Xcode, not of the command line tools**, and is downloaded with
  `xcodebuild -downloadComponent MetalToolchain`. The configure stops when it is missing or refuses
  Metal 4.1, and gives the reason.
- **The build can take a Metal library that another machine compiled**, since a Mac with Xcode 26
  builds everything else. The configure names the file.
- **The device is the library `moya_metal`**, loaded at run time as the HIP and CUDA devices are. It
  exports `moya_metal_module`, which gives the layer's `gpu::Module`. It is written in Objective-C++
  with automatic reference counting, and no other library of the tree is. libmoya holds no Metal
  type.
- **The compiled kernels are inside `moya_metal`**, not in a file beside it. An app bundle keeps
  only code in `MacOS/` and `Frameworks/`. A suite's own kernels are loaded from a file.
- **`moya_metal` is built for macOS 26, and opens the GPU from macOS 27.** On an older macOS it
  loads, and says that the GPU needs macOS 27.
- **The oldest GPU is the M1's**, of family Apple7. The device asks for that family and for ray
  tracing, and says which is missing. No code is compiled apart for a newer family.

Background: [ADR-0346](../adr/offline/0346-offline-metal-kernels-are-compiled-ahead-of-time.md)
