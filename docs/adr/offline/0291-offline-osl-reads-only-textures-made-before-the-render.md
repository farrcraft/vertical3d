# ADR-0291: Offline: OSL reads only textures made before the render

**Status**: accepted
**Date**: 2026-12-09
**Tags**: offline, textures
**Documented in**: [offline/Materials.md](../../offline/Materials.md#what-an-osl-shader-reads)

## Context

moya makes every image a material reads into a tiled texture, and adds it to the cache, when the
surfaces are made for a render. Making a texture reads the whole image, converts its colour and
filters every level, and the device's textures are fixed once the render starts. OSL reports
the constant file names a group reads, and whether it reads names it builds while it runs.
OpenImageIO's texture system opens any file the first time a lookup names it, and renderers
built on it, as Arnold and RenderMan are, read built names that way. Cycles requires every OSL
texture name to be constant.

## Decision

Each constant name an OSL group reads is an image of its material, made into a texture before
the render as any other. A name built while the group runs reads only an image some material
already names, and a group that reads built names is reported when it is compiled. No texture is
made while a thread shades.

## Alternatives

### Make a texture the first time a name is read
- **For**: A shader that builds a file name, from a frame number or a primvar, reads every file
  it names, as it does in Arnold and RenderMan.
- **Against**: The thread that reads the name stops shading to read, convert and filter a whole
  image, every other thread that reads it waits, and the texture joins a cache the devices hold
  as fixed. A device that is not its own host could never read it.
- **Rejected because**: It puts a texture's making inside the render, on the CPU alone, where
  the time it takes shows as a stall.

### Refuse a group that reads a built name
- **For**: A render never meets a name it cannot read, as in Cycles.
- **Against**: A shader that builds a name from a choice of files the scene already names is
  refused, though each file is there to read.
- **Rejected because**: Reporting the group and reading what the scene holds renders more
  shaders and tells the user the same thing.

## Consequences

- **Gains**:
  - Every texture is made, converted and filtered before the render, and shading never waits on a
    file.
  - The CPU and every other device hold the same set of textures.
- **Costs**:
  - A shader that builds names from a frame or a primvar reads nothing for a file no material
    names, and gives its missing colour.
  - A material has to name every file its shaders build, for instance with an image node beside
    them, for those files to render.
- **Revisit when**: moya's texture cache gains textures while a render runs, or a client needs
  shaders that build their file names.
