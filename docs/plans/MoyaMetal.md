# Moya Metal — The Path Tracer on Apple GPUs

Drafted 2026-12-25 against `71bbb760`. This plan takes up section 16 of [the moya rebuild
roadmap](../roadmap/MoyaRebuild.md). When it closes, moya renders on the GPU of an Apple Silicon
Mac. Metal traverses boxes and triangles, and moya's own code intersects everything else. The
stages run through the GPU layer that HIP and CUDA share. The moya command, the editor and the
Hydra delegate can each render on the GPU or on the CPU. A picture from an Apple GPU agrees with
the CPU's within a statistical tolerance, and gives the same bytes on every run.

**The plan waited for release 0.4.0**, by the owner's choice of 2026-12-25. That release is tagged
`v0.4.0`, dated 2026-12-30, so every step may start.

The plan follows these records:

* [ADR-0191](../adr/offline/0191-offline-one-c-kernel-source-for-every-device.md): one C++ kernel
  source compiles for every device.
  [ADR-0345](../adr/offline/0345-offline-kernel-code-compiles-as-metal-4-1-source.md) adds Metal to
  them.
* [ADR-0346](../adr/offline/0346-offline-metal-kernels-are-compiled-ahead-of-time.md): the
  Metal kernels are compiled ahead of time, and the library that calls Metal is Objective-C++.
* [ADR-0197](../adr/offline/0197-offline-kernel-code-uses-glm-for-vectors-and-matrices.md): kernel
  code uses glm's vectors and matrices.
* [ADR-0193](../adr/offline/0193-offline-moya-owns-its-ray-acceleration-structure.md): a GPU's
  hardware traverses boxes and triangles, and moya's own code intersects every other primitive.
* [ADR-0194](../adr/offline/0194-offline-stateless-samples-one-picture-per-device.md): each device
  gives one picture on every run, and a GPU's picture is compared with the CPU's statistically.
* [ADR-0266](../adr/offline/0266-offline-each-device-brings-its-traversal-textures-and-schedule.md):
  each device brings its traversal, its texture access and its schedule.
* [ADR-0245](../adr/offline/0245-offline-grids-are-held-as-nanovdb-on-every-device.md): a grid is
  NanoVDB's bytes on every device.
* [ADR-0275](../adr/offline/0275-offline-gpu-back-ends-share-one-layer.md): the GPU back ends share
  one layer, and a new one writes only memory, launches and traversal.
* [ADR-0276](../adr/offline/0276-offline-a-scene-asks-for-a-gpu-the-machine-picks-which.md): a
  scene asks for a GPU, and the machine picks which.
* [ADR-0288](../adr/offline/0288-offline-a-device-without-osl-gives-its-outputs-defaults.md): a
  device without OSL gives its outputs' defaults. The Metal device is one, as the HIP device is.

The plan adds three things to the roadmap's section:

* **A trial comes first.** The language forbids several things the kernel uses. What compiles
  decides every step after it.
* **The oldest GPU matters.** An M1 lacks things a newer Apple GPU has, ray tracing hardware among
  them. The plan names what each needs.
* **The Mac is reached through the repository.** The owner's M1 Pro runs committed scripts, each a
  single command, as [MacosHomebrew](MacosHomebrew.md)'s `whole.sh` does.

## What the survey found

