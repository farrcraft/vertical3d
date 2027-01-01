# Moya Metal — The Path Tracer on Apple GPUs

Drafted 2026-12-25 against `71bbb760`. This plan takes up section 16 of [the moya rebuild
roadmap](../roadmap/MoyaRebuild.md). When it closes, moya renders on the GPU of an Apple Silicon
Mac. Metal traverses boxes and triangles, and moya's own code intersects everything else. The
stages run through the GPU layer that HIP and CUDA share. The moya command, the editor and the
Hydra delegate can each render on the GPU or on the CPU. A picture from an Apple GPU agrees with
the CPU's within a statistical tolerance, and gives the same bytes on every run.

**No step starts before release 0.4.0.** The owner chose this on 2026-12-25, so that the plans
further along are finished first.

The plan follows these records:

* [ADR-0191](../adr/offline/0191-offline-one-c-kernel-source-for-every-device.md): one C++ kernel
  source compiles for every device. Metal puts this one to the test, and [step
  2](#step-2--the-record-how-kernel-code-reaches-metal) may amend it.
* [ADR-0197](../adr/offline/0197-offline-kernel-code-uses-glm-for-vectors-and-matrices.md): kernel
  code uses glm's vectors and matrices.
* [ADR-0193](../adr/offline/0193-offline-moya-owns-its-ray-acceleration-structure.md): a GPU's
  hardware traverses boxes and triangles, and moya's own code intersects every other primitive.
* [ADR-0194](../adr/offline/0194-offline-stateless-samples-one-picture-per-device.md): each device
  gives one picture on every run, and a GPU's picture is compared with the CPU's statistically.
* [ADR-0266](../adr/offline/0266-offline-each-device-brings-its-traversal-textures-and-schedule.md):
  each device brings its traversal, its texture access and its schedule.
* [ADR-0275](../adr/offline/0275-offline-gpu-back-ends-share-one-layer.md): the GPU back ends share
  one layer, and a new one writes only memory, launches and traversal.
* [ADR-0276](../adr/offline/0276-offline-a-scene-asks-for-a-gpu-the-machine-picks-which.md): a
  scene asks for a GPU, and the machine picks which.
* [ADR-0288](../adr/offline/0288-offline-a-device-without-osl-gives-its-outputs-defaults.md): a
  device without OSL gives its outputs' defaults. The Metal device is one, as the HIP device is.

The plan adds three things to the roadmap's section:

* **A trial comes first.** Nobody has compiled moya's kernel for Metal, and the language forbids
  several things the kernel uses. What compiles decides every step after it.
* **The oldest GPU matters.** An M1 lacks things a newer Apple GPU has, 64-bit atomics among them.
  The plan names what each needs.
* **The Mac is reached through the repository.** The owner's M1 Pro runs committed scripts, each a
  single command, as [MacosHomebrew](MacosHomebrew.md)'s `whole.sh` does.

## What the survey found

The tree was read at `71bbb760`. The facts about Metal were read on 2026-12-25 from Apple's Metal
Shading Language Specification 4.1, dated 2026-06-04, and its Metal Feature Set Tables, dated
2026-10-23. Nothing here has been compiled or run.

**The language against the kernel.** The kernel's headers are about 26,500 lines.

* **Metal's language is based on C++17**, since Metal 4. The kernel is C++20. It uses concepts and
  `requires` in a few headers, and designated initializers in many.
* **There is no C++ standard library.** Metal has its own. The kernel uses `std::uint32_t` about
  1,400 times, and functions of `cmath` throughout. Metal's own library has to be shown to give
  each function used, `expm1`, `log1p` and `nextafter` among them.
* **There is no `double`.** The kernel uses it in one place: `geometry/primitive/Triangle.h`
  computes an edge's function again in it, so that a ray meets one of two triangles that share an
  edge.
* **Pointers name an address space**, such as `device`, `constant` or `thread`. The specification
  calls a pointer or reference without one a compile error. The feature tables list a generic
  address space from the Apple7 family, which is the M1's. On macOS 26.6 the compiler refuses a
  reference without one in every version it takes, 4.0 among them. The kernel passes nearly
  everything by reference.
* **A table at program scope is `constant`.** The kernel marks each of its tables with
  `MOYA_KERNEL_DATA` already.
* **Derived classes are not available.** The compiler refuses any, not only as arguments of an
  entry. The kernel has one, `integrate::Paths`.
* **Lambdas are allowed** from Metal 3.2, and so is recursion in a compute kernel from Metal 2.4.
* **Contraction can be turned off**, by `-ffp-contract=off`, and fast maths by `-fno-fast-math`.
* **glm and NanoVDB are the open question.** Both include the standard library. glm has no build
  for Metal that this survey found.

**The GPUs:**

| | Family | Ray tracing | 64-bit atomics |
|---|---|---|---|
| M1 | Apple7 | In a compute kernel. Apple names no hardware for it before the M3 | None |
| M2 | Apple8 | As the M1 | Minimum and maximum alone |
| M3 and later | Apple9 and later | In hardware | All |

* **The guiding field adds to 64-bit totals**, by `addAtomic` in `kernel/Atomic.h`. The rest of the
  GPU layer's atomics are 32 bits wide, which every family has.
* **An intersector passes through 32 levels** of instances on the M1, and 16 from the M3.
* **Metal traces motion** of instances and of primitives, and calls custom intersection functions
  for boxes.

**The other parts:**

* **The GPU layer's table is `gpu::Gpu`**: memory, copies, code and launches.
  `device/gpu/stages/Vendor.h` names a compiler's atomics and qualifiers. It accepts HIP and CUDA
  alone.
* **`GpuChoice`'s `Backend` is `Cuda` or `Hip`**, and `Devices` tries them in that order.
* **OIDN has a Metal device**, which its overlay port turns off. It takes one command queue, and
  reads a Metal buffer directly.
* **The Metal compiler is a part of Xcode** that is downloaded by itself. Homebrew's build of the
  tree does not need it today.
* **CI's Mac has a virtual GPU without Metal 4**, as
  [ADR-0310](../adr/project/0310-ci-macos-builds-on-the-standard-runner-renders-on-lavapipe.md)
  records. Which kernels it runs is not known.
* **moya on the CPU of a Mac is [step 8 of
  MacosHomebrew](MacosHomebrew.md#step-8--the-whole-tree-on-macos)'s work.** Its state note says
  how far that is. The GPU's pictures are compared with that CPU's.

**How Cycles does it.** Its kernel is one source for every device. Macros name each pointer's
address space, and are empty where a compiler needs none. A header for Metal gives the macros and
the names of the maths functions. Its library compiles the source on the user's machine, and keeps
the result. It can trace through Metal or through its own hierarchy.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0345 | How kernel code reaches Metal | [2](#step-2--the-record-how-kernel-code-reaches-metal) |
| 0346 | How the Metal back end is built, found and loaded, and the oldest GPU it takes | [3](#step-3--the-record-the-build-and-the-library) |
| 0347 | How nested and moving instances become Metal's acceleration structures | [4](#step-4--the-record-the-scene-and-its-traversal) |
| 0348 | How a stage traces, and where moya's own intersections and cut-outs run | [4](#step-4--the-record-the-scene-and-its-traversal) |
| 0349 | What the CPU and the GPU share of their one memory | [5](#step-5--the-record-memory-shared-with-the-cpu) |
| 0350 | What checks the back end, and on which machine | [6](#step-6--the-record-what-checks-the-back-end) |

Each record step researches how production renderers make the choice, and the owner chooses among
the options before the record is drafted. A record that a later step shows is not needed is listed
as a number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-trial-a-kernel-stage-on-an-apple-gpu) | The trial: a kernel stage on an Apple GPU | `scripts/portable` | — | run once on an M1 Pro, a second run open |
| [2](#step-2--the-record-how-kernel-code-reaches-metal) | The record: how kernel code reaches Metal | `docs/adr` | **0345** | open |
| [3](#step-3--the-record-the-build-and-the-library) | The record: the build and the library | `docs/adr` | **0346** | open |
| [4](#step-4--the-record-the-scene-and-its-traversal) | The record: the scene and its traversal | `docs/adr` | **0347**, **0348** | open |
| [5](#step-5--the-record-memory-shared-with-the-cpu) | The record: memory shared with the CPU | `docs/adr` | **0349** | open |
| [6](#step-6--the-record-what-checks-the-back-end) | The record: what checks the back end | `docs/adr` | **0350** | open |
| [7](#step-7--the-kernel-compiles-for-metal) | The kernel compiles for Metal | `moya/libmoya/kernel`, `cmake` | 0345, 0346 | open |
| [8](#step-8--the-metal-device) | The Metal device | `moya/libmoya/device` | 0346, 0349 | open |
| [9](#step-9--traversal-through-metal) | Traversal through Metal | `moya/libmoya/device` | 0347, 0348 | open |
| [10](#step-10--textures-on-the-device) | Textures on the device | `moya/libmoya/device` | 0268, 0349 | open |
| [11](#step-11--the-stages-and-the-film) | The stages and the film | `moya/libmoya/device` | 0192, 0267, 0348 | open |
| [12](#step-12--guiding-and-the-sums-it-trains) | Guiding and the sums it trains | `moya/libmoya/kernel`, `moya/libmoya/device` | 0300, 0345 | open |
| [13](#step-13--the-session-and-choosing-the-gpu) | The session, and choosing the GPU | `moya`, `api/rib`, `vertical3d/src/render` | 0276 | open |
| [14](#step-14--denoising-on-the-device) | Denoising on the device | `moya/libmoya/denoise`, `ports/oidn` | 0346 | open |
| [15](#step-15--the-gpu-against-the-cpu) | The GPU against the CPU | `moya/tests` | 0194, 0350 | open |
| [16](#step-16--ci-and-the-release) | CI and the release | `.github/workflows`, `cmake` | 0350 | open |
| [17](#step-17--speed) | Speed | `moya/bench` | — | open |
| [18](#step-18--the-documents) | The documents | `docs` | — | open |

## What blocks what

```
1 Trial ──┬──> 2 ADR kernel ──┬──> 7 Kernel for Metal ──> 8 Metal device ──┬──> 9 Traversal ──┐
          ├──> 3 ADR build ───┘                                            └──> 10 Textures ──┤
          ├──> 4 ADR scene ───────> 9                                                         │
          ├──> 5 ADR memory ──────> 8                           11 Stages, film <─────────────┘
          └──> 6 ADR checks ──────> 15, 16                           │
                                                                     ├──> 12 Guiding
MacosHomebrew step 8 ──> 15                                          └──> 13 Session ──> 14 Denoising
(11 to 14) ──> 15 GPU against CPU ──> 16 CI, release ──> 17 Speed ──> 18 Documents
```

Step 1 comes first and needs nothing, not even a build of moya on a Mac. Steps 2 to 6 rest on what
it finds, and can run beside one another. Step 7 needs the records of the kernel and the build.
Steps 9 and 10 need a device, and step 11 needs both. Step 15 compares pictures with the CPU's on
the same Mac, so it also needs moya's suites to pass there, which is step 8 of
[MacosHomebrew](MacosHomebrew.md).

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Kernel code passes `kernel.ts`.
* **A build without Metal is unchanged.** The back end is an option, off unless asked for, and
  exists only on macOS.
* **No CPU picture changes.** Every committed reference render gives the same bytes on the CPU
  after every step. A step that changes kernel code also times the CPU's kernels before and after.
* **The other GPUs are unchanged.** The HIP suite passes on the RX 6600, and its pictures give the
  same bytes. The CUDA kernels compile.
* **The Mac runs a script.** A step whose cases need an Apple GPU adds them to one committed
  script, which prints the machine, the GPU's family and each result. The step is not done until
  the owner has run it and its state note holds the results.
* **One picture on every run of the GPU.** A render run twice gives the same bytes in every
  channel, with and without a stop part way through a pass.
* **A suite with no GPU says so.** A case that needs a Metal device is skipped with its reason, and
  never passes without running.

---

### Step 1 — The trial: a kernel stage on an Apple GPU

The facts every record rests on, measured on the owner's M1 Pro and written into this step. One
script, `scripts/portable/metal.sh`, does all of it in one command and prints its findings. It
builds nothing of the tree but its own test sources.

* **The compiler.** Find Metal's compiler, and say what to install when it is missing. Print its
  version and the language versions it takes.
* **The address spaces.** Compile a function that takes a reference with no address space, and call
  it with `thread`, `device` and `constant` values. Try a member function, a pointer held in a
  structure, and a template. This says whether the kernel's references can stay as they are.
* **What the language takes.** Compile a derived structure, a lambda given to a template, a
  designated initializer, a concept and a `constexpr` table. Record each error.
* **glm.** Compile the parts the kernel uses, with stand-ins for the standard headers. Count what
  fails.
* **A real stage.** Compile one BSDF's evaluation with its glm maths, by the least change that
  works. Run it on the GPU over a grid of directions, and compare each value with the CPU's.
* **The whole kernel.** Compile `Kernel.cxx` as Metal, and count the errors of each kind.
* **A translated kernel.** Compile the same BSDF through Clang to SPIR-V, and from there to Metal's
  language. Compare its values and its speed with the first's.
* **A trace.** Trace a triangle mesh, a list of boxes with a custom intersection, a cut-out
  triangle, nested instances and a moving one.
* **The edges.** Compute the edge function of `Triangle.h` in pairs of floats in place of `double`,
  and compare its sign over many rays on shared edges.
* **CI's Mac.** The same script runs there if the owner allows a run, to say what its virtual GPU
  does.

**Recorded** here, as findings the records cite. If no way compiles the BSDF, this step says so and
the plan stops for the owner.

**State, 2026-12-31: the script has run once, on the owner's M1 Pro.** Most of its questions are
answered below. Three parts failed through mistakes of the script's own, which are mended and not
yet run on a Mac. What is left is a second run, its findings written here, and then the question of
a run on CI's Mac. Nothing here chooses a route.

*The second run.* `bash scripts/portable/metal.sh`, with nothing after it. What it prints is also
in `out/mac/metal/findings.txt`. It moves the run before to `out/mac/metal-previous`, and a third
run deletes that.

* **`xcodebuild -downloadComponent MetalToolchain` first** installs the command-line compiler. It
  is optional, and is the only way this Mac may be asked about Metal 4.1.
* **The translated kernel** needs `brew install llvm spirv-cross spirv-tools`, which the M1 Pro
  has.

*The files.* `scripts/portable/metal.sh` holds the parts. `scripts/portable/metal/prepare.sh`
turns a C++ source into one text of Metal's language. The directories beside it hold the stand-ins
for the standard headers (`std`), the questions of the language (`language`), the BSDF (`shade`),
the edge function (`edge`), the trace (`trace`) and what the programs share (`host`). Build.md
lists the script.

*How a stage is compiled.* The source and its headers are preprocessed into one text, which is
compiled as it is and then with one more kind of change at a time, until it compiles. The kinds
are names that are Metal's own words, constants at program scope, glm's pointers to functions,
concepts, and address spaces. The script prints the errors of each. The BSDF is the conductor's.

#### What the first run measured

The machine is an M1 Pro, of family Apple7, on macOS 26.6.2 with the SDK of 27.2, at commit
`315f9f2f5`. Each line here was printed by the run. The values hold for Metal 4.0, 3.2 and 3.1
alike unless a line says otherwise.

* **The compiler.** There is no command-line compiler, so the device's own compiled everything. It
  takes 4.0, 3.2 and 3.1, and refuses 4.1. It has function pointers, ray tracing, motion of
  vertices, and 32 KB of threadgroup memory.
* **Address spaces.** A reference or a pointer with none is refused, in a function, a structure and
  a template. One marked `thread` or `device` is taken. A member function with no mark works on a
  `thread` object, and not on a `device` or a `constant` one.
* **Refused by the language:** a derived structure, a concept, `double`, `long long`, and a
  `constexpr` value at namespace scope or a static member that is not marked `constant`. A 64-bit
  atomic addition is refused too: no form of `atomic_fetch_add_explicit` takes an `atomic_ulong`.
* **Taken by the language:** a designated initializer, `if constexpr`, a table marked `constant`,
  an enumeration of eight bits, a pointer to a function as a parameter, and `as_type`. Lambdas are
  taken by 4.0 and 3.2, and refused by 3.1.
* **The maths library** lacks `cbrt`, `erf`, `expm1`, `hypot` and `log1p`. It has the other
  functions asked for, `nextafter` among them.
* **glm.** None of the 13 headers compiled at any rung. The 22,533 errors printed are those of glm
  as it is, before any change. The script printed no others.
* **The BSDF from the kernel's source** did not compile. Address spaces brought its errors from
  1,769 to 12 in 4.0 and 3.2, and from 1,838 to 152 in 3.1.
* **The BSDF through Clang and SPIR-V** compiled and ran. 56.73% of its values have the CPU's bits,
  98.41% are within 4 units in the last place, and the furthest is 16 away. It gives about 850
  million evaluations a second.
* **The edge function in pairs of floats** has `double`'s sign for all 786,432 rays at ordinary
  scales, with precise and with fast maths. In plain floats the sign is wrong for 65% of the rays
  within a rounding of an edge, and for 21% of those a few roundings away. No ray at those scales
  passed between the two triangles by any way. At coordinates near 1e-17 every sign is wrong by
  every way, and 28 of 262,144 rays pass between.
* **The trace.** None of the ten cases compiled, so nothing is known of a trace on Metal.
* **The whole kernel** has 793 errors in 4.0 after every change, 146 of them in moya's own headers,
  and 775 in 3.2, with 128 in moya's.

#### Why three parts failed

The run printed its errors with their names left out. These causes are therefore inferred. The
first three were found by compiling the script's own texts here with Clang, whose address spaces
were given Metal's names. It gives the Mac's errors, in the Mac's numbers, for the trace and for
the last rung of the BSDF. The last two come from Apple's documents.

* **The trace called `dot` with no namespace.** The function that meets a sphere calls it three
  times, and every case holds that function. Metal keeps its library in the namespace `metal`. The
  run printed no error of another kind.
* **glm met derived structures of the script's own.** Its stand-in for `<type_traits>` derived six,
  and every glm header includes it. Six for each of 13 headers is the 78 that the run counted.
* **The BSDF met the same six, and six more.** Four are glm's assertions that a float follows IEC
  559, in `dot`, `cross` and two forms of `normalize`. The four fail in Clang when its
  `numeric_limits` says that it does not, so Metal's appears to say so. One is a reference to an
  array in glm's `countof`, and one is the pointer in the kernel's `Array.h`. The rewriting missed
  both forms.
* **`vertex` is Metal's own word**, and the kernel names variables with it. That accounts for some
  of the errors left in the whole kernel.
* **Flushed small numbers explain the signs at 1e-17.** Apple's feature tables give 32-bit denormal
  numbers to the family Apple11 alone.

#### What the second run answers

* **Whether the source route compiles**, for glm and for the BSDF, and how its values and its speed
  compare with the translated route's. Both are compared with the same values from the CPU.
* **What contraction does to the translated route.** Precise maths lets Metal contract a product
  and a sum, and the first run did not turn that off. The CPU's build does not contract. The second
  run times the text both ways, and with fast maths, which the first left out with no reason given.
* **The ten cases of the trace**, their hits against the CPU's, and their speed.
* **Every error in full**, with its place and its line, for the commonest kinds of each failure.
  4.0 reports 14 errors of a missing token in moya's headers that 3.2 does not, and nothing here
  explains them.
* **More of the language:** a template that deduces an address space, overloads by address space, a
  member function marked `device`, `vertex` as a name, a 64-bit atomic maximum, and what
  `numeric_limits` says of a float.

#### What stays unknown

* **Metal 4.1.** Apple's article says that a pointer or reference with no address space works
  there. It stands for `thread`, `device` or `threadgroup`, and not for `constant`. The device
  refused the version, and Apple ties it to macOS 27. The tree's floor is macOS 26, so step 2's
  record has to choose. Nothing has compiled a line of 4.1. With the command-line compiler the
  texts can be compiled, but a library of 4.1 may not load on macOS 26.
* **Compiling ahead of time.** Nothing shows that the command-line compiler takes what the device's
  does, how long it takes, or that its library gives the same values. The second run tries the BSDF
  where that compiler is installed.
* **Whether fast maths changed anything.** The edge function gave the same counts with it as
  without.
* **64-bit atomics on a newer GPU.** The feature tables give the family Apple9 the full set. The
  specification of 4.1 lists only a maximum and a minimum for `atomic_ulong`.
* **The whole kernel's true count.** The script turns each test for a member into a branch always
  taken. Some of the errors of a missing member are then the script's own.

#### What was read and checked without a Mac

*Read.* Apple's Metal Shading Language Specification 4.1 and its Metal Feature Set Tables. Apple's
article "Writing reusable GPU functions with generic pointers". The metal-cpp headers. The
documents of LLVM's SPIR-V back end and of SPIRV-Cross. They add one thing the trial has not
tested: **an intersection query takes no motion.** Only an intersector traces moving instances or
moving vertices, which bears on 0348.

*Checked*, on Windows and in a Linux container. None of it is Metal's compiler:

* **The mended texts compile** with Clang under Metal's names for the address spaces: the 13 glm
  headers, the BSDF and, against declarations written by hand, the ten cases of the trace.
* **The BSDF's rewritten text gives the CPU's bits** on all 131,072 questions when Clang compiles
  it as C++.
* **The translated text gives the CPU's bits** too when compiled as C++. SPIRV-Cross refuses the
  OpenCL kind of SPIR-V, so the entry is a Vulkan one, written in `shade/Translated.ll`.
* **The edge function in pairs of floats** is wrong on the CPU for 1.3% of the rays near 1e-17,
  because the products' losses underflow.
* **The script runs from end to end** in bash 3.2 with stand-ins for Apple's tools, with and
  without a command-line compiler. The Objective-C++ that builds Metal's structures built on the
  Mac without an error, and has never run.

### Step 2 — The record: how kernel code reaches Metal

How one kernel source serves Metal as well. The record weighs at least these:

* **The source as it is**, if the compiler takes references with no address space, with a header
  that gives the standard names.
* **Macros that name each address space**, empty on every other device, as Cycles has them.
* **A translation** from Clang's output, with the source left alone.
* **A Metal kernel of its own**, which reverses ADR-0191.

It also decides what stands in for glm, NanoVDB and `cmath` on Metal, and which standard the kernel
is held to. Whatever it chooses becomes a rule of [Kernel.md](../offline/Kernel.md), with a gate
where one can check it. It amends ADR-0191, and ADR-0197 if glm cannot be used.

### Step 3 — The record: the build and the library

Whether the kernels are compiled ahead of time or on the user's machine, and with which compiler.
Whether the library that calls Metal is written in Objective-C++ or through Apple's C++ headers.
What it exports, as the HIP library exports its `gpu::Module`. Which GPU family is the oldest it
takes, and what a newer one gains.

The macOS release needs macOS 26 already, by
[ADR-0305](../adr/rendering/0305-vulkan-kosmickrisp-is-the-driver-on-macos.md), so Metal 4 is on
every Mac it runs on.

### Step 4 — The record: the scene and its traversal

Two records.

* **The scene.** moya's instances nest and move, and its geometry deforms at sample times that need
  not be even. The record says how each becomes Metal's structures, within the levels an
  intersector passes through. It says what is computed again to fit, as
  [ADR-0277](../adr/offline/0277-offline-optix-takes-even-motion-keys-moya-computes.md) does for
  OptiX.
* **The trace.** A stage can trace by an intersector, which calls functions of a table, or by a
  query, whose candidates the stage tests itself. The record chooses between them for curves,
  points, quadrics, cut-outs and the filters a stage takes. It weighs their speed on an M1 and on
  an M3, and how each fits `nearest()` and `any()`.

### Step 5 — The record: memory shared with the CPU

An Apple GPU reads the CPU's memory. The record says which of the scene, the film and the pool of
texture pages is held once and which is copied. It says how kernel structures that hold addresses
get the GPU's, and how the GPU is told which buffers a launch reaches. It keeps `gpu::Gpu`'s table
whole, or says what the table gains.

### Step 6 — The record: what checks the back end

Where the Metal suite runs. The choices include the owner's Mac by a script, a self-hosted runner,
a paid runner, and whatever step 1 finds CI's virtual GPU can do. The record says what a pull
request checks, what is checked before a release, and by whom. It amends
[ADR-0310](../adr/project/0310-ci-macos-builds-on-the-standard-runner-renders-on-lavapipe.md) if
CI's part changes, and stays within the free plan.

### Step 7 — The kernel compiles for Metal

Every kernel header compiles for Metal under ADR-0345's rules, with warnings as errors, without
contraction or fast maths. `Vendor.h` gains Metal's names. `Triangle.h` gains a form with no
`double` for Metal. The gate and [Kernel.md](../offline/Kernel.md) state the new rules. A suite of
kernel values gives the CPU's results on the GPU, within the rounding each function allows.

### Step 8 — The Metal device

`gpu::MetalDevice` in libmoya and the library it loads at run time, with no Metal type in libmoya.
It allocates, copies, loads kernels and launches over a `gpu::Region` in blocks. It opens on a GPU
of a family the record takes, or says why not. macOS can end a launch that holds the GPU too long,
so the step measures how large a block may be. The device suite's cases for HIP run here too.

### Step 9 — Traversal through Metal

`traversal()` builds Metal's structures of the prototypes, by ADR-0347 and ADR-0348, and refits or
keeps what an edit did not touch. The hit view and traced rays run through it and by brute force.
Each traversal case is checked against `BruteForce` on the CPU. Custom primitives agree with it
within the rounding the two compilers allow, and triangles within the GPU's.

### Step 10 — Textures on the device

The pool of pages, in the memory ADR-0349 gives it, filled from the host's tile cache. A page that
is missing is asked for by a 32-bit atomic, and its sample is run again. The texture cases for HIP
run here too.

### Step 11 — The stages and the film

Every stage of `MOYA_GPU_STAGES`, with its counted twin, over Metal's traversal. The waves, the
sort by material, the film's slots, the channels, the deep samples and adaptive sampling are the
GPU layer's, and change only where Metal needs it. A stop ends a pass between blocks. One picture
comes from every run.

### Step 12 — Guiding and the sums it trains

The guiding field trains on every family the device takes. A GPU with no 64-bit atomic adds in two
halves: it adds the low half, reads what was there before, and carries into the high half. Nothing
reads a total until every thread has ended, so the sum is exact. The step checks the totals against
the CPU's sums of the same values, and times both ways on a GPU that has both.

### Step 13 — The session, and choosing the GPU

`metal` is a back end a user can name, with an index, beside `cuda` and `hip`. A render that asks
for a GPU on a Mac gets Metal's. The session, the editor's render view and the Hydra delegate
render on it, and take edits as they do on HIP. A material with OSL gives its defaults, and the log
names it.

### Step 14 — Denoising on the device

OIDN's port builds its Metal device on macOS. The denoiser reads the film's buffers with no copy,
on the queue the library made. Where OIDN cannot open the device, the CPU denoises, and the log
says why.

### Step 15 — The GPU against the CPU

Every reference render is rendered on the Apple GPU, and lies within the tolerance `film/Compare.h`
measures of the CPU's committed picture. The cases are the ones HIP and CUDA run. Each runs with
guiding on and off where the HIP suite does. The script runs them on the M1 Pro, and the state note
holds the results. No newer GPU is at hand. The documents say which families have run, as they do
for HIP.

### Step 16 — CI and the release

CI compiles the kernels and the library on its macOS runner, with whatever cases ADR-0350 gives it.
The bundles of [MacosHomebrew](MacosHomebrew.md) carry the library and its kernels, signed as the
rest is. A release's checklist gains a render on an Apple GPU. The time and the space the Metal
compiler takes on a runner are recorded.

### Step 17 — Speed

`moya_bench` times the seven traversal scenes and the reference renders on the GPU and the CPU of
the M1 Pro. The step looks at the size of a wave, the size of a block and the sort by material, and
keeps what is faster. It compares Metal's traversal with moya's own hierarchy run on the GPU, since
an M1 may have no hardware for either.

### Step 18 — The documents

[Devices.md](../offline/Devices.md) describes the back end and the device,
[Traversal.md](../offline/Traversal.md) its structures, and
[Dependencies.md](../contributing/Dependencies.md) the compiler. The moya manual says how to choose
the GPU on a Mac. The roadmap's section 16 is marked done, and the changelog has its entry. Each
earlier step updates its own part as it lands, and this one checks that they read as a whole.
