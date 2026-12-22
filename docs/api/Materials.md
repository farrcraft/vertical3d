# Materials

`api/material` (`v3dlib_material`, namespace `v3d::material`) holds a surface's look as plain
data: a shader on each of a material's terminals, the inputs an artist set on it, and the pattern
nodes that feed them. It links no MaterialX, so a game reads a material with it alone.
`v3dlib_material_materialx`, in `api/material/materialx` (namespace
`v3d::material::materialx`), writes materials as MaterialX documents and reads them back, checks
them against MaterialX's definitions, and translates other surfaces onto OpenPBR Surface. It is
the one api library that links MaterialX, and moya renders through its translations.

Background: [ADR-0321](../adr/scene/0321-materials-openpbr-inputs-fed-by-textures-and-patterns.md)

## A material

`material::Material` ([api/material/Material.h](../../api/material/Material.h)) holds:

- **A name**, unique in its scene, for people and scripts.
- **An id**, a `material::Id`: a version 4 UUID made by `Material::make()` and kept through every
  save and publish, so another document can name the material. A copy of a material is another
  material, with an id of its own. `Id::text()` writes it
  in RFC 9562's form and `Id::parse()` reads it in either case. The nil UUID names no material.
- **A shader on each terminal that has one**: a surface, a displacement and a volume, as
  MaterialX, UsdShade and moya's `material` name them. A `material::Shader` names its MaterialX
  definition, such as `ND_open_pbr_surface_surfaceshader`, the version of the model it implements,
  and the inputs set on it by the definition's names. `Material::make()` gives a material whose
  surface is OpenPBR Surface at the table's version, with no input set. A surface of another
  model, such as hair, is another definition on the same terminal.
- **Pattern nodes**, by names unique in the material. A `material::Node` names its MaterialX
  definition, such as `ND_noise3d_color3`, and the inputs set on it. Its outputs are its
  definition's.

Only the inputs an artist sets are stored. An input left out takes its definition's default, so
an input set to its default is still set, and a value changed back stays the artist's.

### What feeds an input

A `material::Input` ([api/material/Input.h](../../api/material/Input.h)) is one of four kinds.

- **A constant**: a `material::Type`, a value of that type and, for a colour, a colour space. The
  types are MaterialX's: boolean, integer, float, color3, color4, vector2, vector3, vector4, string
  and filename. A colour of three is a `glm::vec3`, as a vector of three is, and the type tells
  them apart.
- **A texture**, a `material::Texture`:
  - Its file may hold `<UDIM>`, which stands for the tile's number from 1001.
  - Its colour space is empty, or one of the ASWF Color Interop Forum's ids, such as
    `lin_ap1_scene`, `srgb_rec709_scene` or `data`. Empty, a colour image is in the space its file
    states, or else `srgb_rec709_scene`, and any other image is data.
  - `uvs` names the mesh's UV layer, and empty is the first.
  - The wraps of u and v are repeat, clamp or mirror, and the filter linear, closest or cubic.
  - The UVs are scaled by `uvScale`, then turned counter-clockwise about the origin by `rotation`
    in radians, then moved by `offset`, as `KHR_texture_transform` orders them. The UVs are the
    material's, with v running up from the bottom left.
  - A float input reads one channel of the image, which `channel` names: red, green, blue or
    alpha, and `All` reads the first. Each component read is multiplied by `scale` and has `bias`
    added.
  - On a normal, the image is a normal map in tangent space. `normalScale` scales its x and y,
    and `green` says which way its y points: `Up` for OpenGL's convention, `Down` for DirectX's.
    An input is a normal when its name is `normal` or ends in `_normal`, as `material::isNormal()`
    says, such as OpenPBR's `geometry_normal` and `geometry_coat_normal`.
- **A mesh attribute**, a `material::Attribute`, read by its name as MaterialX's `geompropvalue`
  reads it, so a colour layer shows on the surface.
- **A pattern node's output**, a `material::Output`, by the node's name and the output's. An empty
  output is the node's only one.

## OpenPBR Surface

`material::openPbr()` ([api/material/OpenPbr.h](../../api/material/OpenPbr.h)) lists OpenPBR
Surface's 41 inputs in its specification's order, and `material::openPbrInput()` finds one by
name. Each `material::Parameter` gives:

| Field | What it holds |
|---|---|
| `name`, `type` | The input's name and type, as MaterialX's definition gives them |
| `value` | Its default. A normal or a tangent has none |
| `geometry` | For a normal or a tangent, the shading point's own value it takes: `Nworld` or `Tworld` |
| `minimum`, `maximum` | The model's range. Either may be absent, and each bounds every component of a colour |
| `softMinimum`, `softMaximum` | The range an artist usually sets, as a slider's ends |
| `uniform` | Whether the input is one value over the surface: only `geometry_thin_walled` is |
| `label`, `lobe` | The input's name for a person, and its group: Base, Specular, Transmission, Subsurface, Fuzz, Coat, Thin Film, Emission or Geometry |

The table is OpenPBR 1.1 as MaterialX 1.39 defines it, `kOpenPbrVersion`. The MaterialX library's
suite holds it to `ND_open_pbr_surface_surfaceshader` input by input, so a new MaterialX that
changes the definition fails the suite until the table follows.

## Checking a material

`material::check()` returns a sentence for each fault it finds, and nothing for a sound material.
It needs no MaterialX.

- On OpenPBR Surface: an input it does not have, a constant of another type than the input's, a
  value outside the input's range, and anything but a constant on a uniform input. A value past
  only a soft bound is sound.
