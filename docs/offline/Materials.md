# Materials

This page is for anyone changing how moya shades a surface by its material. It covers
how the gather reads a material and compiles it into a node program, the BSDF library the program
feeds, and how OpenPBR's layers are arranged in it. The host side is in `moya/libmoya/material/`,
in the namespace `v3d::moya::material`. The kernel side is in `moya/libmoya/kernel/program/` and
`moya/libmoya/kernel/bsdf/`. [Surfaces.md](Surfaces.md) covers the shading point a material is
evaluated at, [Patterns.md](Patterns.md) the noises a program runs, and
[Textures.md](Textures.md) the images it reads.

## The gathered material

The gather reads the material each instance names, once per material, and reads it again on every
update, so a changed material takes effect as the hierarchy does. A material whose surface node is
of language `materialx` is compiled, as [Compiling a material](#compiling-a-material) says. One of
language `ri` is compiled too, as [RI's built-in surfaces](#ris-built-in-surfaces) says, and one
of language `osl`, as [OSL surfaces](#osl-surfaces) says. Any other material is diffuse: a
`kernel::surface::Material` holds the colour its surface node's `Cs` input gives, converted into
ACEScg from the space the value names, and whether it gives one. A material whose surface node is
of language `osl` holds that colour too, which a device that runs no OSL renders it with. It
also holds the closures its BSDF is built from, at most `kMostMaterialClosures`. Each is a model
and a scale, and a conductor's also holds its roughness, its anisotropy and its F82 tint. A
layered material holds OpenPBR's parameters in a `surface::OpenPbr` in place of its closures, as
[Layering](#layering) says. A flattened material holds a program that gives a tree of closures,
as [Surfaces of BSDF nodes](#surfaces-of-bsdf-nodes) says. The gather gives every material one
diffuse closure of scale one.
Code can set others on the gathered prototypes, and `integrate::render()` renders prototypes it
is given, as [Integrator.md](Integrator.md#rendering-a-scene) says. A shading point names the
material of the innermost instance of its chain that names one, so an instance in a group with no
material takes the material of an instance that places the group.

### Compiling a material

`material::compile()` reads a material's network into a MaterialX document, through the standard
libraries `material::Library::installed()` reads once from beside the executable. It gives the
libraries, or why there are none: the directory is missing, or a file in it is not a valid
MaterialX document. Every later call gives the same. A material compiled with no libraries is
diffuse, encloses no medium and does not displace, and its report gives the reason.
`material::readDocument()` returns MaterialX's reason a document cannot be read, rather than
let its exception through.

- **The network is the surface node and every node that feeds it** through the scene's
  connections. Each node becomes the MaterialX node of the definition its `shader` names, such as
  `ND_open_pbr_surface_surfaceshader`, with the inputs its primvars give. The colour space a
  value names is its input's, so a file's string names the colour space of the image it names.
- **What cannot be read is left out and reported.** That is a node of another language, an OSL
  node that is not read or is a terminal, as [OSL nodes](#osl-nodes) says, or a node of a
  definition the libraries do not hold. It
  is an input the definition does not take, or a value not of its type. It is a connection
  between names or types that do not match. An input fed by a node left out keeps its own value.
- **A colour and a vector of as many floats feed each other through MaterialX's `convert`
  node**, as USD connects them. A `vector3` feeds a `color3`, a `color3` a `vector3`, and the
  same for `vector4` and `color4`. Any other pair of types that differ does not match.
- **Every node a node graph implements is flattened** into the nodes of its graph, as MaterialX's
  own flattening does. Shader, closure and material nodes are not flattened, because their inputs
  feed moya's BSDF library. `material::flattened()` gives the flattened document as XML.
- **A surface of Standard Surface, UsdPreviewSurface or glTF PBR is translated onto
  `open_pbr_surface`** before the network is flattened, as
  [Other surface shaders](#other-surface-shaders) says.
- **A surface of `open_pbr_surface` makes the material layered**, and its program gives OpenPBR's
  parameters, as [The node program](#the-node-program) says. `geometry_thin_walled` sets
  `thinWalled`, and is read as a constant.
- **A layered material transmits** when its transmission's weight varies or is more than zero,
  and **subsurfaces** when its subsurface's weight does. Either lets it enclose a medium, as
  [Integrator.md](Volumes.md#nested-media) says.
- **A layered material is cut out** when its opacity may be less than one. That is when its
  opacity varies over the surface and the program gives it, which sets `programmedOpacity`, or
  when the constant it holds is less than one. `Material::cutOut()` says which. A traversal asks
  about a hit on such a material, as [Integrator.md](Integrator.md#surfaces-that-are-cut-out) says.
- **A surface of MaterialX's `surface` node over a `chiang_hair_bsdf` makes the material a
  hair's**, and sets `haired`. Its program gives the hair's parameters, laid out as
  `kernel/program/Hair.h` says, and `kHairInputs` lists them. They are compiled as OpenPBR's are,
  and the material holds them folded in `hair`. The surface node's emission, an opacity other
  than one, and the hair's `normal` or `curve_direction` are reported, and a hair takes none of
  them, since a fibre runs along its curve.
- **A surface of MaterialX's `surface` node over any other tree of BSDF nodes makes the material
  flattened**, as [Surfaces of BSDF nodes](#surfaces-of-bsdf-nodes) says. A `surface` node over
  no BSDF is reported, and the material is layered with OpenPBR's defaults.
- **The nodes that give a hair's parameters are flattened by moya's own graphs.** MaterialX
  implements `chiang_hair_roughness`, `chiang_hair_absorption_from_color` and
  `deon_hair_absorption_from_melanin` only in its shader generators, which moya does not install.
  `material::Library` reads moya's graphs of them from standard nodes, with the formulas of
  MaterialX's GLSL implementation. The two melanins' colours are in linear Rec. 709, as MaterialX
  declares their defaults.
- **A surface of any other definition is reported**, and the material is layered with OpenPBR's
  defaults.
- **Every input of `open_pbr_surface` but `geometry_thin_walled` reaches the program**, and
  `kOpenPbrInputs` lists them. A dispersion whose scale may be other than zero is reported, since
  nothing renders one, and every wavelength refracts alike.
- **The material holds its parameters as `material::fold()` folds its program.** A register is
  constant when it starts from a value and every instruction writing it reads only constant
  registers. An instruction that reads the shading point or an image varies. The constant
  registers are run on the host, so a parameter a chain of constant nodes feeds holds its value,
  and only a parameter that varies over the surface needs the program. The gather folds each
  program again once its colours are converted.

### Surfaces of BSDF nodes

A material whose surface is MaterialX's `surface` node over a tree of BSDF nodes, other than a
lone `chiang_hair_bsdf`, is flattened, and sets `flattened`. `internal::BsdfTree` flattens the
tree, and the material's program gives it in its registers from the first, laid out as
`kernel/bsdf/Nodes.h` lays out the closures moya_osl flattens. `bsdf::atSurface()` runs the
program and adds the tree through `bsdf::Flattened::add()`, on every device.

- **Each BSDF node becomes the node OSL's closure of its name becomes**, through MaterialX's own
  OSL implementation of the node, so a document and a shader of the same closures render alike.
  The table below says which.
- **`layer` is a layer over its base.** `mix` weighs its `fg` by its `mix` and its `bg` by one
  less, `add` adds its two, and `multiply` weighs its `in1` by its `in2`.
- **A node's weight is the product of its own and every weight above it**, which the program
  computes. A normal or a tangent that no input gives is the shading point's own.
- **A tree holds at most `kMostTreeNodes` nodes**, as many as a shading point's registers
  hold. Each node past them is reported and adds nothing, and so is a node of any other
  definition.
- **The surface node's `edf` is the material's emission**, read as a material's EDF is read for
  its medium, and gives the material's light as a layered material's emission does. An emission
  that varies over the surface is shaded where it is met, as
  [Lights.md](Lights.md#mesh-lights) says.
- **The surface node's `opacity` cuts the material out.** A constant opacity is its geometry
  opacity, and one that varies is a programmed opacity, read from the register the program gives
  it in, as a layered material's is.
- **`thin_walled` makes each dielectric node thin**, so it passes light without bending it and
  encloses nothing.
- **A dielectric node encloses the medium it bounds.** A flattened material whose tree holds a
  `dielectric_bsdf` or a transmitting `generalized_schlick_bsdf`, and that is not thin walled,
  encloses a medium whose index is the first such node's. A `layer` whose base is a VDF is its top
  alone, and its VDF is the enclosed medium, as [The medium inside a glass](#the-medium-inside-a-glass)
  says. A medium that varies over the surface is shaded where a path crosses into it, as
  [Volumes.md](Volumes.md#nested-media) says. Only the first `layer` over a VDF bounds a medium,
  and each after it is reported.
- **A `subsurface_bsdf` lets a path walk below the surface.** A flattened material whose tree
  holds one subsurfaces, and encloses the medium below it unless it is thin walled, as
  [The medium below a subsurface](#the-medium-below-a-subsurface) says.
- **A program that needs more registers than a shading point holds is reported**, and the
  material is layered with OpenPBR's defaults.
- **The distribution, `retroreflective`, `energy_compensation`, sheen's `mode` and
  `generalized_schlick_bsdf`'s `color82` and thin film are not read**, as MaterialX's OSL reads
  none of them.

| Node | moya's node |
|---|---|
| `oren_nayar_diffuse_bsdf`, `burley_diffuse_bsdf`, `sheen_bsdf` | `OrenNayar`, `Burley` and `Sheen`, of its `color` and `roughness` |
| `translucent_bsdf` | `Translucent`, of its `color` |
| `subsurface_bsdf` | `Subsurface`, of its `color`, its `radius` as the mean free path in each channel, and its `anisotropy` |
| `dielectric_bsdf` | `Specular` of its `tint` when its scatter mode is `R`, otherwise `Dielectric`, transmitting its `tint` and reflecting it but for `T`; its roughness is GGX's alphas, and it reads its thin film |
| `conductor_bsdf` | `Conductor` of its `ior` and `extinction`, which are not colours, so no colour space changes them; it reads its thin film |
| `generalized_schlick_bsdf` | `Schlick` of its `color0`, `color90` and `exponent` when its scatter mode is `R`, otherwise `Dielectric` of the index whose reflectance at normal incidence is `color0`'s mean, transmitting white and reflecting white but for `T` |
| `chiang_hair_bsdf` | `Hair`, of every input but its `normal` and `curve_direction` |

Background: [ADR-0222](../adr/offline/0222-offline-a-bsdf-is-a-list-of-weighted-closures.md)

### Other surface shaders

Standard Surface, UsdPreviewSurface and glTF PBR render as OpenPBR Surface. `internal::translated()`
replaces a surface node of one of them by a translation node and an `open_pbr_surface` node
that each of the translation's outputs feeds. The translation of a shader is the node definition
`ND_<shader>_to_open_pbr_surface`, whose outputs are OpenPBR's inputs, each with `_out` after its
name, and a node graph implements it.

- **MaterialX ships Standard Surface's translation**, and moya's own translations of
  UsdPreviewSurface and glTF PBR are read with the libraries, as `material::Library` says.
- **The translation node takes every input of the surface's definition**, with the value or the
  connection the surface gives it, or its definition's default. An input the translation does not
  take, such as an occlusion, is left out.
- **A normal, a tangent and a coat normal in world space pass to OpenPBR's directly** when a node
  feeds them, which are Standard Surface's and glTF PBR's. Standard Surface's `thin_walled`
  passes as it is.
- **UsdPreviewSurface maps by name in its metallic workflow.** In its specular workflow, the
  largest component m of `specularColor` sets the index whose reflectance at normal incidence is
  m, and the colour over m tints it, so the reflectance at normal incidence is `specularColor`.
  An `opacityThreshold` above zero cuts the surface out where the opacity falls below it, in
  either opacity mode. Its tangent-space `normal` is read as a normal map. It has no
  transmission, and its clearcoat's index is a fixed 1.5.
- **glTF PBR maps by name.** A sheen of any colour is a fuzz of weight one in that colour. The
  iridescence's thickness is in nanometres and the thin film's in micrometres. An `alpha_mode`
  of MASK cuts the surface out by `alpha_cutoff`, BLEND takes `alpha` as the opacity, and
  OPAQUE is opaque. Its volume, occlusion and dispersion have no counterpart, and its
  clearcoat's index is a fixed 1.5.
- **A translation missing from the libraries is reported**, and the surface is left as it was.
- **Without the libraries**, a MaterialX material is diffuse, and the reason is reported.

Each report is given once, with the gather's others.

### RI's built-in surfaces

A surface node of language `ri` compiles as a MaterialX node of moya's definition of its shader,
`ND_ri_<shader>_surfaceshader`, which is translated onto OpenPBR as the shaders above are. moya
defines RI's seven built-in surfaces, `constant`, `matte`, `metal`, `plastic`, `paintedplastic`,
`shinymetal` and `glass`, with RI's parameters and defaults, `Cs` and `Os`. Its translations are
read with the libraries, beside UsdPreviewSurface's and glTF PBR's. RI's lobes add without
conserving energy and OpenPBR's layers conserve it, so each translation is near the shader, not
equal to it.

- **`defaultsurface`, RI's default surface, is `matte`.**
- **A shader's document on the shader search path defines it first.** The document is
  `<shader>.mtlx` in the first directory of the options' `shaderSearchPath` that holds one. It
  holds `ND_ri_<shader>_surfaceshader` and its translation, `ND_ri_<shader>_to_open_pbr_surface`,
  with a node graph that implements the translation, as moya's own built-ins are written. Its
  definitions are read before the libraries', so one of a built-in's name takes its place. An
  empty search path names no document, and a document MaterialX cannot read is reported. A
  node of language `materialx` that names `ND_ri_<shader>_surfaceshader`, as a USD shader
  names an RI surface, reads the same document first, so it finds the definition RIB's
  `Surface` finds.
- **A shader neither defines shades as `matte`**, and is reported once by name. Its own
  parameters are not reported.
- **`Kd` weighs the base and `Ks` the specular layer.** `Ka` is taken and not used, because the
  integrator gathers every light.
- **The colour is the geometry's `Cs` primvar**, or the node's `Cs` where the geometry has none, as
  RI's is. The opacity is the mean of the node's `Os`, since OpenPBR's opacity is one number. It is
  the node's alone, so a surface whose opacity is one is never cut out.
- **A roughness is RI's Phong exponent of one over it.** Walter and others' equivalence makes an
  exponent n a Beckmann alpha of `sqrt(2 / (n + 2))`, and OpenPBR's roughness is the square root
  of that alpha. RI's default of 0.1 is a roughness of about 0.64.
- **`matte`** is a base of weight `Kd` in the colour, with no specular layer.
- **`plastic`** adds a specular layer of weight `Ks` in `specularcolor`, at OpenPBR's index of
  1.5. **`paintedplastic`** multiplies the colour by its `texturename`'s image at s and one less
  t, since RI's t runs down an image and MaterialX's v up it. A texture of no name multiplies by
  one.
- **`metal`** is a conductor of the colour, of weight `Ks`.
- **`shinymetal`** adds a mirror of weight `Kr`, which OpenPBR has no second lobe for. Its weight
  is `Ks` and `Kr` together, at most one, and its roughness is the glossy lobe's times `Ks` over
  `Ks` and `Kr` together.
- **`glass`** reflects and refracts sharply, as its traced rays do. Its specular layer has the
  weight `Kr`, its index is `eta`, and it transmits `Kt` in the colour. It is opaque, as the shader
  makes it, and its `roughness` and `Ks`, which shaped a highlight, are not used.
- **`constant`** emits its node's `Cs` at a luminance of one and reflects nothing. Its colour is
  the node's alone, because a material's emission has to be the same at every point.
- **A displacement of language `ri` is the node of `ND_ri_<shader>_displacementshader`**, read
  from `<shader>.mtlx` on the shader search path before moya's own, as a surface's definition
  is. moya defines no RI displacement of its own. A name no document defines is reported once,
  and the material does not displace. A node of language `materialx` that names
  `ND_ri_<shader>_displacementshader` reads the same document first.

### OSL nodes

A node of language `osl` names a shader written in Open Shading Language. moya finds the shader
and reads its parameters through `moya_osl`, the library a build with `V3D_MOYA_OSL` on loads from
beside moya. A node read is a pattern of its material's network, as [OSL patterns](#osl-patterns)
says. A node that is not read is left out of its material and reported, and an input it feeds
keeps its own value. A material whose surface node is an OSL node takes its BSDF from the
closures the shader gives, as [OSL surfaces](#osl-surfaces) says. One whose displacement node is
an OSL node moves its points as the shader moves `P`, as
[Compiling a displacement](#compiling-a-displacement) says. One whose volume node is an OSL node
reports it and leaves it out. The gather reports what reading its
network found.
`material::internal::addOsl()` reads a node, and `osl::read()` a shader.

- **A shader is found by name or by path.** A shader that ends in `.oso` or `.osl` is a file.
  An absolute file is itself. A relative one is in the first directory of the options'
  `shaderSearchPath` that holds it, or in the folder moya runs from when the search path is
  empty. Any other shader is a name. It is `<name>.osl` or `<name>.oso` in the first directory of
  `shaderSearchPath` that holds either, the source when it holds both. An empty search path
  finds no name. A shader not found is reported by its name.
- **A source is compiled in memory**, as `oslc` compiles it, unless an `.oso` of its name beside
  it was written after it, which is read in its place. The source includes `stdosl.h` from `osl/`
  in moya's run-time directory, and its own directory is searched for the files it includes. A
  source that does not compile is reported with OSL's messages.
- **A shader is read each time its material is compiled.** A file written again is read when an
  edit next touches its material's network. Setting a node's `shader` to the path it already
  holds is such an edit. A file written again with no edit is not read until one comes.
- **A compiled shader's parameters are read through OSL's query**: each one's name, type, length,
  whether it is an output, and its default. A file OSL cannot parse is reported.
- **Each input is checked against the parameters.** An input the shader has no parameter of, an
  output, and a value not of the parameter's type or length are each reported, and left out. A
  colour, a point, a vector and a normal are each given to a parameter of any of the four, as
  OSL assigns them. A float array of a width other than one is given to none.
- **A build without OSL finds the shader and reports that it cannot read it**, with the reason
  `moya_osl` does not load.

Background: [ADR-0284](../adr/offline/0284-offline-osl-comes-from-an-overlay-port-off-by-default.md)

### OSL patterns

An OSL node read joins its network as a MaterialX node of a definition the network makes for its
shader alone, `ND_osl_<node>`. The definition's inputs and outputs are the shader's parameters a
connection can carry, each of the type it carries, and each output's default is the shader's.

- **A connection carries five kinds of value.** A `float` is MaterialX's `float`, an `int` its
  `integer`, a `color` its `color3`, a `point`, a `vector` and a `normal` its `vector3`, and a
  `matrix` its `matrix44`. A connection to or from a string, an array, a closure or a structure
  is reported and left out. Between two OSL nodes, a colour and a vector connect directly, and
  OSL converts one into the other. Between an OSL node and a MaterialX node they meet through
  `convert`, as two MaterialX nodes do.
- **The OSL nodes joined to one another with no MaterialX node between them are one group**,
  which one `Osl` instruction of the material's program runs. Each node is a layer, after every
  node of the group that feeds it, with the values its primvars give as its parameters'
  constants. A connection between two of them is a link of the group. A node that feeds itself
  through others is reported, and gives its outputs' defaults.
- **An input a MaterialX node feeds is an input of the group.** The program gathers the values
  of every such input into registers of the instruction's, one after another, and the group
  reads each as OSL user data. An `int` is the float rounded.
- **An output a MaterialX node reads is an output of the group**, which the instruction writes
  to its registers, one after another, an `int` as a float. The instruction also holds each
  output's default, which it writes where the group does not run.
- **A group is made once for each material and version.** `osl::ShadingSystem::made()` makes it
  through the shading system every material shares, which `osl::ShadingSystem::installed()`
  gives, from the shaders' texts loaded once each. The material's compilation holds it, the
  material cache keeps it with the compilation, and every thread that renders shares it. A group
  that OSL does not make is reported, and each of its outputs gives its default.
- **Each attribute OSL finds the group reads of the point is a primvar the surfaces hold**, but
  the camera's, `geom:name`, `identifier:name` and `object:location`, which the services give
  otherwise. An attribute named while the group runs is read only where the surfaces hold it.
- **No group is run while a material is folded.** An `Osl` instruction varies over the surface,
  since OSL does not report every way a group reads the point: a trace, a named space and a
  message are each read while it runs.
- **The CPU runs each group at the shading point**, on each instruction set's library, through
  the texture access's host function `osl::Groups::run()`. It makes the globals of the point as
  [What an OSL shader reads](#what-an-osl-shader-reads) says, and runs the group on the calling
  thread. An OpenPBR surface, a hair, an opacity and a light's host shading each run their
  groups this way. A camera ray's point is of the ray type `camera`, and a shadow ray's of
  `shadow`. A point an indirect ray met is of no ray type, since the shading point does not keep
  the kind of bounce.
- **A displacement's groups run on the host while the surface is diced**, with the scene's
  spaces and camera. A trace they make there meets nothing, since the scene's surfaces are not
  built yet.
- **A GPU other than CUDA runs no OSL.** The CUDA device runs groups as
  [A group compiled for OptiX](#a-group-compiled-for-optix) says, and the HIP device runs none.
  Where a device does not run a group, the group gives its outputs' defaults, and the rest of each
  program runs. A displacement's groups still move the surface, since the host dices it. A build
  names each material with a group the device does not run in `integrate::Built::withoutOsl`. A
  material runs its surface's group, when its surface is an OSL node, and each group its program
  or medium's program runs. The log names each such material once in a session. On HIP it reads
  `material <name> renders without its OSL, because the device runs no OSL`. A scene cannot ask
  for anything else. A user who needs the OSL renders on the CPU.

Background: [ADR-0285](../adr/offline/0285-offline-osl-shades-one-point-at-a-time-on-the-cpu.md),
[ADR-0286](../adr/offline/0286-offline-osl-nodes-run-as-groups-inside-the-node-program.md),
[ADR-0288](../adr/offline/0288-offline-a-device-without-osl-gives-its-outputs-defaults.md),
[ADR-0289](../adr/offline/0289-offline-an-osl-group-is-never-folded.md)

### OSL surfaces

A material whose surface node is an OSL node is closured: its BSDF is made of the closures its
shader leaves in `Ci`. `material::compile()` compiles it through `Emitter::closures()`. Its
definition is a `surfaceshader` whose inputs are the shader's inputs a connection can carry.

- **The surface and the OSL nodes joined to it are one group**, made as a pattern's group is,
  which reads its closures and gives no outputs. An input a MaterialX node feeds is an input of
  the group, and the material's program gathers each into registers of the group's own, one after
  another. `surface::Material` holds the group's number and where its inputs lie.
- **The group runs after the program**, at the shading point, through the texture access's
  `shade()`. moya_osl flattens its `Ci` into at most `kMostNodes` nodes of `kNodeFloats` floats
  each, as `kernel/bsdf/Nodes.h` lays them out, the first a walk from the root meets. The walk
  holds at most 32 closures still to visit, and lets go of those it would visit last where a tree
  nests deeper. `bsdf::Flattened::add()` makes the nodes the BSDF's closures, as
  [The BSDF](#the-bsdf) sets out after the models.
- **A sum adds its two closures, and a product scales one by its weight.** Each closure is
  weighted by every weight above it.
- **`layer(top, base)` scales its base by one less its top's albedo** at outgoing's cosine, each
  wavelength held to [0, 1]. The albedo is what a white closure of the top's parameters reflects.
  A specular reflection under a thin film lets through what a layered material's does: one less
  its albedo, scaled by the film's reflectance over the bare Fresnel factor.
- **`emission` and `uniform_edf` are the point's emission.** Each is a node of the tree that
  scatters nothing. `emission()` sends out its weight as radiance, and `uniform_edf` its weight
  times its emittance. `bsdf::Flattened::add()` sums them, each colour an illuminant in ACEScg,
  into the BSDF's `emission`.
- **A closure of a model moya does not hold adds nothing.** A background and a VDF give no
  closure of the BSDF.
- **A holdout cuts its weight's share from the pixel.** Its share is the mean of its weight, held
  to [0, 1]. A camera ray's sample loses that share of its coverage, weighed by the mean of the
  throughput that reached the point, so the beauty's alpha loses it. The colour loses it already,
  since the holdout's weight is the share of the point's closures it takes. A holdout of the whole
  point ends the path there. A deep output gives the share to its entry of what met nothing, as
  [Compositing.md](Compositing.md) says.
- **A group that OSL does not make is reported, and the material is diffuse.** A group that needs
  a closure moya does not register, such as one of Cycles', is reported in the same way, naming
  the closure. A program that needs more registers than a shading point holds is reported, and the
  material is diffuse.
- **A device that runs no OSL renders a closured material diffuse**, of its surface node's `Cs`.

moya_osl registers MaterialX's closures and OSL's older standard ones, each as moya renders it:

| Closure | moya's model |
|---|---|
| `oren_nayar_diffuse_bsdf`, `oren_nayar` | `OrenNayar`, of its albedo and its roughness, or of sigma |
| `burley_diffuse_bsdf` | `Burley`, of its albedo and its roughness |
| `diffuse` | `Diffuse`, white |
| `translucent_bsdf`, `translucent` | `Diffuse` through the surface, of its albedo |
| `sheen_bsdf` | `Fuzz`, of its albedo and its roughness |
| `dielectric_bsdf` | `Specular` of its reflection tint while its transmission tint is black, otherwise `Dielectric`; its roughnesses are GGX's alphas, and its thin film is the reflection's |
| `conductor_bsdf` | `Conductor`, its complex index made OpenPBR's F82 factor: the reflectance at normal incidence, and the tint that meets the exact Fresnel factor at a cosine of one seventh |
| `generalized_schlick_bsdf` | `Schlick` while its transmission tint is black, otherwise `Dielectric` of the index its f0's mean gives |
| `microfacet` | `Specular` when it does not refract, otherwise `Dielectric`, reflecting nothing when refract is 1 |
| `reflection` | `Mirror` of no index, otherwise a smooth `Specular` |
| `refraction` | a smooth `Dielectric` that reflects nothing |
| `transparent_bsdf`, `transparent` | a thin `Dielectric` of index one, which passes light straight through |
| `subsurface_bssrdf` | a walk below the surface, of its albedo, its radius as the mean free path in each channel, and its anisotropy |
| `chiang_hair_bsdf` | `Hair`, each lobe's roughness its longitudinal one then its azimuthal one; its normal and curve direction are not read |
| `layer` | its top over its base, as above |
| `holdout` | a holdout, cutting its share from the pixel's colour and alpha, as above |
| `emission`, `uniform_edf` | the point's emission, as above |
| `anisotropic_vdf`, `medium_vdf` | the medium the surface encloses, as below |

`background` is registered and adds nothing.

**An OSL surface encloses a medium when its group may give a medium closure.** moya_osl asks OSL
which closures the group needs, and a group that needs `medium_vdf` or `anisotropic_vdf`
encloses the medium its closures give where a path crosses into the surface, as
[Volumes.md](Volumes.md#nested-media) says. A medium closure adds no closure to the BSDF, and the
medium sums them:

- **Each closure gives an absorption and a scattering**: its extinction times one less its
  albedo, and times its albedo, the albedo held to [0, 1]. `anisotropic_vdf` gives its
  extinction. White light that crosses `transmission_depth` of a `medium_vdf` leaves it
  `transmission_color`, by Beer and Lambert's law, which gives its extinction. Each channel of
  the colour is held to at least `kLeastTransmittance`, and a depth of zero gives none.
- **Each closure is weighed by its weight and the weights above it within its layer**, and a
  layer above it takes nothing from it.
- **The absorption is the sum of each closure's.** A closure's scattering joins the lobe of its
  anisotropy, or else the first empty lobe, or else the last of `kMostLobes`.
- **The medium's index is the first `medium_vdf`'s `ior` above zero**, or else the material's
  own, which is one. `priority` is not read, since an instance's priority orders the media.
- **A medium a surface gives never emits.**

A group that encloses a medium runs where a path crosses into its surface, and a device that runs
no OSL gives an empty medium there.

**A path may walk below an OSL surface when its group may give `subsurface_bssrdf`.** moya_osl
asks OSL whether the group needs it, and the material then subsurfaces and encloses the medium
below the closure, as [The medium below a subsurface](#the-medium-below-a-subsurface) says.

**An OSL surface emits when its group may give an emission closure.** moya_osl asks OSL which
closures the group needs, and a group that needs `emission` or `uniform_edf` may emit. Its
material makes a mesh light whose emission is shaded where it is met, as
[Lights.md](Lights.md#mesh-lights) says. The host shades it through the groups the device runs,
so a device that runs no OSL makes no light of it.

The keywords `label`, `energy_compensation`, `thinfilm_thickness` and
`thinfilm_ior` are taken where MaterialX names them. Each older closure takes `label` too, but
`emission`, `background` and `holdout`. A closure's label is its event's in a light path
expression, as [Compositing.md](Compositing.md#closure-labels) says.

The `osl-surfaces` reference scene makes surfaces of a conductor, a glass, a dielectric layered
over Oren-Nayar, a sheen layered over Oren-Nayar, and a sum of a generalized Schlick and a Burley
diffuse. Its twin makes each of the BSDF nodes whose OSL in MaterialX calls the same closures,
and renders every pixel within 10⁻⁴ of the scene, as
[RunningAndTesting.md](RunningAndTesting.md#building-and-testing) says.

In a build with OSL, `moya_osl_openpbr_written_in_osl_renders_as_its_document_test` in
`moya/tests/osl/SurfaceTest.cxx` renders a sphere of OpenPBR as MaterialX's OSL generator writes
it, a whole surface of closures, beside OpenPBR's document. Each channel's mean agrees within 0.5%
but where MaterialX's graph differs from moya's OpenPBR, which the case bounds or checks still
differs. Under a coat, the graph
darkens the base by an albedo it estimates from the base colour. Its subsurface has no surface of
its own, so the walk enters by a diffuse lobe rather than OpenPBR's dielectric. Its glass is
darker, since MaterialX's `dielectric_bsdf` that transmits alone takes its own Fresnel factor
from what it transmits, and the reflection layered over it takes its albedo too.

Background: [ADR-0287](../adr/offline/0287-offline-osl-closures-flatten-into-moyas-closure-list.md)

### What an OSL shader reads

`osl::ShadingSystem::group()` makes a group of the layers, links, inputs and outputs an
`osl::Description` gives, and `osl::Group::run()` runs it at a point and gives the floats of the
outputs it was asked for. OSL optimises and compiles the group when it is made. Many threads may
run one group at once. Each thread holds a shading context of its own, made the first time it
runs a group.

- **The shader globals come from the shading point.** `osl::globalsOf()` makes them from a hit,
  its ray and the shading point the surfaces made of it. `P`, `N` and `Ng` are the point's
  position, shading normal and geometric normal. `N` is not turned to face the ray, and
  `backfacing()` is 1 where the ray met the back of the surface. `I` is the ray's direction, of
  unit length. `time` is the point's.
- **`u` and `v` are the hit's parameters on its primitive.** On a triangle they are the weights of
  its second and third corners, and `dPdu` and `dPdv` are its edges from the first corner to
  them, in the world. On any other primitive `dPdu` and `dPdv` are the shading frame's tangent
  and bitangent.
- **The derivatives come from the footprint.** `Dx(P)` and `Dy(P)` are the footprint's two axes,
  and `Dx(u)`, `Dy(u)`, `Dx(v)` and `Dy(v)` are the parts of each axis along `dPdu` and `dPdv`. A
  primitive other than a triangle, and a point with a footprint of no area, have no derivatives
  of `u` and `v`. `I` has no derivatives.
- **`raytype()` names the ray types Cycles names**: `camera`, `reflection`, `refraction`,
  `diffuse`, `glossy`, `singular`, `transparent`, `shadow` and `volume_scatter`.
- **The common space is the world.** `object` and `shader` are the point's geometry's space at
  its time. `camera` is the camera's space. `screen` is RI's: a perspective camera divides by
  depth and scales by the tangent of half its field of view, and depth runs from 0 at the near
  plane to 1 at the far one. `NDC` spans the screen window from 0 to 1, from its upper left, and
  `raster` is `NDC` in pixels. Any other name is a `coordinateSystem` of the scene, at the
  point's time.
- **`getattribute()` reads the camera, the instance and primvars.** The camera's attributes are
  `camera:resolution`, `camera:pixelaspect`, `camera:projection`, `camera:fov` in degrees,
  `camera:clip_near`, `camera:clip_far`, `camera:clip`, `camera:shutter_open`,
  `camera:shutter_close`, `camera:shutter` and `camera:screen_window`. The name of the innermost
  instance that places the point is `geom:name`, as Cycles names it, and `identifier:name`, as
  RenderMan does. `object:location` is where that instance places its geometry's origin. Any
  other name is a primvar of the point's geometry, read as `geompropvalue` reads one, of the
  floats the shader asks for. A primvar's derivatives are its change along each axis of the
  footprint, read where the triangle's weights move by `u`'s and `v`'s derivatives, and are zero
  on any other primitive. An attribute of another object is not given, and the derivatives of
  any other attribute are zero.
- **`texture()` reads moya's textures** through the CPU's texture access, as the image node reads
  them. `s` runs across from the left and `t` down from the top, so `texture(file, u, 1 - v)`
  reads what an image node reads at `(u, v)`. The lookup is filtered over the footprint the
  shader gives, `Dx` and `Dy` of `s` and `t` scaled by `swidth` and `twidth`, and `"interp"`
  `"closest"` reads the nearest texel of the finest level. `"wrap"` `"periodic"`, `"clamp"` and
  `"mirror"` address the texture as the image node's modes of those names do, and any other
  mode, `"black"` and `"default"` among them, reads zero outside the texture. A UDIM image's
  tile is the one `s` and `t`'s whole parts name, with `t` running down within it. `blur` is not
  read, and the result has no derivatives.
- **A shader's colours are in ACEScg**, the space moya renders in. The shading system's
  `colorspace` is `ACEScg`, so `blackbody()` gives its colour there, `luminance()` weighs ACEScg's
  primaries, and `transformc()` converts from and into ACEScg as `"rgb"`.
- **OSL reads a texture as a colour, in its own colour space converted into ACEScg**, as an image
  node with no colour space reads one. Every constant name a group reads is an image of its
  material, made as any other. The channels past those the texture holds read as `"fill"`, and
  `"alpha"` is the channel after the last asked for.
- **A texture moya does not hold gives `"missingcolor"` and `"missingalpha"`**, or `"fill"` where
  the shader gives no missing colour. A file not found, a UDIM tile not found and a name the
  scene's materials do not hold are all missing.
- **A name made while the group runs reads only an image a material names**, as a constant name
  of an OSL node or as an image node's colour. The group is reported, since such a name reads
  nothing that no material names.
- **`gettextureinfo()` gives `exists`, `channels` and `resolution`.** A constant name is answered
  when the group is made, from the image file, and the answer is folded into the group. A name
  given with `s` and `t` is answered while it runs, for the UDIM tile at them. A UDIM image named
  without a coordinate exists while any of its tiles is found, and has no size or channels. Any
  other piece of information is not given.
- **`texture3d()` and `environment()` read nothing**, and give their missing colour or their
  fill. A material whose OSL shader calls either is reported.
- **`trace()` traces through the device's traversal**, through the function `osl::Services` is
  given. A render gives it the CPU traversal's `nearest()`, through the CPU library's `nearest`
  entry. The ray meets what every kind of ray meets. A ray that starts at the shading point
  starts just off its surface, on the side it leaves by. `getmessage("trace", ...)` then gives
  `hit`, and for a ray that met a surface `hitdist`, `P`, `N`, `Ng`, `u`, `v` and `geom:name`
  there.
- **OSL's optimiser is given no attribute and no matrix**, so nothing the scene holds is folded
  into a group but what `gettextureinfo()` says of an image file.

`osl::Services` serves the spaces, attributes and traces from the scene, the surfaces and a
tracer, through the table `osl::library::Services` that `moya_osl` calls. Inside `moya_osl`,
`osl::library::internal::Renderer` is the `RendererServices` that calls it.

Background: [ADR-0285](../adr/offline/0285-offline-osl-shades-one-point-at-a-time-on-the-cpu.md),
[ADR-0290](../adr/offline/0290-offline-osl-reads-a-texture-as-colour-in-its-files-space.md),
[ADR-0291](../adr/offline/0291-offline-osl-reads-only-textures-made-before-the-render.md)

### A group compiled for OptiX

`osl::ShadingSystem::makeOptix()` makes a shading system whose services tell OSL they support
OptiX. Each group it makes is compiled to PTX for an NVIDIA GPU, which `osl::Group::program()`
gives, and none runs on the CPU. OSL itself does the compiling, through LLVM, so it needs no GPU.
A build with `V3D_MOYA_OSL` and `V3D_MOYA_CUDA` both on has OSL built with OptiX. Any other build
makes no such shading system, and says so.

- **A group's PTX gives one direct callable**, named in `osl::Program::entry`. Each group's name
  differs from every other's, so two groups in one pipeline never share a callable's name.
- **The callable takes six arguments**: the shading point's globals, a pointer to the group's
  data, the inputs' values, a pointer to the outputs, an index of 0, and no interactive
  parameters. The inputs lie one after another, as a group on the CPU reads them.
- **The callable writes each output named to the outputs**, one after another, each as many
  four-byte values as `Group::floats()` gives it. An output of integers is written as integers.
  A group of closures leaves its closures in the globals' `Ci`, and writes none to the outputs.
- **A group's data lies on the callable's stack** when it holds at most
  `library::kOptixGroupData` bytes, 2048, which is `kernel::osl::kGroupDataBytes`. A larger group
  reads it from the pointer it is given, of `osl::Program::groupdata` bytes, and the CUDA device
  gives it none and does not run it.
- **OSL's own operations are PTX too**, which `osl::ShadingSystem::operations()` gives. Every
  group's PTX calls them.
- **A group's PTX rounds as OSL compiles it for OptiX**, unlike kernel code: it fuses multiply and
  add, and OSL's operations are compiled with fast math. OSL offers no option for either, and
  moya's port does not patch them. A render of an OSL material on an NVIDIA GPU agrees with the
  CPU's within the tolerance `film/Compare.h` measures, not to the bit.
- **The CUDA device's texture access runs a group in three direct calls**, through
  `gpu::stages::Textures::shade()`, from an `Osl` instruction and from a closured surface. The
  services' `__direct_callable__moya_globals` makes OSL's globals of the shading point, the
  group's callable runs it, and the services' `__direct_callable__moya_flatten` flattens a group
  of closures' `Ci` after its outputs. The globals are made of the `kernel::osl::Point` that
  `kernel::osl::pointOf()` makes, as the CPU's are, with the ray types the CPU gives the point.
- **The pipeline's callables are the services' two, then the groups'**, from
  `kernel::osl::kFirstGroupCallable`. A `kernel::osl::Groups` in the GPU's memory holds each
  group by the number a material's program names it by: its callable, its group data's bytes, and
  whether each input and each output holds integers. An input is given as the CPU gives it, an
  integer as the whole number nearest it. An access whose groups are null runs none, and each
  group gives its outputs' defaults.
- **The host makes each group again for OptiX.** A group records what it was made of in its
  `osl::Origin`: its description, the text of each layer's shader, and the shape each
  `gettextureinfo()` of constant names was given while it was optimised.
  `osl::ShadingSystem::again()` makes the same group through a shading system for OptiX of those,
  so its optimiser folds what the CPU's folded. `osl::Callables` does so for every group of a
  render, and gives the PTX of each group the GPU runs and the tables `kernel::osl::Groups` holds.
  A group kept from the build before is not made again. A displacement's group is not made for
  OptiX, since the host runs it. A group that is not made, or whose data is past
  `kGroupDataBytes`, has callable 0, and `osl::Callables::unrun()` says why.
- **`osl::DeviceGroups` places a render's groups in a device's memory**: the tables
  `osl::Callables` gives, and the scene the services read. The scene holds the camera, the pixel
  aspect, each coordinate system the scene names and the surfaces the device shades. It holds
  how many channels each texture holds, and each file a shader's `texture()` reads. A file's
  image is the first that reads it as a colour in its own space, as the CPU's services find it.
  It holds each instance's name by its index in the scene, each primvar's by its number, and
  the render's labels. Each name is held as the hash `osl::Library::hash()` gives, which is
  OSL's own, and an empty name's hash is 0. Labels given again replace those placed before.
- **Each build gives the CUDA device its groups.** The builder keeps an `osl::GpuGroups`, which
  makes the groups again through one shading system for OptiX and keeps those the build before
  made. It links them into every pipeline through `CudaDevice::callables()`, and
  `osl::DeviceGroups` places them, for each pass's texture access to run. The modules are the
  services', OSL's operations' and each group's. The callables are the services' two, then the
  groups', then the operations' `__direct_callable__dummy_shadeops`, which keeps their module in
  the pipeline. A build of no groups takes the callables away.
- **The host shades the CUDA device's lights through the groups the GPU runs.**
  `osl::GpuGroups::runs()` gives each group the GPU runs as the CPU made it, and null for the
  rest, a displacement's among them. The builder runs these over the host's own surfaces, with a
  trace that meets nothing, to find what a light of OSL closures emits.
- **The log names each material with a group the CUDA device does not run**, once in a session,
  as `material <name> renders without its OSL, because the device does not run its group <n>:
  <why>`, and `integrate::Built::withoutOsl` names it. Where OSL holds no OptiX, or the callables
  are not linked, the device runs no group, and the log gives that reason for every material
  that needs OSL.
- **A group the device does not run gives its outputs' defaults**, and a closured surface's is
  diffuse. The device does not run a number the groups do not hold, a group whose callable is
  below `kFirstGroupCallable`, nor a group of another count of inputs. Nor does it run one whose
  outputs need more floats than the instruction holds, or whose data is past `kGroupDataBytes`.

#### moya's services on the GPU

OSL leaves some functions to the renderer when it compiles a group for OptiX: the matrices of
named spaces, `getattribute()`, the texture lookups, `trace()`, messages, closure allocation and
printing. `moya_osl/cuda/Services.cxx` defines all of them, as CUDA that LLVM's Clang compiles when
the build has OSL and the CUDA back end. `moya_osl` holds the result twice. As LLVM bitcode, a
shading system for OptiX links it into each group, which may inline it. As PTX,
`osl::ShadingSystem::services()` gives it to the pipeline, where it defines what OSL's operations
and each group still call.

The services read a `kernel::osl::State`, which the globals hold as their render state: the
scene's `kernel::osl::Scene`, the shading point, the pages of the device's textures, the memory
closures are allocated from, and the point's messages. A name arrives as its hash, as OSL hashes
a string. The scene holds the hash of each coordinate system's name, each instance's, each
primvar's, each file's and each of the render's labels. They give what the CPU's services give,
but where this list says otherwise.

- **The spaces and the attributes are the CPU's**, from the same kernel functions in
  `kernel/osl/Spaces.h` and `kernel/osl/Attributes.h`. A primvar's changes across the footprint
  come from the globals' `dudx`, `dvdx`, `dudy` and `dvdy`. A primvar of more than 16 floats is
  not given.
- **`trace()` meets nothing.** A group runs as a direct callable, and OptiX lets a direct callable
  trace no ray. `getmessage("trace", "hit")` gives 0 after it, and every other name gives
  nothing.
- **Messages are kept for the point**, as on the CPU: a name is set once, read as the type it was
  set with, and only by a layer after the one that set it. A name asked for before it is set
  cannot be set after. A point holds at most `kernel::osl::kMessages` messages, 8, of at most
  `kMessageBytes` bytes in all, 256, and a message past either is neither set nor recorded.
- **A closure is allocated from the point's memory for closures**, `kernel::osl::kClosureBytes`,
  4096, on the stack of the program that shades, and none past its end. That holds the
  `kMostNodes` closures a flattened tree keeps, with the sums, scales and layers above them.
- **Closures are flattened as the CPU flattens them.** The services define the direct callable
  `__direct_callable__moya_flatten`, which takes the globals and a pointer to
  `kFlattenedFloats` floats, and writes the nodes of the globals' `Ci` there. It runs the CPU's
  own walk, `osl::library::internal::Flattener`, which visits closures from a list of at most
  `kPending` of them, 32, and so recurses nowhere, as OptiX asks. Where a tree's sums and layers
  nest deeper, the walk lets go of the closures it would visit last, on every device. A label is
  numbered among the hashes of the render's labels that the scene holds.
- **`texture()` reads the GPU's pool of pages**, through the kernel function the CPU's services
  read the cache through, `kernel::osl::textureAt()`, so a lookup reads the CPU's texels. A page
  the pool does not hold reads zero and marks the point's path missed, as any lookup's does, and
  the path runs again once the host has loaded the page. A file is found by the hash of its name
  among the files the scene holds. `gettextureinfo()` gives what the CPU's services give, of a
  texture's size from the catalog and its channels from the scene.
- **`printf()`, `warning()`, `error()` and `fprintf()` print nothing**, no dictionary is read, and
  there is no point cloud.

The services hold no variable in device memory, since OSL declares every variable of the bitcode
it links as one another module defines. They are compiled as OSL compiles a group: for sm_60 and
PTX 6.0, with denormals flushed to zero, which LLVM will not link with code that keeps them. Every
function but those OSL calls is internal, so that no module's copy of a kernel function meets
another's. With OSL 1.16 and LLVM 23, a group inlines none of them, nor any of OSL's own
operations, and calls each in the PTX that defines it.

### Compiling a displacement

`material::compileDisplacement()` compiles a material's `displacement` terminal whose node is
a MaterialX node or an RI displacement, as `compile()` compiles its surface. Its network is
flattened alike, and its reports follow the same rules.

- **An RI displacement's graph is flattened into the network**, though the node is a shader,
  so the displacement node its graph ends in is the terminal.

- **A displacement of `ND_displacement_float` or `ND_displacement_vector3`** gives a program
  whose values begin with `kDisplacementRegisters`, laid out as `kernel/program/Displacement.h`
  says. A float is a displacement along the normal, and a vector3 one along the tangent, the
  bitangent and the normal, as MaterialX gives it. `program::displacement()` gives either times
  its scale.
- **An OSL displacement moves `P` as its shader does.** Its node is an OSL node whose shader is a
  `displacement`, compiled into a group as a pattern's is, with the OSL nodes joined to it. The
  group gives the change it makes to `P`, in world space, after its closures. The program gives
  that change as a vector3 displacement of scale one, which the tessellator takes in world space
  and turns into the tangent, the bitangent and the normal at each point. A shader that OSL does
  not run is reported, and does not displace.
- **A displacement of any other definition is reported**, and does not displace.
- **The gather compiles each such displacement** with the materials' programs, numbering the
  primvars it reads with theirs, and runs it as [Geometry.md](Geometry.md#tessellation-and-displacement)
  says.

### Compiling a volume

`material::compileVolume()` compiles a material's `volume` terminal, the medium inside what the
material is given to, as `compile()` compiles its surface. Its network is flattened alike, and its
reports follow the same rules.

- **A volume of `ND_volume` is rewritten into a medium's values**, by
  `internal::rewrittenMedium()`. Its VDF and its EDF are trees of closures, which no program
  runs, so each tree becomes ordinary nodes that feed a node of a medium's values, and the
  program compiles those.
- **The absorption is every VDF leaf's absorption**, an `absorption_vdf's` or an
  `anisotropic_vdf's`, summed by each `add` and weighed by each `mix` above it. A `mix`
  weighs its `fg` by its `mix` and its `bg` by one less it.
- **Each `anisotropic_vdf` scatters as a lobe of its own**, by its scattering, weighed the same
  way, and by its own anisotropy. The first in the tree's order, `in1` before `in2` and `fg`
  before `bg`, is the first lobe, and the second the second. A third and every later one adds its
  scattering to the second lobe, and is reported. `kernel::volume::kMostLobes` is two.
- **The emission is every `uniform_edf's` colour**, summed and weighed alike. Its colours are
  converted into ACEScg as every colour is. A coefficient is a `vector3`, and is not converted.
- **A closure of any other kind is reported**, and adds nothing.
- **The program's values begin with `kMediumRegisters`**, laid out as
  `kernel/program/Medium.h` says, and `program::mediumOf()` reads them. The compiled medium holds
  what the program gives where its values do not vary.
- **A volume of any other definition is reported**, and holds no medium.

A medium, `kernel::volume::Medium`, holds an absorption, each lobe's scattering and anisotropy,
and an emission, each a coefficient per unit of length in each ACEScg channel. Its extinction is
its absorption and every lobe's scattering together.

### The medium inside a glass

`kernel::volume::openpbr::interior()` gives the medium inside an OpenPBR surface that is not
thin-walled, from its transmission, as OpenPBR gives it.

- **The extinction is the transmission colour's negative logarithm over the depth**, so white
  light that travels `transmission_depth` inside takes the colour. A colour is held to at least
  `kLeastTransmittance`.
- **The scattering is `transmission_scatter` over the depth**, as one lobe of
  `transmission_scatter_anisotropy`.
- **The absorption is the extinction the scattering leaves.** Where that falls below zero in a
  channel, every channel's absorption is raised by the same amount, so the least is zero.
- **A depth of zero, or a thin wall, holds no medium.**

### The medium below a subsurface

`kernel::volume::openpbr::walked()` gives the medium below an OpenPBR surface whose
`subsurface_weight` is above zero and that is not thin-walled. A path walks it once it enters the
surface through the subsurface's closure, as [Integrator.md](Integrator.md#walking-a-subsurface)
says.

- **The mean free path in each ACEScg channel is `subsurface_radius` times
  `subsurface_radius_scale`**, and the extinction is one over it. A mean free path is held to at
  least `kLeastFreePath`.
- **The scattering is the extinction times the single-scattering albedo** that
  `volume::openpbr::singleAlbedo()` gives `subsurface_color`, as one lobe of
  `subsurface_scatter_anisotropy`. The absorption is the rest of the extinction.
- **The albedo is OpenPBR's mapping**: one less s squared, over one less the anisotropy times s
  squared. s is 4.09712 plus 4.20863 times the colour, less the root of 9.59217 plus 41.6808 times
  the colour plus 17.7126 times its square. A colour of zero gives zero and a colour of one gives
  one. The colour is held to [0, 1].
- **A weight of zero, or a thin wall, holds no such medium.**

A subsurface node of a flattened tree or of an OSL surface's closures gives its medium where a
path enters through it. `volume::openpbr::walkedOf()` maps the node's colour, its mean free path
in each channel and its anisotropy by the rules above, and `bsdf::Flattened::walked()` gives the
medium below the tree's first subsurface node. The node is a white `Diffuse` lobe through the
surface, of the node's weight, which walks, and a denoiser takes its albedo as the node's colour.
On a thin wall it is a `Diffuse` reflection of its colour, with no walk. The path holds the
medium it took while it walks, so the medium may vary over the surface.

Each material the scene gathers holds the medium it encloses, as `surface::Material::medium`: its
volume's, compiled from its volume terminal, when it has one, and otherwise the one `interior()`
gives a layered material. A layered material of no volume terminal holds the one `walked()`
gives as `surface::Material::walked` beside it. A volume that does not compile is reported, and
the material encloses no medium. [Integrator.md](Volumes.md#tracking-through-a-medium) says
how a path is tracked through it.

### The node program

A layered material's program is a list of `kernel::program::Instruction` over a store of
`kRegisters` floats, which a shading point holds while the program runs. Its `program::Program`
names its first instruction and their count, and its first value and how many registers it uses.
The gather appends each material's instructions and values after the one before.

- **The registers start from the program's values.** The first `kParameterRegisters` hold
  OpenPBR's parameters, at the offsets `kernel/program/Parameters.h` names. Each constant and each
  node's output takes registers of its own after them. A value of n components takes n registers.
- **Each input of the surface that is not connected is a constant** in its parameter's
  registers: the value its node holds, or the definition's default. A geometry normal or tangent
  given no value is zero, the shading point's own, as [A material's normals](Surfaces.md#a-materials-normals)
  says.
- **Each input that a node feeds is compiled from that node**, and from every node it reads,
  each once. The node's instruction writes its output's registers, and a copy moves them into the
  parameter's.
- **An instruction is one MaterialX node**: an `Op`, its output's registers, and up to
  `kMostOperands` operands, each a first register and its components. Integers and booleans are
  held as floats, a boolean as one or zero. Most operations are taken one component at a time,
  and an operand of one component is spread over every component.
- **The program compiles MaterialX's geometric nodes, and its math, adjustment, compositing,
  conditional, logical and channel nodes** on floats, integers, booleans, vectors and colours,
  each as MaterialX defines it. That is add, subtract, multiply, divide, modulo, fract, invert,
  absval, floor, ceil, round, power, the trigonometric functions and atan2, sqrt, ln, exp, sign,
  clamp, min, max, normalize, magnitude, dotproduct and crossproduct. It is remap, smoothstep,
  luminance, rgbtohsv and hsvtorgb. It is mix, plus, minus, difference, burn, dodge, screen,
  inside and outside, and on colours with alpha it is premult, unpremult, over, in, mask, matte,
  out and disjointover, each as MaterialX's OSL implementations compute it. It is ifgreater,
  ifgreatereq, ifequal, and, or and not, and it is constant, dot, convert, extract and combine.
- **A function outside its domain gives what OSL's gives**, never an infinity or a NaN. A
  division by zero gives zero, in divide, modulo, remap and unpremult too. A power gives one of
  an exponent of zero, zero of a base of zero, and zero of a negative base to an exponent that is
  not whole. sqrt gives zero below zero. ln takes the least normal float in place of anything
  smaller, so ln of zero is about -87.3. asin and acos hold their value to [-1, 1].
- **blackbody gives a Planckian radiator's colour at its temperature**, at a luminance of one, as
  MaterialX's OSL implementation gives it. Planck's law is summed through the observer every
  `kBlackbodyStep` nanometres, from a temperature held to 800 to 25000 kelvin as MaterialX holds
  it. The colour is in ACEScg with no chromatic adaptation, as a light's colour temperature is,
  and a component below zero is zero.
- **The geometric nodes read the shading point.** geompropvalue reads the primvar it names, of up
  to four floats, and gives its `default` where the geometry has none. texcoord reads `st`, or
  `st1` and on for a later index, and geomcolor reads `Cs`, each giving zero where there is none.
  position, normal, tangent and bitangent give the point's, in the world where their `space` is
  `world` and in the geometry's own space otherwise. A primvar's number is its instruction's
  first operand, and a space's is `kObject` or `kWorld`.
- **Matrices are held row after row**, nine registers for a matrix33 and sixteen for a
  matrix44, as MaterialX writes them. A vector is transformed as a row on the matrix's left, as
  MaterialX's own matrices transform it, so a translation is the last row. multiply and divide of
  two matrices are the matrix product, and the product with the second's inverse. The program
  also compiles transpose, determinant, invertmatrix, creatematrix, transformmatrix and extract,
  which gives a matrix's row, and the componentwise nodes on matrices.
- **transformpoint, transformvector and transformnormal** carry a vector between the geometry's
  own space and the world, by the shading point's transformation. A normal moves by the inverse
  transpose and is of unit length. `object`, `model` and an empty space are the geometry's own.
- **The procedural nodes** are the noises, ramps, splits and rotations, each giving what
  MaterialX's implementations give. [Patterns.md](Patterns.md) states their algorithms. An input
  given no value reads the geometry its definition names, such as `st` for `UV0`.
- **The image node reads a texture** through the device's texture access, as
  [Textures.md](Textures.md#looking-up-a-texture) says, and tiledimage flattens to it. Its first
  operand is its texture coordinate and its second its default. Its third is the image's number,
  its fourth u's address mode and four times v's, and its fifth how it filters, each a number. A
  node with no file reads nothing, and gives its default.
- **normalmap gives a normal from a value in tangent space**, as MaterialX's OSL implementation
  does. The value is taken from zero to one onto minus one to one. Its first two components are
  scaled along the tangent and the bitangent, which are first laid flat against the normal and
  each other. A value of no length, or one that gives no direction, gives the normal.
- **heighttonormal gives a value in tangent space from a height's differences**, as MaterialX's
  implementations give it from a height's screen-space derivatives. Its height and texture
  coordinates are compiled three times, as Cycles' SVM compiles a bump's. Two follow a `Shift`
  along each axis of the footprint, and the third a `Shift` back to the point, which every
  instruction after it reads. Each difference is a step's height less the point's, times its
  scale and a sixteenth. The normal is the cross product of the two steps in `s`, `t` and height,
  turned to face up, or flat where they give no direction. bump flattens to heighttonormal and
  normalmap.
- **A heighttonormal that feeds another's height or texture coordinates gives its default**, and
  is reported, since a height's differences are taken once. The nodes the height reads are
  compiled again for it, apart from the same nodes read anywhere else.
- **Any other node gives its output's default**, and is reported. An output with no default
  gives zero, and so does a node that reads its own output.
- **An emission input that varies over the surface gives that default too**, because a
  material's light is made on the host before rendering. It is reported. Emission that a chain of
  constant nodes feeds, as a translation's does, holds its value.
- **A subsurface colour, radius, radius scale or anisotropy that varies over the surface** gives
  OpenPBR's default to the medium below the surface, where the subsurface weight may be more than
  zero. That medium is made on the host before rendering. It is reported. The program
  still gives the varying colour to the coat's darkening and to a thin wall's lobes.
- **A program that needs more than `kRegisters` registers is reported**, and every input a node
  feeds then gives the default of that node's output.
- **Each colour constant is converted into ACEScg** from the space its primvar names, or the space
  its document names for it, when the surfaces are made. `geometry::ConvertedMaterials` converts
  them, and the material's lights read the same conversion.
- **A program of no instructions is not run.** Its material's `surface` holds its parameters.
  Otherwise `bsdf::atSurface()` runs it through `program::evaluate()` before the BSDF is built,
  with the texture access the stage was given.

## The BSDF

A `kernel::bsdf::Bsdf` is how a shading point scatters light. Its directions are in world space and
point away from the surface: outgoing towards where light goes, and incoming towards where it
comes from.

- **It is a list of weighted closures**, at most `kMostClosures`. Each closure is one lobe: a
  `Model`, a weight at the path's wavelengths, and an estimate of its albedo, the mean of its
  weight. A closure of no albedo is left out. A full BSDF replaces its closure of the smallest
  albedo with a larger one, and keeps its closures when the new one is smaller.
- **It evaluates, gives a density and samples**, each at a path's four wavelengths. A sample
  holds the incoming direction, the value, the projected value, the density it was drawn with,
  and its `Lobe`: diffuse, glossy, specular or transmission. A density of zero is no sample.
- **Its value is the sum of its closures' values**, each times its weight.
- **Its projected value** is the sum of each closure's value times the cosine of the incoming
  direction to the normal of that closure's frame. It is what the integrator multiplies light by,
  so each closure takes the cosine to its own normal.
- **A sample picks one closure by its share of the albedo** and draws a direction from it. The
  first random number picks the closure, and is then stretched over the closure's share so the
  closure draws from it again. A BSDF of one closure draws from the same numbers as that closure
  alone. A third random number picks between a dielectric's reflection and its transmission.
- **A sample is weighed by the closure that drew it alone.** Its value and projected value are
  that closure's, and its density is the closure's own density times the chance it was picked.
  Each closure's light is then its own, whichever closures share a direction, so light split by
  lobe adds up to the whole. `sample.closure` names the closure.
- **The density of a direction** is each closure's density times the chance it is picked, summed.
  That is how a BSDF spreads its samples' directions.
- **One closure's part** for two directions, `Bsdf::part()`, is its projected value, its density
  times its chance of being picked, and the kind of bounce it makes. A light sample is gathered
  closure by closure from the parts.
- **A closure that scatters into a single direction is singular**, or into one of two for a
  dielectric. It has no value and no density for any direction it is given, so a light sample
  gathers nothing through it. Its sample is marked `specular`: its value and its projected
  value are the share of light the closure carries along the direction, times its weight, with no
  cosine. Its density is the chance the closure was picked, times the chance of that direction
  among the closure's.
- **Kernel code has no virtual call**, so a BSDF reaches each closure's model through one switch
  over its `Model`, `bsdf::modelled()`. A model is a type of static functions that each take the
  closure and `scattering::Shared`: the albedo tables, the wavelengths and the fibre the BSDF
  holds. Every model gives what it reflects at each wavelength, which the BSDF estimates the
  closure's albedo by. A model that spreads light gives its value, its density, a sample and the
  kind of bounce between two directions. A model whose closure can be singular gives where it
  scatters. Each model, and the GGX distribution and the energy compensation they share, is in
  `kernel/bsdf/scattering/`, in the namespace `bsdf::scattering`. The Fresnel factors the models
  weigh by, `Fresnel`, `F82`, `GeneralSchlick` and `ThinFilm`, are in `kernel/bsdf/reflectance/`,
  in the namespace `bsdf::reflectance`.
- **Each closure works in a frame around a normal.** A coated closure, the coat, works in the
  BSDF's `coatFrame`, and every other closure in its `frame`. A sample is drawn and weighed in the
  picked closure's frame.
- **The geometric surface and a closure's frame have to agree** on whether two directions lie
  on one side or cross the surface. Where they disagree, the closure gives the pair no value, no
  density and no sample, so a reflection never crosses the geometric surface and a transmission
  always does.
- **A sample that crosses the surface is a transmission.** One that stays on its side is
  specular from a singular closure, glossy from a microfacet lobe and diffuse from a diffuse one.

The library's models:

- **`Diffuse` is Lambert's**: its weight over pi, on whichever side light leaves towards. It
  samples by the cosine, through Shirley and Chiu's concentric mapping of the square onto the
  disk. Its bounces are diffuse.
- **`Mirror` is perfect specular reflection** about the shading normal, on either side. It is
  singular, and its bounces are specular.
- **`Conductor` is a metal's reflection**, on either side, and its bounces are glossy. It is
  singular, and its bounces specular, while both its alphas are below `kSmoothest`, 0.001.
  The parts are set out below.
- **`Dielectric` is an interface between two dielectrics**, or a thin slab of one. It reflects on
  the side light leaves towards and transmits to the other. It is singular while both its alphas
  are below `kSmoothest`, and while its index lies within `kLeastBend`, 0.001, of one, where
  light passes straight through. It is set out after the conductor.
- **`OrenNayar` is OpenPBR's energy-preserving Oren-Nayar reflection**, on either side, and its
  bounces are diffuse. It samples by the cosine. It is set out after the dielectric.
- **`Specular` is a dielectric's reflection alone**, as a layer over a base reflects, on either
  side. Its bounces are glossy, or specular while both its alphas are below `kSmoothest`. It is
  GGX's reflection by Fresnel's equations at the closure's index, tinted by its colour. What a
  single scattering loses is given back as a conductor's is, its Fresnel factor's mean being the
  mean a smooth interface reflects. It samples as a conductor does. Its estimated albedo is its
  weight's mean times its colour's, times the mean a smooth interface reflects.
- **`Fuzz` is OpenPBR's fuzz**, Zeltner, Burley and Chiang's sheen of a layer of fibres, on
  either side, and its bounces are diffuse. It is the one lobe that is not reciprocal. It is set
  out after the Oren-Nayar lobe.
- **`Hair` is Chiang and others' far-field model of a hair fibre**, as pbrt-v4 gives it, with
  MaterialX's tints and a roughness for each lobe. Its bounces are glossy, but for TT's, which
  are transmissions. It is set out [below](#hair).
- **`Burley` is Burley's diffuse reflection**, as MaterialX's `burley_diffuse_bsdf` gives it, on
  either side, and its bounces are diffuse. It samples by the cosine. It is set out after fuzz.
- **`Schlick` is MaterialX's `generalized_schlick_bsdf` reflection**: GGX's, by a generalised
  Schlick factor of its own reflectances and exponent, tinted by its colour, on either side. Its
  bounces are glossy, or specular while both its alphas are below `kSmoothest`. It is set out
  after Burley's.

A conductor's or a specular reflection's Fresnel factor can carry a thin film, mixed in by the
film's weight. The film is set out after the Schlick reflection. The BSDF holds the path's
wavelengths, which the film reads. Neither compensation takes the film.

A conductor is made of four parts:

- **GGX's distribution of microfacet normals**, by the closure's alphas along the tangent and
  the bitangent. Masking and shadowing are Smith's, height-correlated.
- **OpenPBR's roughness and anisotropy** give the alphas, through `Ggx::alphas()`. The alpha is
  the roughness squared, and an anisotropy stretches it along the tangent and shrinks it along
  the bitangent, keeping its area. No alpha falls below `kLeast`, 0.0001.
- **Its Fresnel factor is OpenPBR's F82 tint**, an `F82`: Schlick's from the reflectance at
  normal incidence, less Hoffman's term that brings it to the tint times Schlick's at a cosine of
  one seventh. Each wavelength is its own.
- **Kulla and Conty's compensation** gives back what a single scattering loses. It is a lobe of
  one minus each direction's albedo, over pi times one minus the mean albedo, coloured by the
  Fresnel factor's mean over the bounces light makes between microfacets. It reads the albedo
  table at the geometric mean of the two alphas, so an anisotropic conductor's compensation is an
  isotropic one's. Both parts are reciprocal.

A conductor samples a visible normal by Heitz's method with the chance of outgoing's albedo, and
reflects about it. Otherwise it samples by the cosine, as the compensation is shaped. Its
estimated albedo is its weight's mean times its Fresnel factor's.

A dielectric's closure holds the ratio of the index of refraction inside, the side the shading
normal points away from, to the index of the medium outside. The BSDF holds the outside's index,
which is the medium a path is in beyond the surface, as
[Integrator.md](Volumes.md#nested-media) says. A ratio below one turns the closure's frame
over and takes the ratio's reciprocal, so the closure always holds a ratio of at least one. eta is
the ratio of the index on incoming's side to the index on outgoing's.

- **A smooth interface** reflects along the mirror direction by Fresnel's equations for
  unpolarised light, and refracts the rest by Snell's law. Beyond the critical angle it reflects
  everything. A sample takes the reflection with the chance of the Fresnel factor.
- **A rough interface** is GGX's, by the closure's alphas, as a conductor's is. Each microfacet
  reflects by Fresnel's equations at the angle between outgoing and its normal, and refracts the
  rest, as Walter and others give it. A microfacet that faces either direction the wrong way
  scatters nothing.
- **Its colour tints its reflection**, and its transmitted colour its transmission.
- **A transmission's value is the radiance it carries**: the energy it carries, divided by eta
  squared. Its value over the square of the index on outgoing's side is reciprocal.
- **Kulla and Conty's compensation** gives back what a single scattering loses, on each side. It is
  a lobe of one minus outgoing's albedo, times one minus incoming's albedo on incoming's side, over
  pi times one minus that side's mean albedo. From outside, it transmits the share a smooth
  interface transmits, averaged over the hemisphere. From inside, it transmits the share that
  keeps the two sides reciprocal: outside's share times outside's mean loss equals eta squared
  times inside's share times inside's mean loss. Where inside's share would exceed one, it is one
  and outside's follows. The albedos are read at the geometric mean of the two alphas.
- **A thin slab** has the same medium on both sides, so light passes through it unbent. It reflects
  by the slab's Fresnel factor, which counts the light that bounces back and forth inside it, and
  transmits the rest. A rough slab is GGX's reflection by that factor, with its transmission the
  reflection's mirror image through the surface. Its compensation is a conductor's of a white
  Fresnel factor, the slab's mean reflectance of it reflected and the rest transmitted.

A dielectric samples a visible normal with the chance of outgoing's albedo, then reflects about it
with the chance of its Fresnel factor, or refracts through it. A reflection that falls below the
surface, or a refraction that comes out above it, is no sample. Otherwise it samples by the
cosine, on the side the compensation's share picks. Its estimated albedo is its weight's mean
times the larger mean of its two colours.

An Oren-Nayar lobe is Portsmouth, Kutz and Hill's, its closure's colour its reflectance and its
roughness from zero, Lambert's, to one.

- **A single scattering** is Fujii's improved Oren-Nayar: the reflectance over pi, times A times
  one plus the roughness times s over t. A is one over one plus the roughness times one half less
  two over three pi. s is the dot product of the two directions less the product of their
  cosines. t is the larger cosine where s is above zero, and one otherwise.
- **Its albedo** at a cosine has a closed form, and its mean is A times one plus the roughness
  times two thirds less 28 over 15 pi.
- **What it loses** is given back by a lobe of one minus each direction's albedo, over pi times
  one minus the mean albedo. It is coloured by the reflectance of the bounces between facets: the
  colour squared times the mean albedo, over one less the colour times one less the mean. A white
  lobe keeps all its energy, and both parts are reciprocal.

Fuzz's closure reads its colour and its roughness, held to [0.01, 1], where its fits hold.

- **Its value times the cosine** is its albedo at outgoing's cosine times a distribution of
  incoming that integrates to one. The distribution is a clamped cosine, transformed linearly by
  a matrix fitted to outgoing's cosine and the roughness, in a frame whose x lies along
  outgoing's projection onto the surface.
- **Its albedo** is a fitted closed form, held to [0, 1], so a sample's mean weight is it. The fits
  are the authors', as MaterialX's library gives them.
- **A sample** draws from the distribution exactly, so its density is the distribution.
- **It is not reciprocal**, since the distribution is fitted to outgoing alone. Its checks are
  chi-squared and its albedo.
- **Its estimated albedo** is its weight's mean times its colour's, times its albedo at a cosine
  of one half.

Background: [ADR-0228](../adr/offline/0228-offline-fuzz-is-openpbrs-sheen-not-reciprocal.md)

A Burley lobe reads its colour and its roughness, held to [0, 1].

- **Its value** is its colour over pi, times Schlick's factor from one towards F90 at each
  direction's cosine. F90 is one half plus twice the roughness times the square of the cosine of
  half the angle between the two directions. It is reciprocal.
- **Its albedo** is MaterialX's fit: a smooth lobe's and a rough one's, mixed by the roughness. A
  smooth lobe loses light at grazing and a rough one gains it there, so its albedo can exceed one.
- **A sample** draws by the cosine, as Lambert's does. Its estimated albedo is its weight's mean
  times its colour's.

A Schlick reflection reads its colour, its alphas and a `reflectance::GeneralSchlick`: its
reflectances at normal and at grazing incidence, and an exponent, five for Schlick's own.

- **A single scattering** is GGX's, as a conductor's is, times the factor at the angle between
  outgoing and the microfacet normal.
- **What it loses** is given back as a conductor's is, coloured by the factor's mean over the
  bounces between microfacets. The factor's mean over the hemisphere, weighed by the cosine, has a
  closed form. Both parts are reciprocal.
- **A sample** draws as a conductor's does. Its estimated albedo is its weight's mean times its
  colour's, times the factor's mean.
- **Its albedo**, which a layer below it is scaled by, is the reflection table's albedo times the
  factor at outgoing's cosine, plus what the compensation gives back, as a conductor's is.

A `reflectance::ThinFilm` is a film over a surface, in nanometres thick, of an index relative to
the medium over it. Its reflectance at each of the path's wavelengths is Airy's sum over the light
bouncing inside it. Each polarisation is summed from the amplitudes each interface reflects, and
the two are averaged.

- **The phase** between successive bounces is four pi times the film's index, its thickness and the
  cosine inside it, over the wavelength.
- **Over a dielectric**, each interface reflects the amplitudes Fresnel's equations give.
- **Over a conductor**, the conductor reflects the square root of its Fresnel factor at the cosine
  inside the film, for both polarisations. The amplitude turns the phase back where the index its
  reflectance at normal incidence implies lies below the film's.
- **Light that cannot enter the film** is all reflected, and a film of no thickness is no film.
- **An RGB build** has no wavelengths, so it evaluates the film at 630, 532 and 465 nanometres for
  ACEScg's red, green and blue.

**A tree of closures flattened by moya_osl or by a flattened material's program becomes a BSDF's
closures** through `bsdf::Flattened::add()`. Each closure node becomes one closure, weighted by
its node's weight times the scale of the group it lies in, the root's scale being one. A node that
lies past the floats a tree is given adds nothing.

- **A layer's top is scaled by the layer's group's scale times its weight**, and its base by that
  times one less the top's albedo, held to [0, 1] at each wavelength. A group's albedo is the sum
  over its nodes of each weight times what the node covers at outgoing's cosine. A layer covers its
  top's albedo plus its base's times one less its top's.
- **A diffuse, Oren-Nayar, Burley, translucent, mirror or hair closure covers all.** Sheen
  covers fuzz's albedo, a specular reflection and a dielectric their reflection's albedo, and a
  conductor and a Schlick reflection the albedo of their Fresnel factor, compensation and all.
- **Each colour becomes a reflectance** through the RGB table, and each weight an unbounded
  spectrum. An index is taken relative to the medium outside.
- **A BSDF holds two frames**, so closures that name more than two normals share them. The first
  closure's normal and tangent make the shading frame, and the first that names another makes the
  coat frame. A closure of a third takes the frame whose normal lies nearer its own. An isotropic
  closure names another frame only by its normal. Each frame is made as `surface::frameAbout()`
  makes one. A hair names the frame its fibre runs along, as a hair's material's does.
- **A BSDF holds one fibre**, so a tree's first hair node makes it, met at minus the shading
  point's `across`, and every hair node after the first adds nothing. A hair's node holds its
  parameters where `kNodeHairRoughnessTT` says, in place of a normal and a tangent it does not
  read.
- **A BSDF keeps its largest closures**, so a tree of more than `kMostClosures` closures loses its
  smallest.

**The albedo tables are integrated when moya is built.** `moya_albedo`, in `moya/tools/albedo/`,
integrates them at 32 cosines and 32 roughnesses, the roughness being the square root of the
alpha, by the kernel's own GGX and Fresnel.

- **A reflection's table** holds a GGX reflection with a Fresnel factor of one. Each point is the
  mean weight of reflections drawn through visible normals, on a 128 by 128 grid of the random
  numbers.
- **A dielectric's tables** hold its reflection and transmission together, from outside and from
  inside, at 16 points of the ior axis, (eta - 1) / (eta + 1) from zero to 0.6, an index of four.
  Each point weighs each visible normal's reflection by its Fresnel factor and its refraction by
  the rest, on a 64 by 64 grid, and counts the transmission by the energy it carries.
- **A dielectric's reflection alone** is held from outside on the same grid. A smooth
  interface's is Fresnel's factor at the cosine.
- **At each point of the ior axis**, the mean share a smooth interface transmits from outside and
  the mean share a thin slab reflects are integrated over the cosine.
- **The mean albedo** at each roughness is twice the integral of the cosine times a table. The
  table is read between the cosines as the kernel reads it, so the compensation returns all of
  what the table says is lost.

The tool writes a C++ source, which libmoya compiles, and `material::ggxAlbedos()` returns a
`bsdf::Albedos` view of it. The source is generated, so clang-tidy and `/analyze` skip it. Tables
of no points read an albedo of one, which compensates nothing.

### Hair

A hair scatters by `scattering::Hair`, of the `scattering::Fibre` the BSDF holds. A BSDF holds
one fibre, and a hair's material gives it one closure, as a tree's first hair node does.

- **It works in a frame whose tangent runs along the fibre.** A direction's longitudinal sine is
  its part along the tangent, and its azimuth its angle about it, from the bitangent towards the
  normal. On a curve the shading frame's tangent is the fibre, as
  [Traversal.md](Traversal.md#curves) says. On any other surface the model works in the tangent
  frame the surface gives, met at an offset of zero, and the material is reported once.
- **Its lobes are R, TT, TRT and the rest.** R reflects off the cuticle, TT passes through the
  fibre, TRT reflects once inside it, and every longer path is one last lobe. Each is a
  longitudinal term, times an azimuthal term, times an attenuation. The last lobe's azimuthal
  term is uniform.
- **The attenuations** are Fresnel's equations at the fibre's index, at the cosine of the angle
  light meets the cuticle, and the absorption along each pass through the fibre. Each is times its
  lobe's tint, and the last lobe takes TRT's.
- **Each lobe has its own roughness**: MaterialX's longitudinal variance and azimuthal
  roughness, held to [0.001, 1]. The azimuthal roughness times the root of pi over eight is the
  scale of a logistic trimmed to [-pi, pi].
- **The cuticle's tilt** turns the outgoing direction of R by 2 pi (a - 1/2), TT's by
  pi (1/2 - a) and TRT's by four times that, for MaterialX's cuticle angle a. A half tilts
  nothing, and R's peak lies at minus the outgoing longitudinal angle less 2 (a pi - pi/2), as
  MaterialX's GLSL implementation places it.
- **The offset across the fibre** is minus the shading point's `across`. The model's offset is
  positive where the normal leans towards the bitangent, away from the direction light leaves,
  which is the side `across` takes as negative.
- **Its value is the sum of its lobes over the cosine of incoming to the frame's normal**, so its
  projected value is the far-field model's own. A white fibre that absorbs nothing returns a
  white furnace's light, since its attenuations then sum to one.
- **A sample picks a lobe by the mean of its tinted attenuation**, by the third random number,
  which is then stretched over the lobe's share to draw the azimuth. The first two draw the
  longitudinal term exactly. A sample from TT is a transmission, and one from any other lobe is
  glossy. A light sample's part takes the kind of the lobe that carries most of its light.
- **Its estimated albedo** is the mean of what the fibre scatters of light leaving at right
  angles to it. Its roughness, which widens a ray's cone, is the root of R's variance.

The model is not reciprocal once the cuticle tilts, as pbrt-v4's is not.

`bsdf::atSurface(surfaces, point, table, albedos, wavelengths, outgoing)` gives the BSDF at a
shading point: the closures its material names, or one diffuse closure for a surface with no
material. Its colour is the geometry's `Cs` primvar, which overrides its material's as RI's does, or
its material's colour, or a mid grey. The colour becomes a reflectance through the RGB-to-spectrum
table, as [Spectra.md](Spectra.md#rgb-to-spectrum) says. A diffuse closure's or a mirror's weight is
that reflectance times its scale. An Oren-Nayar lobe's weight is its scale, its colour that
reflectance and its roughness its material closure's. A conductor's weight is its scale, and that
reflectance is its reflectance at normal incidence. Its roughness, anisotropy and F82 tint are its
material closure's, the tint becoming a reflectance through the same table. A dielectric's weight is
its scale, and its roughness, anisotropy, index and whether it is thin-walled are its material
closure's. A layered material's closures are OpenPBR's for light leaving along outgoing, and the
`Cs` primvar overrides its base colour. A hair's material is one hair closure of weight one, its
tints reflectances through the same table and its absorption an unbounded spectrum. A closured
material's closures are its group's tree, and a flattened material's its program's, each added
through `bsdf::Flattened::add()`.

Background: [ADR-0222](../adr/offline/0222-offline-a-bsdf-is-a-list-of-weighted-closures.md),
[ADR-0235](../adr/offline/0235-offline-a-bounce-samples-one-closure-alone.md),
[ADR-0247](../adr/offline/0247-offline-hair-scatters-by-chiangs-model.md)

## Layering

`bsdf::Layering::add()` adds the closures of a `surface::OpenPbr` to a BSDF, top down, for light
leaving at a cosine to the BSDF's frame's normal and at another to its coat frame's. Each
parameter has OpenPBR's name and default, and its colours are in ACEScg. Each layer scales what
lies below it by one less its albedo at its cosine, as a white one reflects it, so a white
surface keeps its energy. The whole is not reciprocal, though each lobe but fuzz is.

- **The fuzz**, of its weight, tinted by its colour, lies over everything. What lies below takes
  one less its weight times its albedo, untinted.
- **The coat**, of its weight, is a `Specular` reflection of its own roughness, anisotropy and
  index, in the coat's frame. Its index is relative to the medium outside the surface, and its
  reciprocal where that falls below one. What lies below takes one less the coat's weight, plus
  its weight times one less its albedo, times the coat's colour and its darkening. Its albedo and
  its darkening are taken at the coat's cosine, and every other layer's at the frame's.
- **The coat roughens the layers below it.** Their roughness becomes the fourth root of its fourth
  power plus twice the coat's, at most one, mixed in by the coat's weight.
- **The coat darkens the base** as OpenPBR gives it: one less K, over one less the base's albedo
  times K, mixed in by `coatDarkening`. K is the share of light the coat reflects back down. For a
  smooth base it is Fresnel's factor inside the coat, at the angle light refracts to. For a rough
  base it is one less the mean a smooth interface transmits over the coat's relative index
  squared. The two are mixed by the base's roughness, which is one for the diffuse base. The base's
  albedo is its diffuse colour mixed with the subsurface colour by the subsurface weight, or its
  metal's colour mixed in by the metalness.
- **The metal**, of the base's metalness, is a `Conductor` of the base's colour times its weight,
  with the specular colour as its F82 tint, scaled by the specular weight.
- **The rest is a dielectric.** Its index is the specular index with its reflectance at normal
  incidence scaled by the specular weight, at most 0.9999. Of the transmission's weight, it is a
  `Dielectric` that transmits, thin-walled where the surface is. Its reflection is tinted by the
  specular colour and its transmission by the transmission colour. A surface that is not
  thin-walled and has a `transmission_depth` is not tinted by the transmission colour, which the
  medium inside takes over that depth, as [the medium inside a glass](#the-medium-inside-a-glass)
  says.
- **The opaque rest** is a `Specular` reflection over the diffuse base, tinted by the specular
  colour. Its index is relative to the medium over it: the medium outside the surface, mixed
  towards the coat by the coat's weight. It is the reciprocal where that falls below one. The
  diffuse base is an `OrenNayar` lobe of `baseDiffuseRoughness`, its colour the base colour times
  its weight. It takes one less the specular layer's albedo, which is the table's reflection alone
  plus what the compensation returns, and one less the subsurface weight.
- **The subsurface**, of its weight, takes the rest of the diffuse base's share. On a surface that
  is not thin-walled it takes that share of the opaque rest's `Specular` reflection too, as a
  `Dielectric` that walks. That dielectric has the specular layer's roughness and index, relative
  to the medium outside, and its reflection is tinted by the specular colour. A path it carries
  into the surface walks [the medium below a subsurface](#the-medium-below-a-subsurface), and
  leaves it by a Lambertian lobe, as [Integrator.md](Integrator.md#walking-a-subsurface) says. A
  denoiser takes its albedo as the subsurface colour, and does not count it singular even when it
  is smooth. On a thin wall the subsurface is OpenPBR's sheet, with no walk: two `OrenNayar` lobes
  of `baseDiffuseRoughness`, coloured by the subsurface colour. One reflects with a weight of half
  of one less `subsurface_scatter_anisotropy`. The other goes through the surface with a weight of
  half of one plus it, as a diffuse transmission.
- **A thin film**, of its weight, lies over the metal and the opaque specular layer. Its thickness
  is OpenPBR's in micrometres, and its index is relative to the coat's as the specular layer's is.
  The layer below the specular layer takes one less its albedo times the film's reflectance over
  the bare Fresnel factor, at outgoing's cosine and each wavelength.

Specular anisotropy follows its frame's tangent, and the coat's the coat frame's, with no
rotation. A layered material's emission is no closure: it makes the material's geometry a light
of the light tree, as [Lights.md](Lights.md#mesh-lights) says.
