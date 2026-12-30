# ADR-0355: Editor: each layer is kept as a PNG of the project

**Status**: accepted
**Date**: 2026-12-30
**Tags**: editor, images, files
**Documented in**: [editor/Files.md](../../editor/Files.md#scene-documents)

## Context

A part of an image file can be a layer of a painted PSD. The engine, the views, moya and each
export take an image as a file they can read and a rectangle of it, and none reads a layer. A PSD
is painted outside the editor at any time, and it may be missing on the machine that renders the
scene. An undo has to bring back the figure as it looked.

## Decision

Reading a PSD writes each layer as a PNG among the project's assets, named by its content. A part
names its layer's PNG, and whatever shows the part reads that file. The PSD stays the source, and
is read only when the artist asks for it.

## Alternatives

### Each reader takes layers from the PSD
- **For**: There is one file, and nothing can disagree with it.
- **Against**: Games, Blender and a separate moya cannot read a layer, so an export still has to
  write images. An undo shows the new paint.
- **Rejected because**: Every reader of images would have to know a paint program's format.

### One sheet for each PSD, with a rectangle for each layer
- **For**: A figure's images are one file, and parts are rectangles already.
- **Against**: One repainted layer writes the whole sheet again, and can move every rectangle.
- **Rejected because**: Packing belongs to the export, where the parts in use are known.

### PNGs in the project's cache
- **For**: The cache can be deleted, and stays out of version control.
- **Against**: A project copied without its PSD shows nothing, and the pixels an undo needs cannot
  be made again once the PSD is painted over.
- **Rejected because**: A cache holds only what can be rebuilt.

## Consequences

- **Gains**:
  - What shows a figure is unchanged, in the editor and outside it.
  - An undo finds the pixels it had.
  - A scene renders without its PSD.
  - A layer that was not repainted is not written again, and layers that are alike share a file.
- **Costs**:
  - The pixels are kept twice, in the PSD and in the project.
  - The names of the files mean nothing to a person.
  - PNGs that nothing names collect, and have to be removed with care for the undo history and for
    other scenes of the project.
  - A saved PSD does not show in the views until it is read again.
  - A PNG holds 16 bits at most, so a 32 bit layer loses values above one.
- **Revisit when**: the images of a project's figures become too large to keep twice.
