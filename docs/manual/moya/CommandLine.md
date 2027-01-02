# The command line

```
moya.exe --file <scene.rib> [--output <image>] [--width <n> --height <n>] [--silent]
         [--checkpoint <file> [--checkpoint-interval <seconds>] [--resume]] [--denoise]
         [--device <cpu|gpu>] [--gpu <cuda|hip>[:<index>]] [--threads <n>]
moya.exe --file <scene.rib> --scene
moya.exe --file <scene.rib> --hits [--output <image.exr>] [--device <cpu|gpu>] [--gpu <cuda|hip>[:<index>]] [--threads <n>]
moya.exe --file <stage.usd> [--output <image>] [--width <n> --height <n>] [--silent] [--denoise]
         [--checkpoint <file> [--checkpoint-interval <seconds>] [--resume]]
         [--device <cpu|gpu>] [--gpu <cuda|hip>[:<index>]] [--threads <n>]
         [--settings <prim>] [--camera <prim>] [--frame <n>] [--frame-count <n>] [--frame-inc <n>]
moya.exe --file <stage.usd> --scene [--settings <prim>] [--camera <prim>] [--frame <n>] [--frame-count <n>] [--frame-inc <n>]
moya.exe --file <stage.usd> --hits [--output <image.exr>] [--device <cpu|gpu>] [--gpu <cuda|hip>[:<index>]] [--threads <n>]
         [--settings <prim>] [--camera <prim>] [--frame <n>] [--frame-count <n>] [--frame-inc <n>]
moya.exe --maketexture <image> <texture> [--swrap <mode>] [--twrap <mode>] [--filter <name>]
         [--swidth <n>] [--twidth <n>] [--colorspace <space>]
moya.exe --help
moya.exe --version
```

## Where moya reads and writes

moya runs from any directory. Run it from a folder you can write to, such as one that holds your
scenes, and give `moya.exe` by its full path, such as `"C:\Program Files\Vertical3D\moya.exe"`.
In the Flatpak, run `flatpak run --command=moya com.farrcraft.Vertical3D` from a folder in your
documents, the only folder the Flatpak can see.

Relative paths are read from the folder you run moya from: the scene file, the output file, and
the directories on a search path. Give full paths to work with files elsewhere.

## Options

