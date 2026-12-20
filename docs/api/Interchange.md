# Interchange

`api/interchange` (`v3dlib_interchange`, namespace `v3d::interchange`) reads a scene from a file
another tool wrote, and holds it in terms of no format. It reads glTF.
`v3dlib_interchange_usd`, in `api/interchange/usd`, reads USD into the same scene, and is the one
library that links OpenUSD. The editor imports through both. A game that only draws a model
loads glTF through [asset_media](Models.md#loading-gltf) instead, which merges a file into one
`model::Model`.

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
  alpha is opaque. glTF has no creases.
- **Visibility.** A node `KHR_node_visibility` makes invisible is neither seen nor rendered.
- **Cameras and lights.** Lights come from `KHR_lights_punctual`. A directional light is a
  distant one. glTF gives a light in candela or lux, which the reader divides by 683 lumens per
  watt.
- **Animation.** Every channel of every animation that moves, turns or scales a read node. A
  file whose animations each move one node, as Blender writes one, plays as one scene.

Left out, each with a note:

- a primitive of points or lines, or one with no positions
- a skin, whose mesh is read at rest, and morph targets and their keyed weights
- a mesh's materials, tangents and attributes of its own, whose names start with `_`
- an attribute that some of a mesh's primitives have and others do not
- a second channel for a part of a node that an earlier channel already keys

```cpp
const v3d::interchange::Read read = v3d::interchange::readGltf("scene.glb");
if (!read) {
    return v3d::type::fail(read.error().reason);
}
for (const std::string& note : read->notes) {
    logger_->get()->warn("{}", note);
}
```

## Reading USD

`interchange::usd::read(path)` ([api/interchange/usd/Usd.h](../../api/interchange/usd/Usd.h)) opens
a `.usd`, `.usda`, `.usdc` or `.usdz` stage, and returns an `interchange::Read` as `readGltf()`
does. A stage OpenUSD cannot open is a failure whose reason names the file and carries the errors
OpenUSD posted while opening it. What OpenUSD throws is caught there and becomes the reason too.

What it reads:

- **Which prims.** Every prim that can be placed, and every `Scope`, which groups without
  placing. Instanced prims are read as copies. A prim that cannot be placed, such as a material
  or a shader, is left out with everything beneath it. A material left out is noted.
- **Up and units.** The scene is y up and in metres. A z up stage, or one in another unit, is
  turned and scaled at its top. A still prim at the top takes the turn into its own placement. A
  keyed one goes beneath a group named `stage` that holds the turn, so its keys keep their
  meaning.
- **Placement.** A prim's local transform at the stage's start time, taken apart as a matrix
  is. A keyed placement is sampled at every time the stage keys it, as linear keys of its
  translation, its rotation and its scale. A part that keeps one value is not keyed. Times are
  in seconds, by the stage's time codes per second.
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
  and `displayColor` come first, and the other sets follow by name.
- **Creases.** `creaseIndices`, `creaseLengths` and `creaseSharpnesses`, with one sharpness for
  each crease or one for each edge along them, and `cornerIndices` and `cornerSharpnesses`. A
  sharpness above 10 is read as 10.
- **Cameras.** The lens at the start time. Apertures are in tenths of the stage's unit.
- **Lights.** A `SphereLight` is a point light, or a spot light when it is shaped to a cone
  narrower than a quarter turn. Its outer angle is the cone's angle, and its inner angle is that
  less the cone's softness. A `DistantLight` is a distant light. The power is worked out as
  Blender writes and reads it. A sphere light gives intensity times two to its exposure times pi
  watts when it is normalized or has no radius, and that times its surface area otherwise,
  spread over a sphere of directions. A distant light's intensity is watts per square metre.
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
- creases or corners whose sharpnesses do not match them, or that name a point the mesh does
  not have
- curves of a `hermite` basis, whose prim becomes a node that only groups
- a curve whose count or knots make no curve, such as a Bezier curve of five points
- curves' keyed points, which are read at rest
- a prim's choice to discard its parent's placement, which is placed beneath its parent anyway
- a material, with its shaders, since the scene holds no materials
