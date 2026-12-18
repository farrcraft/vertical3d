# ADR-0288: Offline: a device without OSL gives its outputs' defaults

**Status**: accepted
**Date**: 2026-12-07
**Tags**: offline, shaders
**Documented in**: [offline/Osl.md](../../offline/Osl.md#making-and-running-a-group)

## Context

OSL runs on the CPU and through OptiX, and has no back end for AMD's GPUs. Its C++ back end does
not compile for one, since it needs OSL's own operations built for that GPU. A material's OSL
nodes are groups inside moya's program, so a device that cannot run OSL can still run the rest of
the material. Cycles renders a material through its own nodes on such a device and says nothing.
Each device gives one picture of its own on every run.

## Decision

On a device that cannot run OSL, each group's instruction writes the defaults of the group's
outputs, and the rest of the program runs as on any other device. The render stays on that
device and reports, once, each material whose OSL it left out. moya.exe, the editor's render and
the Hydra delegate do the same, and a scene cannot ask for anything else.

## Alternatives

### The render on the CPU
- **For**: The picture is the CPU's, with every OSL node in it.
- **Against**: A scene with one OSL node renders at the CPU's speed, on a machine whose user
  asked for its GPU.
- **Rejected because**: One node would decide the device of the whole render.

### OSL groups run on the host for the GPU's paths
- **For**: The picture is the CPU's, and every other part of shading stays on the GPU.
- **Against**: Each wave waits for the host, and a group that traces needs a copy of the scene
  that the CPU can traverse. No renderer is known to work this way.
- **Rejected because**: The GPU would spend each wave waiting for the host, and a second copy of
  the scene would be held only to trace from shading.

### Groups compiled for the GPU through OSL's C++ back end
- **For**: The picture is the CPU's, at the GPU's speed.
- **Against**: OSL's own operations are built for the host and CUDA alone, and its strings are
  objects of the host.
- **Rejected because**: It does not compile for an AMD GPU.

### The render refused
- **For**: No picture differs from what the scene describes.
- **Against**: A scene that renders everywhere else gives nothing on that machine's GPU.
- **Rejected because**: A picture with the OSL part left out, and a report that says so, is more
  use than none.

## Consequences

- **Gains**:
  - A scene with OSL in it renders on every device, at that device's speed.
  - The MaterialX part of a material renders as it does elsewhere.
  - Every client behaves the same, and says what it left out.
- **Costs**:
  - The HIP device's picture of an OSL material differs from the CPU's wherever OSL feeds it.
  - An OSL surface takes its fallback there, since the whole surface is the group's.
  - A user who needs the OSL part has to ask for the CPU device.
- **Revisit when**: OSL can compile a group for an AMD GPU, through a back end of its own or its
  C++ back end.
