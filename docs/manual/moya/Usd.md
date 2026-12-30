# Render a USD file

moya renders a USD file as well as a RIB file. It reads the file through hdMoya, its Hydra render
delegate. Hydra is the part of OpenUSD that hands a stage to a renderer, and a render delegate is
a renderer Hydra can hand it to. moya.exe renders through hdMoya from the command line. Blender
renders through it with moya's add-on, and so can another application built against the same
OpenUSD.

## From the command line

Give moya the file with `--file`, as you give it a RIB file:

```
moya.exe --file C:\renders\shot.usda
```

A file whose name ends in `.usd`, `.usda`, `.usdc` or `.usdz`, in any case, is a USD file. A
release holds a small one beside moya, `data\moya\raytrace-scene.usda`, which writes
`raytrace-scene.exr` in the folder you run moya from.

This stage renders a red ball on a floor, through a camera its render settings prim names, to
`shot.exr`:

```
#usda 1.0
(
    renderSettingsPrimPath = "/Render/final"
    upAxis = "Y"
)

def Scope "Render"
{
    def RenderSettings "final"
    {
        rel camera = </shot/cam>
        rel products = </Render/final/beauty>
        uniform int2 resolution = (320, 240)
        int moya:samples = 16

        def RenderProduct "beauty"
        {
            token productName = "shot.exr"
        }
    }
}

def Xform "shot"
{
    def Camera "cam"
    {
        float focalLength = 35
        double3 xformOp:translate = (0, 1, 8)
        uniform token[] xformOpOrder = ["xformOp:translate"]
    }

    def Sphere "ball"
    {
        double radius = 1
        color3f[] primvars:displayColor = [(0.8, 0.2, 0.1)]
        double3 xformOp:translate = (0, 1, 0)
        uniform token[] xformOpOrder = ["xformOp:translate"]
    }

    def Mesh "floor"
    {
        int[] faceVertexCounts = [4]
        int[] faceVertexIndices = [0, 1, 2, 3]
        point3f[] points = [(-5, 0, 5), (5, 0, 5), (5, 0, -5), (-5, 0, -5)]
        uniform token subdivisionScheme = "none"
    }

    def SphereLight "lamp"
    {
        float inputs:intensity = 30
        float inputs:radius = 0.5
        double3 xformOp:translate = (2, 4, 3)
        uniform token[] xformOpOrder = ["xformOp:translate"]
    }

    def DomeLight "sky"
    {
        float inputs:intensity = 0.3
    }
}
```

- **The render settings prim chooses what is rendered.** moya renders with the prim `--settings`
  names, or else the one the stage's `renderSettingsPrimPath` names, or else the first under
  `/Render`. A stage with none renders at 320 by 240 pixels with moya's defaults.
- **The camera** is the one `--camera` names, or else the settings prim's `camera`, or else the
  stage's only camera. A stage with several cameras and none named is refused, and moya prints
  their paths.
- **Each render product of the settings prim is a file**, named by its `productName`, with a
  channel for each of its render vars. `--output` replaces the first product's file. A settings
  prim with no product writes its beauty to the `--output` file, or else to an EXR file named
  after the stage: `shot.usda` writes `shot.exr`.
- **Settings in the `moya:` namespace set moya's options**, such as `int moya:samples = 64` on the
  settings prim. [Quality.md](Quality.md) describes the options, and [Output.md](Output.md) the
  channels a render var can name.
- **`--width` and `--height` replace the settings prim's resolution**, and `--denoise`,
  `--device`, `--gpu` and the checkpoint options work as they do for a RIB file.
- **`--scene` prints the scene hdMoya made of the stage**, in place of rendering it. Use it to see
  what moya read.

### A range of frames

`--frame` names the first frame, the stage's start time unless you give one. `--frame-count`
names how many frames to render, and `--frame-inc` the time from one to the next.

```
moya.exe --file shot.usda --frame 1 --frame-count 3 --output shot.exr
```

That writes `shot.0001.exr`, `shot.0002.exr` and `shot.0003.exr`. The `--output` file, and the
file a settings prim with no product writes, take the frame's number before the extension. A
product's own file takes no number, and each frame writes over it.

## A material from a MaterialX document

A stage can take a material from a `.mtlx` file by referencing it, as it references another USD
file. This document, `painted.mtlx`, holds a material named `painted`:

```
<?xml version="1.0"?>
<materialx version="1.39">
  <open_pbr_surface name="paint" type="surfaceshader">
    <input name="base_color" type="color3" value="0.1, 0.3, 0.7" />
    <input name="specular_roughness" type="float" value="0.2" />
  </open_pbr_surface>
  <surfacematerial name="painted" type="material">
    <input name="surfaceshader" type="surfaceshader" nodename="paint" />
  </surfacematerial>
</materialx>
```

This stage, beside it, binds the material to a ball:

```
#usda 1.0

def Camera "cam"
{
    float focalLength = 35
    double3 xformOp:translate = (0, 0, 8)
    uniform token[] xformOpOrder = ["xformOp:translate"]
}

def DomeLight "sky"
{
    float inputs:intensity = 1
}

def Material "Painted" (
    references = @painted.mtlx@</MaterialX/Materials/painted>
)
{
    float inputs:specular_roughness = 0.6
}

def Sphere "ball" (
    prepend apiSchemas = ["MaterialBindingAPI"]
)
{
    double radius = 1
    rel material:binding = </Painted>
}
```

- **The reference names the document and the material in it**, as `/MaterialX/Materials/` and the
  name of its `surfacematerial`. The document's path is relative to the stage's file.
- **An input set on the material replaces the surface's.** The `specular_roughness` of 0.6 here
  is used in place of the document's 0.2. An input set on the shader inside the material,
  `paint`, changes nothing.
- **The node graphs the material uses come with it**, though they lie outside it in the document.

In another application, this needs an OpenUSD built with its MaterialX support, which moya's own
has.

## In Blender

moya's add-on adds moya to Blender as a render engine. Blender hands its scene to hdMoya, which
renders the final render and the viewport. [Blender.md](Blender.md) says how to install the
add-on and render with it.

## In another application

An application that renders through Hydra can load hdMoya when it is built against the OpenUSD
moya ships with, OpenUSD 26.08. hdMoya is in the `hdMoya` folder beside moya, with the
`plugInfo.json` that names it. The application loads it in one of two ways:

- **It registers the folder with Plug**, OpenUSD's plugin registry, as moya.exe does.
- **The environment variable `PXR_PLUGINPATH_NAME` names the folder** before the application
  starts.

The application then asks Hydra for the renderer named `moya`. An application that does not run
from moya's folder needs two more things:

- **moya's folder on its `PATH`**, on Windows. The libraries hdMoya loads lie beside moya, and
  Windows looks for them beside the application.
- **`"moya": { "runtime": ".." }` in the `Info` of `hdMoya\plugInfo.json`**, beside its
  `"Types"`. moya then finds its own files in the folder above `hdMoya`: its CPU libraries and
  MaterialX's libraries.

[Hydra.md](../../offline/Hydra.md#the-module) describes the module for someone who builds a host.

## What moya reads from a stage

[CommandLine.md](CommandLine.md#what-moya-writes) lists what moya reads from a stage, prim type by
prim type: meshes and subdivision surfaces, skinned characters, curves, points, spheres, cones and
cylinders, instances, materials, lights, volumes, cameras and motion blur. Whatever moya leaves out,
the log names, as [CommandLine.md](CommandLine.md#the-log) describes.
