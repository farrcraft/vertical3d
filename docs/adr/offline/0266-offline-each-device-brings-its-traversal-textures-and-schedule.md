# ADR-0266: Offline: each device brings its traversal, textures and schedule

**Status**: accepted
**Date**: 2026-11-30
**Tags**: offline, build
**Documented in**: [offline/Devices.md](../../offline/Devices.md)

## Context

moya.exe and the editor choose the device a render runs on when they start, and the HIP device is
a library libmoya loads at run time and cannot name. The CPU runs a pass as one fused launch, and a
GPU runs it as a loop of kernels that the host steers by the counts of its queues. A device's
traversal and texture access are types of its own, and kernel parameters are built from them. Kernel
code has no virtual call, and a virtual call once per pass costs nothing.

## Decision

Host code holds a `Device`, which holds memory, builds the device's traversal from an assembly,
makes its texture access, and makes the work that runs a pass, the hit view and traced rays. Each
device's parameter types, entry points and schedule stay inside that device. Host work, such as
building the hierarchy, the light tree and displacement, runs on the CPU whichever device renders.

## Alternatives

### A table of entry points for each device
- **For**: The CPU's instruction sets already load as one, and a device library loaded at run time
  needs a table at its boundary in any case.
- **Against**: The host still builds each device's parameter types. A GPU's pass is a loop the host
  steers, which a table of kernels does not hold.
- **Rejected because**: It moves the CPU's boundary up to the host without hiding what differs.

### The host's code as templates over the device type
- **For**: No virtual call, and every type stays concrete. Mitsuba 3 instantiates its renderer once
  for each variant.
- **Against**: The device is chosen at compile time, so a run-time choice needs a switch over every
  instantiation. A device libmoya cannot name would have to instantiate libmoya's host code
  inside its own library.
- **Rejected because**: The device is chosen at run time and the HIP device is loaded at run time.

### Host work on the device that renders
- **For**: A large scene's light tree and displacement build faster on a GPU.
- **Against**: Each device would bring its own builder for every structure, and host work that runs
  kernel code would need the device's textures.
- **Rejected because**: One builder serves every device, and the CPU's texture cache already holds
  what host work reads.

## Consequences

- **Gains**:
  - libmoya's host code names no device but `Device`, so a device is added without touching it.
  - The CPU keeps its fused path and a GPU its queues, each behind the same calls.
  - A device that wraps several devices, to render one picture on more than one, fits the seam.
- **Costs**:
  - `Device` grows from memory alone to the operations a render needs, and each device implements
    all of them.
  - A GPU render has a CPU device beside it, and its threads, for host work.
  - Host work cannot use the GPU, so a scene's build time is the CPU's on every device.
- **Revisit when**: Host work becomes the larger part of an edit's time on the GPU, or a device
  cannot build its traversal from an assembly.
