# Images

This page is for someone writing an app against the api. It covers `api/image`: the image
type, reading, writing and comparing images, the texture atlas, packing a sprite sheet, and tracing
outlines.
Terms are defined in the [glossary](README.md#glossary).

`api/image` (`v3d::image`) reads, writes and compares images. It depends on libpng, libjpeg and
NanoSVG, and on no device. EXR, TIFF, HDR, PSD and DDS files, and the colour space a file states,
are read by a library of its own that no game links. [ProductionImages.md](ProductionImages.md)
describes it.

## Image

`image::Image` ([api/image/Image.h](../../api/image/Image.h)) is a buffer of pixels with a width,
a height, a format and a channel type.

- **Row 0 is the top of the picture.** Every reader produces this order, and the canvas, the
  texture upload and the atlas packer all expect it.
- **`format()` is the channel count:** `Format::Grey` (1), `RGB` (3) or `RGBA` (4).
- **`channelType()` is what each channel is stored as:** `ChannelType::Integer8`, `Integer16`,
  `Half` or `Float`. A game's image is `Integer8`. `Image(size, bitsPerPixel)` makes an image of
  8 bit channels, whose format follows the depth, and `Image(size, format, type)` makes one of any
  type.
- **`values<Value>()` gives the channels as a span** of `std::uint8_t`, `std::uint16_t` or
  `float`. A half is a `std::uint16_t` of its bits, which `glm::unpackHalf1x16` turns into a
  float. The span is empty when the channels are not that wide. `data()` and `[]` give bytes,
  whatever the type.
- **`bpp()` does not identify an image.** RGBA of 8 bits and grey of one float are both 32 bits a
  pixel. Check `channelType()` as well before reading bytes as channels.
- **`alpha()` says whether the colour is premultiplied:** `Alpha::Straight` or
  `Alpha::Premultiplied`. No reader here sets it, since the files they read hold straight colour, so
  an image is straight until it is marked. `alpha(mark)` marks it without changing a byte.
  `premultiply()` and `unpremultiply()` in [api/image/Channels.h](../../api/image/Channels.h)
  change the bytes of an RGBA image and mark it, rounding to the nearest value, and leave an image
  already so, or one with no alpha, alone. A texel with no alpha is black once premultiplied, and
  the colour of a texel with little alpha comes back to only a few values.
- **An `Image` cannot be copied.** It owns its buffer. Hold one through
  `boost::shared_ptr<Image>`, and use `image::crop()` to make a copy of all or part of one.

### What takes which channel type

| Operation | Channel types |
|---|---|
| `crop()`, `premultiply()`, `unpremultiply()`, `toColour()`, `outline::trace()` | All |
| `toBytes()` | `Integer8` and `Integer16`. It gives null for any other |
| `compare()` | `Integer8` and `Integer16`, both images the same. It gives a reason for any other |
| The png reader and writer | `Integer8` and `Integer16` |
| The bmp, tga and jpeg readers and writers | `Integer8`. The encode fails for any other |
| `swapRedBlue()`, `TextureAtlas`, `pack()`, `encodeIcon()` | `Integer8`. `pack()` and `encodeIcon()` refuse any other |
| A texture made by the renderer, and a grade's strip | `Integer8`. The texture factory throws for any other, and the strip gives no table |

`unpremultiply()` turns an integer colour above its alpha into white. A half or float colour above
its alpha becomes a value above 1, and a half is held to 65504, the largest it stores.

## Reading and writing

`image::Factory` ([api/image/Factory.h](../../api/image/Factory.h)) reads and encodes by
format: `png`, `jpg`, `jpeg`, `bmp` and `tga`. **It writes no file.** It encodes an image to
bytes, and the caller writes them through `asset::writeFile`, which replaces a file atomically.

```cpp
v3d::image::Factory factory;
const v3d::image::Decoded picture = factory.read("sprite.png");
if (!picture) {
    return v3d::type::fail(picture.error().reason);
}
const v3d::image::Encoded bytes = factory.encode(*picture, v3d::image::Factory::kind("out.tga"));
if (!bytes) {
    return v3d::type::fail(bytes.error().reason);
}
return v3d::asset::writeFile("out.tga", *bytes);
```

- **`readable()` lists the format keys the factory reads, and `reads(kind)` asks for one.** The
  asset manager's picture loader is registered for each one's extension, so a format added to the
  factory reaches it.
- **A png of 16 bits a channel reads as 8 bits**, the high byte of each channel, so a game's image
  is always 8 bits. `Factory(Reader::Depth::Stored)` reads it as `Integer16` instead, and so does
  `reader::Png(Reader::Depth::Stored)`. A file of 8 bits or fewer reads as 8 bits either way.
- **A png is written at the image's depth**, 8 or 16 bits a channel.
- `read(data, size, kind)` decodes from memory. Pass the format key, such as `"png"`, because a
  buffer has no extension. A glTF file's embedded images are read this way.
- Every reader returns rows top to bottom. A bmp is read at 8, 16, 24 or 32 bits, uncompressed
  or, at 16 and 32 bits, packed by the masks its header gives. 16 bits uncompressed is five bits
  a channel. 32 bits reads as RGBA, and as opaque when its alpha is zero everywhere, since most
  writers leave it unused. Every other depth comes back as RGB.
- Each read returns a `v3d::image::Decoded`, a `std::expected` of the image, which is never null.
  Its `v3d::type::Failure` says why a read failed: the file will not open, holds nothing, or does
  not decode, or nothing reads its format. A failure reading a file names the file.
- `kind(filename)` is the format key a file name gives: its extension, lower case, without the
  dot.
- `encode` returns a `v3d::image::Encoded`, a `std::expected` of the bytes or of why there are
  none: no writer has the key, or the image does not encode. An error from libpng or libjpeg
  is its reason, and the encode returns it rather than ending the process. A TGA is encoded
  with the 26-byte TGA 2.0 footer.
- Reading and encoding log nothing. The factory, the readers and the writers take no logger.
- Through the asset manager, an image file loads as `asset::media::kind::Image`, and `image()`
  returns the `image::Image`. The loader reads the file through `asset::readFile` and decodes it
  from memory.

**The readers do not agree on greyscale.** Know which you are reading:

| Format | A greyscale file reads as |
|---|---|
| png | RGB. The reader has libpng expand grey to RGB. |
| bmp | RGB. An 8-bit file's indices are resolved through its palette. |
| jpeg | RGB. The reader always has the decoder output RGB. |
| tga | Grey, at the file's own depth. |

**Every writer can write greyscale**: png as a grey image, tga as type 3, jpeg as
`JCS_GRAYSCALE`, and bmp as 8-bit indices into a 256-entry grey ramp.

### Drawing SVG

`image::reader::Svg` ([api/image/reader/Svg.h](../../api/image/reader/Svg.h)) draws an SVG
document into an RGBA image. The factory does not hold it, because a document is drawn at a size
rather than decoded.

- `read(data, size)` draws the document at the size it gives itself. Lengths are pixels at 96 to
  the inch.
- `read(data, size, into)` draws it scaled to fit inside `into`, keeping its proportions, and
  centred.
- Every pixel nothing is drawn on is transparent.
- Only the subset NanoSVG draws is drawn: shapes, paths, fills, strokes and gradients, but no
  text, filters or embedded images.
- Each read returns a `Decoded`, which fails when the text is not SVG, the document gives itself
  no size, or the size asked for is empty. A read at the document's own size also fails when a
  side is longer than `Svg::LARGEST_SIDE`, 16384 pixels, or is not finite.

## Other functions

- `crop(source, x, y, width, height)` cuts a rectangle into a new image of the same format,
  channel type and alpha mark. It returns null when the rectangle is empty or not wholly inside
  the source. Use it to cut a sprite back out of a packed sheet.
- `toBytes(source)` ([api/image/Channels.h](../../api/image/Channels.h)) copies an image with its
  channels at 8 bits, each rounded to the nearest value. `toColour(source)` copies one with its grey
  repeated as red, green and blue. Both copy an image that needs no change as it is.
- `swapRedBlue(from, to, {.pixels, .channels})` swaps the first and third bytes of each pixel, for
  converting between RGB and the BGR order BMP and TGA store. Each channel is one byte. The
  buffers may be the same.
- `compare(a, b, tolerance)` compares two images channel by channel and returns a `Difference`. It
  records the worst pixel even when the images match. `description()` gives one line saying what
  differed and where. The tolerance and the difference count steps of the channel's own type, so
  one step of an 8 bit channel is 257 steps of a 16 bit one. Keep the tolerance for float rounding
  between compilers, not for "close enough".

## Icons

`image/Icon.h` makes an app's icon.

- `drawIcon(svg)` draws an SVG document at each side in `ICON_SIDES`, 16 to 256 pixels,
  smallest first. It returns a `std::expected` of the images, which fails when the document
  cannot be read or gives itself no size.
- `encodeIcon(images)` encodes a Windows `.ico` file. Each image is square, RGBA of 8 bits a
  channel, from 1 to 256 pixels a side, and of a size no other image has. The 256 pixel image is
  stored as a png, and each smaller one as a 32 bit bitmap with a mask of its clear pixels, which
  every reader of the format takes. It returns an `Encoded`, which fails when an image breaks a
  rule.

The engine draws a window's icon with `drawIcon`, and the build tool `appicon` writes each
app's `.ico` with both.

## Texture atlas

`image::TextureAtlas` ([api/image/TextureAtlas.h](../../api/image/TextureAtlas.h)) packs many
small images into one larger image, so they can share one texture.

```cpp
v3d::image::TextureAtlas atlas(512, 512, 4, logger);     // width, height, bytes per texel
glm::ivec4 r = atlas.region(32, 32);                     // the size you will blit
if (r.x < 0) { /* the atlas is full */ }
atlas.region(r.x, r.y, r.z, r.w, pixels, 32 * 4);        // blit into it
```

- **Ask for the size you will blit, and blit into exactly the rectangle you get back.** The
  atlas reserves a one-texel gutter on all four sides of every region itself. Do not add the
  gutter to what you ask for or subtract it from what you get.
- `region(width, height)` returns `x`, `y`, width and height of the usable rectangle, or an `x`
  and `y` of -1 when there is no room left.
- The sheet also keeps a one-texel border around its edge.
- **The gutter is left as zero:** black at depth 3, transparent black at depth 4. Edge texels
  are not copied into it. A linear sampler reading exactly at a region's edge therefore fades
  slightly towards the gutter. If that shows, inset the uvs by half a texel, as tetris does.
- Each region costs two texels more per axis than its size. The largest region a 16 × 16 atlas
  can hold is 12 × 12.
- `image()` returns the packed image, for upload or to encode.

Without a gutter, a linear sampler at a region's edge reads the neighbouring region's texels.
The visible result is a thin line of the wrong colour along a sprite's edge, with nothing in the
log.

### Packing a sprite sheet

`image::pack()` and `image::unpack()` ([api/image/Pack.h](../../api/image/Pack.h)) move named
images into one sheet and back out of it. They work in memory: the caller reads and writes the
files, and the sheet's document is `asset::media::SpriteSheets`.

```cpp
v3d::image::Packing packing = v3d::image::pack(sprites, 4096, logger);   // named images
if (!packing.sheet) { /* packing.refusal says why */ }
v3d::image::Unpacking cut = v3d::image::unpack(*packing.sheet, packing.placements);
```

- **`pack()` makes the smallest square sheet that holds every sprite.** It tries 16 pixels a
  side, doubles until the sprites fit, and tries the largest side last if that is not a power
  of two. Each sprite gets the atlas's one-texel gutter.
- The placements come back in the order the sprites were given. The tallest sprites are placed
  first, and sprites of one height keep their order, so one set of sprites always packs the same
  sheet.
- `pack()` refuses some sprites, with a reason in `refusal` and no sheet. It refuses no sprites, a
  sprite with no pixels, a sprite whose channels are not 8 bits, and two sprites of one name. It
  refuses sprites of different depths, or of a depth other than 8, 24 or 32 bits. It refuses a
  largest side under 16, and sprites that do not fit in the largest side.
- **A sheet of 32 bits is premultiplied and marked so**, since its sprites are drawn by filtering
  across their edges. A straight sprite is premultiplied as it is copied in, and one already
  marked premultiplied is copied as it is. The sprites given are not changed. A sheet of 8 or 24
  bits has no alpha and is straight.
- `unpack()` crops each placement out of the sheet. A placement that is empty or not wholly
  inside the sheet refuses the whole call, with a reason, and nothing is cut. Each sprite keeps
  the sheet's alpha mark.

## Outlines

`image::outline::trace()` ([api/image/outline/Trace.h](../../api/image/outline/Trace.h)) draws an
outline around the painted parts of an image, with few enough points to make a mesh of. The editor
traces the [meshes of a figure](../editor/Scene.md#meshes-of-a-figure) with it.

```cpp
const auto outlines = v3d::image::outline::trace(image, {.tolerance = 3.0F, .padding = 2});
if (!outlines) {
    return v3d::type::fail(outlines.error().reason);
}
```

Each outline is a `Polygon`: its corners in pixels from the image's top left corner, with y down.
It runs anticlockwise as the picture is seen, and its last corner joins its first.

`outline::Settings` has these fields:

| Setting | Default | Meaning |
|---|---|---|
| `threshold` | 0 | A pixel is painted when its alpha is above this, from 0 to 1. |
| `tolerance` | 2 | How far an outline may stand off from the paint and its padding, in pixels. It sets the detail: a larger one gives fewer points, and 0 follows the side of every pixel. |
| `padding` | 1 | How many pixels the painted area is grown by first. Below 0 it is shrunk. |
| `speck` | 16 | An island of fewer pixels than this is dropped. |

- **With a padding of 0 or more, every painted pixel is wholly inside an outline**, other than those
  of dropped specks. Taking points out only ever makes an outline larger.
- **Each island has one outline.** Pixels that touch at a side or a corner are one island. Islands
  whose padding meets are one as well, and so have one outline.
- **Holes are filled**, together with any paint inside them.
- **No outline crosses or touches itself or another.** The outlines of one image can therefore be
  cut into triangles together.
- **No outline leaves the image.** Padding is cut off at the image's sides, so paint that reaches a
  side is outlined along it.
- **Specks are counted before padding is added.** With a padding below 0 they are counted after the
  islands have shrunk, which can break an island into several.
- **A notch narrower than about twice the tolerance is filled**, however deep it is, since no part
  of it is further than the tolerance from paint.
- An image with nothing painted has no outlines, which is not a failure. An image with no alpha
  channel is painted all over.
- `trace()` fails when `threshold` or `tolerance` is out of range, or when the image is longer than
  524288 pixels a side.
