# ADR-0302: Offline: smooth dispersion ends the secondary wavelengths

**Status**: accepted
**Date**: 2026-12-13
**Tags**: offline, colour, volumes
**Documented in**: [offline/Spectra.md](../../offline/Spectra.md#dispersion)

## Context

A path carries four wavelengths in one direction, and a dispersive dielectric refracts each
wavelength by its own index. A smooth interface sends each wavelength along its own single
direction, so only one of them can follow the path's ray. A rough interface gives each wavelength
a lobe, and every lobe has a density for the direction one wavelength drew. pbrt-v4 ends the
secondary wavelengths at any dispersive surface, and Cycles, which carries RGB, picks one
wavelength at the first and weighs it by that wavelength's colour. moya's RGB build carries
three channels and no wavelengths.

## Decision

At a smooth dispersive surface the secondary wavelengths end and the hero goes on alone. At a
rough one all four go on, each weighed by MIS over the four lobes' densities for the hero's
direction. The RGB build picks one channel by a draw at its first dispersive surface, and the
path goes on in that channel alone, at the fixed wavelength thin film uses for it.

## Alternatives

### The secondary wavelengths end at every dispersive surface
- **For**: One rule for smooth and rough, as pbrt-v4 has it.
- **Against**: A rough dispersive surface throws away three wavelengths it could keep, so its
  colour is noisier.
- **Rejected because**: A rough lobe has a density at every wavelength, so MIS keeps all four
  without bias.

### Four paths, one for each wavelength
- **For**: No wavelength ends, at a smooth surface or a rough one.
- **Against**: A path state holds one ray, and a GPU's queues size each stage by its paths.
- **Rejected because**: The path state and every device's queues would change for one material.

### No dispersion in the RGB build
- **For**: The RGB build never reads a wavelength, as it never does elsewhere.
- **Against**: The RGB build's picture of dispersive glass would show no colours where the
  spectral picture does.
- **Rejected because**: A channel picked by a draw splits white light into three colours, as
  Cycles renders it.

## Consequences

- **Gains**:
  - Glass splits white light into colours, as OpenPBR defines it.
  - Rough dispersive glass keeps the four wavelengths' colour noise low.
  - A material whose dispersion scale is zero renders the bytes it rendered.
- **Costs**:
  - A path through smooth dispersive glass carries one wavelength from there on, so its colour
    is noisier, and spectral MIS in a medium after it weighs the hero alone.
  - The BSDF library reads the wavelength to find the index, where kernel code otherwise never
    reads one.
  - The RGB build's dispersion has three colours, not a spectrum.
  - OSL's `dielectric_bsdf` has no dispersion, so an OSL surface never disperses.
- **Revisit when**: a path state can carry more than one ray.
