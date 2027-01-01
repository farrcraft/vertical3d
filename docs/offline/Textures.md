# Textures

moya reads a texture from a tiled, mipmapped OpenEXR file, which the texture maker writes
from images. `moya --maketexture` and RIB's `MakeTexture` both run the maker, and a render makes
any image a material reads that is not yet a texture. A render holds the tiles it reads in a
cache, within a limit of memory, and a material's image node looks a texture up over the shading
point's footprint. The code is `moya/libmoya/texture/` on the host, and
`moya/libmoya/kernel/texture/` for the lookup.

## The texture file

- **Tiled, of every level.** Tiles are 64 by 64 texels. The file holds every mip level, each half
  the one above along each side, rounded down and never below one texel, as OpenEXR's
  `MIPMAP_LEVELS` with `ROUND_DOWN` lays them out. The last level is one texel.
- **ZIP compressed.** Values are 32-bit floats when the image's are, and halves otherwise.
- **The channels.** A colour texture holds `R`, `G` and `B`, and `A` when the image has an alpha.
  A data texture keeps the image's channels: `Y` for one, `Y` and `A` for two, and `R`, `G`, `B`
  and `A` for three or four.
- **The wrap modes** are the string attribute `wrapmodes`, the s mode then the t mode, as
  `"periodic,clamp"`. Each is `black`, `clamp` or `periodic`. OpenImageIO reads the same
  attribute.
- **A colour texture's chromaticities are ACEScg's.** A data texture has none.
- **A texture is written beside its path first**, to the path with a random part and `.partial`
  after it, and moved into place, so a reader never sees half of one. Each maker has its own
  partial file, so two that make one texture at once never write into one file. On Windows the move
  waits up to two seconds for a program that holds an older texture at the path open. A texture that
  fails to be made leaves no file of its own, and an older one at its path stays as it was. A maker
  that is killed leaves its partial file, which can be deleted.
- **A file at the path that already holds the texture's bytes is kept**, and only its time is set.
  Making a texture that a render holds open therefore succeeds when it would not change.

## Reading the image

The maker reads an image through `api/image/production`.
[ProductionImages.md](../api/ProductionImages.md) lists the formats, among them EXR, TIFF, HDR, PSD,
PNG and JPEG, and says what is read of each.

- **An image is read at the depth its file stores.** An integer's values are 0 to 1, and
  its texture holds them as halves.
- **The channels are `R`, `G`, `B` and `A`, or a grey `Y` and `A`.** A colour the image lacks one of
  reads it as zero.
- **A grey PNG or JPEG file is read as `R`, `G` and `B`**, also as data.
- **An image that does not read** makes no texture, and the reason names it.

## The colour space

A colour image is converted into ACEScg before its levels are filtered, so each level averages
light rather than encoded values. A data image is never converted.

- **A colour space that is named wins.** It is a name or role in the colour configuration, the
  built-in ACES one. A space that holds data, as `Raw` does, makes a data texture.
- **Otherwise an image is in the space its file states**, by its Color Interop Forum ID or an EXR
  file's chromaticities. A space the configuration lacks makes no texture. A file that states `data`
  keeps its values.
- **Otherwise an image of halves or floats is in linear Rec. 709, and one of integers in sRGB.**
  An EXR file whose chromaticities name no space with an ID is read as linear Rec. 709, and the
  log says so.
- **A grey colour image becomes `R`, `G` and `B`**, since its grey is converted as a colour.
- **An alpha is never converted.**

## Filtering the levels

Each level is made from the level above it, not from the image.

- **A texel is the filtered sum of the level above** about the texel's centre, divided by the sum
  of the filter's weights. The filter's widths are in texels of the level being made, so a box of
  width 1 averages the two by two texels it covers. Each width is above zero and at most 64.
- **The filters are RI's**: `box`, `triangle`, `catmull-rom`, `gaussian` and `sinc`, each with
  RI's formula and zero outside its width. A texel of the level above is weighed at its centre's
  offset.