| Option | Meaning |
|---|---|
| `--file <path>` | The scene to render: a RIB file, or a USD file whose name ends in `.usd`, `.usda`, `.usdc` or `.usdz`, in any case. Without it, moya prints the help and exits |
| `--output <path>` | The image to write, in place of the file the scene's first `Display` names. It has to end in `.exr` or `.png` |
| `--settings <prim>` | The path of the render settings prim a USD file renders with, such as `/Render/final`. Without it, the prim the stage's `renderSettingsPrimPath` names renders, or else the first render settings prim under `/Render`, or else none |
| `--camera <prim>` | The path of the camera a USD file renders through. Without it, the camera the settings prim names renders, or else the stage's only camera |
| `--frame <n>` | The first frame of a USD file to render. Default the stage's start time |
| `--frame-count <n>` | How many frames of a USD file to render, at least 1. Default 1 |
| `--frame-inc <n>` | The time from one frame of a USD file to the next, above zero. Default 1 |
| `--width <n>` `--height <n>` | The picture's size in pixels, replacing the size the scene's `Format` names, or a USD file's settings prim's resolution. Give both. Each is from 1 to 65536. The scene's pixel aspect still applies |
| `--silent` | Print no progress line |
| `--scene` | Read the scene and print what it holds, in place of rendering. It prints after each frame the file describes, or for a USD file after each frame `--frame-count` names, as hdMoya made it |
| `--hits` | Read the scene and write what its rays hit, in place of rendering, to the `--output` file or to `hits.exr`. The `--output` file has to end in `.exr`. The EXR holds each pixel's `depth`, its surface's `normal`, its `instance`, its `face` and its `coverage`. It is written after each frame, so a file of several frames leaves the last |
| `--checkpoint <file>` | Write a checkpoint of the render to the file after each pass, as an EXR file, so a render that is stopped can continue. A file of several frames leaves the last frame's |
| `--checkpoint-interval <seconds>` | Write the checkpoint at most once in the given seconds, in place of after every pass. The last pass is always written. Needs `--checkpoint` |
| `--resume` | Continue the render the `--checkpoint` file holds, at the pass after its last, and write the same picture a render that never stopped writes. A checkpoint of another scene, or of the same scene changed, is refused. In a file of several frames the first frame resumes, and the frames after it start afresh. Needs `--checkpoint` |
| `--denoise` | Denoise the beauty after the last pass, as the scene's options' `denoise` asks. A PNG output holds the denoised beauty in place of the noisy one. An EXR output holds both, the denoised one as `beauty_denoised` |
| `--device <name>` | The device that renders: `cpu`, or `gpu` for a GPU of a build with a GPU back end, NVIDIA's through CUDA or AMD's through HIP. It replaces the device the scene's `Option "moya" "device"` names, and without either the CPU renders. A render asked of the GPU on a machine where none opens renders on the CPU, and the log says why. It applies to `--hits` too |
| `--gpu <name>` | The GPU that renders what asks for the GPU: `cuda` or `hip`, with an optional index among that back end's GPUs after a colon, such as `cuda:1`. It replaces the environment variable `MOYA_GPU`, which takes the same names. Without either, the first GPU of CUDA, and then of HIP, that opens renders. A chosen GPU that does not open is not replaced by another: the CPU renders, and the log says why. The log names the GPU each frame renders on |
| `--threads <n>` | The most threads the render runs on, a whole number above 0, such as `4`. Every part of the render that runs on several threads shares them: the CPU device, the denoiser and OpenUSD. A picture is the same on any number of threads. Without it, moya runs on as many threads as oneTBB gives the process. The log says the limit. It applies to `--hits` too |
| `--maketexture <image> <texture>` | Make a texture from an image, in place of rendering, and write it to the texture file as a tiled, mipmapped EXR file. The image is an EXR, TIFF, HDR, PSD, DDS, PNG, JPEG, TGA or BMP file, read at the depth it stores. A colour image is converted into ACEScg |
| `--swrap <mode>` `--twrap <mode>` | How the texture is read beyond its edge along s and along t: `black`, `clamp` or `periodic`. Default `black` |
| `--filter <name>` | The filter each smaller level of the texture is made with: `box`, `triangle`, `catmull-rom`, `gaussian` or `sinc`. Default `box` |
| `--swidth <n>` `--twidth <n>` | The filter's width along s and along t, in texels of the level being made, above zero and at most 64. Default 1, which with the box averages two by two texels |
| `--colorspace <space>` | The colour space the image is read in, by its name in the ACES configuration, such as `Raw` for an image that holds data and is not converted. By default it is the space the file states. Where a file states none, an image of halves or floats is in linear Rec. 709 and an image of integers in sRGB |
| `--help` | Print the options and exit |
| `--version` | Print the version and Pixar's RenderMan copyright notice, and exit |

- `--width` or `--height` alone is refused, and so is a side outside its range.
- `--scene` and `--hits` are refused together. Each takes its size from the scene's `Format` and
  renders no picture, so `--width`, `--height`, `--checkpoint`, `--checkpoint-interval`,
  `--resume` and `--denoise` are refused with either. `--output` is refused with `--scene`, which
  writes no file. With `--hits`, an `--output` that does not end in `.exr` is refused, and
  otherwise one that ends in neither `.exr` nor `.png`.
- **On Linux, rendering on a GPU is untested.** The Flatpak can render on AMD's RDNA 2, 3 and 4
  GPUs, and nobody has yet run it on one. It needs Flatpak 1.18 or newer. If a picture looks
  wrong, render it with `--device cpu`.
- `--device` is refused with `--scene`, which renders nothing, and with `--maketexture`, and so
  is a name other than `cpu` or `gpu`.
- `--gpu` is refused with `--scene` and with `--maketexture`, and so is a name other than `cuda`
  or `hip`, alone or with a whole number after a colon.
- `--threads` is refused with `--scene`, which renders nothing, and with `--maketexture`, and so
  is a count that is not a whole number above 0, such as `0`, `2.5` or `four`.
- `--checkpoint-interval` and `--resume` are refused without `--checkpoint`, and an interval below
  zero is refused. A `--resume` whose checkpoint is missing or belongs to another scene prints
  `error:` and the reason, and moya exits with failure.
- Each refusal above prints a line that says which option was refused, and moya exits with
  failure.
- `--maketexture` is refused with `--file`, `--output`, `--denoise`, `--device`, `--gpu`,
  `--threads` and every option that renders, and has to name two files. `--swrap`, `--twrap`,
  `--filter`, `--swidth`, `--twidth` and `--colorspace` are refused without it, and so is a wrap
  mode or filter not in its list, or a width that is not above zero and at most 64. moya prints a
  line that says which, and exits with failure. A texture that cannot be made, from an image that
  does not read or in a colour space the configuration lacks, prints `error making the texture - `
  and the reason, and moya exits with failure.
