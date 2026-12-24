# Production images

This page is for someone reading or writing the image formats production tools exchange, such as
EXR, TIFF, HDR and PSD. It covers `api/image/production` (`v3dlib_image_production`, namespace
`v3d::image::production`). The image type itself, and the readers a game uses, are in
[Images.md](Images.md).

The library reads and writes through OpenImageIO, which it links PRIVATE. It is the one api
library that links it, and no header outside `internal/` includes it. moya's texture maker and
imagetool read through it. It builds only where OpenImageIO and OpenColorIO are installed, which
the manifest's `moya` feature does. [Dependencies.md](../contributing/Dependencies.md) says more.

**No game links it.** The configure fails when one of the demos links it or `api/colour`, directly
or through another library.

Background: [ADR-0324](../adr/scene/0324-images-production-formats-through-openimageio-colour-apart.md)

## Reading

```cpp
const std::expected<v3d::image::production::Picture, v3d::type::Failure> picture =
    v3d::image::production::read("plate.exr");
if (!picture) {
    return v3d::type::fail(picture.error().reason);
}
use(*picture->image, picture->header.colourSpace);
```

- **`read(filename)` gives the image and its header.** `readHeader(filename)` gives the header
  alone, and decodes no pixel.
- **An image keeps the depth its file stores.** Integer channels of 8 bits or fewer read as
  `Integer8`, and wider ones up to 16 bits as `Integer16`. Halves read as `Half`. Every other type,
  a 32 bit integer among them, reads as `Float`, an integer as 0 to 1.
- **The channels are the red, green and blue, or the grey, and the alpha.** A colour the file lacks
  one of reads it as zero. A grey with an alpha reads as RGBA, with the grey repeated, and
  `Header::channels` is 2, which tells it from a colour. Every other channel is left out.
- **The colour stands to the alpha as the file stores it**, and the image's `alpha()` says which way
  that is. Reading neither multiplies nor divides.
- **The format is told from the file's contents** when its extension does not name it.
  `Header::kind` is the format found.
- **`reads(kind)` says whether a format is read**, by a key as `image::Factory::kind()` gives it.
  The set is closed. A file of any other format OpenImageIO opens is refused.
- **A file of several images, or of several levels, gives its first.** A deep image is refused,
  and so is one that holds neither a red, a green or a blue nor a grey.
- A failure's reason names the file.

## The colour space

`Header::colourSpace` is the Color Interop Forum ID of the space the file states, such as
`srgb_rec709_scene`, which `api/colour` finds in a configuration. [Colour.md](Colour.md) describes
the IDs. `data` states that the values are not colours. It is empty when the file states none, and
the reader of the file then chooses. moya reads halves and floats as linear Rec. 709, and integers
as sRGB.

`Header::unnamedSpace` is true for an EXR file whose chromaticities are of no space with an ID. The
spaces that chromaticities name are in
[api/colour/Chromaticities.h](../../api/colour/Chromaticities.h), each matched within 0.001.

No read or write converts a colour.

## Writing

`encode(image, kind, colourSpace)` encodes an image to bytes, and the caller writes them through
`asset::writeFile`. `writes(kind)` says whether a format is written.

- **A format that holds fewer bits rounds to the nearest value.** A 16 bit image is written to
  `bmp`, `jpg` and `tga` at 8 bits.
- **A format of integers refuses an image of halves or floats**, since its values may lie outside 0
  to 1, and nothing says how to show them.
- **The alpha is stored as the format has it.** An `exr` is premultiplied, and a `tif` is as the
  image is marked. Every other format is straight. The image given is not changed.
- **The colour space is stated where the format can.** An `exr` states any ID, as `colorInteropID`,
  and a linear space's chromaticities as well. A `png` states sRGB, and the spaces that have a cICP
  code. A `tif` states sRGB alone. The other formats state nothing. A file that cannot state its
  space reads back in the space the table below gives.

## What each format reads and writes

| Format | Channel types read | Colour space read | Written as |
|---|---|---|---|
| `exr` | `Half` and `Float` | The `colorInteropID` attribute, `lin_ap0_scene` for an ACES container, or the chromaticities. None otherwise | `Half` from 8 bits and halves, `Float` from 16 bits and floats, ZIP compressed |
| `tif`, `tiff` | All. 10, 12 and 14 bits read as `Integer16` | sRGB, when its Exif data says so. None otherwise | The image's type |
| `hdr` | `Float`, from a shared exponent | `lin_rec709_scene` | A shared exponent, without the alpha. A grey is written as a colour |
| `psd`, `psb` | `Integer8`, `Integer16` and `Float` | None | Not written |
| `dds` | `Integer8`, and `Half` or `Float` where the file has them | The one its DXGI format gives, or none | Not written |
| `png` | `Integer8` and `Integer16` | Its cICP or sRGB chunk, or its gamma. sRGB when it states nothing | 8 or 16 bits |
| `jpg`, `jpeg` | `Integer8` | sRGB | 8 bits, without the alpha |
| `tga` | `Integer8` | Its gamma, or none | 8 bits |
| `bmp` | `Integer8` | sRGB | 8 bits |

- **`exr`.** A channel is read by its whole name, `R`, `G`, `B`, `A` or `Y`, so a layer's channels
  are left out. The image is the data window. A file with a channel sampled at a lower rate, as a
  luminance and chroma file has, is refused.
- **`tif`.** A CMYK image is converted to RGB with no profile, and a palette is resolved. An image
  whose alpha is associated reads as premultiplied. A fourth channel the file does not call an alpha
  is left out.
- **`psd`.** The image is the merged one, not the layers. A file saved without it holds none.
- **`dds`.** The first surface and its first level are read. A block compressed image is
  decompressed. DXT2 and DXT4, which are premultiplied, are divided by their alpha.
- **`png`.** A gamma of 1/2.2 reads as sRGB, since tools write that gamma for sRGB images. A
  palette is resolved, and a clear colour becomes an alpha. A grey reads as `Grey`.
- **`jpg`.** A CMYK image is converted to RGB with no profile. A grey reads as `Grey`.
- **`tga`.** The alpha is premultiplied when the file's extension area says so. A gamma of 2.2 reads
  as sRGB.
- **`bmp`.** A grey palette reads as RGB. A 32 bit file is read by `image::reader::Bmp`, which
  follows its masks and reads an alpha that is zero everywhere as opaque. OpenImageIO's own reader
  does neither.
- **An embedded ICC profile is not read** in any format.

The suite's fixtures are written by hand by
`api/image/production/tests/generators/make_image_fixtures.ts`, not through OpenImageIO, and one of
each depth is in `tests/data/`.