- **A texel beyond the edge is found by the axis's wrap mode.** `periodic` reads the far edge,
  `clamp` the nearest edge texel, and `black` adds its weight and no value, so a black edge
  darkens.
- **A sum whose weights total zero takes the nearest texel of the level above**, as a filter
  narrower than a texel of the level above does.
- **A level's rows are made in parallel**, and each texel's sum is taken in one order, so a
  texture is the same file on every run.

## Making a texture

- **`moya --maketexture <image> <texture>`** makes one. `--swrap` and `--twrap` give the wrap
  modes, `black` when not given. `--filter` gives the filter, the box when not given, and
  `--swidth` and `--twidth` its widths, 1 when not given. `--colorspace` names the image's colour
  space. The moya manual's [CommandLine.md](../manual/moya/CommandLine.md) has the refusals.
- **RIB's `MakeTexture`** makes one at once, through the scene client, with the request's wrap
  modes, filter and widths. Its parameter `"string colorspace"` names the image's colour space. A
  wrap mode or filter RI does not name is logged, and the texture is made with `black` or the box.
  A texture that cannot be made, or a width that is not allowed, is logged with the reason, and
  the file reads on.
- **A path is read as given**, relative to the folder moya runs from.
- **`texture::make()` returns why it made no texture**: the image does not read, its colour space
  is not in the configuration, or the texture cannot be written. Nothing is left at the texture's
  path then. A caller checks the widths with `widthAllowed()` first, and `make()` throws
  `std::invalid_argument` for a width it refuses.
- **A caller can pass a check that the image's file is still the one it means.** `make()` asks it
  once the image is read, and makes no texture when the answer is no.

## Finding a texture

`texture::Textures` turns the images every material's program reads into textures, when the
surfaces are made for a render. Each image node names an image by its file, the colour space its
file input names, and whether its output is a colour. Each constant name an OSL shader's
`texture()` reads names an image by its file, with no colour space, as a colour.

- **A file is found** as given when it is absolute. A relative file is looked for in each
  directory of the options' `textureSearchPath` in turn, or in the folder moya runs from when the
  path is empty. Directories are separated by a colon or a semicolon, and a colon after a single
  letter at a directory's start belongs to a drive, as in `C:/maps`.
- **A UDIM image** holds `<UDIM>` in its file. Each tile from 1001 to 1100 that is found is read,
  ten to a row of v, so tile 1012 is the second column of the second row. The image's grid has as
  many rows as the last row with a tile, and a tile not found reads as nothing. A UDIM image of no
  tile is logged.
- **A file that is a texture already is read as it is**: a tiled EXR file of every level rounded
  down, read as data, or with ACEScg's chromaticities. Any other image is made into one, by the
  maker with a box of width 1, black wrap modes, and the image node's colour space, or as data.
- **A texture an image is made into lies in the options' `textureDirectory`**, or in
  `moya-textures` in the system's temporary directory. Its name is a hash of the image's bytes,
  its colour space and whether it is data. A texture made before from the same image is read
  again, and a changed image is made afresh. The name says nothing of the maker, so delete the
  directory after a change to how an image is read.
- **An image saved while its texture is made is read again**, and gives the texture of the image
  as it was saved. The image is hashed before it is read and again after, and no texture is made
  when the two differ, so a texture's name is always that of the image it was made from. After
  four readings that each found the image changed, it counts as one that cannot be made.
- **Renders that first read one image at once share its texture**, in one process or in several.
  Each makes it, the first to finish puts it in place, and the others read that one.
- **An image not found, or one that cannot be made or opened, is logged** with the reason, and
  reads as nothing, so its node gives its default.
- **Images of one file read in one way share a texture.**
- **`texture::shapeOf()` gives the size and channels of the texture a request's image makes**,
  found as a texture is, without making it. A colour of an image with an alpha holds four
  channels and any other colour three, and data keeps the image's. A UDIM image has no one size,
  and gives an empty shape while any of its tiles is found. An image not found, or one that does
  not read, gives nothing.