- `--settings`, `--camera`, `--frame`, `--frame-count` and `--frame-inc` are refused with a RIB
  file. A `--frame-count` below 1 and a `--frame-inc` that is not above zero are refused.
- An option moya does not recognise, or one with a value that is not a number where a number is
  needed, prints `error:` and the reason, and moya exits with failure.

## What moya prints

- **The RenderMan copyright notice**, before every render, even with `--silent`. moya is not a
  RenderMan compliant renderer, and a renderer that is not compliant prints Pixar's notice.
- **`Rendering scene file: <path>`** before it starts, unless `--silent` is given. For a USD file
  the line goes on to name the settings prim and the camera it renders with, or says it has none:
  `Rendering scene file: shot.usda with the settings prim /Render/final and the camera /shot/cam`.
- **`Rendering frame <n>`** before each frame of a USD file, when it renders more than one,
  unless `--silent` is given.
- **`error reading rib file - <reason>`** when the scene cannot be opened or does not parse. The
  reason gives the line and column. moya exits with failure and writes no picture.
- **`error reading usd file - <reason>`** when a USD file cannot be opened, with OpenUSD's
  reasons. It is printed too when a settings prim or a camera named is not one, when the stage
  holds several cameras and none is named, and when the settings prim's `dataWindowNDC` holds no
  pixel. The reason names the prims. moya exits with failure and writes no picture.
- **`error rendering the stage - <reason>`** when a frame of a USD file could not be rendered or
  written, once every frame has rendered. The log names each frame that failed. moya exits with
  failure.
- **`error loading the render delegate - <reason>`** when moya cannot load hdMoya, its Hydra
  render delegate, which it renders a USD file through, from the `hdMoya` folder beside it.
- **`error writing the picture - <reason>`** when a picture could not be written, once the whole
  scene is read. The reason names the last file that was not written and says why, and the log
  names each of them. moya exits with failure.
- **`error writing the hit view - <reason>`** when `--hits` could not write its file, once the
  whole scene is read. moya exits with failure.

## What moya writes

moya renders each frame with its path tracer when it reads the frame's `WorldEnd`, and exits once
the whole file is read.

- **Every file the scene's `Display` requests name**, each as its name says: a `.png` file
  through the display, and any other as EXR, which holds the beauty in ACEScg with the channels
  its mode names. `--output` replaces the first `Display`'s file.
- **A scene that names no `Display`** writes its beauty as floats to the `--output` file, or to
  an EXR file named after the scene in the folder you run moya from. `spheres.rib` writes
  `spheres.exr`.
- **A file of several frames** writes its files after each frame, so it leaves the last frame's.

A USD file renders through hdMoya, moya's Hydra render delegate, as an application that renders
through Hydra does. [Usd.md](Usd.md) says how to render one. moya chooses the settings prim and
the camera, and renders each frame once it holds every sample. hdMoya reads the stage's cameras,
its settings prim, its geometry, its materials and its lights.

- **A USD file writes the settings prim's render products**, each to its `productName`, with
  the channels its `orderedVars` name. `--output` replaces the first product's file. A settings
  prim with no product writes its beauty as floats to the `--output` file, or to an EXR file
  named after the stage in the folder you run moya from: `shot.usda` writes `shot.exr`. The
  picture is the resolution the settings prim gives, or 320 by 240 with none.
- **A product is a file of the beauty and its vars.** A `deepRaster` product is a deep EXR file, and
  a product of another type than `raster` is not written. A var is a channel of its prim's name, or
  of its `driver:parameters:aov:name`. A var whose source is `color`, `Ci`, `C`, `rgb`, `rgba` or
  `a` is the beauty. A `raw` var reads one of moya's values at the first hit, such as `depth`,
  `position`, `normal`, `instance` or `face`, or a Cryptomatte layer, `crypto_object`,
  `crypto_material` or `crypto_asset`. A `primvar` var reads a primvar, and an `lpe` var the light
  of a light path expression. Its `dataType` gives its components. `moya:` settings on a product or
  a var set its output's or channel's parameters, such as `uniform token moya:precision = "float"`
  or `uniform token moya:filter = "min"`. Every placement of an instanced prim has one Cryptomatte
  object ID.
