# The scene

This page is for anyone writing a client of moya, or a structure built from its
scene. The scene is in `moya/libmoya/scene/`, in the namespace `v3d::moya::scene`. It is host
code: no device reads it, and the structures a render needs are built from it. RIB and the editor
fill it.

## Kinds and their parameters

Every object of the scene is of a kind, and a kind declares its parameters once.

- **A `Kind`** has a name, a list of `Declaration`s and a `Category`. A `Schema` holds the
  kinds a scene's objects can be, each reached by its index.
- **A category says what a renderer makes of a kind's objects.** A kind is a surface described
  by its points, one of RI's quadrics, a volume or a group. Or it is a light of a shape of its
  own, or another light. Any other kind is `Category::Other`. A reader that takes every kind of
  one sort finds them by category, through `Schema::category()` and `Schema::named()`, so a
  kind added to a category is read with the others.
- **A `Declaration`** gives a parameter's name, its `Type`, its element count, whether it holds
  samples over the shutter, and its fallback. An object's parameter holds its fallback until a
  client sets it.
- **The count** is one for a parameter that is not an array, a number for an array of exactly
  that many, or `Declaration::kAny` for an array of any length.
- **A string parameter may give its choices**, the strings it may hold. A string outside them is
  refused.
- **The types** are integer, float, string, colour, point, vector, normal, matrix and handle. A
  handle parameter names the kinds of object it may hold, its targets.
- **`Schema::add()` refuses a broken kind** with `std::invalid_argument`:
  - a kind or a parameter with no name, or two kinds or two parameters of one kind with the same
    name
  - a fallback whose type differs from its declaration's
  - a fallback whose count differs from its declaration's, or a string outside its choices
  - choices on a parameter that is not a string
  - a handle parameter with no targets, or one that is no kind added before it

Background: [ADR-0200](../adr/offline/0200-offline-scene-objects-are-nodes-of-declared-parameters.md)

## moya's kinds

`scene::kinds()` gives the schema of moya's scene. Every default is RI's where RI names one. A
parameter whose RI default depends on another is empty or zero until a client sets it, and is
then derived as RI derives it.

- **`camera`**: `transform` from camera space to world space, over the shutter. `projection`,
  `orthographic` or `perspective`, and `fov` in degrees for a perspective one. `screen`, the
  screen window as left, right, bottom and top, which is derived from the frame's aspect while it
  is empty. `near` and `far` clipping. `fstop`, `focalLength` and `focalDistance` for depth of
  field, with an infinite f-stop for a pinhole. `shutter`, its open and close times. Until a
  client sets them, a camera is orthographic with a field of view of 90 degrees, clips from
  `1e-10` to `1e38`, and has a shutter of 0 to 0, which blurs nothing.
- **`coordinateSystem`**: a space a shader names by the object's name. `transform` takes it to
  world space, over the shutter.
