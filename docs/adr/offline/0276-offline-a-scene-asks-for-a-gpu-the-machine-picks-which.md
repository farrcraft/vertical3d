# ADR-0276: Offline: a scene asks for a GPU, the machine picks which

**Status**: accepted
**Date**: 2026-12-03
**Tags**: offline, files
**Documented in**: [offline/Devices.md](../../offline/Devices.md#choosing-a-device)

## Context

A build may hold both GPU back ends, and a machine both an AMD and an NVIDIA GPU, or several of
one. A scene, a RIB file and an editor document travel between machines and to a farm, whose
GPUs differ from the author's. Which GPUs a machine has, and which of them is free, is known only
on that machine. A render asked of a GPU that does not open renders on the CPU, and says why.

## Decision

A scene, moya.exe's `--device` and the editor's render settings keep naming only `cpu` or `gpu`.
Which back end and which of its GPUs opens is chosen on the machine, by an option of moya.exe or
an environment variable every host reads. With no choice made, the first GPU of the first back
end in a fixed order that opens is used.

## Alternatives

### A kind for each back end
- **For**: A scene says exactly what renders it, and needs no setting beside it.
- **Against**: A scene names hardware that one machine has and another lacks, so it renders on
  the CPU on a farm of the other vendor's GPUs until it is edited. Choosing among several GPUs of
  one vendor still needs a setting on the machine.
- **Rejected because**: Cycles, Arnold, RenderMan XPU and Karma XPU each keep the scene to CPU or
  GPU and choose the GPU on the machine, for the same reason.

## Consequences

- **Gains**:
  - A scene renders on any machine's GPU without an edit.
  - Files already written stay valid, since `cpu` and `gpu` keep their meaning.
  - A farm or a user with several GPUs chooses without touching the scene.
- **Costs**:
  - A scene cannot ask for one vendor, so a picture that must come from one GPU depends on the
    machine's setting, and the log must name the device to show which rendered.
  - A setting outside the scene is easy to forget, and on a machine with both GPUs the default
    picks one the user may not expect.
- **Revisit when**: The editor gains preferences of its own that hold settings for a machine, or
  a render splits one picture across several GPUs at once.