- **`--device` and `--gpu` choose the device** as they do for a RIB file. `--device` replaces
  the device the settings prim's `string moya:device` names, and without either the CPU renders.
- **`--checkpoint`, `--checkpoint-interval` and `--resume`** keep and continue a render as they
  do for a RIB file. In a range of frames the first frame resumes, and each frame's checkpoint is
  written over the one before.
- **`--hits` writes what the rays hit**, in place of rendering, to the `--output` file or to
  `hits.exr`, framed by the settings prim. A range of frames writes a file for each, with the
  frame's number before its extension.
- **`--denoise` writes the beauty denoised** beside it in each EXR product, as `beauty_denoised`,
  as `int moya:denoise = 1` on the settings prim does. A var with `uniform int moya:denoise = 1`
  is written denoised beside it too. A PNG holds the denoised beauty alone.
- **The settings prim frames the picture.** Its `dataWindowNDC` crops it, and a window wider than
  the picture is cut to the picture. Its `pixelAspectRatio` is the pixel's width over its
  height, and its `aspectRatioConformPolicy` says how the camera's aperture is fitted to the
  picture. `adjustPixelAspectRatio` makes the pixels as wide as the aperture needs.
- **Settings in the `moya:` namespace set moya's options** of the same name, such as
  `int moya:samples = 64`. One that names no option, or one moya.exe sets from the stage such as
  the resolution, changes nothing, and the log says so.
- **A mesh is a subdivision surface unless its `subdivisionScheme` is `none`**, as USD says,
  with its creases, corners, holes and boundary. Its primvars keep their names, except that
  `normals` is moya's `N`, `displayColor` its `Cs` and `displayOpacity` its `Os`. A mesh that is
  invisible, or of a purpose the settings prim's `includedPurposes` leaves out, is not rendered.
  With no settings prim, `default` and `render` meshes are. The same holds for every other
  geometry prim.
- **A mesh beneath a `SkelRoot` is bent by its skeleton and its blend shapes**, as UsdSkel says,
  with any number of joints to a point. Curves and points are bent too. The skeleton itself is not
  drawn. The normals a mesh holds turn with its joints.
- **Basis curves are tubes, or ribbons when they have normals**, as USD images them, with
  `widths` as their diameters. Pinned curves pass through their end points. Points are spheres
  of their `widths`.
- **Spheres, cones and cylinders are exact**, and a cone or a cylinder is closed at its ends, as
  USD defines them. Cubes, capsules and planes are meshes.
- **Point instancers and native instances place their prototypes**, each prototype held once
  however many times it is placed. A point instancer places by its `positions`, `orientations`
  and `scales`, and leaves out its `invisibleIds`. An instancer inside another's prototype is
  placed with it. A primvar a point instancer gives each instance, such as a colour, is not read,
  and the log says so.
- **Geometry is shaded by the material bound to it**, a MaterialX network or a UsdPreviewSurface.
  The `full` binding is looked for first, then the one for every purpose, unless the settings
  prim's `materialBindingPurposes` names others. Geometry bound to none shades as a grey diffuse
  surface, or in its `displayColor`. A material bound to a `GeomSubset` of a mesh's faces shades
  those faces, and the rest take the mesh's.
