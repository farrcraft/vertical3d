# Colour spaces

`api/colour` (`v3dlib_colour`, namespace `v3d::colour`) names colour spaces and converts between
them. It goes through OpenColorIO, which it links PRIVATE: no header of the library outside
`internal/` includes it. It is the one api library that links OpenColorIO, and moya and the editor
share it. It works on colours and on runs of floats, and holds no image.

The library builds only where OpenColorIO is installed, which the manifest's `moya` feature does.
[Dependencies.md](../contributing/Dependencies.md) says more. No game links it.

Background: [ADR-0324](../adr/scene/0324-images-production-formats-through-openimageio-colour-apart.md)

## The configuration

`colour::Config` ([api/colour/Config.h](../../api/colour/Config.h)) is an OpenColorIO
configuration.

- **With no argument it is the built-in ACES 2.0 CG configuration**,
  `ocio://cg-config-v4.0.0_aces-v2.0_ocio-v2.5`, which OpenColorIO compiles in. No configuration
  file ships. The name is pinned to one version, so a newer OpenColorIO does not change a
  picture.
- **`Config::open(path)` gives another configuration**, from a file or by another built-in
  `ocio://` name. It returns why a configuration cannot be used: it cannot be read, it fails
  OpenColorIO's validation, or its working space cannot reach ACEScg.
- **The working space is the `scene_linear` role.** `workingSpace()` gives its name, ACEScg in the
  built-in configuration, and `workingInteropId()` its Color Interop Forum ID, `lin_ap1_scene`.

## Naming a space

A space is named in one of two ways, and every function that takes a space accepts both.

- **By its Color Interop Forum ID**, such as `lin_rec709_scene` or `srgb_rec709_scene`. An ID means
  the same space in every configuration, so a document or a file stores the ID.
- **By a name of the configuration's own**: the space's name, a role or an alias.

An ID is looked up as a name is. A configuration gives a space its ID as `interop_id`, and `open()`
refuses one that gives an ID which is no space's name or alias, as OpenColorIO's validation does.
`spaceOf(id)` gives the name of the space that
has an ID, or an empty string when none has.

An empty name is the working space.

**A configuration's file rules can name a file's space.** `ruledSpace(file)` gives the ID of the
space the rules name for a path, or its name when it has no ID. It is empty when only the default
rule matches. The rules read the path alone, and nothing in the file.
[Texture sets](Materials.md#texture-sets) follow them.

**A built-in configuration names no file's space.** `ruledSpace()` is empty for one, whether it is
the default or is opened by its `ocio://` name. OpenColorIO's own rules name ACES2065-1 for every
`exr`, which is no choice a studio made about its files.

**A file can name a linear space by its chromaticities instead**, as an EXR file does.
`linearIdOf(xy)` ([api/colour/Chromaticities.h](../../api/colour/Chromaticities.h)) gives the ID
of the space whose primaries and white they are, each within 0.001, or an empty string for any
other. `LINEAR_IDS` and `LINEAR_PRIMARIES` hold the six spaces: AP0, AP1, Rec. 709, P3-D65, Rec.
2020 and Adobe RGB.

## Conversions

Every conversion is to or from ACEScg, through the configuration's interchange roles,
`aces_interchange` or `cie_xyz_d65_interchange`. Without either, OpenColorIO reaches ACEScg only
when it recognises one of the configuration's spaces for itself. A configuration whose working
space reaches ACEScg neither way is refused by `open()`, so the working space of a configuration
that opened always converts.

| Function | Converts |
|---|---|
| `input(space)` | A colour in a space into ACEScg. It returns why a space cannot be converted, as when the configuration lacks it |
| `working()` | The working space into ACEScg |
| `output()` | ACEScg into the working space |
| `outputIn(space)` | ACEScg into a space. It returns why a space cannot be converted |
| `display(display, view)` | ACEScg into the working space, then through a display's view, for an 8-bit picture or a view on screen. It returns why the configuration cannot show a display or a view |

- **`defaultDisplay()` and `defaultView(display)`** give the configuration's defaults: the sRGB
  display through ACES 2.0's SDR 100-nit Rec. 709 view, in the built-in configuration.
- **`data(space)`** says whether a space holds data, as `Raw` does, or returns that the
  configuration lacks it.
- **`colour::Inputs`** ([api/colour/Inputs.h](../../api/colour/Inputs.h)) holds the conversions
  into ACEScg from the spaces a scene names, each made once. It reads a colour in a space the
  configuration lacks as if it were in the working space, and notes why, once for each such space.

## Transforms

A `colour::Transform` ([api/colour/Transform.h](../../api/colour/Transform.h)) is one conversion,
held as an OpenColorIO CPU processor at 32-bit floats.

- **`apply(rgb)`** converts one colour.
- **`apply(values, pixels, stride)`** converts the first three floats of each pixel of a run in
  place, and leaves the rest.
- **A transform is safe to apply from any number of threads at once.**
