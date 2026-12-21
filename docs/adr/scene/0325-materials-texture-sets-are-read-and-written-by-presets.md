# ADR-0325: Materials: texture sets are read and written by presets

**Status**: accepted
**Date**: 2026-12-20
**Tags**: materials, textures, interchange
**Documented in**: `docs/api/Materials.md`, written with the library

## Context

A painter hands over a texture set as files named by its export template, one channel or a
packing of channels to a file, with UDIM tiles numbered in the name. Painter, Mari, ArmorPaint
and 3DCoat each name and pack channels by templates their users change, and studios keep
conventions of their own. A file's name does not say how a normal map's green channel runs, how
an image is packed or which colour space it is in, and OpenPBR requires each to be stated. Sets
are read by the editor and by a pipeline command line with no editor, and the suite will write
sets when it bakes maps.

## Decision

A preset says how a set's files are named, which channels each holds and how they are packed,
the colour space of each and the convention of its normal maps. Presets are data, and the
suite ships presets for common painters' exports beside those a project adds. The same preset
reads a set and writes one, in an api library beside the material library.

## Alternatives

### A fixed table in code
- **For**: Nothing for a project to write, and one behaviour everywhere, as Substance Sampler,
  Fab and Unreal's importer have it.
- **Against**: A studio's names, a new packing or a source with DirectX normals needs a change to
  the code. Baking needs a second table to write with, which can drift from the first.
- **Rejected because**: The ways sets are named and packed belong to the people who make them.

### A built-in table whose name tags a project can edit
- **For**: Most sets need only names, as Blender's Node Wrangler shows.
- **Against**: Packing, normal convention and colour space stay fixed in code. Blender keeps the
  tags in a user's preferences, so a publish cannot reproduce a read.
- **Rejected because**: It covers names alone, and only for reading.

## Consequences

- **Gains**:
  - A studio's convention is a file, not a change to the code.
  - Normal convention, packing and colour space are stated for every set, never guessed.
  - A set baked by the suite reads back by the preset that wrote it.
  - A project's presets travel with it, so a publish reads its sets as the artist did.
- **Costs**:
  - Presets are a file format, with a version to keep.
  - A project can hold a broken preset, so a set read with one reports every file it could not
    place.
  - A channel with no OpenPBR input, such as ambient occlusion, is noted and left out.
- **Revisit when**: Painters hand over materials described in USD or MaterialX as a rule, so that
  sets are no longer matched by name.
