# Devices

This page is for anyone changing how moya holds memory or runs kernel code. A device
is a processor moya renders on: the CPU now, and one kind of GPU for each back end added later.
The device layer is host code, in `moya/libmoya/device/` and the namespace `v3d::moya::device`.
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
inside each one, behind three calls beside memory.

- **`traversal(prototypes, assembly)` builds the device's traversal** of an `accel::Assembly`,
  and `bruteForce(world)` its brute-force traversal of triangles placed in its memory. Each gives
  a `device::Traversal`, which host code holds and never looks inside. The CPU's is moya's
  hierarchy in its eight-wide layout, and a GPU's is the one its ray tracing library builds. A
  device's work takes only a traversal that device built.
- **`work()` makes the work that runs kernel code**, a `device::Work`. `paths()` runs a pass of
  the integrator, `hits()` the hit view and `trace()` a list of rays, each once for a whole
  image, never per pixel. The CPU runs a pass as one launch of the fused path, and a GPU as a loop
  of kernels over queues of paths.
- **`ready()` says whether the device can run kernel code**, or why not. Host code asks before a
  call, so a device that cannot run is found before anything is written to the film.
- **The work makes the device's texture access** from a `texture::Textures`: its catalog, in the
  device's memory, and the cache it reads tiles through.
- **A counted render** asks the work to `count()` the image's pixels, and `counts()` gives the
  rays traced and the shares of time a device measured.
- **Each device's parameter types and entry points are its own.** Host code never builds them.
- **Host work runs on the CPU**, whichever device renders: gathering geometry, building the
  hierarchies and the light tree, and displacing geometry. `host()` gives the `CpuDevice` that
  runs it, which is the device itself when the CPU renders. Host work that runs kernel code reads
  textures through `device::cpuTextures()`, the CPU's texture access.

Background: [ADR-0266](../adr/offline/0266-offline-each-device-brings-its-traversal-textures-and-schedule.md)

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
  limits TBB's threads, as a Hydra host may, limits moya's too.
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

The CPU's fused path is built once for each of SSE4.2, AVX2 and AVX-512, the x86-64 levels v2, v3
and v4. Each build is a shared library of its own, `moya_cpu_sse42`, `moya_cpu_avx2` and
`moya_cpu_avx512`, compiled whole for its instruction set from `device/cpu/Entry.cxx`. What they
share with libmoya is `v3dlib_moya_cpu`, a target of headers alone in `device/cpu/`: the
instruction sets, the node layout, the traversal and the table of entry points.

- **Nothing compiled for one instruction set reaches another.** A library links only the shared
  headers, the kernel's and glm, never libmoya. Its symbols are hidden but for the one function
  it exports, `moya_cpu_module`, which gives a `cpu::Module`: a table of entry points, each a
  kernel function a launch runs. Two sources in one binary that compiled the same inline
  function for different instruction sets would leave the linker free to keep the newer copy
  for both.
- **A table's parameters hold no instruction-specific type**, since libmoya and each library
  compile them from the same headers and have to agree on their layout. `cpu::Traversal`
  declares its functions in a header that libmoya sees, and only the libraries define them.
- **The device chooses when it is made.** `CpuDevice(threads, newest)` takes the older of
  `newest` and what the processor and its operating system run, which `newestIsa()` reports.
  A test names each instruction set in turn. `isa()` gives the choice.
- **The library is loaded the first time it is needed**, by `module()` through
  `CpuLibrary::open()`, from the running executable's directory, and stays loaded while the
  device lives. Both return `std::expected`. The library is refused when the platform cannot load
  it, it exports no table, or its table is of another version or instruction set. The failure
  names the file, and gives the platform's reason when it cannot load it. The device asks once,
  and gives the same failure to each later call.
- **Each executable that traces has the libraries beside it.** `v3d_moya_cpu_libraries(target)`
  copies them there on every build, and an install puts them beside the apps.

A processor older than SSE4.2 does not run moya.

Background: [ADR-0206](../adr/offline/0206-offline-the-cpu-path-is-built-per-instruction-set.md),
[ADR-0210](../adr/offline/0210-offline-each-cpu-instruction-set-is-a-library.md)

## The HIP back end

The HIP back end renders on AMD GPUs, and is built only when the CMake option `V3D_MOYA_HIP` is
on. The build finds ROCm at `V3D_HIP_PATH`, which is `HIP_PATH` unless it is set.
[Dependencies.md](../contributing/Dependencies.md#rocm) says which ROCm to install. A build
without the option, and a machine without HIP, render on the CPU as before.

- **The kernels are compiled ahead of time**, by ROCm's clang, for the GPU targets
  `V3D_MOYA_HIP_TARGETS` lists. By default the list is the generic targets of RDNA 2, 3 and 4,
  `gfx10-3-generic`, `gfx11-generic` and `gfx12-generic`. Each target's kernels are linked with
  HIP RT's bitcode into one code object. Nothing compiles kernel code at run time.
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
  `moya_hip_kernels`. Its entries run the path tracer, the hit view and a list of traced rays,
  each for the item its thread is given. They trace through `BruteForce` and read textures
  through `Untextured`.
- **The host side is built by MSVC**, as the rest of the tree is. Only the kernels go through
  ROCm's clang.
- **The HIP device is a library loaded at run time**, as the CPU's instruction sets are. It loads
  the code object for the GPU present. A GPU outside the target list has no code object and
  renders on the CPU.
- **HIP RT is built from source** by an overlay port in `ports/`, against the same ROCm that
  compiles the kernels. HIP RT's bitcode links only with code from its own ROCm's compiler.

Background: [ADR-0265](../adr/offline/0265-offline-hip-kernels-are-compiled-ahead-of-time.md)
