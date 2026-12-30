# The Hydra render delegate

This page is for anyone changing hdMoya, moya's Hydra render delegate, in `moya/hydra/`, in the
namespace `v3d::moya::hydra`. The readers of each prim type the walk takes are in `prim/`, in
`v3d::moya::hydra::prim`, and what only a cut-out figure needs is in `prim/figure/`. A USD
application renders through moya by loading it, as it loads any of Hydra's renderers.
[Interactive.md](Interactive.md) covers the session it renders through, and [Scene.md](Scene.md) the
scene it fills.

The delegate is moya's third client of the scene, beside the RIB client and the editor. It reads
the prims of a Hydra scene and makes moya's objects through the same builders. The **walk**,
`Walk` in `Walk.cxx`, is the part that does so. It reads each prim a change names, edits the
scene, and commits the edits as one batch. The sections below take each kind of prim in turn,
then the render pass, the buffers, the commands, the settings and the hosts.

## What the delegate reads

| Hydra prim | moya's objects | Section |
|---|---|---|
| `camera` | a `camera`, which the options look through when a pass or the scene globals name it | [Cameras](#cameras-and-render-settings) |
| `renderSettings`, with its products and vars | the `options` parameters its `moya:` settings name, an `output` for each product and a `channel` for each var | [Products](#products-vars-and-channels) |
| `mesh`, and the `cube`, `capsule` and `plane` made meshes | a `mesh`, or a `subdivision` by its scheme | [Meshes](#meshes) |
| a mesh, curves or points under a `SkelRoot` | the object of its type, with the points its skeleton and blend shapes give it | [Skins and blend shapes](#skins-and-blend-shapes) |
| `geomSubset` of a mesh's faces | a slot of the mesh, and the material its instance lists for it | [Geometry subsets](#geometry-subsets) |
| `basisCurves` | a `curves` | [Curves and points](#curves-and-points) |
| `points` | a `points` | [Curves and points](#curves-and-points) |
| `sphere`, `cone`, `cylinder` | a `sphere`, or a `group` of a `cone`, `cylinder` or `hyperboloid` and a `disk` for each end | [Implicit surfaces](#implicit-surfaces) |
| `volume`, `openvdbAsset` | a `volume`, and an `openVDBAsset` for each field | [Volumes](#volumes) |
| each geometry prim above | an `instance` of its path that places its object while it is visible | [Geometry](#geometry) |
| `instancer` | a `group` for each prototype, and an `instance` for each instance | [Instancing](#instancing) |
| `material` | a `material`, a `shader` for each node and a `connection` for each input a node feeds | [Materials](#materials) |
| `rectLight`, `diskLight`, `sphereLight`, `cylinderLight`, `distantLight`, `domeLight` | moya's light of the same name | [Lights](#lights) |
| a `mesh` with `MeshLightAPI` | a `meshLight` beside its mesh | [Lights](#lights) |
| the root prim's scene globals | the options' camera, settings prim and frame | [Cameras](#cameras-and-render-settings) |
| a `renderBuffer` | the beauty, or a channel of the `framebuffer` output `hydra` | [Render buffers](#render-buffers) |

Each object is named by its prim's path, so that a change finds it. What moves over the shutter
is sampled at the times the stage gives, as [the section on motion](#motion-over-the-shutter)
says. Everything else is read at the frame.

## What the delegate leaves out

The delegate logs each thing it leaves out as a warning, once for each delegate. The render goes
on without it.

- **A prim of any other type makes nothing**, such as NURBS curves and patches or a tet mesh. A
  `field3dAsset` is logged, since moya reads OpenVDB files alone.
- **A material bound to a geometry subset of points or curves** is logged, since only a mesh's
  faces have slots.
- **A light in an instancer's prototype** is logged. moya places no light through an instance.
- **An instancer's primvars for each instance**, such as a colour, are logged. moya's instances
  hold no primvars.
- **Light filters, portals, `shaping:focus`, and a `diffuse` or `specular` other than 1** are
  logged. moya's lights have no term for them. A dome's `normalize` is dropped without a log,
  since UsdLux never normalises a dome.
- **A mesh light's links** are logged. OpenUSD's light linking scene index reads the links of
  light prims alone, so a mesh light lights and shadows everything.
- **A subdivision surface's `faceVaryingLinearInterpolation` other than `cornersOnly`, and a
  `triangleSubdivisionRule` of `smooth`**, are logged. moya's subdivision fixes both.
- **A primvar moya's scene cannot hold** is logged: one of another type, one interpolated by
  instance, and one whose element size is above one.
- **A primvar with no value is left out without a log**, on a geometry prim or an instancer.
  OpenUSD names the normals, velocities and accelerations of a prim that authors none. A primvar
  that is declared and given no value, or whose value is blocked, is one too.
- **A product of a type other than `raster` or `deepRaster`** is logged, since moya writes no
  other file. **A var of the `intrinsic` source type**, or of any type but `raw`, `primvar` and
  `lpe`, is logged too.
- **A material with no network of the `mtlx` render context or the universal one** is logged, and
  has no terminal.
- **The normals of a skinned prim** are dropped without a log, because OpenUSD takes them away and
  does not say whether the prim had any. [Skins and blend shapes](#skins-and-blend-shapes) says
  what a mesh is given in their place. Curves are given none, and are round.
- **A `fieldIndex` above zero** is logged, and the field reads the first grid of its name.
- **The `instanceId` AOV** is logged and left as it was allocated. moya's instance is the
  innermost, and no raw value names a placement's index.
- **The stage's up axis and units** change nothing. moya's scene has no unit, and every transform
  is in the stage's space.
- **Hydra's Rprims and `hdx`'s tasks** are not used. The delegate reads the scene index, and a
  host that has `hdx` brings its own tasks.

## The module

- **hdMoya is a module that Plug loads.** `plugInfo.json` beside it names the module and its
  renderer plugin's type, `v3d::moya::hydra::RendererPlugin`, which a host names the renderer by.
  Its display name is `moya`. The build writes `plugInfo.json` beside the module from
  `plugInfo.json.in`.
- **It is built with every build of moya**, against the tree's OpenUSD, which the manifest's
  `moya` feature builds with Hydra and no OpenGL. It links `v3dlib_moya`, and OpenUSD's `hd`,
  `cameraUtil` and `sdf`. It needs nothing of `hdx`: a host that has `hdx` brings its own tasks.
- **An executable that loads it is given it by `v3d_moya_hydra_plugin(<target>)`.** The function
  copies the module and its `plugInfo.json` into `hdMoya/` beside the executable, which registers
  that directory with Plug. It copies the libraries the module loads, and every library of
  OpenUSD's, beside the executable. Plug opens a module by its path, and Windows looks for the
  libraries a module loads beside the executable, not beside the module. usdImaging loads each of
  its scene index plugins when a stage's scene index is made, and those plugins name their
  libraries beside OpenUSD's own.
- **The install holds it as the build does**: the module and its `plugInfo.json` in `hdMoya/`
  beside moya, where moya registers it. On Windows that is beside OpenUSD's libraries, and the
  install holds every library of OpenUSD's and every library the module loads, as
  [Build.md](../contributing/Build.md#the-install-tree) describes. The installer and the
  Flatpak ship it there. Another host built against the same OpenUSD loads it by registering
  that directory with Plug, or by naming it in `PXR_PLUGINPATH_NAME`.
- **On Linux the module links the tree's static libraries in**, so
  `v3d_position_independent(hdMoya)` compiles each of them position independent.
- **The module exports no symbol, on Linux and macOS**, which `v3d_private_symbols(hdMoya)` sees
  to. moya links libmoya, OpenEXR and OpenVDB too, and those are static libraries on macOS, so its
  process holds each of them twice. macOS binds an ordinary function to the image that calls it, but
  binds a template's or an inline function to the first image that exports one. A module that
  exported its own would run partly in moya's copy. OpenEXR would then register its attribute types
  in moya's table twice, and fail the render. OpenVDB would register its grid types in moya's table
  and look for them in the module's, and the volume would be left out. Plug finds the module's
  types with no exported symbol, and values pass between the module and OpenUSD as before, since
  their types are compared by name. On Windows a module exports only what is marked, and nothing in
  the delegate is.
- **moya's run-time files are found in its run-time directory**: the CPU's instruction set
  libraries, MaterialX's libraries and the GPU's libraries. It is the running executable's
  directory unless `plugInfo.json` says otherwise. The key `moya`, `runtime` in the plugin's
  `Info` names a directory relative to the module's, and the renderer plugin places the run-time
  directory there when it is made. The module built for Blender names `.`, its own directory,
  since Blender's executable is not moya's. The tree's `plugInfo.json` names none. Another host
  whose executable does not lie beside moya names `..`, the install's root, there.
- **OpenUSD's Hydra headers need `V3D_MOYA_HYDRA_DEFINITIONS`.** Hydra's data sources hold a
  `std::shared_ptr` through the atomic overloads C++20 deprecates, which MSVC reports in its own
  `<memory>`. Every target that includes Hydra's headers compiles with the definition that
  silences it.

Background: [ADR-0280](../adr/offline/0280-offline-the-hydra-delegate-is-built-for-the-tree-and-blender.md)

## How the delegate reads Hydra

- **The delegate observes the terminal scene index.** The render index gives it the scene index
  through `SetTerminalSceneIndex()` when it is made. From then on the delegate's observer gathers
  every notice: a prim added with its type, a subtree removed, and a prim's data dirtied with the
  locators that changed. A rename arrives as the removal and the addition it amounts to.
  A notice may arrive on any thread, and the observer keeps them in the order they came.
- **A stage's instancing reaches it as Hydra's instancers.** OpenUSD's scene index of a stage
  copies each point instancer's prototypes for it, and makes an instancer for each set of native
  instances that share a prototype, with that prototype copied under it. The prims the delegate
  reads are those copies.
- **It observes the terminal scene index through five of OpenUSD's filters.** The computed
  primvar filter comes first. It runs each computation a stage gives a primvar by, as [the section
  on skins](#skins-and-blend-shapes) says. The render settings filter follows. It gives each
  settings prim its `unionedSamplingInterval`, as [the section on
  motion](#motion-over-the-shutter) says. The light linking scene index follows. It gives each
  light the categories of its light and shadow links, and each geometry prim and instancer the
  categories it is in, as [the section on lights](#lights) says. The implicit surface scene index
  follows that. It makes cubes, capsules and planes meshes, and turns each cone and cylinder to
  lie along z. It leaves spheres, cones and cylinders prims of their own, which become moya's
  quadrics. The velocity motion scene index comes last, and moves points and instances by their
  velocities.
- **It makes no Rprims, and its Sprims are cameras and geometry subsets.** A host's task finds the
  camera a pass looks through as a camera Sprim, so the render index makes an `HdCamera` for each
  camera prim. The delegate reads every camera from the scene index, as it reads every other prim,
  and takes only the Sprim's path from the pass. A subset's Sprim holds nothing. It keeps the render
  index from posting an error about the subset's mesh, which is no Rprim. The delegate's one Bprim
  is the render buffer.
- **`Update()` takes the notices gathered since the last.** The render index calls it at the start
  of each `SyncAll()`. It reads each prim a notice names from the scene index, edits the scene,
  and commits the edits as one batch. A notice that edits nothing commits nothing. Each notice is
  logged at the trace level.
- **An object's name is its prim's path**, and the delegate keeps each prim's object by the path,
  so that a notice finds it. A prim added again is read again. A prim dirtied is read whole,
  whatever its locators say. A subtree removed removes every object under it.
- **A parameter is set only when its value changed**, so a prim read again with nothing new edits
  nothing.
- **The scene holds one `options` object** from the delegate's making.
- **A host applies its stage's edits before it syncs.** A `UsdImagingSceneIndex` queues the edits
  made to its stage, and sends their notices only when the host calls `ApplyPendingUpdates()`.

Background: [ADR-0281](../adr/offline/0281-offline-the-hydra-delegate-observes-the-scene-index.md)

## Cameras and render settings

- **A `camera` prim is a `camera` object**, read through Hydra's camera and xform schemas. A term
  the prim does not give is `UsdGeomCamera`'s default. Hydra gives the apertures and the focal
  length in the stage's unit, a tenth of the unit USD authors them in.
- **The screen window is the aperture**, moved by its offsets and made the frame's aspect by the
  conform policy. A perspective camera's window is divided by the focal length, so that it spans
  the tangents of the camera's angles, and its `fov` is 90 degrees. An orthographic camera's
  window is in the stage's unit.
- **The frame's aspect** is the framing's display window, times its pixel aspect.
- **The conform policy** is the render pass state's override window policy, then the
  `aspectRatioConformPolicy` of the active settings prim's first product, then `expandAperture`,
  which fits the aperture inside the frame. A settings prim with no product gives Hydra no
  policy, so a host that renders one names the policy in the pass state.
- **The transform is the prim's flattened xform with its z turned round.** moya's camera looks
  down +z, as RI's does, and USD's looks down -z.
- **Depth of field is `fstop`, `focalLength` and `focalDistance`.** A camera whose f-stop is zero,
  or whose settings prim disables depth of field, has an infinite f-stop, a pinhole.
- **The shutter** is the camera's `shutter:open` and `shutter:close`, in frames from the frame. A
  settings prim that disables motion blur closes it when it opens.
- **The root prim's scene globals** name the active settings prim, the primary camera and the
  current frame. A host sets them, as moya.exe does through an `HdsiSceneGlobalsSceneIndex`.
- **The options look through the pass's camera**, the camera the render pass state names, or
  else the primary camera, or else the camera the active settings prim names, or else none. A
  host such as Blender names the camera of its view in the pass state, and moya.exe names none.
  The options' `frame` is the current frame, rounded.
- **The active settings prim's `moya:` settings are options parameters** of the same name:
  `int moya:samples = 64` sets `samples`. A setting takes the parameter's type. An integer takes a
  bool or an integer, and a float a number. A string takes a string, a token or an asset's path.
  An array takes a vector or an array, and colours take colours of three floats. A setting the
  options do not declare, of a type they do not hold, or outside a parameter's choices, is logged
  once as a warning and changes nothing. The resolution, the pixel aspect, the frame aspect, the
  crop, the cameras and the frame come from the pass and the scene globals, and no setting sets
  them. A setting no
  longer given goes back to its fallback. The delegate names `moya` as its settings' namespace.
- **The stage's up axis and units change nothing.** The camera and every transform are in the
  stage's space, and moya's scene has no unit.

## Products, vars and channels

- **Each product of the active settings prim is an `output`**, named by the product's path,
  through the `Output` builder. Its file is its `productName`, or its prim's name when it has
  none. A `raster` product is a file, as PNG or EXR by the file's name, and a `deepRaster` product
  a deep EXR. A product of another type is logged once and left out. Its channels are its vars,
  in the order of its `orderedVars`.
- **The settings prims are read again when the scene globals' `currentFrame` moves**, with their
  products and vars. OpenUSD sends no notice of a product or a var whose values move with the time,
  so the delegate goes by the frame. A `productName` with a time sample for each frame writes each
  frame to its own file. The delegate adds no number to it, so each frame of a `productName` that
  does not move writes over the one before.
- **Two products that name one file leave the file of the one written last.** The products are
  written in the order the scene holds their outputs, which is the order of the settings prim's
  `products` unless an edit has added or removed one. The delegate logs the two products and the
  file as a warning, once for each two products. Two spellings of one path are one file. The files
  are compared once they are written, so a first product whose file `moya:write` replaces no
  longer shares its own.
- **Each var is a `channel`**, named by its `driver:parameters:aov:name`, as RenderMan's and
  Karma's drivers name one, or else by its prim's name. The name is the channel's in the file.
- **The var of the beauty is no channel.** A raw var whose source is `color`, `Ci`, `C`, `rgb`,
  `rgba` or `a` names the beauty, which every output holds.
- **The source type and name are the channel's.** A `raw` source is one of moya's raw values,
  such as `depth`, `position` or `crypto_object`, and Hydra's names take moya's: `primId` is
  `instance`, `elementId` is `face` and `cameraDepth` is `depth`. A `primvar` source takes moya's
  name for the primvar, as a primvar reader's does: `displayColor` is `Cs`. An `lpe` source is
  the expression, without an `lpe:` before it. A var of the `intrinsic` source type, or any other,
  is logged once and left out.
- **The components are the var's `dataType`'s**: one for `float`, `int` and `half`, two for
  `float2` and `texCoord2f`, three for `color3f`, `point3f`, `vector3f` and `normal3f`, and four
  for `color4f` and `float4`. A raw value of any other type takes the value's own.
- **A Cryptomatte layer is a raw var** of the source `crypto_object`, `crypto_material` or
  `crypto_asset`. An instanced prim's object ID is that of its instance in its prototype's group,
  so every placement of a prototype shares one ID, as hdPrman's object layer does.
- **A product's and a var's `moya:` settings are its object's parameters** of the same name, as
  the settings prim's are the options', such as `uniform token moya:precision = "float"` on a
  product or `uniform token moya:filter = "min"` and `uniform int moya:denoise = 1` on a var. A
  product's settings do not set its file, format or channels, and a var's do not set its source.
  A setting of no parameter, or of the wrong type, is logged once and changes nothing.
- **Two vars of one name are one channel**, the first's. A second that differs is logged once.
- **A product or var no longer named is removed**, a var once no product names it.

Background: [ADR-0230](../adr/offline/0230-offline-channels-follow-usds-render-vars.md)

## Geometry

A geometry prim is a mesh, basis curves, points, a sphere, a cone, a cylinder or a volume. The
implicit surface scene index has made every cube, capsule and plane a mesh before the delegate
reads it.

- **A prim of one part makes one object**, named by the prim's path: a mesh, curves, points, a
  sphere or a volume.
- **A prim of several parts makes a `group`** named by the prim's path. Each part is an object
  named by the prim's path and its part's suffix, and an `instance` of the same name places it in
  the group. A cone and a cylinder are made so, as the section on implicit surfaces says.
- **An `instance` of the prim's path places the prim's object or its group** while the prim is
  visible and is of a purpose the active settings prim's `includedPurposes` names. With no
  settings prim, the purposes are `default` and `render`. The instance holds the flattened
  transform, and `doubleSided` from a mesh's `doubleSided`. A prim that is not placed keeps its
  geometry, and its instance is removed. A prim an instancer places lies in its prototype's
  group, as [the section on instancing](#instancing) says.
- **A prim whose parts or kinds change, or that loses a primvar, is made again**, with its
  instance, since the scene cannot change an object's kind or take a primvar back. Any other prim
  read again sets only the parameters whose values changed, and declares again only the primvars
  that changed. A parameter it no longer gives, such as a width taken away, goes back to its
  fallback.
- **Primvars keep their names and their interpolation.** Four take moya's names: `points` is
  `P`, `normals` is `N`, `displayColor` is `Cs` and `displayOpacity` is `Os`.
- **An indexed primvar is flattened**, so that it holds an element for each place its
  interpolation names.
- **A primvar takes a type moya's scene holds.** A float, a double or a half is a float, and a
  vector of two to four of them a float of that width, so `st` is a `float2`. A vector of three
  whose role is a colour, a point, a normal or a vector is of that type, and a colour keeps the
  colour space it names. An integer or a bool is an integer, a string or a token a string, and a
  4 by 4 matrix a matrix. A primvar of another type, one interpolated by instance, one with an
  element size above one, and one with a name the kind holds as a parameter, is logged once and
  left out.
- **A constant primvar in moya's namespace sets moya's parameter of its name**, one UsdGeom has
  no term for, as a light's inputs in that namespace do. `int primvars:moya:priority = 1` sets
  the instance's `priority`, which decides which of two nested media a ray is in, and
  `int primvars:moya:caster = 1` makes the instance a caustic caster. `int primvars:moya:figure = 1`
  and `int primvars:moya:order = 3` make it a part of a cut-out figure, as
  [Traversal.md](Traversal.md#figures) says. `int primvars:moya:lightless = 1` has what the prim's
  material emits be seen and light nothing, as [Lights.md](Lights.md#surfaces-that-light-nothing)
  says. `string primvars:moya:profile = "flat"` makes curves
  ribbons that face the ray. Such a primvar sets the
  parameter of the instance that places the prim, when an instance has one. Otherwise it sets the
  parameter of each object the prim makes whose kind has one, in place of what the prim's schema
  gave. It is no primvar of the geometry, and its value is read at the frame. A primvar is logged
  and left out when it names no such parameter, or one the walk sets itself: `prototype`,
  `group`, `transform`, `material`, `doubleSided` and `slot`. A parameter that moves over the
  shutter, such as `radius`, is the prim's schema's to give, and is left out too. A primvar that is
  not constant, or a value the parameter does not take, is logged and left out as well. One with
  no value sets nothing, and is not logged.
- **An instance names the material bound to its prim**, as [the section on
  materials](#materials) says. Geometry bound to none shades as a surface of no material does, as
  [Materials.md](Materials.md) says of `bsdf::atSurface()`. That is one diffuse closure of its
  `Cs`, which its `displayColor` gives, or of a mid grey.

### Meshes

- **A `mesh` prim is a `mesh` or a `subdivision`**, read through Hydra's mesh and primvars
  schemas and made through the `Mesh` builder. Its scheme decides which: `catmullClark`, which is
  `UsdGeomMesh`'s default, `loop` and `bilinear` make a `subdivision`, and `none` makes a `mesh`
  of flat faces. A scheme moya does not name is subdivided by catmull-clark, and logged.
- **A subdivision surface keeps its tags.** Its holes are its `holes`, and its corners and their
  sharpness its `corners` and `cornerSharpness`. Its `interpolateBoundary` is its `boundary`:
  `none`, `edgeOnly` as `edges`, and `edgeAndCorner`, the default, as `edges-and-corners`. A
  crease with one sharpness keeps it. A crease given a sharpness for each of its edges becomes a
  crease of two points for each edge. moya interpolates face-varying primvars by `cornersOnly`
  and subdivides triangles by catmull-clark's rule, so another `faceVaryingLinearInterpolation`,
  or a `triangleSubdivisionRule` of `smooth`, is logged and changes nothing.
- **A left-handed mesh has each face's corners reversed**, with its face-varying primvars, so that
  its faces wind counterclockwise as moya's do. A right-handed mesh is read as it is.
- **The holes of a mesh of flat faces are left out**, with their elements of each uniform and
  face-varying primvar.
- **A subdivision surface takes no `normals`**, since its limit surface gives its own.
- **A mesh of flat faces keeps its `normals`**, and has facets when it has none. A skinned one is
  given normals of its own, as [the next section](#skins-and-blend-shapes) says.
- **A subdivision surface's `displacementBound` is `float primvars:moya:displacementBound`**, as
  a primvar in moya's namespace sets any parameter. Hydra gives a mesh no bound of its own. A mesh
  of flat faces has no bound and is not displaced, so its bound is logged and left out.
- **A cube is a bilinear `subdivision` and a capsule a catmull-clark one**, since those are the
  schemes the implicit surface scene index gives the meshes it makes. A plane is a mesh the same
  way.

### Skins and blend shapes

- **OpenUSD bends a prim before the delegate reads it.** A stage's scene index resolves each
  skeleton of UsdSkel, its animation, its joints' influences and its blend shapes. It gives a prim
  they bend its points as a computation. OpenUSD's
  `HdSiExtComputationPrimvarPruningSceneIndex` runs the computation on the CPU when the points are
  read. The delegate reads them as it reads any other points.
- **The points are those `UsdSkelBakeSkinning` writes**, with any number of influences to a point
  and either of UsdSkel's skinning methods. Blend shapes are applied first, then the skeleton.
- **The primvars that bind a prim to its skeleton are not kept**: those named `skel:`, such as its
  joints' weights.
- **A prim is bent only beneath a `SkelRoot`**, as UsdSkel says. The skeleton itself draws nothing.
- **A character that moves is sampled over the shutter.** The points are read at each time the
  animation, the skeleton's place or the prim's own transform gives, as
  [the section on motion](#motion-over-the-shutter) says.
- **A skinned mesh of flat faces has smooth normals, unless OpenUSD is asked to skin its own.** By
  default OpenUSD takes away the normals of a prim it skins. The delegate then gives the mesh a
  normal at each point, the mean of the normals of the faces about it, weighted by area and found
  from the bent points. It does so whether or not the mesh had normals, so a hard edge between two
  faces that share points renders smooth. A mesh keeps an edge hard when its faces there have points
  of their own, or when it is a subdivision surface with a crease.
- **OpenUSD skins a mesh's own normals when
  `USDSKELIMAGING_ENABLE_NORMAL_COMPUTATIONS` is 1** in the environment the host starts in. The
  delegate then takes those normals, hard edges included, and finds none itself for that mesh.
- **moya.exe sets that variable for itself**, so it renders a bent mesh with the hard edges it was
  given. The editor finds a bent mesh's normals from its bent points. A character it exports
  therefore has the same shape in both, and is shaded a little differently where it bends far. A
  value the user has set wins, so 0 renders the mesh smooth. moya sets it before it makes
  the stage's scene index, since OpenUSD reads it once, as it loads its plugin for skeletons.
  OpenUSD would warn on stderr that the variable is not at its default, and moya drops the warning
  for the value it set itself. The delegate never sets it: in another host, such as Blender, the
  variable is the host's to set.
- **`HD_ENABLE_DEFERRED_SKINNING` has to stay off**, as it is by default. It leaves the skinning to
  the renderer, and moya has none, so each prim would render at rest.
- **An edit of an animation, a skeleton or a blend shape reaches a render in progress.** OpenUSD
  dirties the points of each prim it bends, and the delegate reads the prim again.

### Geometry subsets

A `geomSubset` prim below a mesh names some of its faces, and USD binds a material to them. The
delegate's `Subsets` holds each, and gives the mesh its slots.

- **Slot 0 is the mesh's own material**, which every face in no subset takes. Each subset bound
  to a material takes the next slot, in the order of the subsets' paths. The mesh's `slot` gives
  each face its slot, and its instance's `material` lists the material of each, as
  [Scene.md](Scene.md#slots) says.
- **A subset bound as its mesh is takes no slot.** OpenUSD gives a subset with no binding of its
  own the mesh's, so a subset of any other family changes nothing. A mesh whose subsets take no
  slot has none, and its instance lists one material.
- **A subset's material is chosen as a prim's is**, by the settings prim's binding purposes. A
  subset that none of them binds takes the mesh's own material. One bound to a prim that is no
  material is logged, and its faces have none.
- **A face is one of the prim's own**, so a hole left out of a mesh of flat faces takes its slot
  with it. A face two subsets name is the first's, by path, and the second is logged. An index of no
  face is logged and left out.
- **A subset's edit sets its mesh's slots or its instance's list**, and neither builds the mesh's
  hierarchy again. The walk gives slots once it has read every prim of a batch.

Background: [ADR-0327](../adr/offline/0327-offline-an-instance-lists-the-materials-of-its-slots.md)

### Curves and points

- **A `basisCurves` prim is a `curves`**, read through Hydra's basis curves and primvars schemas
  and made through the `Curves` builder. Its type and wrap are moya's. Its basis is moya's too:
  `bspline` is `b-spline` and `catmullRom` is `catmull-rom`. A basis moya does not name is logged,
  and evaluated as `bezier`.
- **A pinned curve is a nonperiodic one with a phantom point at each end**, as USD defines it:
  `2 * P[0] - P[1]` before the first point, and `2 * P[n-1] - P[n-2]` after the last. Each vertex
  primvar and the widths gain an element at each end alike: a float by the same rule, and any
  other by repeating its end. Only a cubic `bspline` or `catmullRom` curve gains them, since
  pinning changes no other. A pinned curve of fewer than two points is logged, and left
  nonperiodic as it is.
- **Curves with indices have their points and vertex primvars picked by them.** An index of no
  point is logged, and the indices are left out.
- **Widths are diameters.** A constant width is the `constantWidth`, a width for each vertex or
  varying value the `width`, and a width for each curve is given to each of its vertices.
- **Curves without normals are tubes, and curves with normals are ribbons**, as USD images them:
  a `profile` of `round`, or `flat`. moya's flat curves face the ray, so a ribbon's normals are
  its `N`, which shades it, and do not turn it.
- **A `points` prim is a `points`**, each point a sphere of its width: a constant width is the
  `constantWidth`, and a width for each point the `width`. Its normals are its `N`.

### Implicit surfaces

- **A `sphere` prim is a whole `sphere`** of its radius.
- **A cone and a cylinder are closed, as USD defines them.** Each is a group of its side, of the
  suffix `.side`, and a `disk` for each end, of the suffixes `.top` and `.bottom`. A disk faces
  away from the side, and an end of no radius has none.
- **A cone's side is a `cone`** of its height and radius, whose base lies at z = 0, where the
  implicit surface scene index places it.
- **A cylinder's side is a `cylinder`** from `-height / 2` to `height / 2`. A cylinder whose top
  and bottom radii differ, as `Cylinder_1` may, has a `hyperboloid`'s side between the two.
- **A prim's own axis is not read.** The implicit surface scene index has turned the prim to lie
  along z, in its transform.
- **Each part takes the prim's constant primvars.** A primvar of another interpolation is logged
  and left out, since a quadric has no vertices to hold one by.

### Volumes

- **A `volume` prim is a `volume`**, read through Hydra's volume field binding schema. Each
  binding names a field prim, and the name the volume's material reads that field by, such as
  `density`. The binding names are the volume's `fieldNames`, and the fields' objects its
  `fields`, in the same order.
- **An `openvdbAsset` prim is an `openVDBAsset`** of its path, read through Hydra's volume field
  schema. Its `filePath` is the file its asset resolves to, its directories separated by slashes,
  or the path as written when it resolves to none. Its `fieldName` names the grid in that file,
  which is not the name a volume reads it by.
- **A volume names its fields once the walk has read every prim of the batch**, so a field prim
  added after its volume is named in the same commit. A field prim edited sets its own object, and
  the volume still names it. A binding to a prim that is no OpenVDB field, or to no prim, is
  logged and left out.
- **A `fieldIndex` above zero is logged**, since moya reads the first grid of a name. A
  `field3dAsset` prim is logged and left out, since moya reads OpenVDB files alone.
- **A volume's medium is its material's `volume` terminal**, as the instance names the material
  bound to its prim.

### Instancing

An `instancer` prim names its prototypes, each the root of a subtree, and the indices of the
instances that place each. Each prim of a prototype names the instancer and the prototype's root
in its `instancedBy` schema.

- **Each prototype is a `group`**, named by the prototype's root and `.prototype`. A geometry prim
  in the prototype is placed in that group by its instance, which names the group. Its flattened
  transform starts at the prototype's root, so the instancer's own transform is not in it.
- **Each instance an instancer places is an `instance`** of its prototype's group. It moves the
  prototype by the instance's transform, then its scale, its rotation and its translation, and
  then by the instancer's flattened transform. Each is taken by the instance's index from the
  instancer's `hydra:instanceTransforms`, `hydra:instanceScales`, `hydra:instanceRotations` and
  `hydra:instanceTranslations`, and an array too short for an index leaves that step out. A point
  instancer gives scales, rotations and translations, and a native instancer a transform for each
  instance.
- **An instance is named where it lies in the stage**, by the instancer's `instanceLocations`,
  as native instances are, such as `/trees/oak_1`. Any other is named by the instancer's path and
  its index in brackets, such as `/trees[3]`. Each is an object of its own, so an edit to one
  instance's position sets that instance alone.
- **An instancer places its instances while it is visible and of a purpose included**, and each
  instance only while the instancer's mask leaves it in. A point instancer's `invisibleIds` reach
  the delegate as that mask.
- **The parts of a cut-out figure stay one figure within one prototype.** Parts that are
  instanced apart are placed by different instances, so each is a figure of its own.
- **Instancers nest.** An instancer that lies in another's prototype places its instances in that
  prototype's group, from its own transform there, as a geometry prim in the prototype is placed.
- **A prim is not placed when the walk holds no instancer of its `instancedBy`**, or when that
  instancer does not name the prim's prototype. A prim several instancers place is placed by the
  first, and logged.
- **A group is made before an instance names it, and removed once no instancer names it.** The
  walk places every prim and instance between the two, so no handle names a removed object.
  Every instancer removes the instances it no longer places before any makes one, so a name one
  instancer gives up is free for another.
- **An instancer's other primvars are logged and left out**, such as a colour for each instance,
  since moya's instances hold no primvars. One with no value is not logged.

## Motion over the shutter

- **What moves is sampled over the sampling interval**, in frames from the frame, as Hydra gives
  every time and the camera's shutter. The interval is the active settings prim's
  `unionedSamplingInterval`. OpenUSD's render settings filter gives it from the shutters of the
  cameras the prim's products name, or else of the prim's own camera, closed where motion blur
  is disabled. Without one, the interval is the shutter of the camera the options look through,
  closed when the active settings prim disables motion blur. With no camera it has no length.
- **Transforms, points, widths and instances are sampled.** These are the `transform` of each
  camera, light and geometry prim's instance, and each instance an instancer places. They are a
  geometry prim's `P` and its `width` too. Each is sampled at the times the scene index gives
  over the interval: the stage's samples within it, and its ends or the samples beyond them. Each
  object keeps its own times. A value that does not vary over the interval, or whose samples are
  all alike, is one value at every time. An interval of no length samples nothing.
- **A part of a cut-out figure has more samples than the stage.** Between two of the stage's
  samples, moya blends each part's transform by itself and its points in straight lines. A part that
  turns in its figure while the figure turns out of its plane would then leave the plane, and one
  that a skeleton turns would shrink. The stage has every part in the plane at every time, so
  `figure::Pose::timesOf()` halves the span between two samples until the blend is close enough. In
  the middle of each step, every point is then within a thousandth of the part's size of where the
  stage has it. A span has 32 steps at most, and one that already holds is not cut. A part is a prim
  with a `primvars:moya:figure` other than 0. Any other prim has the stage's own samples.
- **Everything else is read at the frame**: a geometry prim's topology and its other primvars, a
  quadric's dimensions, a `constantWidth`, and where a part lies in its prim's group. RIB's motion
  blocks move only what moya declares for motion, and the delegate moves the same.
- **Points or widths whose number changes over the interval are logged**, and hold the frame's
  alone, since every sample of a parameter has the same size.
- **An instancer is sampled at every time its transform or any of its instance arrays gives**, so
  that its instances move as both do.
- **Velocities move points and instances.** OpenUSD's velocity motion scene index gives a
  points-based prim's points, and a point instancer's translations and rotations, at the times
  its velocities, accelerations and angular velocities need. Velocities are per second, and the
  scene globals' `timeCodesPerSecond` makes them per frame. moya.exe gives it the stage's.
- **A change of interval reads every camera, geometry prim, light and instancer again**, so that
  each is sampled over the new one.

Background: [ADR-0201](../adr/offline/0201-offline-each-scene-object-keeps-its-own-sample-times.md)

## Materials

A `material` prim holds a network for each render context. The delegate reads MaterialX's
context, `mtlx`, or else the universal one, which holds UsdPreviewSurface's nodes and those
written in OSL. A material of neither is logged, and has no terminal.

- **A material prim is a `material` object** of its path. Its `surface`, `displacement` and
  `volume` name the nodes the network's terminals of those names name, with their outputs. A
  terminal of another name is logged and left out.
- **A stage may reference a material of a `.mtlx` document**, as
  `@looks/wood.mtlx@</MaterialX/Materials/wood>`. OpenUSD's `usdMtlx` plugin opens the document
  as a layer, and the delegate reads the material as any other. The port builds the plugin, and it
  is copied beside each program with OpenUSD's others. The plugin gives the material an input for
  each input of its surface, and connects the two. An input set on the referencing prim therefore
  replaces the document's, and one set on the surface's prim is not read.
- **A node written in OSL is a `shader` of language `osl`**, whose `shader` is its file. UsdShade
  names such a shader by its source: an `info:implementationSource` of `sourceAsset` and an
  `info:osl:sourceAsset`, whose source type may be written in any case, or an `info:sourceAsset`
  whose file ends in `.osl` or `.oso`. The file is resolved as any asset is. The node's outputs
  keep their names, such as an OSL pattern's `Cout`, and a surface shader may be the material's
  `surface` terminal, whose closures make the BSDF. A node whose OSL is given as `sourceCode` is
  logged and left out, since moya compiles a shader only from its file. OpenUSD's `sdrOsl` is not
  needed: the scene index gives a node's `info:` attributes as its type info, and an authored
  parameter gives its own type.
- **Every other node is a `shader` of language `materialx`.** A node of MaterialX keeps its
  definition, such as `ND_open_pbr_surface_surfaceshader`. `UsdPreviewSurface`, `UsdUVTexture`,
  `UsdTransform2d` and each `UsdPrimvarReader_<type>` take MaterialX's definitions of them,
  `ND_UsdPreviewSurface_surfaceshader`, `ND_UsdUVTexture_23`, `ND_UsdTransform2d` and
  `ND_UsdPrimvarReader_<type>` by MaterialX's name for the type. Their outputs `result` and
  `surface` are MaterialX's `out`. A node of any other identifier keeps it, so the material's
  compile reports it, and the material shades as the compile says of a node it cannot read.
- **A node of the material's subtree is named by its path**, as `/Looks/wood/Surface`. A node
  outside it, such as one of a node graph two materials share, is named by the material's path, a
  colon and its own path, as `/Looks/wood:/Looks/Shared/Noise`, so that each material holds its
  own. A prim's path holds no colon, so no two names meet.
- **Each input a node feeds is a `connection`**, named by the node it feeds, a dot and the
  input, as `/Looks/wood/Surface.base_color`. An input fed by several outputs is fed by the first,
  and logged. An input fed by a node outside the network is logged and left out.
- **Each parameter of a node is an input**, a constant primvar of the shader, as RIB's are. A
  parameter takes the types a geometry's primvar takes. A vector of three takes its type from the
  parameter's role, so a `color3f` is a colour and keeps the colour space it names. A colour that
  names none is in the space `moya:materialSpace` names, or else in moya's working space. A
  parameter of another type is logged and left out. One with no value is left out without a log.
  OpenUSD names a UsdUVTexture's `sourceColorSpace` with no value, once it has given it to the
  file.
- **`bool inputs:moya:blend = 1` on the surface terminal's node makes the material blended**, as
  [Materials.md](Materials.md#a-blended-material) says. An integer other than 0 does too. It is no
  input of the node, whose definition does not have it. On any other node it is left out and marks
  nothing, and one of another type is logged.
- **A legacy network's `typeName:` parameters give their parameters' types.** A host that gives
  its materials through Hydra's legacy scene delegate, as Blender's Hydra export does, holds each
  parameter's value type as a parameter of its own, `typeName:` and the parameter's name. The
  delegate reads it as the parameter's type when the schema gives none, and reads it as no input.
- **An asset is the file USD resolves it to**, with its directories separated by slashes, or the
  path as written when it resolves to none. A relative path is resolved beside the layer that
  names it.
- **A texture's file names its image's colour space.** The scene index gives UsdUVTexture's
  `sourceColorSpace` as its file's colour space: `sRGB` is `srgb_texture` and `raw` is `Raw`,
  and `auto` names none, so the image's own rules decide, as
  [Textures.md](Textures.md#the-colour-space) says. UsdUVTexture's wraps `repeat` and
  `useMetadata` are MaterialX's `periodic`.
- **A primvar a node reads takes moya's name for it.** The `varname` of a UsdPrimvarReader and
  the `geomprop` of MaterialX's `geompropvalue` read `displayColor` as `Cs`, `displayOpacity`
  as `Os`, `points` as `P` and `normals` as `N`, the names a geometry's primvars take.
- **A UsdPreviewSurface displaces through a node of its own.** Its displacement terminal names
  the surface's `displacement` output, which MaterialX's definition does not have. The terminal is
  a node of `ND_displacement_float`, named by the surface's node and `.displacement`, which takes
  the surface's `displacement` input, its value or the connection that feeds it.
- **A material read again sets only what changed.** An input whose value changed is declared
  again. A node whose definition changes, or that loses an input, is made again with every
  connection that joins it, since the scene cannot take an input back. A node or a connection no
  longer in the network is removed, and the material keeps its object.
- **An instance names the material bound to its prim.** The prim's binding for each purpose comes
  through OpenUSD's binding resolution, so a prim bound to none takes its ancestor's. The instance
  names the material of the first of the active settings prim's `materialBindingPurposes` that
  binds one, `full` and then the binding for every purpose with no settings prim. A binding to a
  prim that is no material is logged, and the instance names none.
- **A material bound to a geometry subset is its faces'**, as [the section on geometry
  subsets](#geometry-subsets) says.
- **A material removed removes its nodes and connections**, and an instance that named it names
  none.

## Lights

- **Each UsdLux light is moya's light of the same name**, named by its path: a `rectLight`,
  `diskLight`, `sphereLight`, `cylinderLight`, `distantLight` or `domeLight`. It is read
  through Hydra's light schema, which gives each input by its name without `inputs:`.
- **A light's parameters keep UsdLux's names**, but `color`, which is `colour`. A light with an
  area takes its shaping: `shaping:cone:angle` and `shaping:cone:softness` are `coneAngle` and
  `coneSoftness`, and `shaping:ies:file`, `shaping:ies:angleScale` and
  `shaping:ies:normalize` are `iesFile`, `iesAngleScale` and `iesNormalize`. A rect's and a
  dome's `texture:file` is `texture`, and a dome's `texture:format` its `format`. A string
  `lightGroup` is its `lightGroup`. A value of a type the parameter does not take is logged and
  left out.
- **An input in moya's namespace sets the parameter it names**, one UsdLux has no term for, as
  `int inputs:moya:camera = 0` hides a dome from the camera. moya's namespace holds what only
  moya reads, as its settings do. The light schema gives an input by its name, but does not list
  every input. The names are read from the light's node in the material network UsdImaging gives
  a light, which holds every input authored. An input is logged and left out when it names no
  parameter of the kind, or one UsdLux gives, such as `moya:intensity`. One the walk sets, such
  as `moya:shadowIncludeRoot`, is too, and so is a value of a type the parameter does not take.
  A mesh light takes them as a light prim does.
- **An asset is the file USD resolves it to**, with its directories separated by slashes, or the
  path as written when it resolves to none, as a material's is.
- **A dome is never normalised**, as UsdLux says, so its `normalize` is left out.
- **A `DomeLight_1` is a `domeLight` turned by its `domeOffset`.** OpenUSD gives that offset
  from its `poleAxis` and the stage's up axis, and it puts the dome's +y, its pole, along the
  axis `poleAxis` names.
- **A light's transform is its flattened xform.** moya's lights face -z as UsdLux's do, so it is
  not turned.
- **A light is made while it is visible.** A light made invisible is removed, and made again once
  it is visible. A light in an instancer's prototype is logged and left out, since moya places no
  light through an instance.
- **A light links what its categories hold.** The light linking scene index gives a light the
  category of its `lightLink` collection, or none when the collection holds everything. A light
  with a category has an `includeRoot` of 0, and its `instances` name the instances in that
  category: each geometry prim's instance, and every instance of each instancer. OpenUSD links a
  prim of an instancer's prototype through its instancer alone. The `shadowLink` collection gives
  `shadowIncludeRoot` and `shadowInstances` alike.
- **A light whose `shadow:enable` is off casts no shadows**: its `shadowIncludeRoot` is 0 and its
  `shadowInstances` name none.
- **A mesh with `MeshLightAPI` is a `meshLight` too**, named by the mesh's path, whose
  `geometry` is the mesh's object. It takes the mesh's transform and the light's parameters, as a
  light with an area does. The mesh is still placed by its instance, as RIB's area light is. It
  gives light while its mesh is placed and is not in an instancer's prototype. A mesh light is
  removed when the mesh loses the schema. The light linking scene index reads the links of light
  prims only, so a mesh light lights and shadows everything, and a link it holds is logged.
- **What moya has no term for is logged and left out**: a `diffuse` or `specular` other than 1,
  a `shaping:focus`, a light's filters and a dome's portals.
- **A light read again sets only what changed.** A parameter it no longer gives goes back to its
  fallback, and a link changes the light's `instances` as the instances in its category change.

## A render pass and its session

- **One delegate is one scene and one session.** The session renders on a thread of the
  delegate's, which the first `Execute()` starts. The thread owns the scene while it lives: it
  applies the commits and is the only thread that reads the scene. The thread ends, and the
  session with it, when the delegate is destroyed, before the scene is released.
- **The options' `device` names the device**, `cpu` or `gpu`, as the settings prim's
  `moya:device` sets it, unless the delegate's setting `moya:device` names one. The GPU is the
  one `moya:gpu` names, or else the machine's choice, as
  [Devices.md](Devices.md#choosing-a-device) says. A GPU that does not open renders on the CPU,
  and the render stats say why.
- **A session renders on one device for as long as it lives.** Before each pass the thread
  applies the commits, and a version whose options name another device ends the session. A change
  to `moya:gpu` or to the checkpoint settings ends it too. The next session renders the scene from
  nothing, and ends where a fresh render on its device does.
- **A session that took edits ends where a fresh render does**, on each device, as
  [Interactive.md](Interactive.md#a-render-session) says of a session.
- **`Execute()` returns at once.** It gives the options the pass's framing, binds the pass's
  buffers and starts the thread, and a host calls it again until the pass has converged. A batch
  committed while the thread renders drops the pass in progress, and the next pass applies it.
- **The framing is the options'.** The display window gives the resolution, and the data window
  the crop window, as a share of the display window from its left and its top, so that the film
  is the data window's size. The framing's pixel aspect is the options' `pixelAspect`. A data
  window beyond the display window is cut to it. A pass with no framing renders its viewport
  whole, with square pixels. A framing that changes commits the options and conforms every
  camera to it, and one that does not commits nothing.
- **The pass has converged once the render has ended** with every sample the scene takes, or every
  pixel stopped. A pause or a stop does not converge it. A render that fails converges, so that a
  host stops waiting for it, and logs its reason.
- **The thread runs one pass after another**, and waits once the film holds every sample, until
  an edit, a resume, a change of `moya:interactive` or a buffer bound. A buffer bound while it
  waits is written from the film at once.
- **It pauses, resumes, stops and restarts.** A pause stops the pass in progress before the
  device's next block of work, and a resume samples on from the passes the film holds. A stop
  does the same until a restart, and `Stop(true)` waits for the pass in progress. A restart
  commits the options again, and the new version starts the film again, keeping every structure
  the session built.
- **`percentDone`** is the share of the version's passes the film holds, as a double from 0 to
  100, in the delegate's render stats.
- **`moya:device`** in the render stats names the device the session renders on, and
  **`moya:unopened`** says why the GPU asked for did not open.
- **`moya:built`** in the render stats says what the session's last build rebuilt, as a
  dictionary of `integrate::Built`'s counts, `geometries`, `groups`, `compiled` and
  `madeLights`, and its flags, `tree`, `laidOut`, `madeFilm`, `madeSurfaces` and `madeFilter`.
- **`moya:withoutOsl`** in the render stats names, as an array of strings, each material whose
  OSL the device does not run, as `integrate::Built::withoutOsl` names them. It is absent when
  the last build left out no OSL.

Background: [ADR-0282](../adr/offline/0282-offline-a-hydra-render-pass-runs-a-session-on-its-own-thread.md)

## Render buffers

- **The beauty is written to each buffer bound to `color`**, after every pass, from the film.
- **Every other AOV a pass binds reads a channel**: the channel of its name when a var names one,
  or else one the delegate makes for it. `depth` and `cameraDepth` read the raw depth, `primId`
  the raw instance and `elementId` the raw face. `lpe:` and an expression reads the expression's
  light, and `primvars:` and a primvar's name the primvar, each of the buffer's components. The
  name of any other raw value reads that value. The channels the delegate makes are those of a
  `framebuffer` output, `hydra`, which holds them in the film and is written to no file.
- **An AOV of no channel is left as it was allocated**, and is converged at once. `instanceId` is
  one: moya's instance is the innermost, and no raw value names a placement's index. The AOV is
  logged once.
- **`depth` is clip-space depth**, as Hydra defines it. It is OpenGL's projection of the view
  depth between the clipping distances of the camera the options look through, from 0 at the
  near plane to 1 at the far one. A pixel that meets nothing is 1. `cameraDepth` is the view
  depth itself.
- **The delegate's default descriptors** are four floats for `color`, cleared to zero, a float for
  `depth` cleared to 1, and a 32-bit integer for `primId` and `elementId`, cleared to -1. A raw
  value's are its own floats, and an expression's or a primvar's three floats, each cleared to
  zero. It gives none for any other AOV.
- **A float buffer holds the film's values with no view applied.** It holds the beauty's red,
  green and blue and its alpha, or a channel's values, as many of them as the format has
  components. The beauty is in ACEScg, or in the space `moya:bufferSpace` names. A component the
  channel does not hold is zero. Float16 and Float32 are written.
- **A 32-bit integer buffer holds a channel's values rounded**, as an ID is, and -1 where a value
  is no integer.
- **An 8-bit buffer holds the beauty through the colour configuration's default display and
  view**, as a PNG output does, with its alpha scaled to 0 to 255. An 8-bit buffer of any other
  AOV, or a buffer of any other format, is left as it was allocated.
- **A buffer's first row is the picture's bottom row**, as Hydra's hosts read a buffer. The film's
  top left pixel is the buffer's top left.
- **No buffer is composited over the options' `background`.** The background is an output's, as
  [Output.md](Output.md#a-background) says, and a host composites a buffer itself.
- **`Map()` holds the buffer's lock until `Unmap()`.** The thread writes each buffer under the same
  lock, so a host never reads half a picture, and `Resolve()` does nothing.
- **A buffer the delegate destroys is no longer written.** `DestroyBprim()` waits for a write in
  progress, then removes the buffer from those the thread writes.

## Commands

- **`moya:write` writes the scene's outputs** once the version holds every sample, on the render's
  thread, through the writer a RIB render uses. Its argument `file` names the file the first
  output is written to in place of the scene's own, and `fallback` the file a scene with no output
  writes its beauty to. The pass has not converged until they are written. A render that already
  holds every sample writes them at once, so a host can write a frame whose scene did not change.
  A paused or stopped render writes them once it goes on.
- **`moya:describe` describes the scene** as `scene::describe()` writes it, into the render stats'
  `moya:scene`. The next `Execute()` frames the options, and then describes the scene in place of
  starting the render, so that the description holds the pass's framing. It fails once a pass has
  started the render, since the render's thread alone reads the scene from then on.
- **`moya:hits` writes the scene's hit view** to the EXR file its argument `file` names, as a
  RIB file's `--hits` does, through the device the options name. The next `Execute()` frames the
  options, and then traces the hit view in place of starting the render. It fails once a pass has
  started the render.
- **The render stats' `moya:failure`** says why the render failed, or else why an output
  `moya:write` asked for, or the hit view `moya:hits` asked for, could not be written. A render
  that failed takes no edit and writes nothing, and its pass stays converged, so that a host stops
  waiting for it.

## Settings

- **Settings are compared by value**, as `HdRenderDelegate` compares them, so a setting given its
  value again changes nothing. The settings that changed take effect in the next `Update()`.
- **`moya:interactive`**, true unless a host turns it off, makes coarse pictures first after each
  edit, as [Interactive.md](Interactive.md#pictures-as-a-session-samples) says. Each coarse
  picture fills the colour of the 8-bit buffers of the beauty, and leaves their alpha and the
  float buffers as they were. Pictures then come at least a second apart and are denoised, as
  [Interactive.md](Interactive.md#denoising-while-sampling) says. Once a picture of the version is
  denoised, its colour fills the 8-bit buffers of the beauty, and the passes leave their colour
  until the next edit, so they end on the denoised beauty. A host that renders a batch, where no
  one sees the first pictures, turns it off. The film's bytes are the same either way.
- **`moya:denoise`**, false unless a host turns it on, writes the beauty denoised beside it
  whatever the settings prim says, as the options' `denoise` does.
- **`moya:samples`**, 0 unless a host names a count, is the options' `samples` whatever the
  settings prim says. 0 leaves the options' samples.
- **`moya:bufferSpace`**, empty unless a host names one, is the linear colour space a float
  buffer's beauty is written in, by its Color Interop Forum ID, such as `lin_rec709_scene`, or
  its name in the colour configuration. Empty leaves the beauty in ACEScg. A space the
  configuration cannot reach from ACEScg is logged, and leaves it in ACEScg. A change ends the
  session, and the next renders from nothing.
- **`moya:materialSpace`**, empty unless a host names one, is the colour space of a material's
  colour that names none, as `moya:bufferSpace` names a space. A change reads every material
  again.
- **`moya:device`**, empty unless a host names `cpu` or `gpu`, is the options' `device`
  whatever the settings prim says. Any other name is logged once and leaves the options' device.
- **`moya:gpu`**, empty unless a host names one, is the GPU that renders what asks for the GPU,
  as `device::gpuNamed()` reads it, in place of the machine's choice. A name that is no GPU is
  logged once and left out.
- **`moya:checkpoint`, `moya:checkpointInterval` and `moya:resume`** are the session's
  checkpoint, the least seconds between two writes, and whether the render continues from it, as
  [Integrator.md](Integrator.md#checkpoint-and-resume) says. Only the delegate's first session
  resumes. No checkpoint is written unless a host names one.

## moya.exe as a host

- **moya.exe renders a USD file as a Hydra host of the delegate**, through `moya/Stage.cxx` and
  the host `StageHost` in `moya/StageHost.cxx`. It registers `hdMoya/` beside itself with Plug,
  and makes the delegate through `HdRendererPluginRegistry` with `moya:interactive` off, and
  `moya:denoise` on under `--denoise`. Its render index holds the stage's `UsdImagingSceneIndex`
  under an `HdsiSceneGlobalsSceneIndex`, whose `timeCodesPerSecond` is the stage's, and its one
  render pass binds no buffer. Its `--device`, `--gpu`, `--checkpoint`, `--checkpoint-interval`
  and `--resume` are the delegate's settings `moya:device`, `moya:gpu`, `moya:checkpoint`,
  `moya:checkpointInterval` and `moya:resume`.
- **It chooses the settings prim and the camera** and gives them to the delegate through the scene
  globals, as `activeRenderSettingsPrim` and `primaryCameraPrim`. The settings prim is the one
  `--settings` names, then the one the stage's `renderSettingsPrimPath` names, then the first
  under `/Render`. The camera is the one `--camera` names, then the settings prim's, then the
  stage's only camera. A stage with several cameras and none named fails with their paths.
- **It frames the settings prim's picture.** The display window is the resolution: `--width` and
  `--height`, then the settings prim's at the frame, then the options'. The data window holds the
  pixels whose centres the settings prim's `dataWindowNDC` holds, as UsdRender says, with NDC's y
  turned to fall from the top, and is cut to the display window. A data window that holds no
  pixel fails the render. The pixel aspect is the settings prim's `pixelAspectRatio`. The pass
  state's override window policy is the settings prim's `aspectRatioConformPolicy`, through
  `HdUtils::ToConformWindowPolicy()`. Under `adjustPixelAspectRatio`, the pixel aspect is the one
  that makes the frame the camera's aperture.
- **One delegate renders every frame.** For each, moya.exe moves the stage's time and the scene
  globals' `currentFrame` to the frame, syncs, asks for `moya:write`, and executes the pass until
  it converges. moya writes no file itself and reads no buffer back. Under `--hits` it asks for
  `moya:hits` and executes the pass once, in place of rendering.
- **moya.exe ends without the teardown of its libraries.** Windows ends every other thread before
  it destroys a library's static objects. OpenUSD's can then wait for ever for work that one of
  oneTBB's threads held. Once the render has destroyed what it made and closed its files,
  `endProcess()` in `moya/Ending.cxx` writes out the standard streams and ends the process with its
  exit code. It calls `TerminateProcess` on Windows, since `_Exit` still tears the libraries down
  there, and `_Exit` elsewhere. This holds for every run of moya.exe, whether it succeeds or fails,
  and `moya_bench` ends the same way.
  A Linux build under AddressSanitizer checks for leaks before it ends.

Background: [ADR-0283](../adr/offline/0283-offline-moyaexe-renders-a-usd-stage-through-the-delegate.md)

## Blender

- **The add-on is a Python package, `moya`**, in `moya/hydra/blender/`, that subclasses
  Blender's `HydraRenderEngine`. Blender exports its scene to Hydra and renders it through the
  delegate, for the final render and for the viewport. It names the plugin by its type,
  `v3d::moya::hydra::RendererPlugin`, and registers the directory `hdMoya/` beside it with
  Blender's Plug when Blender registers the add-on.
- **It gives moya's settings through `get_render_settings`.** The scene's `moya` settings are
  the device, the samples and the denoise, which the add-on's panel shows. It gives `moya:device`
  and `moya:interactive`, on in the viewport. The final render adds `moya:samples` and
  `moya:denoise`. Both name Blender's working space, which Blender reads its pictures in, as
  `moya:bufferSpace` and `moya:materialSpace`.
- **It registers moya's channels as Blender's passes.** Combined reads `color`, Depth
  `cameraDepth`, Normal `normal`, Position `position`, UV `st` and Vector `motion`, each the
  setting `aovToken:` and the pass's name. Hydra's `depth` is clip-space depth, where Blender's
  Depth pass is the distance along the view.
- **An armature is bent by the export the scene names.** Blender's Hydra export bends the mesh and
  gives the delegate its points and normals. Its USD export writes a `SkelRoot`, and Blender's
  OpenUSD bends the mesh. Such a mesh has smooth normals, as
  [Skins and blend shapes](#skins-and-blend-shapes) says.
- **Either export method renders the same picture** of a scene with no armature. Blender's Hydra
  export gives materials through Hydra's legacy scene delegate, with each colour in Blender's
  working space and naming none. Its USD export writes a stage whose root names the space.
  MaterialX's export is off, since its networks render other than the stage Blender's USD export
  writes.
- **A cut-out figure of a stage renders without its marks.** Blender's USD import keeps no constant
  primvar in moya's namespace and no MaterialX network, so neither export method gives them to the
  delegate. The parts are then in order only by the gap the stage has between them, and only from in
  front of the figure. A part of any blend mode is a normal one, as its preview material says.
- **The add-on's module is hdMoya built a second time**, `hdMoya_blender`, from the delegate's
  own sources. `moya/hydra/Blender.cmake` builds it when `V3D_BLENDER_LIBRARIES` names a checkout
  of Blender's prebuilt libraries for Windows, at the tag of the release the add-on is for. It
  compiles against Blender's OpenUSD, which is one library, `usd_ms`, in a namespace of Blender's
  own, and against Blender's TBB and Python, which OpenUSD's headers include. The sources name
  OpenUSD's namespace through its macros alone, so they build against either OpenUSD. It is built
  only in Release, since Blender's libraries are.
- **The module force-includes `blender/Windows.h`.** Blender's TBB includes `windows.h`, whose
  `near` and `far` macros break moya's headers, and whose `interface` breaks OpenUSD's token
  lists. The header includes it lean and takes `near` and `far` away.
- **Each library the module loads is the one it was built against.** Blender's process has already
  loaded a library of the same name as some of those moya loads: `tbb12`, `MaterialXCore`,
  `MaterialXFormat`, `openvdb`, `OpenImageIO`, `OpenImageIO_Util` and OIDN's three. Windows gives a
  library that asks for a name already loaded the library loaded, wherever it lies, unless a
  manifest redirects the name. The module's manifest names a private assembly, `hdMoya.shared`, a
  directory beside the module that holds every library the module loads but `tbb12` and Blender's
  own. A manifest redirects only the libraries its own module loads, so each library of the
  assembly is given the module's manifest too, and the libraries it loads come from the assembly
  as well. `tbb12` is Blender's: OpenUSD's headers compile TBB's code into the module, which
  shares it with `usd_ms`, and Blender's `tbb12` exports every function the tree's libraries
  import from theirs.
- **A buffer of no bytes still takes one.** Blender's process replaces the C runtime's allocator
  with TBB's, which gives no memory for an aligned request of none, so the CPU device's buffer
  asks for at least one byte.
- **`moya_blender` makes the add-on** in `blender/addons/moya/` under the build's `moya/hydra/`:
  `__init__.py`, and `hdMoya/` with the module, its `plugInfo.json`, the CPU's libraries,
  MaterialX's libraries and `hdMoya.shared`. `moya_blender.zip` is the same package, which
  Blender's add-on preferences install. Blender loads the add-on in place when
  `BLENDER_USER_SCRIPTS` names `blender/`.

Background: [ADR-0280](../adr/offline/0280-offline-the-hydra-delegate-is-built-for-the-tree-and-blender.md)

## Testing

- **The delegate's suite, `v3dtest_moya_hydra`, is a Hydra host.** It registers `hdMoya/` beside
  itself with Plug, and makes the delegate through `HdRendererPluginRegistry`. It drives a render
  index over an in-memory stage's scene index with a render pass, as an application with no
  `hdx` tasks does. It calls `ApplyPendingUpdates()` on the stage's scene index, `Sync()` on the
  pass, then `SyncAll()`, then `Execute()`, until the pass converges.
- **A case goes in the file for what the delegate reads.** The files are in `moya/hydra/tests/`.
  `CamerasTest.cxx` holds cameras, the pass's framing and the options a settings prim gives.
  `GeometryTest.cxx` holds meshes, curves, points, implicit surfaces and instancers.
  `MotionTest.cxx` holds what is sampled over the shutter, and `FiguresTest.cxx` how the parts of a
  cut-out figure are. `MaterialsTest.cxx` holds material networks, a referenced `.mtlx` document and
  `moya:materialSpace`. `LightsTest.cxx` holds lights and their links, and `VolumesTest.cxx` volumes
  and their fields. `SettingsTest.cxx` holds render products, vars, bound AOVs and the settings that
  change the beauty. `EditsTest.cxx` holds edits made while rendering and the device setting.
  `PluginTest.cxx` holds finding the plugin, its exports and the delegate's lifetime. `Hosted.h`
  holds the host the cases drive and the readers of a description.
- **A described case renders nothing.** It syncs, asks for `moya:describe`, and executes the pass
  once. It compares the objects of the description with the ones it expects. The described cases
  cover each prim type the walk reads. They describe cameras, settings prims with their products
  and vars, meshes, subdivision surfaces, curves, points and each implicit surface. They describe
  point instancers and native instances, MaterialX and UsdPreviewSurface networks, each UsdLux
  light, mesh lights and volumes. They cover the `moya:` settings, light inputs and primvars that
  set a parameter, and ones that set none. They edit, remove and make again each kind of prim, and
  check that a prim read again sets only what changed. They sample transforms, points, widths,
  instances and cameras over the shutter, by the stage's time samples and by velocities.
- **A skinned case holds the delegate to OpenUSD's own skinning.** `SkinsTest.cxx` opens a stage
  twice and bakes the second with `UsdSkelBakeSkinning`. The points of the two descriptions agree
  at each time of the shutter, and so do the two pictures, for a skin, a blend shape and both.
  Others hold an instanced character, normals found from bent points, and an animation edited while
  it renders. `data/skinned.usda` is a column an armature bends, as Blender's USD exporter writes
  it, and `make_skinned_scene.py` makes it in Blender. A build that names Blender and builds the
  add-on renders the same scene, `data/skinned.blend`, in Blender, and holds the picture to the
  stage's.
- **The editor's suite renders a figure through both of its exports.** `FigureStageTest.cxx` in
  `vertical3d/tests/render/` holds moya.exe's picture of the USD export to its picture of the RIB
  export, with the shutter open. The figure has a soft edge, a clip, each blend mode and a part two
  joints weight. In one case it also turns out of its plane, and is seen from behind.
- **A rendered case checks what a description cannot.** One renders a mesh that fills the
  camera's view, and checks that it covers every pixel. Another renders a cylinder whose top fills
  the view, which only the disk its group places can cover. Others render a wall lit by a material
  that emits, until its binding is taken away, and a wall a distant light lights, until the
  light's link holds nothing. One binds a buffer of each AOV the delegate fills, and `instanceId`,
  and reads each back. One renders interactively and as a batch into an 8-bit buffer, whose colour
  differs once the interactive render denoises it. One edits a lit wall on each device, checks
  after each edit what `moya:built` says was rebuilt, and ends on the floats of a fresh
  delegate's render of the edited stage. Others move the render to the GPU through `moya:device`,
  make an edit that moves nothing, and write the beauty in the space `moya:bufferSpace` names.
- **Blender renders a scene through the add-on**, in `v3dtest_moya`'s case
  `moya_blender_renders_a_scene_as_moya_renders_its_export_test`, which a build that names
  Blender's executable in `V3D_BLENDER` and builds the add-on compiles. Blender renders
  `data/blender/scene.blend` in the background with the add-on, by its Hydra export. moya.exe
  renders `data/blender/scene.usda`, the same scene as Blender's USD exporter writes it, with a
  checkpoint, which holds each pixel's error. Blender's picture, in its working space, is taken
  into ACEScg, and lies within the bounds `References.h` holds a stage's render to. The two draw
  the same samples. `make_blender_scene.py` makes both files in Blender.
- **moya's command line cases render stages through moya.exe**, in `v3dtest_moya`. They render an
  empty stage, a stage that cannot be opened, and each choice of the settings prim and the camera.
  They render a range of frames, and the settings prim's framing. They hold a mesh a blend shape
  bends to the hard edges it was given, and moya to the user's own value of the variable that keeps
  them. One case describes a USD camera and a RIB file of the same camera, and holds their `camera`
  objects' parameters to each other. Another holds a USD mesh and subdivision surface to a RIB
  file's `PointsPolygons` and `SubdivisionMesh`, which an `identifier` attribute names by the
  prim's path. It holds their instances to each other too, but for the RIB file's default material.
  A third holds USD curves with normals, points and a sphere to a RIB file's `Curves`, `Points` and
  `Sphere`. A fourth holds a USD point instancer's instances and its prototype's sphere to a RIB
  file's `ObjectInstance`s and the `Sphere` of its `ObjectBegin`. A fifth holds a USD material of
  an image that feeds OpenPBR's base colour to a RIB file's `Pattern` and `Bxdf`, whose handles are
  the shader prims' paths. A sixth holds a USD rect light linked to one of two meshes to a RIB
  file's `PxrRectLight`, which `Illuminate` turns off for the other. A seventh holds a USD volume
  of two OpenVDB fields to a RIB file's `Volume` of the same grids, its fields and its instance. An
  eighth holds a USD quad under a moving Xform and a deforming USD quad to a RIB file's motion
  blocks of a `Translate` and of a `Polygon`. A ninth holds a USD product of raw values with their
  filters, of light path expressions and of a Cryptomatte layer to a RIB file's `DisplayChannel`s,
  `Display` and `PxrCryptomatte`, their channels and outputs. A tenth renders a stage with
  `--denoise`, and finds the denoised beauty in the file. Others render a stage on the device
  `--device`, the settings prim and `--gpu` ask for. They resume a stage from its checkpoint to the
  same picture, fail on a checkpoint that cannot be read, and write a stage's hit view. One has
  OpenUSD trace the program, and finds none of the report that OpenUSD's teardown prints.
- **The reference scenes are written in USD too**, as `<scene>.usda` beside each `.rib` file in
  `moya/tests/data/<group>/`, and a case for each group of scenes in `moya/tests/stages` holds each
  to its RIB file. moya.exe describes both, and the two descriptions agree but for the differences
  each case lists with its reason. A case maps each prim's path to the name the RIB client gives the
  same object, or the object of a kind, as `meshLight "/glow"`, where a mesh light shares its mesh's
  path. A stage of a path scene renders through moya.exe, and its picture lies within the bounds
  `References.h` holds a RIB render to. The bound is taken against the RIB file's render on the CPU,
  which draws the same samples. It draws them only while the stage makes its instances in the RIB
  file's order. Whether a ray keeps a hit on a translucent surface is hashed from the place among
  the world's instances of the instance it met. Hydra makes prims in the order of their paths, so a
  stage names a translucent prim's path to sort where RIB makes the object. A stage of a compositing
  scene writes its products through moya.exe in floats, and the case reads them back channel by
  channel, with each Cryptomatte manifest and each pixel's deep samples. They lie within the bounds
  a compositing render is held to its committed one. The raw `instance` is an instance's index among
  every object its scene made, and Hydra makes them in an order of its own. The case holds that the
  stage's indices map one to one onto the RIB render's. A Cryptomatte ID hashes its object's name,
  so the case names each ID as the RIB file names its object, and puts a pixel's ranks in moya's
  order again. Every reference scene is written: the compositing, materials, paths, raytrace,
  reference and volume scenes, the specification's cube and the textured quad.
- **A stage says what a RIB file says in USD's terms.** An RI surface is a shader whose `info:id`
  is moya's MaterialX definition of it, as `ND_ri_matte_surfaceshader`. RI's default surface,
  `defaultsurface`, has no definition of its own and is `matte`. RI's point light is a sphere
  light of no radius, normalized, at four times RI's intensity, and its spot light the same with
  a cone. A RIB `Illuminate` is a light's `lightLink` collection, and a `PxrMeshLight` or an
  `AreaLightSource` a mesh with `MeshLightAPI`. The camera carries a mirror in z, since RI's
  camera looks down +z in a world of RIB's handedness. A RenderMan light is mirrored through its
  origin, and a RenderMan dome turned to put its pole on +z, as the RIB client turns them onto
  UsdLux. A distant light sets its `angle` to 0, since RI's has none, and its `intensity` to RI's,
  since UsdLux's default is 50000. RI's ambient light is a dome with `shadow:enable` off and
  `inputs:moya:camera` of 0, since it casts no shadow and the camera does not see it. An
  orthographic camera's aperture is in tenths of a unit, so RIB's screen times 10. RIB's
  `Shutter` is the camera's `shutter:open` and `shutter:close`, and a transformation in a
  `MotionBegin` block is a transform op with a time sample at each of the block's times. RIB's
  `DepthOfField` is the camera's `fStop`, its `focalLength` in tenths of a unit, and its
  `focusDistance`. RIB's varying `N` is a mesh's `normals` of `varying` interpolation. RIB's
  `PixelSamples` is the settings prim's `moya:samples`, their product, whose fallback of 4 is
  RIB's 2 by 2. RIB's `Imager "background"`, `PixelFilter` and `Option "searchpath" "shader"`
  are the settings prim's `moya:background`, `moya:filter` and `moya:filterWidth`, and
  `moya:shaderSearchPath`. A shader that names the definition of an RI surface from a document
  on that path, as `ND_ri_checked_surfaceshader`, reads the document as RIB's `Surface` does. A
  texture an RI surface names is an `asset` input, which USD resolves against its layer, where
  RIB searches `Option "searchpath" "texture"` for it. A `Bxdf` that names a VDF is a material's
  `volume` terminal of an `ND_volume` node that its VDF feeds, as the RIB client makes it. A
  material of a MaterialX document is its network written out as shader prims, though a stage can
  also reference the document, as [Materials](#materials) says. RIB's
  `Attribute "shade" "intersectpriority"` is `primvars:moya:priority`, and RIB's curves of no
  `"profile"`, which are ribbons that face the ray, say `primvars:moya:profile` of `flat`. RIB's
  `Display` is a render product of its file, and each `DisplayChannel` a render var. A
  `PxrCryptomatte` sample filter is a product of a var of `crypto_object` or `crypto_material`, and
  a `deepexr` display a product of the type `deepRaster`. RIB's `Option "moya" "denoise"` is the
  settings prim's `moya:denoise`. A light's `lightGroup` is a string `lightGroup` attribute.
- **What the two descriptions say alike is not a difference.** A field of view is a screen at
  90 degrees, and an RI surface its definition. An RI surface's `Cs` and `Os` of 1, which RIB's
  graphics state always gives, are left out of both, since an unset input renders as 1. A
  camera's focal length and distance, under an infinite f-stop, and the `doubleSided` of an
  instance that is no mesh, are left out of both, since OpenUSD's scene index gives
  `doubleSided` to a mesh alone.
- **A case fills a buffer with a value no render writes** before it renders, so that what it reads
  back is what the render wrote.
- **`moya_bench` times the delegate**, as a Hydra host of it over the benchmark's scenes written
  as USD stages, as [Traversal.md](Traversal.md#speed) describes. It gives the delegate's sync of
  each stage, and the time from an edit made through USD to the delegate's first picture, beside a
  render session's. `moya/bench/Baseline.md` holds the figures. Its short pass, in `v3dtest_moya`,
  checks that each edit to the painted room's stage rebuilds what the same edit rebuilds in a
  session.
