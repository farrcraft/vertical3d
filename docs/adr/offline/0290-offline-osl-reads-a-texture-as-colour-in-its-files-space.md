# ADR-0290: Offline: OSL reads a texture as colour in its file's space

**Status**: accepted
**Date**: 2026-12-09
**Tags**: offline, colour, textures
**Documented in**: [offline/Materials.md](../../offline/Materials.md#what-an-osl-shader-reads)

## Context

moya makes every image into a tiled texture before a render, and converts a colour image into
ACEScg when it does, so each level averages light. An image node names its file's colour space
or that it holds data, but an OSL shader names only a file, inside its code. OSL 1.14 gave
`texture()` a `"colorspace"` option, but OSL 1.16 drops it before the renderer's services see
it. Cycles converts an image an OSL shader reads into its scene-linear space, and chooses the space
from the file when none is named. Arnold and RenderMan bake a conversion into the texture files
their texture managers make.

## Decision

A texture an OSL shader reads is a colour texture in its file's own colour space, converted into
ACEScg, as an image node that names no colour space reads one. The space is found from the file
as the texture maker finds it: an EXR file's chromaticities, and sRGB for any other image.

## Alternatives

### Read the file's values as data
- **For**: OSL and OpenImageIO return a texture's stored values, so a shader written for
  OpenImageIO's own texture system reads the same numbers. A normal or roughness map in an 8-bit
  file is read as it is.
- **Against**: A colour map in an sRGB file is read as encoded values in no known space, and a
  shader has to linearise it and convert its primaries by hand. The levels of the texture are
  then averages of encoded values.
- **Rejected because**: Most textures a pattern reads are colour, and every other path into moya
  reads a colour image as light in the working space.

### Take the space from a parameter beside the shader
- **For**: A material names each file's space, as an image node does, and data maps read right.
- **Against**: The file name is in the shader's code, one shader can read several files, and
  neither MaterialX nor USD has a place to say a space for a name inside a shader.
- **Rejected because**: There is no standard place for the parameter, so no client could set it.

## Consequences

- **Gains**:
  - An OSL pattern reads a colour map as an image node beside it reads the same file, and
    filters light, not encoded values.
  - The texture is made once, by the maker every image goes through.
- **Costs**:
  - A data map stored in an 8-bit file, such as a normal map, is linearised as if it were sRGB.
    A shader has to undo it, or read the data from an EXR file.
  - A shader cannot name another space, and a shader written for OpenImageIO's raw values reads
    different numbers.
- **Revisit when**: OSL passes `texture()`'s `"colorspace"` option to the renderer's services.
