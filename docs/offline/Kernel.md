# Kernel code

This page is for anyone writing moya's kernel code. Kernel code is the part of moya that
every device compiles from one source: the CPU, HIP and CUDA.
It lives in `moya/libmoya/kernel/`, in the namespace `v3d::moya::kernel`. Everything outside that
directory is host code, which calls kernel code and is never called by it.

## The rules

Kernel code compiles under the rules a GPU compiler imposes. On the CPU, the kernel target and
[`kernel.ts`](../contributing/Gates.md) enforce them between them, so a breach fails in a build
without a GPU back end. A build with the HIP or the CUDA back end also compiles every kernel
function a device launches for the GPU, and that compile fails on a function a kernel reaches
that is not marked. Devices.md describes the compile for [HIP](Devices.md#the-hip-back-end) and
for [CUDA](Devices.md#the-cuda-back-end).

| Rule | Why | Enforced by |
|---|---|---|
| No exceptions: no `throw`, `try` or `catch` | A GPU has no unwinding | The target, and the gate |
| No RTTI: no `dynamic_cast` or `typeid` | A GPU compiler has none | The target, and the gate |
| No virtual functions | A GPU has no virtual call. A choice between kinds is a `switch` over a tag | The gate |
| No allocation: no `new`, `delete`, `malloc` and its kin, and no type that allocates, such as `std::vector`, `std::function` or anything from boost | A GPU allocates nothing per thread. Memory comes from the device layer, sized before a launch | The gate |
| Includes only kernel headers, glm, NanoVDB's `nanovdb/NanoVDB.h`, and `cfloat`, `climits`, `cmath`, `cstddef`, `cstdint`, `limits` and `type_traits`. `Atomic.h` alone may also include `atomic` | These are what every device compiler provides, with the two libraries whose code runs on every device | The gate |
| C++20 | The newest standard both HIP and nvcc accept. The rest of the tree is C++23 | The target |
| No multiply and add fused into one rounding | MSVC, Clang and GCC then round kernel code alike | The target, for itself and for every source that links it |
| Every function carries `MOYA_KERNEL`, but one defaulted on its first declaration | A GPU compiler builds a function for the device only when it is marked. It builds a defaulted function for both, and nvcc warns that the qualifiers on one are ignored | The HIP and CUDA builds, for a function a kernel reaches, and review |
| Every table at namespace scope carries `MOYA_KERNEL_DATA` | A GPU compiler places a copy in device memory only when it is marked | Review |
| A constant of a class type, such as a glm vector, is a `MOYA_KERNEL` function that returns it | nvcc's device code cannot read a constant variable of a class type through a reference | The CUDA build |
| `isNan`, `isInfinite`, `isFinite` and `copySign` from `kernel/Float.h`, never `std::isnan`, `std::isinf`, `std::isfinite` or `std::copysign` | nvcc with MSVC's standard library builds those four for the host alone. Every other function of `cmath` that kernel code calls is built for both | The gate, and the CUDA build |
| Every header is included by `Kernel.cxx` | A header is compiled under the kernel's rules only through a source of the kernel target | The gate |

A deleted function, `= delete`, is not an allocation, and the gate does not report one.

Kernel code that LLVM's Clang compiles into moya's services to OSL calls `largerOf`, `smallerOf`
and `log2Of` from `kernel/Float.h` in place of `std::fmax`, `std::fmin` and `std::log2`. Clang's
CUDA headers give the float overloads of those as functions the services' module calls and never
defines. The services' case of the OSL suite finds such a call.

A function only a GPU compiler builds, as `kernel::texture::Pages::texel()` is, may call the
GPU's atomics. A HIP source includes HIP's runtime before the kernel header, and nvcc and Clang
declare the atomics for CUDA themselves.

Kernel code that every device runs adds to a 64-bit total that many threads share through
`addAtomic` in `kernel/Atomic.h`. It adds through a GPU's `atomicAdd`, and through
`std::atomic_ref` on the CPU. `Atomic.h` alone may include `atomic`, and only its CPU branch
does.

Vectors, matrices and quaternions are glm's, with glm's SIMD intrinsics left off. glm marks each
of its functions as host and device code under HIP and nvcc. Sampled spectra and the lanes of a
SIMD traversal are moya's own types.

Background: [ADR-0191](../adr/offline/0191-offline-one-c-kernel-source-for-every-device.md),
[ADR-0197](../adr/offline/0197-offline-kernel-code-uses-glm-for-vectors-and-matrices.md)

## The rules for Metal

moya has no Metal back end. Nothing compiles kernel code for Metal, no gate checks these rules, and
some kernel code breaks them. They are the rules a Metal back end compiles kernel code under, so new
kernel code follows them beside [the rules above](#the-rules).

Metal compiles the same kernel source as every other device, as Metal 4.1, which runs from macOS 27.
On an older macOS, moya renders on the CPU. Metal's language is based on C++17 and has no standard
library. It sorts memory into address spaces: `thread` for a function's own values, `device` for
buffers and `constant` for values at program scope.

| Rule | Why |
|---|---|
| A pointer or a reference names no address space. The two exceptions are the pointer that `kernel::Array` holds, which is marked `device` on Metal, and code that Metal alone compiles | In Metal 4.1 a plain one reaches `thread` and `device` values. One read from a buffer can cost a branch where it is used, and the mark removes it |
| An `Array` refers to device memory alone, never to a function's own values | Its pointer is marked `device` |
| A table at namespace scope is read by its name. It is passed by reference only to a template | A plain reference to a `constant` value is refused, but for a template's parameter |
| A call whose arguments share one template parameter names that parameter where one argument is in device memory and another is not | Metal deduces a different type from each, and refuses the call |
| Every value at namespace scope and every static member is marked as constant memory, a single `constexpr` value as well as a table | Metal refuses one that is not |
| No `concept` and no `requires`. A structure that C++17's type traits choose asks the same question | Metal's language has neither |
| No derived structure. A structure holds the other as a member | Metal refuses a derived structure |
| No `double`, but behind a switch that gives Metal another form, and no `long long` | Metal has neither type |
| No `cbrt`, `erf` or `hypot` | Metal's library lacks them, and `expm1` and `log1p`. A kernel header gives Metal those last two, and the names of `cmath` that kernel code calls |
| No multiply and add fused into one rounding, and no fast maths | Metal's results then stay close to the CPU's |

Kernel code is still C++20 on the other devices. Designated initializers, `if constexpr` and lambdas
compile for Metal too. `kernel` and `vertex` are words of Metal's language. A Metal build defines
them away, so the source keeps them as names.

Metal has no atomic addition to 64 bits. `addAtomic` needs a form for Metal that adds in two halves
of 32 bits.

Vectors and matrices are glm's on Metal too. glm's overlay port is to patch its constants, and a
Metal build defines `noexcept` away.

NanoVDB's header does not compile for Metal, because each level of its tree is a derived class. A
short reader of moya's own, which reads the same bytes, is to take the header's place in kernel code
on every device. Host code keeps NanoVDB's tools.

Background: [ADR-0345](../adr/offline/0345-offline-kernel-code-compiles-as-metal-4-1-source.md)

## Reading a grid

Kernel code reads a volume's grids through NanoVDB's own header, by way of
`kernel/volume/Nano.h`, which a kernel header includes in its place. NanoVDB marks its functions
for the same compilers `MOYA_KERNEL` marks moya's. MSVC reports code it cannot reach in NanoVDB's
header once it inlines it, so `Nano.h` switches that warning off around it. NanoVDB chooses its
type traits by `__cplusplus`, so the kernel target compiles with `/Zc:__cplusplus` on MSVC, and so
does every source that links it.

[Volumes.md](Volumes.md#grids) states how a grid is held, looked up and bounded.

Background: [ADR-0245](../adr/offline/0245-offline-grids-are-held-as-nanovdb-on-every-device.md)

## Reaching a traversal

Kernel code names no device's traversal. A stage that traces rays takes its traversal as a template
parameter, and a device instantiates the stage with its own: the CPU's is `device::cpu::Traversal`,
and `kernel::geometry::BruteForce` is the oracle every traversal is checked against. A traversal
gives `nearest(ray, filter)` and `any(ray, filter)`, which the concept `Traversal` names.
[Traversal.md](Traversal.md#the-traversal-a-stage-takes) states the rules, and
[Devices.md](Devices.md#the-cpus-instruction-sets) the CPU's builds for each instruction set.

Background: [ADR-0204](../adr/offline/0204-offline-stages-take-their-traversal-as-a-type.md)

## Reaching textures

Kernel code names no device's texture access either. A stage that runs a material's program takes
the access as a second template parameter, after its traversal. A device instantiates the stage
with its own: the CPU's is `device::cpu::Textures`, and `kernel::texture::Resident` is the oracle
every access is checked against. An access gives a texel of a texture's level, which the
concept `kernel::texture::Texels` names. [Textures.md](Textures.md#the-texture-access) states the
rules.

Background: [ADR-0229](../adr/offline/0229-offline-stages-take-their-texture-access-as-a-type.md)

## What a function takes

The integrator's inputs are `integrate::Paths`: the film, the camera, the sampler, the scene's
surfaces, volumes and lights, the tables, the settings, the records a pass keeps, the traversal and
the texture access.

- **A function that traces a ray or writes a record takes the whole `Paths`.** That is each stage of
  a path, the shadow ray, and the functions that record events, coverage and a denoiser's
  features. A function that calls one of them takes it too.
- **Every other function takes the parts it reads**: the lights, the surfaces, the volumes, the
  settings, the sampler, the RGB table or the texture access, each by itself. A function that
  reads the texture access is a template over it alone.

A helper's signature then says what it depends on, and a test or another stage can call it with
only those parts.

## The kernel target

`v3dlib_moya_kernel` is a static library built from `moya/libmoya/kernel/CMakeLists.txt`.

- **It compiles as C++20**, without exceptions and without RTTI. Under MSVC it has no `/EH` flag
  and defines `_HAS_EXCEPTIONS=0`, so the standard headers do not throw. The top-level build
  leaves `/EHsc` off any target whose `V3D_KERNEL` property is on, and puts it on every other.
  Under Clang and GCC it has `-fno-exceptions` and `-fno-rtti`.
- **Its contraction rule is PUBLIC.** A source that links the target and compiles a kernel header
  gets `-ffp-contract=off` under Clang and GCC too, so a kernel function inlined into host code
  rounds as it does in the kernel. MSVC's `cl` fuses only under `/fp:contract` or `/fp:fast`,
  which the tree never gives.
- **`Kernel.cxx` includes every kernel header**, and does nothing else. Each include carries
  `// IWYU pragma: keep`, since clang-tidy otherwise finds nothing in the file that uses it.
- **`Qualifiers.h` defines `MOYA_KERNEL`**: `__host__ __device__` under nvcc and HIP, and
  nothing on the CPU. It defines `MOYA_KERNEL_DATA` too: `__device__` under nvcc and HIP, and
  nothing on the CPU.

## Building moya without the apps

`V3D_BUILD_MOYA` adds `moya/` to a build whose `V3D_BUILD_APPS` is off: libmoya, the kernel
target, `moya.exe` and moya's suite. moya needs neither a window nor a device, so the Linux job
that builds the api libraries under the sanitizers builds and tests moya too. The api libraries
moya links are added to a narrowed `V3D_LIBRARIES`. Without the apps, moya has no icon and no
install rule.