## The cache

`texture::Cache` holds the tiles a render reads, within the options' `textureMemory`, which RI's
`Option "limits" "texturememory"` gives in kilobytes, 1 GiB until a client sets it.

- **A texel's tile is loaded when the cache does not hold it**, and the tile used longest ago is
  dropped when the tiles held pass the limit. The tile just loaded is never dropped, so a limit
  below one tile holds one tile.
- **`open(path)` returns why a file is not a texture.** It may not read as a tiled EXR file, or
  not hold every level rounded down. It may hold neither `R`, `G` and `B` nor `Y`.
- **A tile is held as four floats for each texel**: grey as red, green and blue, an alpha of one
  where the file has none, and two channels as grey and alpha. The limit counts those floats.
- **`channels(texture)` gives the channels an open texture's file holds**, and none for a number
  no open texture holds.
- **A texel's value never depends on what the cache holds**, so a render gives the same picture
  with any limit.
- **Any number of threads read at once**, while no thread opens or closes a texture. A thread
  loading a tile holds only its file's lock while it reads, and the cache's own lock while it
  finds or adds a tile.
- **A texel that cannot be read is zero**, and the render logs each file that failed once it
  ends.
- **A closed texture's tiles leave the cache**, and its file is released. A texel of it is zero
  until its number is given again: `open()` gives a texture the least number no open texture
  holds.

## Textures kept across versions

`texture::Textures` can be kept from one version of a scene to the next, while the options are
unchanged. `update(device, images)` brings it to another set of images, between passes.

- **A texture read before is kept**, with its number and the tiles the cache holds of it. Only a
  file no image read before is found, made and opened.
- **A texture no image reads any more is closed**, so its tiles leave the cache.
- **A kept texture is read from its file as it was when it was opened.** A file written again
  under the same name is read again only by textures made anew.
- **Every texel is the one textures made from nothing give**, though a texture's number may
  differ.

## Looking up a texture

`kernel::texture::lookup()` reads an image at a texture coordinate, over the shading point's
footprint in `st`, with the image node's address modes and filter.

- **v runs up the texture**, as MaterialX places it, so a v of zero reads the bottom row.
- **A UDIM image reads the tile its coordinate's whole parts name**, at the coordinate's
  fractions. A coordinate outside the grid, or on a tile not found, gives the node's default.
- **The address modes are MaterialX's.** `constant` gives the default for a coordinate outside
  zero to one along its axis, and clamps a texel that a filter reaches past the edge. `clamp`
  reads the nearest edge texel, `periodic` repeats the texture, and `mirror` repeats it with
  every other copy reflected. They replace the file's `wrapmodes`.
- **`closest` reads the first level's texel the coordinate lies in.** `linear` and `cubic` both
  filter over the footprint.
- **The footprint's minor axis chooses the level**: its length in texels of the first level,
  as a power of two, between the two levels it falls between. Probes spread evenly along the
  major axis, as many as the axes' ratio, at most eight, and each is the two levels' bilinear
  values mixed. A footprint more than eight times as long as it is wide is read at the coarser
  level its major axis over eight gives. A point with no footprint reads the first level.
- **The footprint is the shading point's in `st`**, whatever coordinate the node reads, so a
  node whose coordinate is scaled, as a tiledimage's is, filters over the footprint of the
  unscaled coordinate.

## The texture access

Each stage that runs a material's program takes the device's texture access as a template
parameter, beside its traversal. The access holds the catalog of images, each image's grid of
textures and each texture's size, and gives one texel of a texture's level. The concept
`kernel::texture::Texels` names what it gives.

- **A device makes its own access** from `texture::Textures`, whose `catalog()` is in the
  device's memory and whose `reader()` is the cache a lookup loads tiles through.