- On any shader or node: a constant whose value is not of its own type, an output of a node the
  material lacks, and a node that reads its own output through other nodes.
- On any constant or texture: a number that is not finite.

`materialx::check()`, in [Libraries.h](../../api/material/materialx/Libraries.h), adds what
MaterialX's definitions say. It reports:

- a shader or a node whose definition the libraries do not hold;
- a shader whose definition is not of its terminal's type;
- an input its definition does not declare;
- a constant of another type than the declared input's;
- a texture or an attribute on an input that is not a number, a colour or a vector;
- an output a node's definition does not have, or of another type than the input it feeds.

## MaterialX's libraries

`materialx::readLibraries()` reads MaterialX's standard libraries from a directory that holds
MaterialX's own folders, such as `stdlib`, `pbrlib` and `bxdf`. Every `.mtlx` file under it is read
in an order of their paths, so the definitions depend on no MaterialX install and no search path
in the environment. The translations below are added to them. The document is the caller's, and
moya imports its own definitions into it. The package installs the libraries where its CMake
configuration's `MATERIALX_STDLIB_DIR` says, and moya copies them beside each program that reads
materials.

## Writing and reading MaterialX

`materialx::write()` ([api/material/materialx/Document.h](../../api/material/materialx/Document.h))
writes materials as one MaterialX document whose node definitions are the libraries', and
`materialx::writeText()` as MaterialX's XML. Writing fails, with the reason, for a definition the
libraries do not hold or an input its definition does not declare.

- **Each material** is a `surfacematerial` node of its name, with a node of each terminal's
  shader. MaterialX holds a volume on a material of its own. A material with a volume and no
  surface is a `volumematerial` of its name. One with both has a `volumematerial` too, named as
  the material with `_volume` after it.
- **A constant** is the value of a shader's input, with its colour space. A float is written in the
  fewest digits that read back as the same float.
- **Everything else** is in a node graph of the material's own, named `NG_` and the material's
  name: its pattern nodes by their names, and the nodes that read each texture and attribute. The
  graph's outputs feed the shaders' inputs.
- **A texture** is an `image` node of the input's type. It reads through the UVs of a
  `geompropvalue` node when it names a layer, and through a `multiply`, a `rotate2d` in degrees and
  an `add` when it is placed. A channel is an `extract` node of a `color3` image, or a `color4`
  one for alpha, a scale is a `multiply` and a bias an `add`. A normal map is a `normalmap` node,
  with its green channel turned over first by a `multiply` and an `add` when it points down. Each
  node is written only when it changes the image.
- **An attribute** is a `geompropvalue` node.
- **A name** that MaterialX cannot hold is written with each character it cannot hold made an
  underscore.

`materialx::read()` reads the materials of a document whose data library holds its definitions,
and `materialx::readText()` reads MaterialX's XML with the libraries as its data library. Each
`surfacematerial` and `volumematerial` is a material of its name with a new id, and a
`volumematerial` named as a `surfacematerial` with `_volume` after it is that material's volume.
A read returns its materials and a note of each thing it left out or changed.

- **A value** is a constant, with its input's colour space.
- **A chain of nodes** that `write()` makes of a texture or an attribute is one again, when it sets
  nothing `write()` would not. A rotation reads back to within a float's rounding, since MaterialX
  turns by degrees.
- **Every other node** that feeds an input is a pattern node, named as the document names it, or
  with its node graph's name and an underscore before it where two would share a name. An input a
  node graph's interface gives takes what the graph's own input is given.
- **A node whose definition the libraries do not hold** is noted and left out, with the inputs it
  feeds. An input of a type a material does not hold, such as a matrix, is noted and left out
  too, and so is a back surface.
- **A surface** of Standard Surface, UsdPreviewSurface or glTF PBR is translated onto OpenPBR
  Surface, with a note, and its translation node becomes one of the material's pattern nodes. Any
  other surface is kept as it is, with a note when it is not OpenPBR Surface.

## Translations onto OpenPBR

`materialx::translated()`, in [Translate.h](../../api/material/materialx/Translate.h), replaces a
surface node of Standard Surface, UsdPreviewSurface or glTF PBR by two nodes: a translation node,
and an `open_pbr_surface` node that each of the translation's outputs feeds.
`materialx::translatorOf()` names the translation of a definition. The editor's import and moya's
renders translate through the same code, so a file reads as moya renders it.

- **The translation of a shader** is the node definition `ND_<shader>_to_open_pbr_surface`, whose
  outputs are OpenPBR's inputs, each with `_out` after its name. MaterialX ships Standard
  Surface's. The library adds UsdPreviewSurface's and glTF PBR's, each a node graph of standard
  nodes, when it reads the libraries.
- **The translation node takes every input of the surface's definition**, with the value or the
  connection the surface gives it, or its definition's default. An input fed by a node graph's
  output is fed by the same output. An input the translation does not take, such as an occlusion,
  is left out.
- **A normal, a tangent and a coat normal in world space pass to OpenPBR's directly** when a node
  feeds them, which are Standard Surface's and glTF PBR's. Standard Surface's `thin_walled` passes
  as it is. Its `transmission_dispersion` is an Abbe number, none at zero, so it passes to
  `transmission_dispersion_abbe_number` at a `transmission_dispersion_scale` of one.
- **A translation missing from the libraries** is reported, and the surface is left as it was.

[offline/Materials.md](../offline/Materials.md#other-surface-shaders) says how each shader's inputs
map onto OpenPBR's, and how moya translates RI's built-in surfaces the same way.
