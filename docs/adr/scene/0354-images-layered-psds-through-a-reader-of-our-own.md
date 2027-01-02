# ADR-0354: Images: layered PSDs through a reader of our own

**Status**: accepted
**Date**: 2026-12-30
**Tags**: images, files, editor
**Amends**: [ADR-0324](0324-images-production-formats-through-openimageio-colour-apart.md)
**Documented in**: [api/ProductionImages.md](../../api/ProductionImages.md)

## Context

A cut-out figure is painted as one file of layers, and PSD is the format most paint programs
write. A figure needs each layer's id, full name, group, place, visibility, opacity, blend mode,
mask and pixels. OpenImageIO reads a PSD's layers as images, and gives only their pixels, place
and short name. The files come from other people's programs, so a damaged one has to be refused
safely.

## Decision

The production image library reads the layers of PSD and PSB files with a reader of its own, for
RGB and grey files. OpenImageIO still reads every flat image, a PSD's merged picture among them.
No other layered format is read.

## Alternatives

### OpenImageIO for the pixels, with our own reading of the layer records
- **For**: The code that unpacks pixels is shared with other production tools.
- **Against**: Masks are lost, because OpenImageIO unpacks them and does not give them. Each file
  is parsed twice, and the two have to agree on the number of each layer.
- **Rejected because**: A masked layer would not look as it was painted.

### PhotoshopAPI
- **For**: It reads and writes PSD and PSB, with groups and pixel masks, and is maintained.
- **Against**: It does not model a layer's id. Its authors call it early in development. It is not
  in vcpkg, and it brings several libraries the tree does not use.
- **Rejected because**: It lacks the id, and most of it edits files, which nothing here does.

### psd_sdk
- **For**: It is small, long used, and gives names, groups, masks and every compression.
- **Against**: It does not give a layer's id. PSB support is in a fork. It is not in vcpkg.
- **Rejected because**: It would have to be changed and kept as a fork of our own.

### OpenRaster as well as PSD
- **For**: It is an open format, and Krita and GIMP write it.
- **Against**: It is a second reader with rules of its own for groups and blend modes.
- **Rejected because**: The programs that write it also write PSD.

## Consequences

- **Gains**:
  - A layer reads with everything a figure uses, its id and its mask among them.
  - No dependency is added.
  - A file's faults are reported in the library's own terms.
- **Costs**:
  - The tree owns a parser of a large format that is documented in part, and has to fuzz it.
  - What a new version of a paint program writes can need a change here.
  - A PSD's flat picture and its layers are read by two pieces of code.
  - CMYK, Lab and indexed files have to be converted before they are read.
- **Revisit when**: OpenImageIO gives a layer's id, group, mask and blend mode, or artists need a
  format that is not PSD.