- **The CPU's access is `device::cpu::Textures`**, which `device::cpuTextures()` makes. It reads
  each texel through a host function in libmoya, `texture::Cache::fetch()`, which loads the tile
  when the cache does not hold it. The CPU's libraries call it by its address and compile none of
  it. Host work that runs kernel code reads textures through it, whichever device renders.
- **The CPU's access also runs groups of OSL shaders.** Given a scene's `osl::Groups`, its
  `shade()` runs an `Osl` instruction's group through the host function `osl::Groups::run()`, by
  its address. Given none, and on every other access, the instruction writes its outputs'
  defaults. [Osl.md](Osl.md#making-and-running-a-group) says how a group runs. An OSL shader's
  `texture()` reads through the same access, as
  [Osl.md](Osl.md#what-a-shader-reads) says.
- **`kernel::texture::Resident` holds every level of every texture in device memory.** It is the
  oracle every device's access is checked against.
- **`kernel::texture::Untextured` holds no image**, so every lookup gives its default. A caller
  that runs a program without textures uses it.

Background: [ADR-0225](../adr/offline/0225-offline-textures-are-tiled-exr-cached-by-tile.md),
[ADR-0229](../adr/offline/0229-offline-stages-take-their-texture-access-as-a-type.md)

## Textures on a GPU

A GPU holds the pages its lookups read in a pool in device memory, and filters them with moya's
own code, so its texels are the CPU's. `device::gpu::GpuTextures` holds a GPU's pool, and
`kernel::texture::Pages` reads a texel of it. `device::gpu::stages::Textures`, the access a
GPU's kernels read through, is the pages with the groups of OSL shaders a CUDA GPU runs. A
group's `texture()` reads the same pages, as [Osl.md](Osl.md#moyas-services-on-the-gpu)
says.

- **The pool holds pages, not the files' tiles.** A page is 64 texels square, counted from its
  level's top left, and cut short at the level's right and bottom edges. Every texture is paged
  alike, whatever its file's tiling. Each slot of the pool holds one page, as four floats for each
  texel.
- **A page table names the slot each page is in.** A texture's levels follow one another, and a
  level's pages run row after row from its top. A lookup finds its page from the texture, the
  level and the texel.
- **A lookup whose page is not in the pool misses.** It reads zero, sets the page's bit in a map
  of requests, and sets its item's missed flag. Each thread of a stage kernel points the flag at
  its own, and a path whose flag was set is marked missed in the wave and runs no further stage. A
  miss in the opacity filter, inside the traversal, or in a shadow ray, marks its path the same way.
- **The host loads the requested pages once a wave's steps end.** `GpuTextures::load()` reads each
  one through `texture::Cache` and copies it into the pool. The wave then generates its marked
  paths again, and runs steps again. A path generated again draws the samples it drew before. A
  wave is added to the film once none of its paths missed, and its picture is the one a pool that
  held every page gives.
- **Pages leave the pool only once a wave's steps end**, the page read longest ago first, so the
  pool does not change while a path runs. Each run marks the slots it reads with its number. A
  page loaded by a call to `load()` is never replaced by the same call.
- **The pool takes `textureMemory`**, capped at the GPU's free memory when the pool is made. It
  holds no more pages than the textures have, and at least one. `load()` counts the requests it
  has no room for. A GPU keeps its pool from pass to pass while `Textures::stamp()` is
  unchanged.
- **A group of paths that does not fit runs in halves.** When none of the marked paths run again
  finished, twice running, the next run takes half of them. A path run alone finishes within as
  many runs as the pool holds pages, when the pages it reads fit in the pool at once. A path whose
  pages do not fit never finishes, so its render throws `std::runtime_error`, and the texture
  memory has to be raised.
- **Each image's grid of textures**, a UDIM image's among them, is in device memory as the CPU's
  access holds it.

Background: [ADR-0268](../adr/offline/0268-offline-a-gpu-runs-a-sample-again-when-a-tile-is-missing.md)
