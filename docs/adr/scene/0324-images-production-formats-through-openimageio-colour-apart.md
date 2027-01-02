# ADR-0324: Images: production formats through OpenImageIO, colour apart

**Status**: amended
**Date**: 2026-12-20
**Tags**: images, colour, textures, build, offline, editor
**Amended by**: [ADR-0354](0354-images-layered-psds-through-a-reader-of-our-own.md)
**Documented in**: [api/Images.md](../../api/Images.md), [api/Colour.md](../../api/Colour.md)

## Context

`api/image` reads 8-bit PNG, JPEG, BMP and TGA, every game links it, and moya's texture maker
reads through it. Painters write 16-bit PNG and TIFF, half and float EXR, and Mari also PSD and
DDS, and compositing will need layered and deep EXR and image operations. OpenColorIO is moya's,
while the editor's colour pickers, material constants and lights need colour with no image.
OpenImageIO reads and writes every production format for Blender, Houdini, Maya, Katana and
Arnold, and the tree builds it for OSL.

## Decision

An image holds 8 or 16-bit integer, half or float channels, and `api/image` reads the formats
games ship, PNG at 16 bits among them. A library beside it reads and writes the production
formats through OpenImageIO, and the editor, imagetool and moya's texture maker read through it.
OpenColorIO moves from moya to a colour library of its own, which the editor and moya share.

## Alternatives

### One library, with production formats behind a build option
- **For**: One target to name.
- **Against**: Two builds of the library have different interfaces, and a game cannot tell which
  it linked.
- **Rejected because**: A library carries its dependencies, and its interface does not change
  with an option.

### Readers of the tree's own, in libraries beside the core
- **For**: Games are untouched, and moya's EXR and colour code move down as they are.
- **Against**: Each further format is another reader to write, and image operations become a
  library of the tree's own. A file can read differently here than in other tools.
- **Rejected because**: OpenImageIO is the reader production tools share, and the tree builds it.

### OpenImageIO as `api/image`
- **For**: One layer reads every format, as Blender is moving its image reading to it.
- **Against**: Every game carries OpenColorIO, OpenEXR and libtiff that it never uses.
- **Rejected because**: A game's build should not grow for production formats.

## Consequences

- **Gains**:
  - Games keep the small core.
  - The editor, imagetool and moya read a file alike, and moya makes textures from 16-bit PNG and
    TIFF.
  - Layered and deep EXR and image operations come from the library compositing tools use.
  - Colour has one home, for pickers and constants as well as images.
- **Costs**:
  - PNG is read in two places, so production code is held to the production library.
  - What OpenImageIO does with each format, such as how it widens grey or maps metadata, is
    written down as the core's readers are.
  - OpenImageIO joins the dependencies of the editor and moya.
- **Revisit when**: A game needs a production format, or OpenImageIO stops being the shared reader
  of the tools around the suite.
