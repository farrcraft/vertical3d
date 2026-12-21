# imagetool

A command-line tool over `api/image` and `api/image/production`. It reads an image, can report its
size, can cut out a rectangle, and can write the result in another format. It also packs images
into a sprite sheet and cuts a sheet back into its sprites.

```
imagetool --file in.png --info
imagetool --file sheet.png --crop 64,0,32,32 --outfile sprite.tga
imagetool --file photo.jpg --outfile photo.bmp
imagetool --file plate.tif --outfile plate.exr
imagetool --pack sprites/ --sheet units --outfile data/units.png
imagetool --unpack data/sprites.json --sheet units
```

| Option | Effect |
|---|---|
| `--file <path>` | The image to read. Without it, the tool prints the help |
| `--info` | Print the width, the height, the bits per pixel and the colour space of the image read |
| `--outfile <path>` | Write the image to this file |
| `--crop x,y,width,height` | Cut out this rectangle before writing. Requires `--outfile`, four non-negative whole numbers, and a rectangle inside the image |
| `--pack <dir or files>` | Pack these images, and every image in these directories, into one sheet. Requires `--sheet`, and takes no `--file`, `--crop` or `--info` |
| `--sheet <name>` | The name of the sheet to pack, or the one sheet to unpack |
| `--unpack <sprites.json>` | Cut every sprite of the document's sheets, or of the one `--sheet` names, out of its image |
| `--silent` | Do not print the progress lines. `--info` still prints |
| `--help` | Print the options |

**It reads** `bmp`, `dds`, `exr`, `hdr`, `jpg`, `png`, `psd`, `tga` and `tif` files, at the depth
each stores. **`--outfile` writes** each of those but `dds` and `psd`, in the format its extension
names. [ProductionImages.md](api/ProductionImages.md) says what each format keeps.

- **No colour is converted.** The file written states the colour space the one read does, where its
  format can.
- **An image of halves or floats is written to `exr`, `hdr` or `tif` alone.** The other formats hold
  integers, and refuse it.
- Relative paths resolve against the working directory. The tool exits with a failure status and a
  message on any error.

**A pack writes two files.** The sheet goes to `--outfile`, or to `<sheet>.png` when there is
none, and `sprites.json` goes beside it. Each sprite is named for its file without the extension,
and a directory's images are packed in name order. A `sprites.json` that is already there is read
first, and only the sheet of that name is replaced, so one document can hold several sheets. A
sheet is at most 4096 pixels a side, and sprites that do not fit are refused. The images may be of
any format the tool reads. One of 16 bits a channel is rounded to 8, one of halves or floats is
refused, and a grey one among coloured ones is made a colour. The sheet is a game's image, so it
is written as png, tga, bmp or jpeg. Choose one of the first three: a jpeg sheet changes its
pixels, and the sprites no longer match the files they came from. A sheet with an alpha is written
premultiplied, and its entry in `sprites.json` says `"premultiplied": true`.

**An unpack writes one png for each sprite**, to `<sheet>/<sprite>.png` beside the document.
The sheet's image is read from beside the document, and has to be the size the sheet states. A
premultiplied sheet's colour is divided back out before the sprites are written, so a sprite
with little alpha comes back with its colour rounded to a few values. A
sheet or sprite name with a directory in it is refused.

## appicon

imagetool's directory also builds `appicon`, which the build runs to make each app's `.ico`.
It draws an SVG at each size an icon file holds and writes the file:

```
appicon icon.svg app.ico
```

It exits with a failure status and a message when the SVG cannot be read or the file cannot
be written. It is a step of the build rather than an app, so it has no icon of its own.
[Build.md](contributing/Build.md#app-icons) says where each app's SVG lives.
