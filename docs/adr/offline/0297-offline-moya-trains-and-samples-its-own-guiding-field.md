# ADR-0297: Offline: moya trains and samples its own guiding field

**Status**: accepted
**Date**: 2026-12-13
**Tags**: offline, build, volumes
**Documented in**: [offline/Integrator.md](../../offline/Integrator.md#path-guiding)

## Context

Path guiding learns where light arrives from while a render runs, and samples directions from
what it learned. Open PGL is the one guiding library, and Cycles, Karma and V-Ray use it on the
CPU alone, while RenderMan's RIS guides with an SD-tree of its own. Open PGL's field is the same
on every run only for one device width, one build, one compiler and one version, and its API
gives no access to the field's tree or mixtures. Its training samples carry one float, and moya
carries four wavelengths. moya runs one kernel source on the CPU and on its GPUs, and each device
must give one picture on every run.

## Decision

moya trains a guiding field of its own on the host and samples it in kernel code on every device.
The field is Müller and others' SD-tree: a binary tree over space whose leaves hold a quadtree
over directions, on surfaces and in volumes alike. Guiding is off by default, and a render's
options turn it on.

## Alternatives

### Open PGL on the CPU
- **For**: A mature fitting that learns from few samples, guiding in volumes and of the chance to
  scatter, and a maintainer that keeps it current.
- **Against**: The field changes with Open PGL's version, so updating the port changes every
  guided reference. moya would have to pin Open PGL to its 4-wide device on every instruction
  set, carry a port, and reach it by address from the CPU's libraries. A GPU would render
  unguided, and its picture would differ in noise from the CPU's.
- **Rejected because**: moya cannot control what makes the field the same on every run, and the
  CPU and the GPUs would render the same scene by different methods.

### Open PGL trains, and moya samples
- **For**: Open PGL's fitting with moya's sampling on every device.
- **Against**: No API gives the field. Its stored file is a private format of arrays at the
  device's width, which changes with the version.
- **Rejected because**: Only a private format could carry the field across.

### A mixture of von Mises-Fisher lobes of moya's own
- **For**: Learns from fewer samples than a quadtree, holds a leaf in a few lobes, and gives an
  exact product with the cosine. Open PGL uses it by default.
- **Against**: Its expectation-maximisation fitting depends on the order of its samples unless
  they are sorted first, and its lobes have to be re-fitted rather than refined when the tree
  splits.
- **Rejected because**: A quadtree is built from sums alone, which exact sums keep the same from
  any order of samples, and it is sampled exactly by the same code on every device.

### Guiding on by default
- **For**: A scene lit through a gap improves without the user asking.
- **Against**: Training costs time at the start of a render, a scene lit directly gains nothing,
  and every reference render's noise would change.
- **Rejected because**: Cycles leaves it off for the same reasons, and the scenes that need it are
  the user's to name.

## Consequences

- **Gains**:
  - Every device samples the same field, and moya's own code decides that it is the same on
    every run.
  - A training sample can weigh the four wavelengths as moya chooses.
  - No port, no build option and no new dependency. ADR-0187's rule for algorithms holds.
- **Costs**:
  - moya writes and maintains the field's training, its tree's refinement and its sampling, on
    surfaces and in volumes.
  - A quadtree needs more samples to train than a mixture, and gives no exact product with a
    cosine or a BSDF.
  - Advances in Open PGL's fitting reach moya only when moya adopts them.
- **Revisit when**: Open PGL gives its field as plain arrays and keeps it the same across widths
  and builds, or a quadtree's training cost dominates guided renders.
