# ADR-0298: Offline: a guiding field trains in doubling iterations, then freezes

**Status**: accepted
**Date**: 2026-12-13
**Tags**: offline, testing
**Amends**: [ADR-0194](0194-offline-stateless-samples-one-picture-per-device.md)
**Documented in**: [offline/Integrator.md](../../offline/Integrator.md#path-guiding)

## Context

A guiding field is trained from the render's own samples, so a guided sample depends on the
samples before it, and not only on its pixel, index, dimension and seed. moya promises one
picture on every run on any thread count, however samples are split into passes, after a
checkpoint is resumed, and after a session is edited. Threads add training samples in any order,
and a sum of floats changes its bits with the order of its terms. Cycles trains on a render's
first samples and then freezes the field, Hyperion trains to the end and weighs its iterations by
their variance, and V-Ray trains in a pass it throws away. moya carries four wavelengths, and a
quadtree counts one weight.

## Decision

The field is updated at each power of two samples a pixel, from that iteration's samples alone,
and freezes at a limit, 128 by default, with every sample kept in the picture at full weight.
Each training sample adds the luminance of its light to the tree as a 64-bit fixed-point
integer, so any order gives the same tree. A checkpoint holds the tree, and an edit
that restarts a session resets it.

## Alternatives

### A training pass thrown away
- **For**: The whole picture is drawn from one fixed field, and ADR-0194 holds for every sample
  in it.
- **Against**: The training pass's samples are lost, and an interactive session shows nothing
  until the pass ends.
- **Rejected because**: Samples drawn with a young field are unbiased, so throwing them away
  only wastes them.

### Training to the end, iterations weighed by their variance
- **For**: A long render keeps learning, and early samples count for less as later ones improve.
- **Against**: The weights are estimated from the samples they weigh, which adds a small bias.
  The film holds an image for each iteration, and no sample is ever stateless.
- **Rejected because**: It gives up unbiased pictures and stateless samples for a gain that only
  long renders see.

### Float sums, sorted before each update
- **For**: The tree keeps float energies, as Open PGL's deterministic mode keeps them.
- **Against**: Each update sorts every sample it trains on, and a GPU would have to sort too.
- **Rejected because**: Integer sums are exact in any order, on the CPU and under a GPU's
  atomics, with no sort.

### A field kept across an edit that cannot change light
- **For**: A camera move need not train again.
- **Against**: A fresh render of the edited scene trains a different field from different
  samples, so the session would end with other bytes.
- **Rejected because**: An edited session must end with the bytes of a fresh render.

### The four wavelengths' mean, or the hero's value, as the weight
- **For**: Radiometric, and the hero's value costs nothing to compute.
- **Against**: Wavelengths the film barely sees steer the field as much as those it sees most,
  and one wavelength's value is noisier than the sample's luminance.
- **Rejected because**: Luminance spends samples where the picture's error is.

## Consequences

- **Gains**:
  - A guided render gives one picture on every run, on any thread count and pass split, and
    after a checkpoint is resumed or a session is edited.
  - Every sample counts, and after the freeze a sample depends only on its pixel, index,
    dimension, seed and the frozen field.
- **Costs**:
  - A pass is split at each update, so the first passes of a guided render run in smaller parts.
  - The field stops learning at the freeze, and a long render gains nothing more from guiding.
  - Fixed-point sums need a scale that holds the brightest sample without losing the dimmest.
  - Every edit trains the field again from nothing.
- **Revisit when**: renders that run long past the freeze show the frozen field as their largest
  error.
