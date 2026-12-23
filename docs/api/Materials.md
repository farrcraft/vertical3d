# Materials

`api/material` (`v3dlib_material`, namespace `v3d::material`) holds a surface's look as plain
data: a shader on each of a material's terminals, the inputs an artist set on it, and the pattern
nodes that feed them. It links no MaterialX, so a game reads a material with it alone.
`v3dlib_material_materialx`, in `api/material/materialx` (namespace
`v3d::material::materialx`), writes materials as MaterialX documents and reads them back, checks
them against MaterialX's definitions, and translates other surfaces onto OpenPBR Surface. It is
the one api library that links MaterialX, and moya renders through its translations.

`v3dlib_material_textures`, in `api/material/textures` (namespace `v3d::material::textures`), reads
the images a painter writes for a surface into a material, and writes them from one.
[Texture sets](#texture-sets) describes it.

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

A shader and a node may each have a `position`: where a graph of the material shows it, by its top
left corner, with y down. One is about the size of a node. It changes nothing of how the material
looks, and one with none is placed by whatever shows the graph.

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
- On any constant, texture or position: a number that is not finite.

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

### The definitions as plain data

`materialx::Definitions` ([Definitions.h](../../api/material/materialx/Definitions.h)) reads the
libraries' node definitions once, for an editor that lists them and draws a node's inputs. What it
gives names no MaterialX.

- **`find()`** gives a `materialx::Definition` by its name: its category, its group, its inputs and
  its outputs. `signature()` tells it from the others of its category, such as `color3`.
- **An input** is a `materialx::Port`: its type, its default, its bounds, whether it is one value
  over the surface, and the values it is chosen from. One with no default may read geometry
  instead, which `geometry` names.
- **`patterns()`** lists the definitions a pattern node can have: those whose every output is of a
  type a material holds, by group and category.
- **`shaders()`** lists those of a terminal, such as `displacement`.
- **`outputOf()`** gives the output an input of a material reads.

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
- **A position** is the node's `xpos` and `ypos`, which a read takes back.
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
- **A colour space** is named by its ASWF Color Interop Forum id, so MaterialX's `srgb_texture`
  reads as `srgb_rec709_scene` and its `lin_rec709` as `lin_rec709_scene`.
- **A surface** of Standard Surface, UsdPreviewSurface or glTF PBR is translated onto OpenPBR
  Surface, and `Read::translated` says so. Any other surface is kept as it is, with a note when it
  is not OpenPBR Surface.
- **An input of a translated surface** is the value, the texture or the attribute the translation
  comes to. Constants are worked out through the translation's graph. A texture keeps what scales
  and biases it, and which channel is read.
  - An input the translation works out from a texture in any other way, such as a mask, is a
    pattern's output. The translation node is that pattern, with only the inputs it needs.
  - An input at OpenPBR's default is left out, and so are those of a lobe whose weight is zero.
  - An input the surface sets and the translation has no use for, such as an occlusion, is noted.

`materialx::onOpenPbr()` does the same to materials that are in memory. A reader of another format
fills a `material::Material` whose surface is glTF PBR, UsdPreviewSurface or Standard Surface, and
gets it back as OpenPBR Surface, with its name and its id. It takes the libraries, or the directory
they are read from. An input the definition does not declare is noted and left out.

## Translations onto OpenPBR

`materialx::translated()`, in [Translate.h](../../api/material/materialx/Translate.h), replaces a
surface node of Standard Surface, UsdPreviewSurface or glTF PBR by two nodes: a translation node,
and an `open_pbr_surface` node that each of the translation's outputs feeds.
`materialx::translatorOf()` names the translation of a definition. The file readers and moya's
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

## Texture sets

A texture set is the images of one surface, a file for each channel or for a packing of several,
named by the template of the painter that wrote it. A preset says how a set is named and packed,
and one preset both reads a set and writes one.

```cpp
v3d::material::textures::Presets presets;
for (const std::string& fault : presets.add(project / "presets" / "textures")) {
    logger->get()->warn("{}", fault);
}
const std::expected<v3d::material::textures::Found, v3d::type::Failure> found =
    v3d::material::textures::find("textures/robot", presets.defaults(), v3d::colour::Config());
if (!found) {
    return v3d::type::fail(found.error().reason);
}
v3d::material::Material material = v3d::material::Material::make(found->sets.front().name);
return v3d::material::textures::apply(found->sets.front(), &material);
```

The library reads and writes images through `api/image/production` and converts colours through
`api/colour`, so no game links it.

Background: [ADR-0325](../adr/scene/0325-materials-texture-sets-are-read-and-written-by-presets.md)

### Presets

`textures::Presets` ([Presets.h](../../api/material/textures/Presets.h)) holds the defaults, which
are compiled into the library, and the presets `add()` reads from a project's directory. The
defaults are the documents in
[api/material/textures/presets/](../../api/material/textures/presets/), in this order:

| Preset | Reads |
|---|---|
| `painter-metal-rough` | Substance 3D Painter's metallic and roughness export, one channel to an image |
| `painter-openpbr` | An image for each input of OpenPBR that an image can feed, by the input's name |
| `gltf` | glTF's packing: occlusion, roughness and metalness in one image, and opacity in the base colour's alpha |
| `generic` | The names painters and texture libraries commonly use, such as `diff`, `nor`, `gloss` and `arm` |

A preset added with a default's name takes the default's place in the order. One with a name of its
own is used only when it is named. `add()` returns why each file that is not a preset was left out.

A preset is a JSON document:

```json
{
  "version": 1,
  "format": "v3d-texture-preset",
  "name": "studio",
  "description": "A studio's own names, with DirectX normals",
  "file": "<set>_<image>",
  "tiled": "<set>_<image>.<UDIM>",
  "type": "png",
  "normals": "directx",
  "images": [
    { "name": "colour", "tags": ["col"], "channels": [{ "input": "base_color", "colour_space": "srgb_rec709_scene" }] },
    { "name": "mix", "channels": [{ "part": "red", "input": "specular_roughness" }, { "part": "green", "holds": "ambient occlusion" }] },
    { "name": "nrm", "channels": [{ "input": "geometry_normal" }] },
    { "name": "glow", "channels": [{ "input": "emission_color", "colour_space": "srgb_rec709_scene" }], "constants": { "emission_luminance": 1 } }
  ]
}
```

- **`file` and `tiled`** are the names a set is written with, for one with no tiles and for one
  tile. `type` is the format it is written in. A set is read in any format
  [the production library](ProductionImages.md) reads.
- **`normals`** is `opengl`, the default, or `directx`.
- **An image** is written by its `name`, and read by its name or any of its `tags`.
- **A channel** feeds an `input` of OpenPBR Surface. `part` is `red`, `green`, `blue` or `alpha`,
  and left out it is the whole image. A colour states its `colour_space`. `inverted` says the image
  holds one minus the input, as a gloss does. A channel no input takes says what it `holds`.
- **`constants`** are inputs that take a value when the set has the image and the material gives
  them none. An emission's colour is not seen until `emission_luminance` is above 0, so each default
  gives it 1, as the translations of glTF PBR and UsdPreviewSurface do.

`parsePreset()` and `documentOf()` read and write the document, and `check()` returns a sentence for
each fault in a preset. A member the document does not have is refused, and so is an image whose
written name would not read back as that image.

### Reading a set

`textures::find()` ([Find.h](../../api/material/textures/Find.h)) reads a folder, or the one set an
image of it belongs to. Folders within it are not read. Only its images are looked at, by their
extensions.

- **A name is parted into words** at each underscore, dash, dot and space, and case is ignored. The
  words nearest the end that make an image's name or tag name the image, so `Base_Color` and
  `BaseColor` are the same. What is left is the set's name. A set with nothing left takes the
  folder's name.
- **A number from 1001 to 1100 is a tile.** An image's tiles become one file name with `<UDIM>` in
  it. A tile that another image of the set has is noted when it is missing. A lone 1024, which may
  be a size, is noted too.
- **Each set is read by the preset that places the most of its files**, and by the first of those
  when several place as many. `Set::preset` says which.
- **A colour's space** is the first of these that names one, and a note says where it is not the
  preset's:
  1. the file rules of a configuration a studio supplies, as
     [`Config::ruledSpace()`](Colour.md#naming-a-space) gives them. A built-in configuration has
     none to follow.
  2. the file, as [the production library](ProductionImages.md#the-colour-space) reads it. A `png`,
     `jpg` or `bmp` that reads as sRGB may state nothing, so its preset decides.
  3. the preset. A file of floats that states no space and is read as sRGB is noted, since floats
     are linear as a rule.
- **Tiles share one space**, the first tile's. A tile that states another is noted.
- **A normal map's convention** is the preset's, unless a word of the file's name says otherwise:
  `dx` or `directx`, and `gl`, `ogl` or `opengl`. The word may be joined to the image's name, as in
  `NormalDX`. It is no part of the set's name.
- **Nothing is dropped in silence.** A note tells of a channel with no input, such as an ambient
  occlusion or a height. Others tell of two files that are the same image, a file that cannot be
  read and images that differ in size. `Found::notes` lists each image of a folder no preset places.

`textures::apply()` sets what a set holds on a material whose surface is OpenPBR Surface. A texture
replaces what fed its input, a constant is set only where the material has none, and every other
input is left alone.

The defaults read each channel so:

| Channel | Input | Read as |
|---|---|---|
| Base colour | `base_color` | `srgb_rec709_scene` |
| Metallic | `base_metalness` | Data |
| Roughness | `specular_roughness` | Data |
| Gloss | `specular_roughness` | Data, one minus the image |
| Normal | `geometry_normal` | A normal map, OpenGL's |
| Emissive | `emission_color`, with `emission_luminance` at 1 | `srgb_rec709_scene` |
| Opacity | `geometry_opacity` | Data |
| Transmission | `transmission_weight` | Data |
| Ambient occlusion, height, bump | None. Noted and left out | |
| Specular, in `generic` | None. The name does not say whether it is a level or a colour | |

### Writing a set

`textures::write()` ([Write.h](../../api/material/textures/Write.h)) writes the textures of a
material's surface as a set, by a preset. A set written by a preset reads back by it.

- **An image is written when a texture feeds one of its channels**, once for each tile. A packed
  channel with no texture holds the material's constant or the input's default, and one that no
  input takes is white. Two textures packed into one image must be of one size.
- **The values are the preset's.** A colour is converted into the preset's space, and a normal map's
  green is turned over when the conventions differ. A texture's scale, bias and normal scale are
  worked in.
- **A studio's file rules come before the preset's space**, as they do when the set is read. A
  colour is converted into the space they name for the file, so it reads back in the space it is
  written in.
- **An `hdr` is always linear Rec. 709**, so `check()` refuses a preset of that type with a colour
  in any other space.
- **The channel type is the deepest among the textures**, and at least a half for `exr` and `hdr`.
  A format of integers refuses halves and floats.
- **What a set cannot hold is noted**: a constant with no image, an input fed by a pattern or an
  attribute, an input the preset has no image for, and a texture's placement.
- **Every image is made before the first is written**, so a set that cannot be made writes nothing.

### An image composed for a file

A file format that holds a surface's images reads each channel from one place, in one colour space.
`material::Composition` ([Composition.h](../../api/material/Composition.h)) says how to make such
an image from a material's textures: a colour or a normal map, and a texture's channel or a number
for any of its channels. `textures::compose()` ([Compose.h](../../api/material/textures/Compose.h))
makes it, as a PNG's bytes.

- **It is as large as the largest texture**, and a smaller one is stretched over it. It has 16 bits
  a channel when any texture is deeper than 8.
- **A colour is converted** into the composition's space. Its scale and bias are worked in as linear
  light.
- **A normal map** has its green turned to point up, and its normal scale worked in.
- **Placement and wrapping** are not the image's, and stay on what reads it.

`textures::toRec709()` converts one colour into linear Rec. 709. The interchange writers take both
through [`MaterialTools`](Interchange.md#what-a-writer-writes-materials-with).