- **`options`**: `resolution` in pixels, 320 by 240 until a client sets it, `pixelAspect`, 1
  until a client sets it, and `frameAspect`, which is derived from the resolution while it is
  zero. `crop` as RI's crop window. `samples` per pixel, the most a pixel takes, which is 4,
  RI's two by two. `noiseThreshold`, the noise at which a pixel stops sampling, and zero for
  none, and `minSamples`, the samples a pixel takes before its noise is first checked, as
  [Integrator.md](Integrator.md#adaptive-sampling) says. The pixel `filter`, one of RI's five,
  and `filterWidth`, which are RI's gaussian two pixels wide until a client sets them. `frame`,
  which seeds the sampler. `camera`, the camera the render looks through. `edgeLength`, the
  longest a tessellated edge may be in pixels, 1 until a client sets it, and `dicingCamera`, the
  camera that length is measured from, which is the render camera while it names none.
  `maxDepth`, `diffuseDepth`, `glossyDepth`, `specularDepth`, `transmissionDepth`,
  `volumeDepth`, `subsurfaceDepth` and `rouletteDepth` limit a path's bounces, as
  [Integrator.md](Integrator.md#depth-limits-and-russian-roulette) says. `lightSampling` is
  how a path finds the lights: `mis`, the fallback, `light` or `bsdf`, as
  [Integrator.md](Integrator.md#lights) says. `lightPicking` is how a light sample draws its
  light: `tree`, the fallback, or `power`, as [Lights.md](Lights.md#drawing-a-light) says.
  `guiding` is 1 to guide a render's paths, and 0, the fallback, for none. `guidingLimit`, 128
  by default, is the samples a pixel holds when the field stops learning, as
  [Guiding.md](Guiding.md#when-the-field-learns) says. `mnee` is 1 to walk light samples through
  caustic casters, and 0, the fallback, for none. `mneeInterfaces`, 4 by default, is the most
  casters' surfaces a walk crosses, and `mneeIterations`, 64 by default, the most steps it
  tries, as [Lights.md](Lights.md#caustics-through-glass) says.
  `deepTolerance`, 0.001 by default, is how far apart two samples' depths may lie, as a share of
  the first, and still join in a deep file, as [Compositing.md](Compositing.md#deep-lists) says.
  `denoise` is 1 to write the beauty denoised beside it, as
  [Output.md](Output.md#denoised-channels) says. `device` is the device a render asks for,
  `cpu`, the fallback, or `gpu`. No render reads it: moya.exe and the editor choose a device
  by it, as [Devices.md](Devices.md#choosing-a-device) says.
  `background` holds the colour each output is composited over, or none, the fallback, as
  [Output.md](Output.md#a-background) says. `textureSearchPath` holds the directories a texture's
  relative path is looked for in, and
  `shaderSearchPath` those an RI shader's document and an OSL shader are looked for in, as
  [Materials.md](Materials.md#ris-built-in-surfaces) and
  [Osl.md](Osl.md#finding-and-reading-a-shader) say.
  `textureMemory` is the most kilobytes the texture tiles held take, 1 GiB until a client sets
  it. `textureDirectory` is where an image that is not a texture is made into one, as
  [Textures.md](Textures.md#finding-a-texture) says.
- **`channel`**: what a film channel collects, as UsdRender's `RenderVar` names it.
  `sourceType` is `raw`, the fallback, for a value the renderer computes, `primvar` for a
  primvar of the geometry, or `lpe` for the light of a light path expression. `sourceName` is the
  value's, the primvar's or the expression's name. `components` is its floats per pixel.
  `filter` is how its samples make a pixel: `mean`, `sum`, `closest`, `min` or `max`, or
  `default`, the fallback, which is `closest` for a raw depth, position, instance or face and
  `mean` for any other. The channel's name is the object's. A raw channel of the source name
  `crypto_object`, `crypto_material` or `crypto_asset` is a Cryptomatte layer of that name, and
  `ranks`, 6 by default, is how many of each pixel's IDs it keeps, as
  [Compositing.md](Compositing.md#coverage) says. `denoise` is 1 to write a channel denoised beside
  it, as [Output.md](Output.md#denoised-channels) says.
- **`output`**: `file` and `format`, which is `exr`, `deepexr`, `png` or `framebuffer`.
  `channels`, the channels it writes beside the beauty, which is alone when there are none.
  `precision`, `half` or `float`, and `compression`, one of OpenEXR's.
- **`mesh`**: `P` over the shutter, `vertices`, the count of each face's vertices, and `indices`
  into `P`, face after face. `slot`, one integer for each face, which says which of its
  instance's materials the face takes. It is empty, the fallback, for a mesh whose every face
  takes slot 0.
- **`subdivision`**: a mesh's four, then its `scheme`, `catmull-clark`, `loop` or `bilinear`.
  `creases` holds the vertices of each crease in turn, `creaseLengths` how many each has, and
  `creaseSharpness` one sharpness each. `corners` and `cornerSharpness`, `holes` by face, and
  `boundary`, as RI's `interpolateboundary` gives it. `displacementBound`, the furthest its
  surface is displaced, in its own space. A float primvar named `displacement` gives the height
  it is displaced by.
- **`curves`**: `P` and `vertices` per curve, `type` linear or cubic, `basis` one of RI's five,
  and `wrap`. `width` per varying value or per vertex over the shutter, or `constantWidth` while
  it is empty, and `profile`, flat or round.
- **`points`**: `P`, and `width` per point or `constantWidth`. A `profile` of `round`, RI's
  default, makes each point a sphere, and `flat` a disk that faces the ray.
- **The quadrics**, `sphere`, `cone`, `cylinder`, `hyperboloid`, `paraboloid`, `disk` and `torus`,
  take RI's dimensions, and each may move over the shutter. RI gives no defaults, so each is a
  unit shape until a client sets it.
- **`openVDBAsset`**: a grid of an OpenVDB file, as UsdVol's `OpenVDBAsset` names one: its
  `filePath`, and its `fieldName`, the grid's name in the file.
- **`volume`**: a volume, as UsdVol's `Volume` is. `fields` names the `openVDBAsset` objects it
  reads, and `fieldNames` the name its shader reads each by, one each in the same order. A field's
  name here and its grid's name in its file are two names, as UsdVol keeps them. An instance
  places a volume as it places any geometry, and a path is tracked through it, as
  [the integrator](Volumes.md#tracking-through-volumes) says. A field's grid must hold floats.
  One that cannot be read is reported, and its volume holds nothing.
- **`group`**: a prototype made of the instances that name it.
- **`instance`**: the `prototype` it places, any geometry or a group, and the `group` it belongs
  to, or none for the world. `transform` over the shutter, its `material`, a list of materials
  as [Slots](#slots) says, and its visibility to `camera`, `shadow` and `indirect` rays, each 1
  or 0. `doubleSided`, 1 or 0 and 0 unless a
  client sets it, says whether a material that emits from the geometry it places emits from both
  faces, as [Lights.md](Lights.md#mesh-lights) says. `priority`, 0 unless a client sets it, says
  which medium fills the space where closed surfaces overlap, as
  [Volumes.md](Volumes.md#nested-media) says. `caster`, 1 or 0 and 0 unless a client sets
  it, marks what it places as a caustic caster, as
  [Lights.md](Lights.md#caustics-through-glass) says. `lightless`, 1 or 0 and 0 unless a client
  sets it, has what its materials emit be seen and light nothing, as
  [Lights.md](Lights.md#surfaces-that-light-nothing) says. `figure`, 0 unless a client sets it,
  makes what it places a part of the cut-out figure of that number, and 0 is no figure. `order`, 0
  unless a client sets it, is the part's number in the figure, where the highest a ray meets is in
  front, as [Traversal.md](Traversal.md#figures) says. An instance of a group places every
  instance in it, so instancing nests. An instance in a group with no material takes the
  materials of the instance that places the group. Flattening it into placements is the work of
  whatever is built from the scene, which stops at a group that holds itself.
- **`shader`**: a node of a material's network. `shader` names what it runs, and `language` the
  language it is written in, `materialx`, `osl` or `ri`. Its inputs are declared on it as
  primvars of constant interpolation, so each node holds the inputs its shader takes.
- **`connection`**: `from` one node's `output`, `to` another node's `input`.
- **`material`**: its terminals, `surface`, `displacement` and `volume`, each a node and an output.
  The volume terminal names the medium inside a volume, or inside a closed surface, the material
  is given to. Its `blend` of 1 asks for what the surface transmits to pass straight through, as
  [Materials.md](Materials.md#a-blended-material) says. The scene does not read the shaders a
  network names. Compiling them is the work of whatever is built from the scene.
- **The lights** are UsdLux's, with its parameters and defaults: `rectLight`, `diskLight`,
  `sphereLight`, `cylinderLight`, `meshLight`, `distantLight` and `domeLight`. Each holds a
  `transform` over the shutter, `colour`, `intensity`, `exposure` and `normalize`, and what it
  lights. Each also holds a colour temperature in kelvin, `colorTemperature`, which applies while
  `enableColorTemperature` is 1. As in UsdLux's light linking, a light lights every instance while
  its `includeRoot` is 1, the fallback. When it is 0, the light lights only the `instances` it
  names, which may be none. As in UsdLux's shadow linking, every instance casts a light's
  shadows while its `shadowIncludeRoot` is 1, the fallback. When it is 0, only the
  `shadowInstances` it names do, as [Lights.md](Lights.md#light-linking) says. Each light also
  names its light group, `lightGroup`, which is empty, the fallback, for none, as
  [Compositing.md](Compositing.md#light-groups) says. A light with an
  area holds `coneAngle` and `coneSoftness`, and an IES profile, after UsdLux's
  `shaping:ies`: `iesFile`, `iesAngleScale` and `iesNormalize`, as
  [Lights.md](Lights.md#ies-profiles) says. It also holds
  `camera`, which is 1 for a light camera rays see, and 0, the fallback, for one they do not. A rect
  light holds its `width`, `height` and `texture`, a disk or sphere light its `radius`, and a
  cylinder light its `radius` and `length`. A sphere light also holds `treatAsPoint`, which is 1 for
  a light that is a point. A distant light holds its `angle` in degrees, and a dome light its
  `texture` and its `format`, UsdLux's `texture:format`: `automatic`, the fallback, `latlong`,
  `mirroredBall`, `angular` or `cubeMapVerticalCross`. A dome light also holds `camera`, which is 1,
  the fallback, for a dome camera rays see. A mesh light makes the geometry prototype its
  `geometry` names emit, which may be any geometry but a volume, wherever an instance places it,
  as [Lights.md](Lights.md#mesh-lights) says.
- **Every geometry holds primvars.** Its points' count is the same at every time, so a deforming
  geometry keeps its topology.

Background: [ADR-0230](../adr/offline/0230-offline-channels-follow-usds-render-vars.md)

## Slots

A mesh's or a subdivision surface's `slot` gives each face a slot, and an instance's `material`
lists the material of each slot, from slot 0. Two instances of one mesh may list different
materials.

- **A single material is a list of one**, which slot 0 takes.
- **A face takes its slot's entry in the list of the innermost instance that names a material.**
  An instance that lists nothing, or only null handles, takes the list around it.
- **A slot with no entry has no material.** A slot below zero, one past the end of the list and
  one whose entry is the null handle or a removed material have none. The list around it is not
  asked, since the innermost list settles every slot.
- **Slots that are not one for each face are reported**, and every face takes slot 0.
- **Every other geometry is in slot 0**: curves, points, the quadrics and volumes.
- **RIB lists materials by name**, as [Rib.md](Rib.md#the-scene-client) says, and the Hydra delegate
  makes slots of a mesh's geometry subsets, as [Hydra.md](Hydra.md#geometry-subsets) says.

Background: [ADR-0327](../adr/offline/0327-offline-an-instance-lists-the-materials-of-its-slots.md)

## Builders

The builders in `scene/build/`, in the namespace `v3d::moya::scene::build`, turn the ideas
every client of moya names into the parameters of moya's kinds. Each client keeps its own walk
of its own source, and builds each of these ideas through them, so that two clients make one
idea alike. The RIB client and the editor's translator both use them.

- **A builder gives parameters, and sets none.** Each holds an idea's terms, and its
  `parameters()` gives a list of names and values in the order they are set. A parameter it
  leaves out keeps its kind's fallback. A client makes the object, sets the list, and adds what
  is its own, such as a transformation over the shutter or an output's channels.
- **A `Light` is a point, a distant light or a spot.** Its terms are its place, the point it
  shines towards, its colour and its intensity. A spot also has its cone and the angle its edge
  softens over, in radians. A point or a spot is a `sphereLight` of radius zero, normalised,
  with four times the intensity, so that its radiant intensity is the one given, as
  [Lights.md](Lights.md#points) says. A spot's `coneAngle` is its cone in degrees. Its
  `coneSoftness` is the angle it softens over as a share of its cone, from 0 to 1, and 0 for a
  cone of nothing. A distant light is a `distantLight` of the intensity given and no `angle`.
- **A light's `kind()` and `placement()`** name the kind it is made as and where it is in the
  space its terms are given in. The placement is at its place, its -z looking towards the point
  it shines at. A point light has no direction, so it looks down z wherever it is told to shine.
- **A `Lens` is what a camera sees**: its projection, a perspective camera's `fov`, the
  screen window, the clipping distances, what it focuses on, and when its shutter opens and
  closes. Each term it leaves empty is left out. An orthographic camera has no field of view, so
  its `fov` is left out too.
- **A `Picture` is the options' size and sampling**: the resolution, the pixel aspect, the
  samples along each axis of a pixel, whether the beauty is written denoised, and the device
  that renders it. Its `samples` is the two counts multiplied.
- **An `Output` is a file name and where its picture goes.** A file is written as PNG when its
  name ends in `.png`, and as EXR otherwise. A deep file is a deep EXR, and a framebuffer keeps
  the picture in the renderer, under the file's name.
- **A `Mesh` and `Curves` are a geometry's points and how they join.** A mesh holds the count of
  each face's corners and each corner's point. A mesh given a `Subdivision` is made as a
  `subdivision`, and holds its scheme, its creases, corners and holes, and its boundary rule.
  Any other is made as a `mesh`, and `kind()` names which. Curves hold the count of each curve's
  points, whether they are cubic and periodic, and the basis a cubic curve is evaluated through.
  They also hold a width per value, a constant width, or both, and whether each curve is a
  round tube or a flat ribbon that faces the ray.

Background: [ADR-0264](../adr/offline/0264-offline-each-client-walks-its-source-into-shared-builders.md)

## Values

A `Value` is an array of elements of one type.

- **A parameter that is not an array holds a value of one element.** `Value::integer()`,
  `number()`, `colour()` and the others make one, and `integers()`, `floats()`, `colours()` and
  the others make an array.
- **Colours, points, vectors, normals and matrices are floats.** `floatArray()` gives them element
  after element, 3 floats for each colour, point, vector or normal and 16 for each matrix, column
  by column. `triple()` and `matrixAt()` give one element.
- **A colour value names its colour space** as OpenColorIO names it. An empty name is the working
  space.
- **A string value may name the colour space of the image it names**, as a shader's file input
  does. The texture made of the image takes that space, as [Textures.md](Textures.md#the-colour-space)
  says. An empty name leaves the space to the texture's rules.
- **Reading a value as another type** throws `std::logic_error`.

## Handles and names

`create(kind, name)` returns a `Handle`: the object's kind, its index among the scene's objects,
and the generation of that index.

- **An index is used again** once its object is removed, with the next generation. The handle of
  a removed object therefore matches nothing, and every call that takes it refuses it.
- **A handle no scene gave** has generation zero, and `valid()` is false. `Value::handle({})` is
  the null handle.
- **A handle parameter is set to a live object** of one of its targets. `set()` refuses a handle
  that names no object, as a removed object's does, and one of a kind the parameter does not
  take.
- **The null handle sets a parameter that is not an array back to naming nothing**, its
  fallback. An array of handles names nothing when it is empty. It takes a null handle only where
  its declaration sets `gaps`, as an instance's `material` does for a slot with no material.
- **A handle parameter that names an object removed after it was set names nothing.** The scene
  does not clear it. `targets(object, parameter)` gives the objects a handle parameter names that
  the scene still holds, and `target()` the first of them. Every reader of a handle parameter
  reads through them, so a structure built from the scene treats a removed object as absent.
- **Every object has a name**, unique among the objects of its kind that have not been removed.
  An empty name, or one that another live object of the kind has, throws
  `std::invalid_argument`. A removed object's name is free again at once.
- **A name does not depend on the order objects were made in**, as an index does.
  `find(kind, name)` gives the handle of the object with a name, and `name(handle)` gives an
  object's name.

## Samples over the shutter

A parameter declared for motion holds `Samples`: one value at each of a list of times.

- **The times are the object's own**, as its client gave them. Two objects need not share times
  or a count of samples.
- **The times rise strictly**, there is one value at each, and every value has the same type and
  size. A deforming geometry keeps its topology at every time.
- **A value set with no times holds at every time.** A parameter not declared for motion takes
  only that.

Background: [ADR-0201](../adr/offline/0201-offline-each-scene-object-keeps-its-own-sample-times.md)

## Primvars

A kind that holds primvars takes a declaration of each one from its client, per object, with
`declare()`.

- **A primvar's `Interpolation`** is one of RI's and USD's five classes: constant, uniform,
  varying, vertex and face-varying.
- **A float primvar's `width`** is the floats each of its elements holds, one to four, as RI's
  `float[n]` gives it, so `st` is of width two. Its count counts elements, and its value holds
  count times width floats. A primvar of any other type is of width one. A description writes a
  width above one after the type, as `float2`.
- **A primvar is set and read as a parameter** once it is declared, and holds its fallback until
  it is set.
- **Declaring a primvar the object already has replaces it**, and its value goes back to the new
  declaration's fallback.
- **A primvar cannot take the name of one of its kind's parameters.**

## Edits, commits and versions

- **A client edits from any thread.** `create()`, `set()`, `declare()` and `remove()` are checked
  when they are called, and refused with `std::invalid_argument`. An edit that passes is held
  back.
- **A client holding a file's values asks first.** `admits()` makes the checks `declare()` makes
  of a primvar, and those `set()` makes of samples over the shutter, and returns the reason in a
  `std::expected` without editing. `Schema::admits()` makes the primvar's checks for a kind, before
  any object of it is made. An edit refused after those is a bug in the client. A handle that
  names no object is a bug too, and `admits()` throws for it.
- **`commit()` closes the edits since the last commit into one batch.**
- **The owner applies.** `apply()` makes each committed batch one new version of the scene, in
  the order they were committed. A render calls it between passes, never during one, so a pass
  sees whole batches. `apply()` and every read are called by one thread, the owner.
- **The reads** are `contains()`, `objects()`, `find()`, `name()`, `samples()`, `value()` and
  `primvars()`. A read of
  an object the scene does not hold throws `std::out_of_range`. An object a client created is not
  held until its batch is applied.
- **A read of an option takes the options' fallback while the scene holds no options.**
  `scene::option(scene, name)` is that read, and `Schema::fallback(kind, parameter)` gives a
  kind's fallback. An option the options kind does not declare is a bug in the reader, and throws
  `std::out_of_range` as a read of the scene does.

## Changes

Each object holds the version that created it, and each parameter the version that last set or
declared it.

- **A consumer keeps the version it last built from**, and `changes(since)` gives every object
  created, modified or removed after it. A modified object lists the parameters that changed.
- **Several consumers** each ask with their own version, so none hides a change from another.
- **The changes are ordered by index.** At one index, a removal comes before the object made
  there after it.
- **`forget(through)`** drops the record of removals up to a version, once every consumer has
  built past it.
- **A render session owns the scene it renders.** It applies the batches clients commit, and is
  the only reader while it lives. It forgets the removals up to each version it builds, as
  [Interactive.md](Interactive.md#a-render-session) says.

Background: [ADR-0203](../adr/offline/0203-offline-scene-changes-are-versioned-and-committed.md)

## The description

`scene::describe(scene)` writes the objects the applied batches hold as text. Tests compare a
scene with a committed description, and two scenes that hold the same objects describe alike
whatever order they were made in.

- **The order is by name.** Kinds come in name order, the objects of each kind in name order,
  and each object's parameters and primvars in name order.
- **An object** is a line of its kind and its quoted name. Each parameter follows on a line of
  its own, indented four spaces.
- **A parameter's line** gives its name and type, then its element count in brackets when it is
  an array, then a primvar's interpolation class unless it is constant. Its value follows `=`.
  A parameter with samples gives each one as `@ time = value`.
- **A float** is written to six significant digits, and a negative zero as zero. Two compilers'
  mathematics round a sine or an inverse differently in the last bits a float holds, and six
  digits leave those bits out, so a description is the same on every platform.
  `describe(scene, Floats::Exact)` writes each float's bits in hexadecimal instead, and a
  checkpoint's fingerprint is made from that. A colour, point,
  vector or normal is three floats in parentheses, and a colour with a space names it after
  `in`. A matrix is sixteen floats in square brackets, column by column. A string is quoted,
  with a quote or a backslash inside it escaped, and a string with a space names it after `in`.
- **A handle** is its object's kind and quoted name, or `none` when the scene holds no object it
  names.