- **A material may be referenced from a MaterialX document**, a `.mtlx` file, as
  [Usd.md](Usd.md#a-material-from-a-materialx-document) shows.
- **A shader whose `info:id` names an RI surface shades as that surface**, such as
  `ND_ri_plastic_surfaceshader`. A surface of your own, written as
  [Materials.md](Materials.md) says, is read from its document on the settings prim's
  `string moya:shaderSearchPath`, as RIB's `Surface` reads it.
- **A shader whose `info:osl:sourceAsset` names a `.osl` or `.oso` file is written in OSL**, in a
  build of moya with OSL, as [Osl.md](Osl.md#4-use-it-from-usd) shows.
- **A texture's file is found as USD resolves it**, beside the layer that names it, and
  UsdUVTexture's `sourceColorSpace` is its image's colour space.
- **A subdivision surface displaces** by its material's displacement, within the distance its
  `float primvars:moya:displacementBound` gives, in its own space. With no bound it is not
  displaced, and the log says so.
- **Each UsdLux light lights the scene**: rect, disk, sphere, cylinder, distant and dome lights,
  with their shaping and IES profiles, and a mesh with `MeshLightAPI`, which glows and is still
  seen. A `DomeLight_1` puts its pole on the axis its `poleAxis` names. An invisible light gives
  no light. A light's `lightGroup` names its light group.
- **Light linking and shadow linking** follow each light's `lightLink` and `shadowLink`
  collections. A point instancer can be linked as a whole, but not one of its prototype's prims,
  and a mesh light lights and shadows everything. A light whose `shadow:enable` is off casts no
  shadows.
- **Light filters, portals, `shaping:focus`, and a `diffuse` or `specular` other than 1** are
  not read, and the log says so. A light inside a point instancer's prototype is not placed.
- **A light's inputs in the `moya:` namespace set moya's light parameters** that UsdLux has no
  term for, such as `int inputs:moya:camera = 0`, which hides a dome from the camera, as RI's
  ambient light is hidden. One that names no such parameter changes nothing, and the log says so.
- **A geometry prim's constant primvars in the `moya:` namespace set moya's parameters** that
  UsdGeom has no term for. `int primvars:moya:priority = 1` gives a liquid priority over the glass
  that holds it. `int primvars:moya:caster = 1` marks a glass whose caustics `int moya:mnee = 1` on
  the settings prim finds. `string primvars:moya:profile = "flat"` makes curves ribbons that face
  the camera, as RIB's are unless they ask to be round, where USD's curves without normals are
  tubes. `int primvars:moya:lightless = 1` shows what a prim emits without lighting the scene, as
  [Materials.md](Materials.md#a-surface-that-shows-its-own-colours) describes.
  `int primvars:moya:figure = 1` and `int primvars:moya:order = 3` make a prim a layer of a figure,
  as [Materials.md](Materials.md#layers-that-lie-in-one-plane) describes. A primvar sets its
  instance's parameter when an instance has one, such as `camera`, `shadow` or `indirect`, and
  otherwise its geometry's. One that names no such parameter, or one the prim's transform, material
  or shape gives, changes nothing, and the log says so.
- **A surface shader's `bool inputs:moya:blend = 1`** makes its material a blend mode, as
  [Materials.md](Materials.md#a-surface-that-glows-or-tints) describes.
- **A volume reads its OpenVDB fields**, each `field:` relationship naming an `OpenVDBAsset` by
  the name its material reads it by, such as `field:density`. The asset's `filePath` is found as
  USD resolves it, and its `fieldName` is the grid's name in that file. The volume's medium is
  its material's `volume` output, such as `outputs:mtlx:volume`. A Field3D field is not read, and
  a `fieldIndex` above zero reads the first grid of its name, and the log says so of each.
- **What moves is blurred over the camera's shutter**, from `shutter:open` to `shutter:close` in
  frames from the frame, or over the settings prim's cameras' shutters together. Transforms of
  geometry, cameras, lights and instances move, as do a mesh's, curves' or points' `points` and
  `widths`, at the times the stage gives within the shutter. Everything else is read at the frame.
  `velocities`, `accelerations` and `angularVelocities` move points and a point instancer's
  instances, in the stage's `timeCodesPerSecond`. A settings prim's `disableMotionBlur` blurs
  nothing. Points whose number changes within the shutter are not blurred, and the log says so.
- **More than one frame** writes the `--output` file, or the file a settings prim with no product
  writes, once for each frame, with the frame's number before its extension. A whole frame has
  four digits: `--frame 1 --frame-count 3` writes `shot.0001.exr`, `shot.0002.exr` and
  `shot.0003.exr`. A product's own file takes no number. Give its `productName` a time sample for
  each frame to write a file for each, or else each frame writes over the one before.

## The log

moya writes its messages to `v3d.log`, in the folder you run it from. Each run adds to the
end of the file.

| Level | Means |
|---|---|
| `[info]` | The most threads the render runs on, when `--threads` gives it: `rendering on at most 4 threads`. How long the render took and on which device: `rendered 320 by 240 pixels in 5.570 s on CPU`, or for a USD file `rendered frame 0001 at 320 by 240 pixels in 5.570 s on CPU` |
| `[warning]` | Something in the scene moya skipped or changed, such as an unknown request, a parameter with no type, or a surface moya does not have |
| `[error]` | Something that failed, such as a picture that could not be written |
| `[debug]` | Detail, such as which file a texture was read from |

A warning or an error does not stop the render. moya still exits with success, unless the
error is a picture that could not be written. Read the log when a picture does not look as you
expect.

## Exit status

moya exits with 0 when it read the whole scene and wrote every picture, or made the texture
`--maketexture` names. It exits with 1 when the scene could not be read or parsed, a picture could
not be written, a texture could not be made, or the command line was wrong.