The tree was read at `71bbb760`. The facts about Metal were read on 2026-12-25 from Apple's Metal
Shading Language Specification 4.1, dated 2026-06-04, and its Metal Feature Set Tables, dated
2026-10-23. The survey itself compiled nothing. A line that says "measured" was corrected from the
runs of [step 1](#step-1--the-trial-a-kernel-stage-on-an-apple-gpu).

**The language against the kernel.** The kernel's headers are about 26,500 lines.

* **Metal's language is based on C++17**, since Metal 4. The kernel is C++20. It uses concepts and
  `requires` in a few headers, and designated initializers in many. Measured: every version refuses
  a concept, and takes a designated initializer.
* **`kernel` and `vertex` are Metal's own words.** Measured: neither can be a name. moya's namespace
  is `v3d::moya::kernel`, and the kernel has variables named `vertex`.
* **There is no C++ standard library.** Metal has its own. The kernel uses `std::uint32_t` about
  1,400 times, and functions of `cmath` throughout. Measured: Metal's library lacks `cbrt`, `erf`,
  `expm1`, `hypot` and `log1p`. The kernel uses `expm1` and `log1p` of those.
* **There is no `double`.** The kernel uses it in one place: `geometry/primitive/Triangle.h`
  computes an edge's function again in it, so that a ray meets one of two triangles that share an
  edge.
* **Pointers name an address space**, such as `device`, `constant` or `thread`. The specification
  calls a pointer or reference without one a compile error. Measured: that holds up to 4.0. In 4.1 a
  plain pointer or reference reaches `thread` and `device` values. It reaches a `constant` value
  only as a template's parameter. The feature tables list this generic address space from the Apple7
  family, which is the M1's. The kernel passes nearly everything by reference.
* **A variable at program scope is `constant`**, and so is a static member. The kernel marks its
  tables with `MOYA_KERNEL_DATA`. Measured: a single `constexpr` value needs the mark too, and the
  kernel marks none of those.
* **Derived classes are not available.** The compiler refuses any, not only as arguments of an
  entry. The kernel has one, `integrate::Paths`.
* **Lambdas are allowed** from Metal 3.2, and so is recursion in a compute kernel from Metal 2.4.
* **Contraction can be turned off**, by `-ffp-contract=off`, and fast maths by `-fno-fast-math`.
  The trial turned contraction off by a pragma in the text.
* **Neither glm nor NanoVDB compiles as it is.** Both include the standard library. glm has no build
  for Metal that this survey found. Measured: in 4.1, all 13 glm headers compile once their names
  and constants are rewritten. NanoVDB's does not, since its tree is made of derived classes.

**The GPUs:**

| | Family | Ray tracing | 64-bit atomics |
|---|---|---|---|
| M1 | Apple7 | In a compute kernel. Apple names no hardware for it before the M3 | None |
| M2 | Apple8 | As the M1 | Minimum and maximum alone |
| M3 and later | Apple9 and later | In hardware | All |

* **The last column is what the feature tables say.** Measured: no version of the language takes a
  64-bit addition. That includes 4.1 from the command-line compiler, which builds for no one GPU.
  Each version takes a 64-bit maximum.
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

## Waiting on the owner

Step 4 needs both of these.

* **Do the M1 and the M2 trace with Metal's ray tracing, or with moya's own?** Recommended: Metal's,
  as on every newer Mac. Those two have no ray tracing hardware, and Blender's renderer uses its own
  code on them because it is faster. Metal's keeps one way to trace, and the M1 then checks what
  newer Macs run. Step 17 times both, so moya's own can still be added.
* **Does a turning object move the same way on every Mac, or by Apple's newer method on the M3 and
  later?** Recommended: the same way on every Mac. Many closely spaced positions follow moya's own
  motion and can be checked on the M1. The newer method needs far fewer, but Apple does not say how
  it turns an object, and there is no M3 here to check it on.

Step 5 is researched, and its record is ready to accept or refuse:

* **Does a Mac's GPU read a copy of the scene, or the host's own arrays?** Recommended: a copy, as
  on every other device. The CPU and the GPU share one memory on a Mac, so a large scene fills it
  sooner. Cycles holds one copy there, as Apple advises. Holding one can be added later, for the CPU
  device too, without changing a call.

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-trial-a-kernel-stage-on-an-apple-gpu) | The trial: a kernel stage on an Apple GPU | `scripts/portable` | — | done |
| [2](#step-2--the-record-how-kernel-code-reaches-metal) | The record: how kernel code reaches Metal | `docs/adr` | **0345** | done |
| [3](#step-3--the-record-the-build-and-the-library) | The record: the build and the library | `docs/adr` | **0346** | done |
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
* **CI's Mac.** The same script runs there once, by the owner's leave of 2027-01-01, to say what its
  virtual GPU does.

**Recorded** here, as findings the records cite. If no way compiles the BSDF, this step says so and
the plan stops for the owner.

**State, 2027-01-01: done.** The script has run three times on the owner's M1 Pro, twice on macOS 26
and once on macOS 27, and once on CI's Mac. All four runs are recorded below. [The run on macOS
27](#what-the-run-on-macos-27-measured) confirms Metal 4.1, which the owner chose on that condition.
What no run answered is under [what stays unknown](#what-stays-unknown).

*To run it again:* `bash scripts/portable/metal.sh`, with nothing after it. What it prints is also
in `out/mac/metal/findings.txt`. It moves the run before to `out/mac/metal-previous`, and a third
run deletes the first. The M1 Pro has every tool the script can use.

*The files.* `scripts/portable/metal.sh` holds the parts. `scripts/portable/metal/prepare.sh`
turns a C++ source into one text of Metal's language. Build.md lists the script, and CI.md its job.
The directories beside `prepare.sh` hold:

* `std`: the stand-ins for the standard headers.
* `language`: the questions of the language.
* `shade`, `reach`, `edge` and `trace`: the BSDF, the walk along a chain of pointers, the edge
  function and the trace.
* `host`: what the programs share.

*How a stage is compiled.* The source and its headers are preprocessed into one text, which is
compiled as it is and then with one more kind of change at a time, until it compiles. The kinds are
names that are Metal's own words or that it lacks, constants at program scope, glm's pointers to
functions, concepts, and address spaces. The script prints the errors of each. The BSDF is the
conductor's.

#### What the first run measured

The machine is an M1 Pro, of family Apple7, on macOS 26.6.2 with the SDK of 27.2, at commit
`315f9f2f5`. Each line here was printed by the run. The values hold for Metal 4.0, 3.2 and 3.1
alike unless a line says otherwise.

* **The compiler.** There is no command-line compiler, so the device's own compiled everything. It
  takes 4.0, 3.2 and 3.1, and refuses 4.1. The device has function pointers, ray tracing, motion of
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

#### Why three parts of the first run failed

The first run printed its errors with their names left out, so the causes were inferred. The second
run, with the script mended, confirms these:

* **The trace called `dot` with no namespace.** With `metal::` before it, all ten cases compile.
* **`numeric_limits` says that a float does not follow IEC 559.** Four of glm's assertions ask it.
* **glm and the BSDF met derived structures of the script's own.** Without them, and with two forms
  of reference rewritten that were missed before, the BSDF compiles. glm's errors are now of other
  kinds.
* **`vertex` is Metal's own word.** It is refused as a variable's name.

One is still inferred. **Flushed small numbers would explain the signs at 1e-17**, which the second
run gives again. Apple's feature tables give 32-bit denormal numbers to the family Apple11 alone.

#### What the second run measured

The same machine and macOS, at commit `e079ad136`, now with the command-line compiler of Apple's
Metal toolchain, 32023.922. The device's own compiler takes 4.0, 3.2 and 3.1. The command-line one
was asked for 4.1, and takes it. Where the script had not changed, the first run's answers came out
the same.

**Metal 4.1 compiles on macOS 26.6.2 and does not load there.** The device answers that the
language version "is not supported on this OS". Each finding for 4.1 below is therefore of what
compiles, never of a value or a speed.

*The language.*

* **4.1 takes a plain reference or pointer** to `thread` and `device` values: in a function, a
  structure, a template and a member function. It refuses a `constant` value in a function, a
  structure and a member function. A template was not asked.
* **Versions up to 4.0 take the marked forms.** A template deduces the address space of a pointer
  and not of a reference. A function can be overloaded by address space, and a member function can
  be marked `device`.
* **4.1 refuses the rest of what 4.0 does:** a derived structure, a concept, `double`, `long long`,
  an unmarked value at program scope, and a 64-bit atomic addition. It lacks the same five maths
  functions.
* **A 64-bit atomic maximum compiles** in every version. No kernel that holds one was run on the M1.

*The BSDF on the GPU*, over 131,072 questions, each value against the CPU's:

| Route and language | Maths | Same bits | Furthest, in units of the last place | Million evaluations a second |
|---|---|---|---|---|
| Source, 4.0 | precise | 99.30% | 4 | 860 |
| Source, 3.2 | precise | 99.30% | 4 | 855 |
| Source, 4.0, compiled ahead | precise | 99.30% | 4 | 860 |
| Translated, 4.0 | precise | 99.30% | 4 | 833 |
| Translated, 4.0, contraction allowed | precise | 56.73% | 16 | 851 |
| Source, 4.0 | fast | 29.23% | 17 | 1,908 |
| Source, 3.2 | fast | 29.23% | 17 | 2,345 |
| Translated, 4.0 | fast | 29.23% | 17 | 1,985 |

* **The source route compiles.** In 4.1 it needs 45 lines of names and 39 of constants rewritten,
  and no pointer. In 4.0 and 3.2 it needs those, 31 lines of glm's pointers to functions, 2 of
  conditional expressions and 1,100 lines of pointers and references, glm's included.
* **The source route does not compile in 3.1**, which has no lambdas. The translated route does, and
  gives the values it gives in 4.0.
* **Compiling ahead gives the same values and speed**, in 4.0 and in 3.2.

*glm.* None of the 13 headers compiles as it is. In 4.1, 8 compile once names and constants are
rewritten, and all 90 errors left are `noexcept`. In 4.0, 7 compile after every change. Its 184
errors are 90 of `noexcept` and 94 of references the script's rewriting missed.

*The whole kernel.* In 4.1, with no address space added, 307 errors are left: 58 in moya's headers,
19 in glm and 230 in NanoVDB. In 4.0, after every change, 780 are left: 213, 82 and 482, with 3
elsewhere. The commonest of moya's in 4.0, 79 of them, is a `thread` reference that cannot take a
`device` value. 4.1 has none of that kind.

*The edge function* gives the first run's counts again. Pairs of floats have `double`'s sign at
ordinary scales, with precise and with fast maths.

*The trace.* All ten cases compile, each in 3.1, and run. Of 10,382 rays checked in each, none hit
on one side alone and none met another shape. Distances agree within 2e-6 of themselves, and the
weights of a hit within 3.7e-5.

| Case | Million rays a second |
|---|---|
| A mesh | 433 |
| Boxes, by an intersection function | 335 |
| Boxes, by a query | 491 |
| A cut-out, by an intersection function | 795 |
| A cut-out, by a query | 601 |
| Nested instances, by an intersector | 470 |
| Nested instances, by a query | 177 |
| Moving instances | 410 |
| Moving vertices, of three even keys | 431 |
| Moving instances inside instances | 288 |

Every speed is the best of five launches in one run. Each scene is small, and none shades.

#### What CI's Mac measured

[metal.yml](../../.github/workflows/metal.yml) ran the mended script on GitHub's `macos-26` runner
at commit `80b0f44d5`, run 53211294825. It took two minutes. The machine is an "Apple M1 (Virtual)"
on macOS 26.7.3 with the SDK of 26.5, and its GPU is an "Apple Paravirtual device" of family Apple5.

* **It has no ray tracing**, no motion of vertices and no function pointers. Every case of the trace
  was passed over. It can check shading, and no stage that traces through Metal.
* **It takes Metal 4.0, 3.2 and 3.1.** Both the device's compiler and the command-line one refuse
  4.1, so this runner cannot even compile the source as it is.
* **It shades as the M1 Pro does.** The BSDF from source gives the M1 Pro's counts: 99.30% of the
  values have the CPU's bits with precise maths, and the furthest is 4 units in the last place away.
  Fast maths gives 29.23% and 17. It makes 294 to 357 million evaluations a second with precise
  maths.
* **The edge function** gives the M1 Pro's counts, at every scale.
* **Pointers in a buffer work in 4.0 and 3.2**, each marked `device`. The GPU stores a pointer as
  the address that the CPU is given. Reading through a pointer held in a buffer costs nothing
  measurable beside one given as an argument: 11.2 thousand million reads a second by either. This
  says nothing of a pointer with no address space.
* **glm.** In 4.0, 8 of the 13 headers compile after every change, and 90 errors are left. All come
  from the one `operator[]` whose reference the script's rewriting missed.
* **The whole kernel** has 582 errors in 4.0 after every change: 179 in moya's headers, 62 in glm,
  338 in NanoVDB and 3 elsewhere. The second run had 780.
* **The translated kernel** was not run, since the runner has no LLVM or SPIRV-Cross.

#### What is inferred from the second run

* **Contraction was the whole difference between the routes** in the first run. With it off, the two
  give the same counts. The values were not compared with each other.
* **Address spaces cost the source route most before 4.1**, because the kernel passes both `thread`
  and `device` values to the same functions. A mark alone does not mend the 79
  errors: each such function needs a form for each space, or a copy of what it reads.
* **The count for the whole kernel is not the kernel's own.** The script had mistakes of its own,
  which [the next run](#what-was-mended-for-the-next-run) is without.
* **4.0's 14 errors of a missing token may follow from refused references.** They are in
  `surface/Surfaces.h`, and are not among the commonest once references are marked. 4.1 does not
  list them.
* **An M1 traces a query through nested instances slowly**, at 38% of an intersector's speed. Boxes
  go the other way. Step 4 weighs this, and has no number for a newer GPU.

#### What was mended for the next run

The script now rewrites what it missed or got wrong. Clang stands in for Metal's compiler in what is
said here of counts. Its OpenCL C++ has plain pointers that reach what 4.1's do.

* **A table marked `MOYA_KERNEL_DATA`** is now put in constant memory. An empty mark leaves a space
  before the line, which the script did not allow. Clang gives no such error any more.
* **`noexcept` is taken out**, and the references in glm that had no mark now have one. Both were in
  glm's 184 errors in 4.0. With Clang, all 13 headers compile.
* **A concept, or a test for a member, becomes a structure that C++17 chooses between.** It asks the
  kernel's own question, where the script took each answer as yes. Clang gives no error for a
  member that a type lacks.
* **`double` keeps its eight bytes**, and NanoVDB has a list in braces to take. Without them one
  error made others, in every structure that holds such a value.
* **The errors of glm and NanoVDB are printed in each version**, at the last kind of change it is
  given. Any that belong to none of the three are printed as well.
* **A library that the device would not load is no longer opened.** The script says that it
  compiles.

With Clang, 113 errors are left in the whole kernel as 4.1 would read it: 24 in moya, 2 in glm, 86
in NanoVDB and 1 elsewhere. As 4.0 would read it, 163 are left: 144, none, 19 and none. Apple's
compiler will differ. What Clang says of them:

* **moya's in 4.1** are the 64-bit addition, `expm1`, and two kinds that follow from generic
  pointers. Two arguments of one template parameter, one of them a plain reference, can give two
  types, which `mix` in `bsdf/Layering.h` meets. The script now asks that of Metal by itself.
* **NanoVDB's in 4.1** are almost all in functions a kernel never calls: names written by `strcpy`
  from text in constant memory, and the reading and writing of files.

#### What the run on macOS 27 measured

The same M1 Pro, now on macOS 27.3.1 with the SDK of 27.3, at commit `80b0f44d5`. It had no
command-line compiler, so the device's own compiled everything and nothing was compiled ahead. That
compiler takes 4.1, 4.0, 3.2 and 3.1.

*The language.* 4.1 answers as it did on macOS 26, and two questions are new:

* **A template whose parameter is a plain reference takes a `constant` value** in 4.1. A function, a
  structure and a member function still refuse one.
* **One template parameter cannot be deduced from a `device` value and a `thread` value.** Every
  version refuses it.

*The BSDF on the GPU*, from source, with precise maths. "Given" passes the tables as arguments of
the kernel. "Held" reads them through pointers that a buffer holds, as moya reads its scene.

| Language | Same bits | Furthest, in units of the last place | Given, million a second | Held, million a second |
|---|---|---|---|---|
| 4.1, as it is | 99.30% | 4 | 894.8 | 770.2 |
| 4.1, `kernel::Array`'s pointer marked `device` | 99.30% | 4 | 897.3 | 849.4 |
| 4.0, every pointer marked | 99.30% | 4 | 895.5 | 848.3 |

* **4.1 gives 4.0's counts at 4.0's speed.** With fast maths the counts are the same too: 29.23% and
  17.
* **A plain pointer held in a buffer costs 9% of the BSDF's speed**, and marking the one in
  `kernel::Array` takes that away. Both languages are 5% slower held than given.
* **The walk along a chain shows a smaller cost.** It makes 13,744 million reads a second through
  plain pointers that are held, and 14,442 million once they are marked. Every sum is the CPU's.
* **With every pointer marked, 4.1 refuses the BSDF**, with 34 errors.
* **The GPU stores a pointer as the address that the CPU is given**, in 4.1 as in 4.0, marked or
  not. The CPU can therefore write one. That is inferred: no case had the CPU write it.
* **The translated route** gives the source route's counts, at 827 million a second in 4.1.

*The trace.* All ten cases compile and run in 4.1. Of 10,382 rays checked in each, none hit on one
side alone and none met another shape. Distances and weights agree as closely as in 3.1.

*The edge function* gives the counts of the earlier runs in 4.1.

*glm.* All 13 headers compile in 4.1 with names and constants rewritten, and nothing else.

*The whole kernel* has 261 errors in 4.1: 37 in moya's headers, 1 in glm and 223 in NanoVDB.

* **19 of moya's are tables that the script left unmarked.** The language takes a marked one. The
  rest are the 64-bit addition, `integrate::Paths`, which is derived, two calls of `mix`, and six
  calls of NanoVDB's functions.
* **glm's is in `quaternion_common.inl`**, where a `float` multiplies a quaternion. Its cause is not
  known.
* **NanoVDB's tree is made of derived classes**, which no version of Metal takes. The compiler
  refuses 29 of them. In the header, the grid, the tree, the root, the inner nodes and the leaves
  each derive from a structure that holds their data. Many of the other errors name a member of such
  a base. 63 more are text that `strcpy` copies, in functions that a kernel never calls.

*What these numbers cannot show:*

* **Each speed is from one run**, and some vary widely for the same work. Boxes by an intersection
  function in 3.1 made 335 million rays a second in the second run and 795 in this one. The BSDF
  with fast maths in 4.0 made 1,908 and then 970. A case of the trace that is faster or slower in
  4.1 than in 3.1 therefore says nothing of the language.
* **The cost of a plain pointer is that of one small BSDF.** A whole stage has more pointers and
  more places where the compiler cannot find the space.
* **The count of the whole kernel is not the work left.** One error can hide others or cause them.

#### What GitHub's macOS 27 runner measured

[metal.yml](../../.github/workflows/metal.yml) ran the script on GitHub's `xcode-27` runner on
2027-01-02, run 53264267802, at `f120ff214` with the runner's label changed. It took under three
minutes. The machine is an "Apple M1 (Virtual)" on macOS 27.0.1 with Xcode 27.1, and its GPU is an
"Apple Paravirtual device" of family Apple5, as on `macos-26`.

* **It compiles Metal 4.1**, by the device's compiler and ahead of time by the command line. The
  image has the Metal toolchain.
* **Its GPU has no ray tracing**, no motion of vertices and no function pointers. Every case of the
  trace was passed over.
* **It runs a plain pointer wrongly.** The BSDF in 4.1 as it is compiles and runs, and none of its
  values is the CPU's, with precise maths, with fast maths or compiled ahead. Nothing reports an
  error. Where a buffer holds the pointers, making the pipeline fails instead. Apple lists pointers
  with no address space from Apple7, and this GPU is an Apple5.
* **With `kernel::Array`'s pointer marked `device`** the same BSDF gives the M1 Pro's counts:
  99.30% of the values have the CPU's bits, and the furthest is 4 units in the last place away. It
  is right only while no plain pointer is left that matters, so a pass there proves little of a
  whole stage.
* **Compiled ahead, 4.1 gave the same wrong values** as from the device's compiler, so this run does
  not say whether the two agree on a GPU that has the feature. 4.0 and 3.2 gave the right ones both
  ways.

#### What stays unknown

* **What a plain pointer costs in a whole stage**, once `kernel::Array`'s is marked. Apple's article
  says that a pointer whose space the compiler cannot find branches at run time.
* **Whether 4.1 compiled ahead runs as it does from the device's compiler**, on a GPU that has
  every feature the kernel needs. Only the virtual GPU has run it, and wrongly both ways.
* **How long a compile takes**, ahead of time or on the device, and for a stage of full size.
* **Whether a query takes motion.** Apple's documents say not, and no case tried it.
* **Motion at uneven keys, and curves.** No case has either.
* **Any GPU but the M1 Pro's** and CI's virtual one.
* **Whether the M1 runs a 64-bit maximum.** The feature tables say not.

#### What was read and checked without a Mac

*Read.* Apple's Metal Shading Language Specification 4.1 and its Metal Feature Set Tables. Apple's
article "Writing reusable GPU functions with generic pointers". The metal-cpp headers. The
documents of LLVM's SPIR-V back end and of SPIRV-Cross. They add one thing the trial has not
tested: **an intersection query takes no motion.** Only an intersector traces moving instances or
moving vertices, which bears on 0348.

*Checked*, on Windows and in a Linux container. None of it is Metal's compiler:

* **The mended texts compile** with Clang under Metal's names for the address spaces: the 13 glm
  headers, the BSDF and, against declarations written by hand, the ten cases of the trace. Metal's
  compiler has since taken the BSDF and the trace, and refused glm's `noexcept`.
* **The BSDF's rewritten text gives the CPU's bits** on all 131,072 questions when Clang compiles
  it as C++.
* **The translated text gives the CPU's bits** too when compiled as C++. SPIRV-Cross refuses the
  OpenCL kind of SPIR-V, so the entry is a Vulkan one, written in `shade/Translated.ll`.
* **The edge function in pairs of floats** is wrong on the CPU for 1.3% of the rays near 1e-17,
  because the products' losses underflow.
* **The script runs from end to end** in bash 3.2 with stand-ins for Apple's tools, and ends with
  status 0. It was run where the device takes 4.1, and where only the command-line compiler does. It
  was also run where neither does and the GPU has no ray tracing.
* **The programs changed for the next run pass Clang's type check** against declarations of Metal's
  classes written by hand. The walk along a chain gives the same sums by both kinds of pointer when
  compiled as C++.

### Step 2 — The record: how kernel code reaches Metal

How one kernel source serves Metal as well. The record weighs at least these:

* **The source as it is**, in Metal 4.1, which takes references with no address space, with a header
  that gives the standard names.
* **Macros that name each address space**, empty on every other device, as Cycles has them.
* **A translation** from Clang's output, with the source left alone.
* **A Metal kernel of its own**, which reverses ADR-0191.

It also decides what stands in for glm, NanoVDB and `cmath` on Metal, and which standard the kernel
is held to. Whatever it chooses becomes a rule of [Kernel.md](../offline/Kernel.md), with a gate
where one can check it. It amends ADR-0191, and ADR-0197 if glm cannot be used.

**State, 2027-01-01: done.** The owner chose option A, the source as it is in Metal 4.1, from macOS
27, and [the run there](#what-the-run-on-macos-27-measured) confirms it. On macOS 26 moya renders on
the CPU, as it does now.
[ADR-0345](../adr/offline/0345-offline-kernel-code-compiles-as-metal-4-1-source.md) is written. It
amends ADR-0191 and
[ADR-0245](../adr/offline/0245-offline-grids-are-held-as-nanovdb-on-every-device.md).
[Kernel.md](../offline/Kernel.md#the-rules-for-metal) states the rules. No kernel code is changed
and no gate checks the rules, which is [step 7](#step-7--the-kernel-compiles-for-metal).

#### What the record is written from

[The second run](#what-the-second-run-measured) and [the run on macOS
27](#what-the-run-on-macos-27-measured) measured what is said here of Metal.

**How others do it**, read on 2027-01-01:

* **Cycles and Open Image Denoise write macros.** `ccl_global` and `ccl_private`, or `oidn_global`
  and `oidn_private`, are `device` and `thread` for Metal and empty elsewhere. Cycles has vector
  types of its own. It reads NanoVDB through a shortened copy of its header, because the original
  has no address spaces. Cycles asks for Metal 3.0 to 3.2, by the version of macOS.
* **ALICE's reconstruction at CERN is moving from macros to 4.1's plain pointers.** One C++ source
  serves the CPU, CUDA, HIP, OpenCL and Metal. The change that left the macro for device memory
  empty on Metal says it was not tested.
* **RenderMan XPU compiles a subset of C++** with templates and a few macros, for the CPU and CUDA.
  Pixar's paper of 2025 says it was compiled for Metal as a proof of concept, and not how.
* **Mitsuba 3 generates its kernels** for Metal while it runs. Its first version for Metal had
  intersection functions written in Metal's own language.
* **Redshift, V-Ray GPU and Octane render on Metal.** Little was found on how their kernels get
  there. A forum post by OTOY says that Octane was being moved to a framework that cross-compiles to
  Metal, Vulkan and CUDA.
* **No renderer was found that goes through SPIR-V** from C++ to Metal. Julia's Metal.jl writes the
  code of Apple's compiler directly, and its authors work that format out by observation.

**The criteria:** one source, whose pictures agree with the CPU's. How the kernel reads, since every
later feature is written in it. What becomes of glm and NanoVDB. Whether Metal's tracing, moving
instances included, can be reached. Speed. Which Macs it runs on. Whether it rests on what Apple
documents.

**A. The source as it is, in Metal 4.1.**

* *For:* the kernel keeps plain references, as CUDA and HIP have them. A new function needs no
  thought of Metal's spaces, and glm needs none added. The BSDF compiled with its names and
  constants rewritten alone, and gives B's counts at B's speed. Metal's own tracing is called
  directly. It is Apple's documented path for C++ that was written elsewhere.
* *Against:* it needs macOS 27. A pointer whose space the compiler cannot find costs a branch, and
  one held in a buffer is such a case. `kernel::Array` holds one, and marking that one member
  `device` removed the cost in the BSDF. A table in `constant` memory cannot be passed by a plain
  reference, but to a template. NanoVDB's header does not compile.
* *Which Macs:* published lists give macOS 27 to every Mac with Apple Silicon, so no machine is left
  out, only a version of macOS. The rest of the release still runs on macOS 26.

**B. Macros that name each address space.**

* *For:* it runs on macOS 26, and was measured there. 99.30% of the BSDF's values have the CPU's
  bits, and the furthest is 4 units in the last place away. Nothing was faster with precise maths.
  The space of every pointer is stated, so none branches. Cycles has shipped it for years.
* *Against:* every pointer and reference in the kernel carries a word that means nothing on the
  other devices. A function that serves both spaces is written twice, or as a template, or copies
  what it reads. A forgotten mark fails only in a Metal build. glm and NanoVDB cannot carry moya's
  macros, so moya would hold types of its own in glm's place, and a copy of NanoVDB's reader.

**C. A translation through Clang, SPIR-V and SPIRV-Cross.**

* *For:* the C++ is not touched, concepts and glm included. It runs on macOS 26, gives the same
  counts as B, and is 3% slower.
* *Against:* SPIR-V for shaders, as the trial had to use it, holds no pointer in memory. moya's
  kernel structures are made of them. The trial passed each value as an argument, and its entry was
  written by hand in LLVM's own language. Moving instances need Metal's intersector, by Apple's
  documents, and SPIR-V has only the query. Stages that trace would be split or patched.
  Three tools stand between the source and the GPU, and no renderer was found that proves them
  together.

**D. A Metal kernel of its own.**

* *For:* each line suits Metal, with every feature at hand and no rule on the shared source.
* *Against:* the integrator, materials, lights and volumes are written twice and drift apart.
  ADR-0191 was made to prevent that. Nothing measured calls for it, since the BSDF compiles from the
  shared source by A and by B.

| | One source | How it reads | glm and NanoVDB | Metal's tracing | Speed | Runs on |
|---|---|---|---|---|---|---|
| A | Yes | As now | glm patched, NanoVDB's header replaced | Direct | 895 | macOS 27 |
| B | Yes | A mark on every pointer | Replaced | Direct | 860 | macOS 26 |
| C | Yes | As now | Kept | By a detour | 833 | macOS 26 |
| D | No | Two kernels | Replaced | Direct | Not measured | macOS 26 |

Speed is in millions of the BSDF's evaluations a second, with precise maths. A's is from the run on
macOS 27, where B made 896 and C 824 in 4.0. The others are from the second run.

**Why A:** every later feature of moya is written in the kernel. A alone keeps it one source that
reads as it does now, and reaches all of Metal's tracing. What A gives up is a version of macOS,
which every Apple Silicon Mac can leave. A Mac can hold macOS 27 on a second volume beside macOS 26.

**What goes with A**, decided in the same record:

* **glm stays**, so ADR-0197 stands. An overlay port patches its constants for Metal. `noexcept` and
  the names Metal reserves are defined away.
* **NanoVDB's bytes stay and its header leaves the kernel.** The header was to stay if it could be
  patched as glm is. Its tree is made of derived classes, so a patch would rewrite every node. moya
  reads the same bytes by a short reader of its own, as Cycles does. The owner
  chose that every device uses that reader, again as in Cycles, so that the kernel has one lookup
  and the CPU can check it against NanoVDB's.
* **`cmath`'s names come from a kernel header on Metal**, which writes `expm1` and `log1p` itself.
* **The pointer that `kernel::Array` holds is marked `device`** on Metal. Other pointers and
  references stay plain.
* **The kernel keeps to what Metal's language takes:** no concept, no derived structure, no `double`
  but behind a switch, and a mark on every value at program scope. C++17's type traits do what the
  concepts did. It is still compiled as C++20 elsewhere, and designated initializers stay.

### Step 3 — The record: the build and the library

Whether the kernels are compiled ahead of time or on the user's machine, and with which compiler.
Whether the library that calls Metal is written in Objective-C++ or through Apple's C++ headers.
What it exports, as the HIP library exports its `gpu::Module`. Which GPU family is the oldest it
takes, and what a newer one gains.

The macOS release needs macOS 26 already, by
[ADR-0305](../adr/rendering/0305-vulkan-kosmickrisp-is-the-driver-on-macos.md), so Metal 4.0 is on
every Mac it runs on. Metal 4.1 needs macOS 27.

**State, 2027-01-01: done.** The owner chose kernels compiled ahead of time, when a release is
built, and a library in Objective-C++. The oldest GPU is the M1's, and nothing is compiled apart for
a newer one.
[ADR-0346](../adr/offline/0346-offline-metal-kernels-are-compiled-ahead-of-time.md) is written,
and amends ADR-0304. [Devices.md](../offline/Devices.md#the-metal-back-end) states the rules, and
says that the back end is not built yet. ADR-0345 now says that a runner needs Xcode 27 to compile
the kernel, where it said macOS 27. No code, build file or workflow is changed. That is steps
[7](#step-7--the-kernel-compiles-for-metal), [8](#step-8--the-metal-device) and
[16](#step-16--ci-and-the-release).

#### What was read for this step

Read on 2027-01-01. Nothing here was run.

* **GitHub has a free runner with macOS 27.** Its label is `xcode-27`, and it was declared generally
  available on 2026-10-15. Its image of 2026-12-16 holds macOS 27.0.1 and Xcode 27.0 to 27.3, with
  27.1 the default. GitHub lists it among the standard runners that cost a public repository
  nothing, with 3 cores, 7 GB of memory and 14 GB of disk. `macos-26` has no Xcode newer than 26.6,
  so step 1's run there was refused Metal 4.1.
  ([runners](https://docs.github.com/en/actions/reference/runners/github-hosted-runners),
  [image](https://github.com/actions/runner-images/blob/main/images/macos/xcode-27-arm64-Readme.md))
* **That image should hold the Metal toolchain.** The script that builds it downloads the component
  for Xcode 26 and later, by a fix merged on 2026-10-25. The image's own list does not name it.
  ([fix](https://github.com/actions/runner-images/pull/15066))
* **Compiling Metal 4.1 needs Xcode 27, not macOS 27.** Xcode 27 runs from macOS 26.6, and step 1's
  second run compiled 4.1 on macOS 26.6.2. Loading it needs macOS 27. ([Xcode's
  versions](https://developer.apple.com/support/xcode/))
* **A Metal library holds code for no one GPU.** macOS compiles it for the GPU present, and keeps
  the result. Compiling from source on the machine does both halves there.
  ([libraries](https://developer.apple.com/documentation/metal/metal-libraries))
* **Source compiled on the machine cannot include a file**, and the compiler's `-I` option is for
  the command line alone.
  ([source](https://developer.apple.com/documentation/metal/mtldevice/makelibrary(source:options:)),
  [specification 4.1](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf),
  section 1.6)
* **`-fno-fast-math` still allows contraction within a statement.** `-ffp-contract=off` turns it
  off. (The same section.)
* **Machine code for named GPUs can be made ahead**, by `metal-tt`. macOS may invalidate it at an
  upgrade, and then compiles the library again.
  (Apple's page "Creating binary archives from device-built pipeline state objects".)
* **What the GPU families have**, from Apple's feature tables of 2026-10-23. Ray tracing and
  function pointers in compute are from Apple6. The generic address space, float atomics and Metal
  4's calls are from Apple7. Every 64-bit atomic, intersection function buffers and motion by
  component are from Apple9.
  ([tables](https://developer.apple.com/metal/Metal-Feature-Set-Tables.pdf))
* **OIDN's Metal device** takes the GPU from Apple6, a command queue of the older kind and a buffer.
  It compiles its own kernels ahead and embeds them, so its port needs the Metal toolchain too.
  Metal 3.0 is enough for it.
  ([source](https://github.com/RenderKit/oidn/tree/master/devices/metal))

How others do it, read from their sources:

| | Kernels | Calls Metal through |
|---|---|---|
| Cycles | Source, compiled on the machine and archived from macOS 15.4 | Objective-C++ |
| Open Image Denoise | Ahead, embedded in its library | Objective-C++ |
| Dr.Jit, Mitsuba 3 | Made for each scene. Fixed helpers are embedded | Objective-C++ |
| OpenUSD's Metal renderer | Not read | Objective-C++ |
| MLX | Ahead, in a file beside it. An option compiles most on the machine | metal-cpp |
| llama.cpp | Ahead, or source embedded and compiled on the machine, by an option | Objective-C |

#### What only the Mac can answer

One script can ask all of it: `scripts/portable/metal.sh`, with a part added. It needs the Metal
toolchain first, which the M1 Pro lacked in the run on macOS 27. With that installed, the script as
it is answers the first question.

1. **Does 4.1 compiled ahead give the values and the speed of 4.1 compiled on the device?** The part
   "a real stage" compares both once the toolchain is there.
2. **How long is each half of a compile?** Time the command line, the compile from source, and the
   first use of a kernel. Time that first use again in a second process, to see whether macOS keeps
   the result for a program that is in no bundle. Ask it of the BSDF and of the largest trace now,
   and of a whole stage in step 8.
3. **Does a library embedded in another load as one from a file does**, and does the signature hold?
4. **Does a library from Xcode 27.3 load on macOS 27.0?** The M1 Pro has 27.3.1, so only the runner
   can say.
5. **Does machine code made ahead spare the first wait**, for a kernel with an intersection function
   too, and how large is it?

The `macos-26` runner can check, with no GPU, that `moya_metal` loads there and says what it needs.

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

**State, 2027-01-01: researched, and waiting on the owner.** Two records are drafted. Metal nests
groups as moya's scene does, and moves instances by closely spaced matrices on every GPU. A stage
traces by an intersector that calls moya's tests. Nothing in the tree is changed, and nothing was
run. Left: the owner's two answers, then the records, the section in Traversal.md and the index.

#### What was read for this step

Read on 2027-01-01. "The specification" is Apple's [Metal Shading Language Specification
4.1](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf), and "the tables"
are its [feature tables](https://developer.apple.com/metal/Metal-Feature-Set-Tables.pdf) of
2026-10-23.

* **A query traces no motion.** The tags it may carry leave out both kinds of motion.
  (Specification, section 2.17.8)
* **Nesting fits.** An intersector passes 32 levels on the M1 and the M2, and 16 from the M3. A
  query passes 16. moya needs five: four of instances, and one for the primitives. (Tables)
* **Motion keys are evenly spaced**, and Metal interpolates the elements of two matrices. Each
  instance and each geometry has its own start, end and number of keys, and either holds still or
  vanishes outside them. (WWDC21, "Enhance your app with Metal ray tracing", and the page
  [MTLMotionBorderMode](https://developer.apple.com/documentation/metal/mtlmotionbordermode))
* **Motion by component is from Apple9, the M3.** The page of
  [MTLComponentTransform](https://developer.apple.com/documentation/metal/mtlcomponenttransform)
  gives a quaternion and does not say how it is interpolated. (Tables)
* **A payload is copied in and out.** It may hold pointers to device and constant memory, and not
  to the stage's own variables. (Specification, section 5.2.3.7)
* **An intersection function cannot start a ray**, and a box it accepts returns no `uv`. The
  distance has to lie in the ray's range and in the primitive's box. (Sections 5.1.6 and 5.2.3.8)
* **Metal may call a function twice for one primitive** unless the geometry forbids it, by
  `allowDuplicateIntersectionFunctionInvocation`. A shadow ray's filter needs that off.
* **An opaque triangle calls no function.** An instance's flag overrides its geometry's, so one mesh
  serves solid and cut-out chains. (Section 6.19.3)
* **Apple advises the intersector from the M3 on.** A query there uses more memory and turns off the
  stage that groups rays. It also advises a small payload, and a function for each routine.
  ([Tech Talk 111375](https://developer.apple.com/videos/play/tech-talks/111375/))

How others do it, read from their sources:

| | Traces by | Nesting | A moving instance |
|---|---|---|---|
| Cycles | Intersector and functions from the M3. Its own hierarchy by default before it | One level | By component from the M3, and matrices at its motion steps before it |
| MoonRay | Intersector and functions | Up to 16 levels | 64 matrices over the shutter, from its own motion |
| LuisaCompute | Intersector, and a query for its query calls | Not read | Matrices or components, as the caller chooses |

Cycles had [a report](https://projects.blender.org/blender/blender/issues/135659) of wrong blur on a
turning object, which matrices at too few steps caused. MoonRay's source gives the same reason for
its 64.

How far apart the matrices may be was worked out, not measured. Halfway between two keys an object
that turns shrinks by one less the cosine of half the turn:

| Turn between keys | Shrinks by | Keys for a full turn | Memory |
|---|---|---|---|
| 20 degrees | 1.5% | 19 | 0.9 KB |
| 5 degrees | 0.1% | 73 | 3.4 KB |
| 1 degree | 0.004% | 361 | 17 KB |
| 0.5 degrees | 0.001% | 721 | 34 KB |

A ray leaves a surface about 0.0015% to 0.003% of its coordinate away. An object as large as its
distance from the origin needs about 0.6 degrees between keys, and a smaller or farther one needs
fewer keys. The errors of nested instances add up, so each level takes a share.

#### What only the Mac can answer

One script can ask all of it: `scripts/portable/metal.sh`, with cases added to its trace part. The
M1 Pro answers all but the last.

1. **Do closely spaced matrices match `transformAt()`** to the bound above, with uneven samples and
   with motion at two levels?
2. **What do many keys cost?** Time the moving instances with 2, 8, 64 and 512 keys.
3. **Do four nested levels trace**, and name the chain of instances in order?
4. **Is a function called once for each primitive** with duplicates off? Count the calls for stacked
   cut-out triangles and for boxes, and compare the light a shadow ray keeps with the CPU's.
5. **What does the payload's size cost?** Time the filters as they would be carried, and a figure's
   front, against an empty one.
6. **Can kernel code use the payload where it lies**, or is it copied to the stage's memory first?
   The specification does not say. Cycles copies.
7. **Is a hit at exactly the ray's end left out**, as moya's rays need? Metal's range includes it.
8. **What do the motion tags cost a still scene?** This decides whether a stage is compiled twice.
9. **Is a query refused** when it carries a motion tag, as the specification says?
10. **On an M3 or newer alone:** the speed of the intersector against a query, and how the rotation
    is interpolated. The project has no such Mac.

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
CI's part changes, and stays within the free plan. [CI's run](#what-cis-mac-measured) found that the
`macos-26` runner cannot compile Metal 4.1, and that its GPU shades and does not trace. That holds
for `macos-26` alone. [The `xcode-27` runner](#what-githubs-macos-27-runner-measured) compiles 4.1,
ahead of time too. Its GPU does not trace either, and it runs a plain pointer wrongly without an
error. No picture can therefore be checked on a free runner, and the owner's Mac checks them.
Compiling the kernels needs no GPU, so a job on `xcode-27` can compile every one with warnings as
errors.

### Step 7 — The kernel compiles for Metal

Every kernel header compiles for Metal under ADR-0345's rules, with warnings as errors, without
contraction or fast maths. `Vendor.h` gains Metal's names. moya's reader of NanoVDB's bytes takes
the place of NanoVDB's header on every device, and a case checks it against that header on the CPU.
The volume renders are timed before and after. `Triangle.h` gains a form with no `double` for Metal.
The gate and [Kernel.md](../offline/Kernel.md) state the new rules.

The option `V3D_MOYA_METAL` and the compile are this step's, by ADR-0346. Xcode's Metal compiler
makes one Metal library ahead of time, and the configure stops with the reason when it cannot. The
configure can also be given a library that another machine compiled.

A suite of kernel values gives the CPU's results on the GPU, within the rounding each function
allows.

### Step 8 — The Metal device

`gpu::MetalDevice` in libmoya and the library it loads at run time, with no Metal type in libmoya.
The library is `moya_metal`, in Objective-C++ with automatic reference counting, and holds the
compiled kernels inside itself. The gates and cpplint learn to read `.mm` files. The device
allocates, copies, loads kernels and launches over a `gpu::Region` in blocks. It opens from
macOS 27, on a GPU of the M1's family or newer that traces rays, or says why not. On macOS 26 the
library loads and gives that reason. macOS can end a launch that holds the GPU too long, so the step
measures how large a block may be. The device suite's cases for HIP run here too.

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

The guiding field trains on every family the device takes. Metal's language has no 64-bit atomic
addition, so every GPU adds in two halves: it adds the low half, reads what was there before, and
carries into the high half. Nothing reads a total until every thread has ended, so the sum is
exact. The step checks the totals against the CPU's sums of the same values, and times them.

### Step 13 — The session, and choosing the GPU

`metal` is a back end a user can name, with an index, beside `cuda` and `hip`. A render that asks
for a GPU on a Mac gets Metal's. The session, the editor's render view and the Hydra delegate
render on it, and take edits as they do on HIP. A material with OSL gives its defaults, and the log
names it.

### Step 14 — Denoising on the device

OIDN's port builds its Metal device on macOS. OIDN compiles its own kernels ahead of time, so the
port needs Xcode's Metal toolchain as well. The denoiser reads the film's buffers with no copy,
on the queue the library made. Where OIDN cannot open the device, the CPU denoises, and the log
says why.

### Step 15 — The GPU against the CPU

Every reference render is rendered on the Apple GPU, and lies within the tolerance `film/Compare.h`
measures of the CPU's committed picture. The cases are the ones HIP and CUDA run. Each runs with
guiding on and off where the HIP suite does. The script runs them on the M1 Pro, and the state note
holds the results. No newer GPU is at hand. The documents say which families have run, as they do
for HIP.

### Step 16 — CI and the release

A small job on GitHub's `xcode-27` runner compiles the Metal library and hands it on, as ctest's
`release-packages` job hands on packages. CI's macOS job and the release stay on `macos-26`. They
build `moya_metal` with that library inside it, and check that it loads there and says what it
needs. Moving the whole release to `xcode-27` would leave macOS 26, the oldest version it supports,
with no run of the suites. The new job takes one of the five macOS jobs that run at once. CI also
runs whatever cases ADR-0350 gives it.

The bundles of [MacosHomebrew](MacosHomebrew.md) carry `moya_metal`, signed as the rest is. A
release's checklist gains a render on an Apple GPU. The time and the space the Metal compiler takes
on a runner are recorded.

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
