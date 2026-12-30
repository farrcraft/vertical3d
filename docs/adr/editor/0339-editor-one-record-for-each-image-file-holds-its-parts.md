# ADR-0339: Editor: one record for each image file holds its parts

**Status**: amended
**Date**: 2026-12-24
**Tags**: editor, images, files
**Amended by**: [ADR-0357](0357-editor-a-layers-frame-only-grows.md)
**Documented in**: [editor/Files.md](../../editor/Files.md#scene-documents)

## Context

A cut-out figure is made of pictures. They come as loose files, as rectangles of an atlas, or as
the layers of one painted file. Several attachments, skins and sequences can show one picture.
Artists repaint a file while the figure is open, and add, move and rename layers after the figure
is rigged and animated. An export packs the pictures into a new atlas, and a project keeps its
assets as ordinary files, as [ADR-0100](0100-editor-a-project-is-a-directory-with-a-manifest.md)
has it.

## Decision

Each image file that figures show is one record of the scene, which names the file and holds its
parts: the whole image, a rectangle of it, or a layer. An attachment names a part by an id that
stays the same when the file is read again. A region, the rectangle that shows a part, holds its
own size in the document's unit and does not take it from the file's pixels.

## Alternatives

### Each attachment names a file and a rectangle
- **For**: A material's texture names its file this way, and there is no record to keep.
- **Against**: A moved file or a changed rectangle is mended in every attachment that shows it. A
  layer has no id that lasts from one read to the next.
- **Rejected because**: One picture is shown in many places, and should be changed in one.

### A record for each picture
- **For**: Rive's image assets and Godot's atlas textures have this form. A loose image is one
  plain record, replaced once for everything that shows it.
- **Against**: Each part of an atlas repeats the file's path. What is true of a layered file as a
  whole, such as how it was read, is repeated or has no place.
- **Rejected because**: A file is moved, repainted and read again as a whole.

### Pixels held in the document
- **For**: A figure is whole in one file, and nothing it shows can go missing.
- **Against**: A paint program cannot open its pictures, and the document grows with every repaint.
- **Rejected because**: Pictures are painted in other tools, which need ordinary files.

### A folder of images, found by name
- **For**: Spine's form. An image saved into the folder can be used at once.
- **Against**: A renamed file loses its attachments. Neither an atlas nor a layered file fits
  until it is cut into separate files.
- **Rejected because**: A name is what an artist changes, so it should not be what holds the link.

### An id kept beside each file, for the whole project
- **For**: Unity's form. Every scene and material could refer to an image by one id, which holds
  when the file and its id move together.
- **Against**: The id is in a small file of its own. A tool that moves the image and not the id
  breaks every reference to it.
- **Rejected because**: Files are moved outside the editor, where nothing keeps the two together.

## Consequences

- **Gains**:
  - A file that moves or is replaced is changed once, for every figure in the scene that shows it.
  - A loose image, an atlas and a layered image are the same to an attachment.
  - A layer read again keeps its part, and with it the attachments, meshes and keys made from it.
  - An export can pack parts into any atlas without changing an attachment.
- **Costs**:
  - A loose image takes a file record and a part, so the panels have to show the two as one.
  - Two scenes that show one file each hold a record of it, and each is mended when it moves.
  - A part repainted with a wider canvas is squeezed into its old size until the artist takes the
    new one.
  - A part nothing shows is still kept, so that a later read finds it. Unwanted parts are removed
    by hand.
  - A layer has to be matched to its part by what the file says of it, and a match can be wrong.
  - A material's texture still names its file directly, so the editor refers to images in two ways.
- **Revisit when**: scenes of one project share so many images that mending each scene is felt, or
  materials need parts of an image.
