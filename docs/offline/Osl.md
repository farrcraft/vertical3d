# OSL

This page is for anyone changing how moya runs shaders written in Open Shading Language. It
covers the library that holds OSL, and how a shader is found and read. It covers how a group of
shaders is made and run, what a shader reads of the scene, and how a group is compiled for an
NVIDIA GPU. The host
side is in `moya/libmoya/osl/`, in the namespace `v3d::moya::osl`. `moya_osl` is in
`moya/libmoya/osl/library/`, and the kernel code the CPU and the GPU share is in
`moya/libmoya/kernel/osl/`. [Materials.md](Materials.md#osl-nodes) says how an OSL node joins a
material's network, and how a surface's closures become its BSDF. The
[moya manual](../manual/moya/Osl.md) says how to write a shader for moya.

## moya_osl

moya never links OSL. `moya_osl` is a shared library that links OSL's shading system, its
compiler and its query, and holds moya's renderer services. A build with `V3D_MOYA_OSL` on
builds it, and puts it beside moya, with OSL's standard headers in `osl/`.
[Build.md](../contributing/Build.md) covers the option, and
[Dependencies.md](../contributing/Dependencies.md#the-osl-overlay-port) the port it builds OSL from.

- **moya loads it while running.** `osl::Library::installed()` loads it from moya's run-time
  directory the first time it is asked for, and keeps it loaded. OSL's own libraries are loaded
  from beside it. Every later call gives what the first gave: the library, or why there is none.
- **It exports one table of entry points**, `osl::library::Module`. A library that exports none,
  or a table of another version, is not used, and the reason names the file. On Linux and macOS it
  exports nothing else, so its own copies of OpenEXR and OpenImageIO stay apart from the host's.
- **A build without OSL has no such library**, so every material that names an OSL shader
  reports that it cannot read it, as [Finding and reading a shader](#finding-and-reading-a-shader)
  says.
- **Every material's groups share one shading system**, which
  `osl::ShadingSystem::installed()` makes the first time it is asked for after no one holds it.
  It ends when the last group made through it lets it go.

## Finding and reading a shader

`material::internal::addOsl()` reads a material's OSL node, and `osl::read()` the shader it
names.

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

## Making and running a group

`osl::ShadingSystem::group()` makes a group of the layers, links, inputs and outputs an
`osl::Description` gives, and `osl::Group::run()` runs it at a point and gives the floats of the
outputs it was asked for. OSL optimises and compiles the group when it is made. Many threads may
run one group at once. Each thread holds a shading context of its own, made the first time it
runs a group.

- **A group is made once for each material and version.** `osl::ShadingSystem::made()` makes it
  through the shading system every material shares, which `osl::ShadingSystem::installed()`
  gives, from the shaders' texts loaded once each. The material's compilation holds it, the
  material cache keeps it with the compilation, and every thread that renders shares it. A group
  that OSL does not make is reported, and each of its outputs gives its default.
- **The CPU runs each group at the shading point**, on each instruction set's library, through
  the texture access's host function `osl::Groups::run()`. It makes the globals of the point as
  [What a shader reads](#what-a-shader-reads) says, and runs the group on the calling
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
  for anything else. A user who needs the OSL renders the scene on the CPU.

Background: [ADR-0285](../adr/offline/0285-offline-osl-shades-one-point-at-a-time-on-the-cpu.md),
[ADR-0288](../adr/offline/0288-offline-a-device-without-osl-gives-its-outputs-defaults.md)

## What a shader reads

A shader reads the shading point through OSL's globals, and the rest of the scene through moya's
renderer services. This section says what the CPU gives it.
[moya's services on the GPU](#moyas-services-on-the-gpu) says where the CUDA device differs.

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

## A group compiled for OptiX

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

### moya's services on the GPU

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
