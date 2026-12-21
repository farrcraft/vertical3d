# Interchange

`api/interchange` (`v3dlib_interchange`, namespace `v3d::interchange`) reads a scene from a file
another tool wrote, holds it in terms of no format, and writes one for another tool to read. It
reads and writes glTF.
`v3dlib_interchange_usd`, in `api/interchange/usd`, reads USD into the same scene and writes
it, and is the one library that links OpenUSD. The editor imports and exports through both. A
game that only draws a model loads glTF through [asset_media](Models.md#loading-gltf) instead, which
merges a file into one `model::Model`.

The library also owns cgltf's implementation, which is compiled once for every program, and
opens every glTF file the api reads. `interchange::GltfFile`
([api/interchange/GltfFile.h](../../api/interchange/GltfFile.h)) reads a file and the buffers
it names through `asset::readFile`, and checks every accessor against its buffer before
anything reads one. Its failure gives the same reasons as a scene's, below. `asset_media`'s model
loader opens its files through it.

Background: [ADR-0123](../adr/scene/0123-interchange-file-readers-fill-a-neutral-scene.md)

## The scene

`interchange::Scene` ([api/interchange/Scene.h](../../api/interchange/Scene.h)) holds six
lists and a timeline. Up is +y, and every length is in metres. A reader fills one, and the
editor fills one to export. Each list holds one kind of record, and each kind has a header of
its own beside `Scene.h`, named after it, such as `Node.h` and `Mesh.h`.

- **Nodes.** Each has a name, a parent, a placement and up to one mesh, one camera, one light and
  one set of curves, each by its index in the scene. A node with none of them only groups its
  children.
  - The placement is a `type::Transform` in the parent's space, or the scene's when the node has
    no parent.
  - `order` is the order the node's rotation turns about its axes, one of the six from `XYZ`,
    which turns about x first, then y, then z. A format that turns by a quaternion or a matrix
    gives none, and the node is `XYZ`. The placement's rotation is the same whatever the order.
  - A parent always comes before its children in the list, so a walk in order meets every parent
    first.
  - `visible` and `renders` say whether the node is seen at all and whether a render draws it.
    Both are true unless the file says otherwise. A node that is not seen is not rendered either,
    and one that is seen and not rendered is a guide or a stand-in. Each is the node's own value:
    what a node hides, it hides beneath it too, and a node beneath it keeps its own.
- **Meshes.** A list of points, a count of corners for each face, and every face's corners as
  indices into the points, one face after another. A face runs counter-clockwise seen from
  outside. `triangulated` says that the format stores only triangles, so a quad the author made
  arrives cut in two. `brep::build::mesh()` with `joinTriangles` puts such quads back together.
  A mesh also holds what the file gives its parts:
  - **Attributes.** `normals`, a list of UV sets in `uvs` and a list of colours in `colors`.
    Each is an `Attribute` with the file's name for it, a domain and one value for each part of
    the domain. The domain is the whole mesh, each face in order, each point, or each corner,
    which is one entry of the indices. A reader leaves out, with a note, an attribute that does
    not hold one value for each part.
  - **Normals** point out of the surface, as the file gives them. A mesh without them is lit
    flat.
  - **A UV** has v running up from the bottom left. The first UV set is the one the format
    makes primary: glTF's `TEXCOORD_0` and USD's `st`.
  - **A colour** is linear red, green, blue and alpha. The first is glTF's `COLOR_0` or USD's
    `displayColor`.
  - **Others.** `others` holds every other attribute, each an `AnyAttribute`: an `Attribute` of
    flags, whole numbers, or one to four floats on each part. Each has a name no other of them
    has.
  - **Creases.** `creases` holds each creased edge as the two points it runs between, and
    `pointCreases` each creased point. A sharpness runs from 0 to 10, and 10 is infinitely
    sharp.
- **Cameras.** A camera looks along its node's -z axis, with +y up.
  - A perspective camera gives its full angle of view from the bottom of the picture to the top
    (`yfov`), in radians, and its aspect when the file states one.
  - An orthographic camera gives half the width and half the height it sees (`magnification`).
  - Both give their near and far clipping distances, in that order, as `clipping`. The far one is
    zero when there is no far plane.
- **Lights.** A point, distant or spot light, with a colour and an intensity. The intensity is
  in watts per steradian for a point or spot light and watts per square metre for a distant
  one. A distant or spot light shines along its node's -z axis. A spot light gives two half
  angles: `outerCone`, where its light ends, and `innerCone`, where it starts to fade toward
  that edge.
- **Curves.** `curve::Curve` values in the node's space, each of any type, and one width for
  all of them in the node's units. The width is zero when the file does not give one.
  [Curves.md](Curves.md) describes the types.
- **Channels.** The keyed values of one part of one node: its translation, rotation or scale,
  its camera's `Yfov`, `Magnification` or `Clipping`, or its light's `Colour`, `Intensity` or
  `Cone`.
  - Times are in seconds, rising.
  - A value is a `vec4` for every part, which uses as many numbers as the part has, from x. A
    translation, a scale or a colour is x, y and z, and a rotation a quaternion's x, y, z and w.
    A magnification, a clipping and a cone are two numbers in the order the camera or light
    holds them, and a yfov or an intensity one.
  - Interpolation is step, linear or cubic spline. A linear rotation turns the short way. A cubic
    spline key also has a tangent on each side, in value per second. It runs to the next key as
    the cubic Hermite curve of its out tangent and the next key's in tangent.
- **The timeline.** `timeline` holds the frames a second the keys were set on, and the times of
  the first and last frame in seconds. The rate is zero when the file does not say, as glTF does
  not.

Both readers give a scene in metres. `interchange::rescale(scene, factor)` in `Rescale.h`
multiplies every length by a factor, so a caller that measures in another unit can scale the
scene into it, and the editor scales a scene the other way to export it. The lengths are mesh
points, node positions, the keys and tangents of a translation, a magnification or a clipping,
curve points, handles and widths, and a camera's clipping planes and orthographic extent.
Rotations, scales, angles, a NURBS curve's weights and knots, and a light's power are kept.

## Reading glTF

`interchange::readGltf(path)` ([api/interchange/Gltf.h](../../api/interchange/Gltf.h)) reads a
`.gltf` or `.glb` file. It returns an `interchange::Read`, a `std::expected` of an
`Imported`:

- `scene` holds the scene.
- `notes` lists, a line each, what the file held that the scene cannot describe.

A file that cannot be read, parsed or validated is a `type::Failure` instead. Its reason names
the file and says which: it could not be read, it is not glTF, it is not valid JSON, it is glTF
1.0, or it is not valid glTF.

What it reads:

- **Which nodes.** The scene the file names as its default, or its first scene, or every root
  node when the file has no scene.
- **Placement.** A node's translation, rotation and scale. A node placed by a matrix is placed
  by that matrix taken apart: the last column is the translation, the length of each other
  column is a scale, and what is left is the rotation. A matrix that mirrors puts the mirror in
  its x scale.
- **Meshes.** All of a mesh's primitives join into one mesh of triangles. Strips and fans are cut
  into triangles, and a primitive with no indices takes its points in order. A mesh that two
  nodes use is read once, and both nodes name it.
- **Mesh attributes.** `NORMAL`, every `TEXCOORD_n` and every `COLOR_n`, each on the points
  and named as the file names it. v is turned to run up from the bottom, and a colour without
  alpha is opaque. An attribute whose name starts with an underscore, such as `_WEIGHT`, is one
  of the mesh's others: floats of the accessor's width, named without the underscore. glTF has
  no creases.
- **Visibility.** A node `KHR_node_visibility` makes invisible is neither seen nor rendered.
- **Cameras and lights.** Lights come from `KHR_lights_punctual`. A directional light is a
  distant one. glTF gives a light in candela or lux, which the reader divides by 683 lumens per
  watt.
- **Animation.** Every channel of every animation that moves, turns or scales a read node. A
  file whose animations each move one node, as Blender writes one, plays as one scene.
- **Keyed lenses and lights.** A channel through `KHR_animation_pointer` that keys a camera's
  `yfov`, `xmag`, `ymag`, `znear` or `zfar`, or a light's `color`, `intensity` or spot cone
  angles, is a channel of every node that holds the camera or light. `xmag` and `ymag` join
  into one `Magnification` channel, `znear` and `zfar` into one `Clipping` channel and the two
  cone angles into one `Cone` channel. A number of the pair that no pointer keys holds its value
  at rest. A pointer to a node's translation, rotation or scale is read as the node's own
  channel would be.

Left out, each with a note:

- a primitive of points or lines, or one with no positions
- a skin, whose mesh is read at rest, and morph targets and their keyed weights
- a mesh's materials and tangents, and an attribute of its own that holds matrices
- an attribute that some of a mesh's primitives have and others do not
- a second channel for a part of a node that an earlier channel already keys, and the second of
  a pair of numbers keyed at other times than the first
- a pointer to anything else, and one whose keys do not each have a value

```cpp
const v3d::interchange::Read read = v3d::interchange::readGltf("scene.glb");
if (!read) {
    return v3d::type::fail(read.error().reason);
}
for (const std::string& note : read->notes) {
    logger_->get()->warn("{}", note);
}
```

## Writing glTF

`interchange::writeGltf(scene, path)` ([api/interchange/Gltf.h](../../api/interchange/Gltf.h))
writes a scene as glTF 2.0, the reverse of `readGltf()`, so the file reads back as the scene it
was written from within what glTF holds. The path's extension chooses the form: a `.glb` holds
its buffer, and a `.gltf` names a `.bin` of the same name beside it. It returns a
`std::expected` of the notes, one line for each thing the scene held that glTF cannot, or a
`type::Failure` when the extension is neither, or a file cannot be written. The scene is in
metres, as glTF is, so a caller scales it first, as the editor's export does.

What it writes:

- **Nodes.** Every node, with its name, its parent, its placement as a translation, a quaternion
  and a scale, and its mesh, camera and light. A node that is not seen is hidden by
  `KHR_node_visibility`. The rotation order is not written, so a node reads back as `XYZ`, with
  the same rotation.
- **Meshes.** Each face is cut into triangles by `brep::triangulatePolygon()`, which clips ears
  in the face's plane, and keeps its winding. Each different set of a point and its corner's
  values is one glTF point. A mesh shared by several nodes is written once.
- **Mesh attributes.** Normals are always written, and a mesh without them is given each face's
  own. Each UV set is a `TEXCOORD_n` with v turned to run down from the top. Each colour is a
  `COLOR_n` of four floats. Each of the others is written as floats, under its name with an
  underscore before it, and a flag is 0 or 1.
- **Cameras.** A perspective camera's `yfov`, its `aspectRatio` when it has one, and `znear`,
  with `zfar` when it has a far plane. An orthographic camera's `xmag`, `ymag`, `znear` and
  `zfar`.
- **Lights.** `KHR_lights_punctual`, with a point or spot light's power times 683 lumens per
  watt as candela, and a distant light's as lux.
- **Animation.** One animation holds every channel, each with its keys and its interpolation. A
  channel on a camera's lens or a light's emission is written through `KHR_animation_pointer`,
  one channel for each property it keys. `Magnification` is `xmag` and `ymag`, `Clipping` is
  `znear` and `zfar`, and `Cone` is the outer and inner cone angles.

Left out, each with a note:

- creases, which glTF cannot hold
- curves
- that a node is seen and not rendered, which is written as rendered
- a flag or a whole number, which is written as floats
- a mesh whose faces do not match its points, or that has no face of three corners
- an attribute that does not hold one value for each part
- keys on a camera or light the node does not have, or on a property its camera or light does
  not hold, such as the extent of a perspective camera
- keys that do not each have a value

The files the tests write are checked by the Khronos glTF validator, as
[Testing.md](../contributing/Testing.md) describes.

```cpp
const auto written = v3d::interchange::writeGltf(scene, "robot.glb");
if (!written) {
    return v3d::type::fail(written.error().reason);
}
for (const std::string& note : *written) {
    logger_->get()->warn("{}", note);
}
```

Background: [ADR-0295](../adr/scene/0295-interchange-the-gltf-writer-is-the-reader-reversed.md)

## Reading USD

`interchange::usd::read(path)` ([api/interchange/usd/Usd.h](../../api/interchange/usd/Usd.h)) opens
a `.usd`, `.usda`, `.usdc` or `.usdz` stage, and returns an `interchange::Read` as `readGltf()`
does. A stage OpenUSD cannot open is a failure whose reason names the file and carries the errors
OpenUSD posted while opening it. What OpenUSD throws is caught there and becomes the reason too.

What it reads:

- **Which prims.** Every prim that can be placed, and every `Scope`, which groups without
  placing. A prim that cannot be placed, such as a material or a shader, is left out with
  everything beneath it. A material left out is noted.
- **The root an exporter adds.** A root that places nothing and whose `customData` marks it
  `Blender:generated` is the exporter's own, and is left out, so its children are the roots.
  Blender marks its root so, and so does `write()`.
- **The surface the writer adds.** A `Scope` whose `customData` marks it
  `vertical3d:surface` holds the one surface `write()` binds to every mesh. It is left out
  with everything beneath it, and is not noted.
- **Data in a prim of its own.** A `Mesh`, camera, light or curves prim is part of its parent's
  node when it places nothing and is shown, and its parent is an `Xform` that carries nothing
  else. It must also be its parent's only child, as Blender writes an object's data, or be
  marked `vertical3d:holdsParent` in its `customData`, as `write()` marks one.
- **Instances.** An instance whose prototype holds one such prim carries it, and every instance
  of a prototype shares its one mesh. Other instanced prims are read as copies.
- **Up and units.** The scene is y up and in metres. A stage in another unit has every length
  scaled into metres, as `rescale()` scales them. A z up stage is turned at its top. A still
  prim at the top takes the turn into its own placement. A keyed one goes beneath a group named
  `stage` that holds the turn, so its keys keep their meaning.
- **The timeline.** The stage's time codes per second are the rate, and its start and end codes
  the start and end, when the stage gives them.
- **Placement.** A prim's local transform at the stage's start time, taken apart as a matrix
  is, with the order of its rotate operation. A keyed placement is sampled at every time the
  stage keys it, as linear keys of its translation, its rotation and its scale. A part that
  keeps one value is not keyed. Times are in seconds, by the stage's time codes per second.
- **Visibility and purpose.** A prim whose `visibility` is `invisible` at the start time is
  neither seen nor rendered. A prim whose `purpose` is `guide` or `proxy` is seen and not
  rendered.
- **Meshes.** Polygons as the file gives them, so `triangulated` is false. A left handed mesh
  has each face turned round, and the values on its corners with it.
- **Mesh attributes.** Normals from the `normals` primvar where it is authored and the
  `normals` attribute otherwise. Every `texCoord2f` primvar is a UV set, and every `color3f` or
  `color4f` primvar a colour, a `color3f` one opaque. An indexed primvar is read with its
  indices applied. A primvar's interpolation gives its domain: `constant` the whole mesh,
  `uniform` the faces, `vertex` and `varying` the points, and `faceVarying` the corners. `st`
  and `displayColor` come first, and the other sets follow by name. `displayOpacity` is the
  alpha of `displayColor`. A primvar of flags, whole numbers, or one to four floats is one of
  the mesh's others.
- **Creases.** `creaseIndices`, `creaseLengths` and `creaseSharpnesses`, with one sharpness for
  each crease or one for each edge along them, and `cornerIndices` and `cornerSharpnesses`. A
  sharpness above 10 is read as 10.
- **Cameras.** The lens at the start time. Apertures are in tenths of the stage's unit. A far
  plane infinitely far away is none. A keyed lens is sampled at every time the stage keys it, as
  keys of the angle of view or the extent and of the clipping.
- **Lights.** A `SphereLight` is a point light, or a spot light when it is shaped to a cone
  narrower than a quarter turn. Its outer angle is the cone's angle, and its inner angle is that
  less the cone's softness. A `DistantLight` is a distant light. The power is worked out as
  Blender writes and reads it. A sphere light gives intensity times two to its exposure times pi
  watts when it is normalized or has no radius, and that times its surface area otherwise,
  spread over a sphere of directions. A distant light's intensity is watts per square metre. A
  keyed light is sampled at every time the stage keys it, as keys of its colour, intensity and
  cone.
- **Curves.** A `BasisCurves` or `NurbsCurves` prim gives its curves at the start time, at the
  mean of its widths. Each is converted to the type that is the same curve:

  | USD | Curve |
  |---|---|
  | `linear` | Poly, closed when periodic |
  | `bezier` | Bezier, every third point on the curve and the two between its handles, all free |
  | `catmullRom`, periodic | Catmull-Rom, closed |
  | `catmullRom`, not periodic | Bezier, from the second point to the second to last, each segment's handles a sixth of the way between its neighbours |
  | `bspline`, periodic | NURBS, cubic, closed |
  | `bspline`, not periodic | NURBS, cubic, over evenly spaced knots |
  | `NurbsCurves` | NURBS, with each curve's order, run of the knots and weights |

  A pinned curve gains each end point reflected through its neighbour beyond its end, so it
  starts and ends on them.

Left out, each with a note:

- a light of any other kind, whose prim becomes a node that only groups
- a mesh's keyed points, which are read at rest
- a mesh's subdivision scheme, other than `none`, which is read as its polygons. A mesh that
  names none is subdivided by `catmullClark`, as USD has it
- a mesh's holes, which are read as faces
- a primvar of any other type, one with more than one value for each part, and one whose values
  do not match its parts
- a `displayOpacity` with no `displayColor` it fits
- creases or corners whose sharpnesses do not match them, or that name a point the mesh does
  not have
- curves of a `hermite` basis, whose prim becomes a node that only groups
- a curve whose count or knots make no curve, such as a Bezier curve of five points
- curves' keyed points, which are read at rest
- a prim's choice to discard its parent's placement, which is placed beneath its parent anyway
- a material, with its shaders, since the scene holds no materials

## Writing USD

`interchange::usd::write(scene, path, metresPerUnit)`
([api/interchange/usd/Usd.h](../../api/interchange/usd/Usd.h)) writes a scene as a USD stage,
the reverse of `read()`, so the stage reads back as the scene it was written from within what
USD holds. The extension chooses the form: `.usda` is text, `.usdc` and `.usd` are binary, and
`.usdz` is a package holding a `.usdc`. It returns a `std::expected` of the notes, or a
`type::Failure` when the extension is none of these, the unit is not above zero, or OpenUSD
cannot write the file.

What it writes:

- **The stage.** Y up, with `metersPerUnit` the unit given, and every length scaled into it. The
  time codes per second are the timeline's rate, a code is a frame, and the start and end codes
  are the timeline's first and last frames. A scene with no rate is written at 24 frames a
  second over the time its keys span, with a note.
- **Nodes.** Every node is a prim beneath one root `Xform`, `root`, which is the default prim
  and is marked `Blender:generated` in its `customData`. `read()` and Blender's importer both
  leave it out. A name USD refuses has each character it refuses written as an underscore, and
  siblings of the same name gain `_1`, `_2` and so on. A node is placed by a translate, the
  rotate of its order and a scale, so the order reads back. A node that is not seen is
  `invisible`, and one seen and not rendered has the `guide` purpose.
- **Where the data goes.** A node's prim is its mesh, camera, light or curves where it can be.
  It cannot be when the mesh or curves are a gprim with children, which USD's validators refuse,
  or when the mesh is shared. That data goes in a child prim marked `vertical3d:holdsParent`,
  which `read()` takes as part of its parent. A node with nothing of its own is an `Xform`.
- **Shared meshes.** A mesh more than one node holds is written once, beneath the abstract prim
  `Prototypes`, as a `Mesh` within an `Xform`. Each node that holds it has a marked child that
  is an instanceable reference to it, so the stage shares it as instancing and `read()` gives it
  back as one mesh. Blender imports each as an instance of one collection.
- **Meshes.** Polygons wound counter-clockwise, which is USD's `rightHanded`, with
  `subdivisionScheme` `none` and an `extent`. Normals are the `normals` attribute, at
  `vertex` interpolation where every corner of a point agrees. The first UV set is `st`, and
  the first colour `displayColor`, with `displayOpacity` where any colour is not opaque. The
  other sets and every other attribute are primvars of their own names. An attribute on the
  corners is indexed, so each different value is stored once. Creases on edges are
  `creaseIndices`, `creaseLengths` and `creaseSharpnesses`, and creases on points are corners.
- **The surface.** The scene holds no materials, so every mesh is drawn with one matte, as the
  editor draws it and the RIB export shades it. The `Material` `Surface` is in the `Scope`
  `root/_materials`, where Blender writes its materials, and is bound to `root`, so every mesh
  and instance takes it. Its `UsdPreviewSurface` is diffuse only: the specular workflow with
  no specular colour, and a roughness of 1. Its diffuse colour is read from `displayColor` by a
  `UsdPrimvarReader_float3` that falls back to white. The scope is marked
  `vertical3d:surface` in its `customData`, which `read()` leaves out.
- **Cameras.** A perspective camera's angle of view is its focal length over a vertical aperture
  of 24 tenths of a unit, with a horizontal aperture from its aspect ratio. An orthographic
  camera's extent is its apertures. A camera with no far plane has one infinitely far away.
- **Lights.** A point light is a `SphereLight` of no radius, treated as a point, whose intensity
  is four times its watts per steradian. A spot light adds `ShapingAPI`, with its outer angle as
  the cone's angle and the softness from its inner angle. A distant light is a `DistantLight`
  of no angle, whose intensity is its watts per square metre. UsdLux's default angle of 0.53
  degrees would make the intensity a radiance over that cone, which lights almost nothing.
- **Curves.** A `BasisCurves` prim for each form the node's curves take: `linear` for poly
  curves, `bezier` for Bezier curves, `catmullRom` for Catmull-Rom curves, and a periodic
  `bspline` for a closed uniform cubic NURBS curve. Open NURBS curves are a `NurbsCurves` prim.
  The first form is the node's prim when it has no children, and each other form is a marked
  child.
- **Keys.** Every keyed part is sampled on every frame of the timeline: a placement on its
  operations, a lens on the camera's attributes and an emission on the light's. The stage plays
  back the same on each frame, and linearly between them. A rotation's angles keep close to the
  frame before, so they turn the short way.

Left out, each with a note:

- a closed NURBS curve other than a uniform cubic B-spline
- an attribute whose values do not match its parts
- keys on a camera or light the node does not have, or on a lens its camera does not have, such
  as the extent of a perspective camera
- a second of a mesh, a camera, a light and curves on one node, which is written as a marked
  child, and so reads back as a node of its own beneath it

The stages the tests write are checked by OpenUSD's geometry, light and utility validators, as
[Testing.md](../contributing/Testing.md) describes.

```cpp
const auto written = v3d::interchange::usd::write(scene, "robot.usdc", 0.01);
if (!written) {
    return v3d::type::fail(written.error().reason);
}
for (const std::string& note : *written) {
    logger_->get()->warn("{}", note);
}
```

Background: [ADR-0296](../adr/scene/0296-interchange-the-usd-writer-is-the-reader-reversed.md)
