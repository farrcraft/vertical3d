# Interchange

`api/interchange` (`v3dlib_interchange`, namespace `v3d::interchange`) holds a scene in terms of no
format. Two libraries beside it read one from a file another tool wrote, and write one for
another tool to read. A third reads and writes the cut-out rigs of a glTF file:

- `v3dlib_interchange_gltf`, in `api/interchange/gltf`, reads and writes glTF.
- `v3dlib_interchange_usd`, in `api/interchange/usd`, reads and writes USD, and is the one library
  that links OpenUSD.
- `v3dlib_interchange_rig`, in `api/interchange/rig`, reads [rigs](#rigs-in-gltf) and
  [writes them](#rigs-written-as-gltf). It links neither MaterialX nor OpenUSD, so a game's loader
  uses it too.

The first two translate a file's materials through
[material_materialx](Materials.md#translations-onto-openpbr), so both link MaterialX. The editor
imports and exports through them. A game that only draws a model loads glTF through
[asset_media](Models.md#loading-gltf) instead, which merges a file into one `model::Model`.

The library also owns cgltf's implementation, which is compiled once for every program, and
opens every glTF file the api reads. `interchange::GltfFile`
([api/interchange/GltfFile.h](../../api/interchange/GltfFile.h)) reads a file and the buffers
it names through `asset::readFile`, and checks every accessor against its buffer before
anything reads one. Its failure gives the same reasons as a scene's, below. `asset_media`'s model
loader opens its files through it.

Background: [ADR-0123](../adr/scene/0123-interchange-file-readers-fill-a-neutral-scene.md)

## The scene

`interchange::Scene` ([api/interchange/Scene.h](../../api/interchange/Scene.h)) holds thirteen
lists, the constraints of its nodes and a timeline. Up is +y, and every length is in metres. A
reader fills one, and the editor fills one to export. Each list holds one kind of record, and each
kind has a header of its own beside `Scene.h`, named after it, such as `Node.h` and `Mesh.h`.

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
  A mesh also holds what the file gives its parts, as the types of `v3d::interchange::mesh`:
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
  - **Slots.** `slots` holds the materials its faces take: each `Slot` has a name, unique in the
    mesh, and its material's index in the scene. `faceSlots` holds each face's index in `slots`,
    or `Mesh::NO_SLOT` for a face that takes no material. It is empty when the mesh has no slot.
  - **Targets.** `targets` holds the shapes the mesh blends toward. Each `Target` has a name,
    unique in the mesh, how far it moves each point, and how far it turns each normal. The second
    is empty, or has one offset for each value of `normals`. At a weight of one a target adds its
    offsets whole, and the targets add up.
  - **Keyed points.** `pointKeys` holds the mesh's points at each of some rising times, for a
    motion no targets describe. Each `PointKey` has a time in seconds, a place for each point, and
    the normals there, or none when they do not change. The points move in a straight line between
    two keys, and hold the first and last outside them. A mesh has targets or keyed points, not
    both.
  - **Influences.** `influences` holds, for each point, a list of the joints that move it and their
    weights. A list has any length, names each joint once, by its place in the skin's joints, and is
    in that order. A weight is above zero, and a point's weights need not sum to one.
    `mesh::addInfluence()` keeps a list so. A mesh no skin moves has no lists.
- **Skins.** A `skin::Skin` ([api/interchange/skin/Skin.h](../../api/interchange/skin/Skin.h)) has
  a name and a list of joints. Each joint is a node of the scene, with the matrix that takes a point
  from the mesh's space to the joint's as they stood when the mesh was bound. A node with a mesh
  names the skin the mesh wears in `Node::skin`, so two nodes can hold one mesh with two skins, and
  two skins can bind one node at two poses.
  - A point stands in the scene at the sum, over its influences, of its share times the joint's
    placement in the scene, times the joint's matrix, times the point. A share is a weight over the
    sum of the point's weights.
  - The node that holds the mesh does not move such a point. It places a point with no influence, as
    it does one of a mesh with no skin.
  - A mesh's targets move a point before its joints do.
  - `Skin::method` is how the joints are blended. `Linear`, the default, is the sum above.
    `DualQuaternion` averages the joints' turns and moves by the same shares instead, which keeps
    the volume of a twist. USD holds the method. glTF has only the linear one.
  - `skin::fits()` says whether a skin can move a mesh. Each joint must be a node of the scene and
    be there once, and the mesh must have a list for each point that names no other joint.
- **Materials.** Each is a `material::Material`, as [Materials.md](Materials.md) describes one, with
  OpenPBR Surface as its surface. Its textures name a file by its whole path, or one of the
  scene's images by its name.
- **Images.** An `Image` is one the file holds within itself, as a `.glb`, a `.usdz` or a data URI
  does. It has a file name, unique in the scene, and its bytes as a file would hold them.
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
- **Weights.** A node's `weights` are how far its mesh is toward each of the mesh's targets at
  rest, so two nodes can hold one mesh at different weights. An empty list is all zeros.
  `weightKeys` holds their keys, one `WeightKeys` at most for a node. Its `values` have one weight
  for each target at each time, and a cubic spline has as many tangents on each side. `fits()` says
  whether the keys match a number of targets, and `sample()` gives the weights at a time.
- **Clips.** A `clip::Clip` ([api/interchange/clip/Clip.h](../../api/interchange/clip/Clip.h)) is a
  named set of keys, such as a walk, that plays apart from the scene's own timeline. It has channels
  and weight keys of its own, in the forms above, with one at most for each part of a node.
  - The scene's `channels` and `weightKeys` are its timeline's, and no clip changes them.
  - A clip's times are its own. A part that it does not key stays as it is.
  - Each clip has a name no other of the scene's has. `clip::addClip()` numbers a name that is
    taken, and calls a clip with no name `clip`.
  - The clips that play a cut-out figure are the figure's, and none of these.
- **Constraints.** `constraints`, a `constraint::Constraints`
  ([api/interchange/constraint/Constraints.h](../../api/interchange/constraint/Constraints.h)),
  holds what poses nodes after their keys have, such as a leg that reaches for a target.
  - `solvers` holds the engine's own constraints, in the order they solve.
    [Animation.md](Animation.md#constraints) describes each kind. `joints` holds the node of each
    joint they number, each node once. Such a node need not be a joint of a skin.
  - A constraint that measures a joint locally measures it from its node's parent.
  - `constraintKeys` keys their numbers and switches on the scene's timeline, and resets their
    springs. A clip has `constraintKeys` of its own.
  - A slider's clip has the keys of the nodes of the scene's clip of its name, or of the timeline
    when it has no name.
  - The constraints of a cut-out figure are its rig's, and none of these.
- **Figures.** A `figure::Figure`
  ([api/interchange/figure/Figure.h](../../api/interchange/figure/Figure.h)) is a cut-out figure:
  the engine's `animation::rig::Rig`, the clips that play it, and the node each of its joints is.
  [Animation.md](Animation.md#cut-out-rigs) describes a rig.
  - A joint is a node, since other nodes can hang from it. Its keys are in the figure's clips alone,
    and are none of the scene's channels.
  - An attachment is neither a node nor a mesh. The figure alone holds it.
  - The rig's images name their textures as a material does: a file by its whole path, or one of the
    scene's images by its name. Each has the rectangle of its texture that it shows.
- **Parts of a figure.** A format that holds no figure can be given one as meshes, which only the
  USD writer reads. A node's `part`, a `figure::Part`, says which figure its mesh is of, its place
  in the draw order and whether it lights nothing. The scene's `looks` say two things of a material
  that such a mesh wears: whether what it passes is blended, and the plainer material its preview is
  made from.
- **The timeline.** `timeline` holds the frames a second the keys were set on, and the times of
  the first and last frame in seconds. The rate is zero when the file does not say, as glTF does
  not.

Both readers give a scene in metres. `interchange::rescale(scene, factor)` in `Rescale.h`
multiplies every length by a factor, so a caller that measures in another unit can scale the scene
into it, and the editor scales a scene the other way to export it. The lengths of a mesh are its
points, its targets' offsets and its keyed points. Node positions and the translation of a skin's
matrices are lengths. The rest are the keys and tangents of a translation, a magnification or a
clipping, curve points, handles and widths, and a camera's clipping planes and orthographic extent.
The keys are those of the scene's channels and of each clip's.
The lengths of a constraint are its tip, its offset, its curve and a range of a translation. A place
along a path is one when it is measured as a length. A spring's wind, gravity and limit are lengths
too, and the keys of each of these are scaled with it.
A figure's are its joints' places and lengths, its attachments' points and sizes, its curves'
lengths, and what its constraints and its clips measure in lengths.
A material's transmission depth, subsurface radius and displacement are lengths too, and a depth or
a radius that a pattern gives is kept. Rotations, scales, angles, targets' weights, a NURBS curve's
weights and knots, and a light's power are kept.

The USD reader also notes each mesh that has keyed points. A caller that does not play them, as the
editor's import does not, so tells its user what it leaves out. The glTF reader does not note a
figure or a clip. A caller that cannot use the scene's `figures` or `clips` has to say so itself.

## Reading glTF

`interchange::gltf::read(path, materialx)`
([api/interchange/gltf/Gltf.h](../../api/interchange/gltf/Gltf.h)) reads a `.gltf` or `.glb` file.
`materialx` is the directory of MaterialX's standard libraries, which the file's materials are
translated against. They are read only for a file that has materials. Without them the scene is
read, its materials have no surface, and a note says why. It returns an `interchange::Read`, a
`std::expected` of an `Imported`:

- `scene` holds the scene.
- `notes` lists, a line each, what the file held that the scene cannot describe.

A file that cannot be read, parsed or validated is a `type::Failure` instead. Its reason names
the file and says which: it could not be read, it is not glTF, it is not valid JSON, it is glTF
1.0, or it is not valid glTF. A file with a broken rig or a broken constraint is refused too, in the
words a game's loader has for it.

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
- **Materials.** Every material of the file, in its order, as [below](#materials-in-gltf). A mesh
  has a slot for each material its primitives name, and a face is in the slot of its primitive.
  The faces of a primitive with no material are in none.
- **Morph targets.** Each of a mesh's targets, with the offsets of its points and normals and the
  name `extras.targetNames` gives it. One without a name is `target`, and a name that is taken is
  numbered. A node's weights are its own `weights`, or its mesh's when it has none. A `weights`
  channel, or a `KHR_animation_pointer` to `/nodes/n/weights`, is keys of the node's weights with
  the interpolation the file gives.
- **Skins.** Each skin a read node wears, once. A mesh's influences come from every `JOINTS_n` and
  `WEIGHTS_n` it has, so a point can have more than four. A weight of zero adds none, and two
  weights of one joint add. A skin with no `inverseBindMatrices` binds each joint by the
  identity. Every skin is linear, since glTF has no other method. A skin's `skeleton` is not read,
  since it moves nothing.
- **Figures.** Each rig of the file, as [below](#rigs-in-gltf).
- **Constraints.** Those `V3D_rig` gives a model, as [below](#constraints-read-from-gltf).
- **Visibility.** A node `KHR_node_visibility` makes invisible is neither seen nor rendered.
- **Cameras and lights.** Lights come from `KHR_lights_punctual`. A directional light is a
  distant one. glTF gives a light in candela or lux, which the reader divides by 683 lumens per
  watt.
- **Animation.** Every channel of every animation that moves, turns or scales a read node. A
  file whose animations each move one node, as Blender writes one, plays as one scene.
- **Clips.** Each animation that keys a part of the scene is also a clip, under its name and with
  every key it has. A file with a walk and a run of one skeleton gives both, where the scene's own
  channels have the first alone. An animation that keys only a cut-out figure is a clip of the
  figure's. In a file whose `generator` is `Vertical3D`, an animation with no name is the scene's
  own timeline and no clip, and one with a name is a clip alone.
- **Keyed lenses and lights.** A channel through `KHR_animation_pointer` that keys a camera's
  `yfov`, `xmag`, `ymag`, `znear` or `zfar`, or a light's `color`, `intensity` or spot cone
  angles, is a channel of every node that holds the camera or light. `xmag` and `ymag` join
  into one `Magnification` channel, `znear` and `zfar` into one `Clipping` channel and the two
  cone angles into one `Cone` channel. A number of the pair that no pointer keys holds its value
  at rest. A pointer to a node's translation, rotation or scale is read as the node's own
  channel would be.

Left out, each with a note:

- a primitive of points or lines, or one with no positions
- a skin that does not fit its mesh, that has a joint outside the scene that is read, or that has
  fewer matrices than joints. The mesh is read at rest
- a mesh's tangents, with those of its targets, its material variants, and an attribute of its own
  that holds matrices
- an attribute that some of a mesh's primitives have and others do not
- a second channel for a part of a node that an earlier channel already keys. When the two are of
  two animations, the note is of the scene's own channels, and each clip has its own
- the second of a pair of numbers keyed at other times than the first
- a pointer to anything else, such as one of a node's weights or a mesh's, and one whose keys do not
  each have a value

```cpp
const v3d::interchange::Read read = v3d::interchange::gltf::read("scene.glb", v3d::moya::runtimeDirectory() / "materialx");
if (!read) {
    return v3d::type::fail(read.error().reason);
}
for (const std::string& note : read->notes) {
    logger_->get()->warn("{}", note);
}
```

### Constraints read from glTF

`V3D_rig` holds a model's constraints, as [Models.md](Models.md#constraints-in-gltf) describes them.
The reader reads them by the code a game's loader does, so the two refuse the same files.

- Each constraint names joints of the first skin that a mesh of the scene wears, in the order a game
  meets the nodes. `constraints.joints` lists those joints and every node above one.
- What a constraint measures from rest is worked out from where the nodes stand.
- An animation's keys of a constraint and its resets are its clip's `constraintKeys`. The scene's
  timeline has the first track of each number and switch, and the resets of the first animation that
  has any. In a file the writer made, they are those of the animation with no name.
- A slider's clip has the keys its animation has of the skin's joints and of the nodes between them.
- A file whose skin has a joint outside the scene that is read gives no constraints, with a note.
- A game measures a local joint from the joint above it, and the scene from the node above it. A
  note names each joint for which the two differ.

### Rigs in glTF

`interchange::rig` ([api/interchange/rig/Rigs.h](../../api/interchange/rig/Rigs.h)) reads the rigs
`V3D_rig` lists, in the form and by the rules of [Models.md](Models.md#cut-out-rigs-in-gltf).
`asset_media` loads a game's rigs through it, and `gltf::read()` fills a scene's figures through it,
so both give the same rig and refuse a file in the same words.

- `listed(data)` says whether an open file lists rigs. A model with events or constraints has
  `V3D_rig` as well, and lists none.
- `read(data, path)` gives a `Rigs`, or why the file is refused. Each of its figures is a rig and
  its clips. It also gives the node of each joint and of each attachment, and the file's image for
  each of the rig's. It lists the animation channels its clips hold.

`gltf::read()` then takes from the scene what is the figure's:

- An attachment is not a node of the scene, and its mesh is not a mesh. One that has a camera, a
  light or any other node beneath it stays a node without its mesh, since its transform places them.
- A material that only attachments wear is left out, since the figure holds its texture and its
  colour.
- A channel a figure's clip holds is not read again. What a rig leaves out has a note.
- A figure with a joint outside the scene that is read is left out, with a note. Its nodes,
  materials and keys are then read as any other is.

### Materials in glTF

Each material is filled as MaterialX's glTF PBR surface and translated onto OpenPBR, by the
translation moya renders glTF PBR with. It gives these:

| glTF | What is read |
|---|---|
| `pbrMetallicRoughness` | The base colour, the metalness from the texture's blue and the roughness from its green, each scaled by its factor |
| `normalTexture` | A normal map with its scale as its strength |
| `emissiveTexture`, `emissiveFactor`, `KHR_materials_emissive_strength` | The emission's colour and luminance |
| `alphaMode`, `alphaCutoff` | The opacity, from the base colour's alpha. `MASK` compares it with the cutoff |
| `KHR_materials_ior`, `KHR_materials_specular` | The specular lobe's ior, weight and colour |
| `KHR_materials_clearcoat` | The coat's weight, roughness and normal map |
| `KHR_materials_sheen` | The fuzz's weight, colour and roughness |
| `KHR_materials_iridescence` | The thin film's weight, thickness and ior |
| `KHR_materials_anisotropy` | The roughness's anisotropy, without its direction |
| `KHR_materials_transmission`, `KHR_materials_volume` | The transmission. The attenuation's colour and distance are the transmission's colour and depth. A surface with no thickness is thin walled |
| `KHR_materials_diffuse_transmission` | On a surface with no thickness, OpenPBR's thin-walled subsurface, all of it transmitted |
| `KHR_materials_dispersion` | The transmission's dispersion |
| `KHR_texture_transform`, samplers | A texture's placement, with v turned to run up, its UV set, its wrap and its filter |

The first UV set is unnamed, so a texture reads whichever is the mesh's first, and another is
named as the mesh names it, such as `TEXCOORD_1`. A colour is linear Rec. 709, a colour's texture is
sRGB and any other texture is data.

An input that comes to OpenPBR's default is left out, and so are those of a lobe with no weight.
Some inputs are worked out from a texture in a way no texture can say, such as a mask or a
textured sheen. Such an input is a pattern: the material holds the translation's own node, which
gives it.

Left out, each with a note:

- an occlusion texture, and the direction of an anisotropy
- a diffuse transmission through a volume
- `KHR_materials_unlit`, so the material is lit, and `KHR_materials_pbrSpecularGlossiness`
- any other extension of a material, among them `KHR_materials_retroreflection`, which cgltf does
  not read, and every draft
- an image that cannot be read, or that is on a network

glTF multiplies the base colour by a mesh's `COLOR_0`. The colour is read as an attribute, and a
note says that the material does not use it.

## Writing glTF

`interchange::gltf::write(scene, path, tools)`
([api/interchange/gltf/Gltf.h](../../api/interchange/gltf/Gltf.h))
writes a scene as glTF 2.0, the reverse of `read()`, so the file reads back as the scene it
was written from within what glTF holds. The path's extension chooses the form: a `.glb` holds
its buffer, and a `.gltf` names a `.bin` of the same name beside it. It returns a
`std::expected` of the notes, one line for each thing the scene held that glTF cannot, or a
`type::Failure` when the extension is neither, or a file cannot be written. The scene is in
metres, as glTF is, so a caller scales it first, as the editor's export does. The
writer makes materials with `tools`, as [below](#what-a-writer-writes-materials-with).

What it writes:

- **Nodes.** Every node, with its name, its parent, its placement as a translation, a quaternion
  and a scale, and its mesh, camera and light. A node that is not seen is hidden by
  `KHR_node_visibility`. The rotation order is not written, so a node reads back as `XYZ`, with
  the same rotation.
- **Meshes.** Each face is cut into triangles by `brep::triangulatePolygon()`, which clips ears
  in the face's plane, and keeps its winding. Each different set of a point and its corner's
  values is one glTF point. A mesh shared by several nodes is written once.
- **Slots.** A mesh is one primitive to each slot that has a material, and one of the faces that
  wear none. glTF draws a primitive with no material as a metal. Those faces therefore wear a plain
  white matte the writer adds, marked `vertical3d:plain` in its `extras`, and `read()` gives them no
  slot.
- **Materials.** Every material, worn or not, as [below](#materials-written-as-gltf).
- **Mesh attributes.** Normals are always written, and a mesh without them is given each face's
  own. Each UV set is a `TEXCOORD_n` with v turned to run down from the top. A mesh with no UV set
  that a texture reads is given one of zeros, with a note. `TANGENT` is written along the UVs for a
  material with a normal map or an anisotropy, by `internal/Tangents.h`, and `read()` does not note
  it in a file of our own. Each colour is a `COLOR_n` of four floats when every material the mesh
  wears reads the first as its base colour, since glTF multiplies the two. On any other mesh with a
  material a colour is one of the others, with a note. Each of the others is written as floats,
  under its name with an underscore before it, and a flag is 0 or 1.
- **Targets.** Each of a mesh's targets is a morph target of every primitive, with the mesh's
  `extras.targetNames` naming them. Two points in one place that a target parts are two glTF points.
  A target that turns the normals has offsets for them. The normals a mesh without any is given are
  its faces', so its targets turn them to those of the faces they make. Each node that holds the
  mesh has its own `weights`, and the mesh has the first node's, for a reader that takes only those.
- **Skins.** Each skin a node wears, with its joints and their matrices. `JOINTS_0` and `WEIGHTS_0`
  hold the four largest influences of each point, with weights that sum to one, since many readers
  take one set alone. A note says how many of a mesh's points had more. A dual quaternion skin is
  written as a linear one, with a note. glTF and the extension ask for four things a
  scene does not have, and the writer adds each only where it is needed:
  - glTF places a skinned mesh by its joints alone. A node that has a parent, or a placement that
    is keyed or is not the identity, therefore stays where it is without its mesh. A node added at
    the top of the scene has the mesh, the skin and the weights.
  - glTF gives a point whose weights are all zero no place. A mesh with such a point has the node
    that holds it as one more joint, which moves the point as that node would.
  - glTF requires a skin's joints to have an ancestor in common. Joints that have none are put
    beneath one node, `skeletons`, which does not move them.
  - The first skin is given the joints that the scene's constraints need and it lacks, as
    [below](#constraints-written-as-gltf). No point follows them.

  The four are marked in `extras` as `vertical3d:holds`, `vertical3d:still`,
  `vertical3d:generated` and `vertical3d:added`. `read()` takes them out again, but only from a file
  whose `generator` is `Vertical3D`, since another tool can keep `extras` and number the nodes anew.
  Blender, a game and any other reader take them as the nodes and the joint they are.
- **Cameras.** A perspective camera's `yfov`, its `aspectRatio` when it has one, and `znear`,
  with `zfar` when it has a far plane. An orthographic camera's `xmag`, `ymag`, `znear` and
  `zfar`.
- **Lights.** `KHR_lights_punctual`, with a point or spot light's power times 683 lumens per
  watt as candela, and a distant light's as lux.
- **Constraints.** As [below](#constraints-written-as-gltf).
- **Cut-out figures.** Each figure is a rig of `V3D_rig`, as [below](#rigs-written-as-gltf). Its
  clips are animations after the scene's own.
- **Animation.** One animation, with no name, holds every channel of the scene, each with its keys
  and its interpolation. A channel on a camera's lens or a light's emission is written through
  `KHR_animation_pointer`, one channel for each property it keys. `Magnification` is `xmag` and
  `ymag`, `Clipping` is `znear` and `zfar`, and `Cone` is the outer and inner cone angles. A node's
  keyed weights are a `weights` channel with their own interpolation.
- **Clips.** Each is an animation of its name, in the same form, between the scene's own and the
  figures'. A clip with no name is written as `clip`.

Left out, each with a note:

- creases, which glTF cannot hold
- curves
- a cut-out figure, or a part of one, that a file cannot hold, as [below](#rigs-written-as-gltf)
- a constraint that a file cannot hold, as [below](#constraints-written-as-gltf)
- a mesh's keyed points, which glTF has no form for. The mesh is written at rest
- a target that does not hold one offset for each point, which is written as one that moves nothing
- keyed weights that do not match the targets of a mesh their node holds
- a skin that does not fit its node's mesh, whose mesh is written at rest, a skin no node wears, and
  the influences of a mesh whose nodes wear none
- that a node is seen and not rendered, which is written as rendered
- a flag or a whole number, which is written as floats
- a mesh whose faces do not match its points, or that has no face of three corners
- an attribute that does not hold one value for each part
- keys on a camera or light the node does not have, or on a property its camera or light does
  not hold, such as the extent of a perspective camera
- keys that do not each have a value
- a clip that then has no keys, since a glTF animation has at least one channel

The files the tests write are checked by the Khronos glTF validator, as
[Testing.md](../contributing/Testing.md) describes.

```cpp
const auto written = v3d::interchange::gltf::write(scene, "robot.glb");
if (!written) {
    return v3d::type::fail(written.error().reason);
}
for (const std::string& note : *written) {
    logger_->get()->warn("{}", note);
}
```

Background: [ADR-0295](../adr/scene/0295-interchange-the-gltf-writer-is-the-reader-reversed.md)

### Constraints written as glTF

The scene's constraints are the `constraints` of `V3D_rig`, which
[Models.md](Models.md#constraints-in-gltf) describes, and each clip's keys and resets of them are in
its animation. A game solves them to the pose the scene has.

- **A constraint names joints of the first skin a game meets.** That skin is given a joint for each
  node that a constraint names and it lacks, such as a target. It is given one for each node that a
  joint is measured from locally, and for each node above its joints that is keyed, since a game
  plays the keys of joints alone. They come after the skin's own joints, and `read()` takes them
  out.
- **A path's curve** is written as the points and the handles of a Bezier curve. A curve of straight
  lines and a smooth one come back as Bezier curves of the same shape.
- **A slider** slides through the animation of the scene's clip of its clip's name, or of the
  timeline, when that keys the joints as its own clip does. Any other clip is written as one more
  animation, with a note, and reads back as one more of the scene's clips.

Left out, each with a note:

- every constraint of a scene with no skin that is written
- a constraint that `read()` would refuse, such as one whose target moves with a joint it poses
- a constraint of a kind a game wrote itself, or that names a node the scene does not have
- a path on a NURBS curve, and a slider whose clip keys nothing a file holds
- keys whose times do not rise from 0 with a value for each, and keys of one number of a vector at
  other times than another's

A file says nothing of where a constraint measures rest from, so a note names each one whose rest is
not where its joints stand. A slider's clip lasts until its last key, and a note names one that
lasted another time when that moves the joints.

### Rigs written as glTF

`rig::write::writeFigures()`
([api/interchange/rig/write/Figures.h](../../api/interchange/rig/write/Figures.h)) adds a scene's
figures to the document the glTF writer makes, in the form of
[Models.md](Models.md#cut-out-rigs-in-gltf). What it writes, `rig::read()` gives again: the same
joints, slots, attachments, skins, events, constraints and clips, in the same order.

- **Joints.** The rig places each joint's node in the plane, and the node keeps its depth. The
  joint's shear, inheritance and length are in `V3D_rig`. A joint with a node between it and its
  parent stays where its node is, and its keys are left out.
- **Attachments.** Each is a node with the name its slot has for it. One that several skins give by
  that name is one node. One that a later skin gives has the skin's name after its own, as
  `body.armour`.
- **Weighted attachments.** They are skinned by all the rig's joints, through the code that writes a
  scene's skins, with the four largest influences of each point. A skinned mesh is at the top of the
  scene, since glTF places it by its joints alone. Its matrices make up for the shear and the
  inheritance the nodes lack, so a viewer stands it right at the setup pose.
- **A point with no weight** in a weighted attachment is written as weighted to its slot's joint
  alone, since a glTF skin has to weight each point. It moves as it did.
- **Linked meshes.** Each names its source's node, and is read with the source's weights. One is
  written as a mesh of its own instead, with a note, in two cases. The first is a source that no
  skin gives. The second is a source with a point written as weighted to the joint of its slot, when
  the linked mesh's slot is on another joint. The source's deform keys that bend the linked mesh are
  then written on its own node.
- **A joint with no size at rest.** Nothing can be measured from it, so points on it are written as
  weighted to it alone. They play as they did.
- **Images.** Each image file is one image and one texture, which a scene's materials share. A mesh
  whose uvs do not reach its image's edges has a `rectangle`. One whose uvs pass them has a larger
  image, on which its uvs show the same texels.
- **Materials.** Attachments that show one texture in one colour share a material. A figure that is
  not `lit` has `KHR_materials_unlit` on each, so that a viewer shows its own colours.
- **Clips.** Each is an animation of its name. A turn of half a circle or more between two keys
  gains keys between them, since a quaternion turns the short way. The angle is the same at every
  time. A clip of events alone has one channel that names no node, since glTF asks for a channel.
- **A slot's attachment keys** are written on one node for each name. That is the first skin's, or
  the first skin's that has the name.

Left out, each with a note:

- a figure whose joints are not nodes of the scene beneath each other as its rig has them, or whose
  root joints are not children of one node. Its nodes are written as any other is
- an attachment that has no size or no points, whose arrays do not match, or that shows an image
  the rig does not hold
- a constraint that `rig::read()` would refuse, such as one whose target moves with a joint it
  poses, or a slider with no clip. Its keys go with it
- keys whose times do not rise from 0, or that do not each have a value
- keys of one number of a pair, such as a constraint's x and y, at other times than the other's
- a clip that then has no keys

A slider's clip that is not one of the figure's is written as one more of its clips, with a note. A
mirrored image is written the right way round, with a note. An image that cannot be read has a
note, and its parts have a texture without one.

Background: [ADR-0341](../adr/scene/0341-interchange-an-imported-scene-holds-the-engines-rigs.md),
[ADR-0313](../adr/scene/0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md)

### Materials written as glTF

Each surface is OpenPBR's, and any other is translated onto it first. It is written in glTF's core
material and the ratified extensions, as the reverse of [what is read](#materials-in-gltf).

- **Sides.** A material is double sided, as the editor and moya draw it, but one with a volume is
  not, since glTF asks that a volume be closed.
- **Images.** A PNG or a JPEG whose channels are where glTF reads them is written byte for byte.
  The tools make a PNG of any other. Such an image is of another format, is a colour in another
  space, has a scale above one or a bias, or packs its channels another way. A normal map whose
  green points down, and an opacity beside a base colour, are made too. The images are within a
  `.glb`. A `.gltf` names them in a directory beside it, named after it with `_textures`.
- **The base** has its weight worked in. A subsurface that is not thin walled has no place in glTF,
  so its colour is mixed into the base's, with a note.
- **A transmission** writes a volume whose thickness is the least side of the meshes that wear it,
  unless the surface is thin walled.
- **An opacity** is `BLEND`, and a mask `MASK` with its cutoff.

Left out, each with a note:

- a pattern, and an attribute on any input but the base colour. The input has its default
- an input glTF has no place for, such as a coat's colour, on a lobe that shows
- a displacement, and a volume's shader
- an image of tiles, and an image when the tools that would make it are missing

Background: [ADR-0326](../adr/scene/0326-interchange-files-carry-the-editors-openpbr-materials.md)

## What a writer writes materials with

`interchange::MaterialTools`
([api/interchange/MaterialTools.h](../../api/interchange/MaterialTools.h)) holds what a writer
needs and does not link, because a game that reads interchange files links neither the colour nor
the image library. Whoever writes a scene fills it, as the editor does:

- `materialx` is the directory of MaterialX's standard libraries.
- `convert` gives a colour in linear Rec. 709, from one in a space. `textures::toRec709()` is one.
- `compose` makes a PNG of a `material::Composition`, and `textures::compose()` is one.
  [Materials.md](Materials.md#an-image-composed-for-a-file) describes both.

Each can be left out. A colour is then written as its numbers are, and a texture that a file cannot
hold as it is has a note.

`interchange::opacityOf()` ([api/interchange/Opacity.h](../../api/interchange/Opacity.h)) gives both
writers the alpha and the cutoff of a material that is a mask, which it holds in a pattern node.

## Reading USD

`interchange::usd::read(path, materialx)`
([api/interchange/usd/Usd.h](../../api/interchange/usd/Usd.h)) opens a `.usd`, `.usda`, `.usdc` or
`.usdz` stage, and returns an `interchange::Read` as `gltf::read()` does. `materialx` is
MaterialX's directory, as it is there. A stage OpenUSD cannot open is a failure whose reason names
the file and carries the errors OpenUSD posted while opening it. What OpenUSD throws is caught
there and becomes the reason too.

What it reads:

- **Which prims.** Every prim that can be placed, and every `Scope`, which groups without
  placing. A `Scope` that holds materials alone makes no node. Any other prim that cannot be
  placed is left out with everything beneath it.
- **The root an exporter adds.** A root that places nothing and whose `customData` marks it
  `vertical3d:generated` or `Blender:generated` is the exporter's own, and is left out, so its
  children are the roots. `write()` marks its root the first way, and Blender the second.
- **Data in a prim of its own.** A `Mesh`, camera, light or curves prim is part of its parent's
  node when it places nothing and is shown, and its parent is an `Xform` that carries nothing
  else. It must also be its parent's only child, as Blender writes an object's data, or be
  marked `vertical3d:holdsParent` in its `customData`, as `write()` marks one.
- **Instances.** An instance whose prototype holds one such prim, with or without a `Scope` of
  materials beside it, carries it, and every instance
  of a prototype shares its one mesh. Instances that bind different materials each have a mesh of
  their own. Other instanced prims are read as copies.
- **Blend shapes.** A mesh's UsdSkel blend shapes are its targets, in the order the mesh names them.
  The weights of the `SkelAnimation` that plays them are its node's, keyed at every time the stage
  samples them. UsdSkel plays a blend shape only on a mesh bound to a skeleton, so a file whose
  meshes have no bones still has one. A skeleton of one joint or none that a mesh of blend shapes is
  bound to, and whose joint no animation names, makes no node and no skin. A `SkelRoot` that holds
  one mesh, and otherwise only such a skeleton, an animation or materials, is one node with the
  mesh, as Blender writes an object with shape keys.
- **Skeletons.** Each joint of any other `Skeleton` is a node, named by the last part of its path
  and beneath the joint above it.
  - Its placement is its `restTransforms`, or its place in `bindTransforms` when the skeleton gives
    no rest.
  - The `SkelAnimation` the skeleton is bound to gives its keys, at each time the stage samples
    them. A part that stays at rest has none, and one that stays anywhere else has one key.
  - A skeleton that places nothing makes no node of its own, and its topmost joints are beneath its
    parent's node. Any other skeleton is a node above its joints.
- **Skins.** A mesh bound to such a skeleton beneath a `SkelRoot` wears a skin, named after the
  skeleton. Its joints are those the mesh lists in `skel:joints`, or all the skeleton's. Each one's
  matrix is the inverse of its `bindTransforms` times the mesh's `geomBindTransform`.
  - Every influence is read, however many a point has. Influences at `constant` interpolation are
    each point's.
  - A point whose weights are all zero has no influence, and stays with the node that holds the
    mesh. OpenUSD itself would put it at the skeleton's origin.
  - The skin has the method the mesh's `skinningMethod` names. Two meshes that follow one skeleton
    by different methods wear two skins.
- **Keyed points.** A mesh whose `points` the stage samples at several times has a key at each, with
  the normals there. Its points at rest are those at the start time.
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
- **Materials.** Every `Material` of the stage, bound or not, as [below](#materials-in-usd).
- **Slots.** A mesh has a slot for each material bound to it and to its `GeomSubset`s of the
  `materialBind` family. A face two subsets name is in the first's, and one no subset gives a
  material is in the mesh's own. A material bound for a `full` render is taken before one bound for
  every purpose. Inherited and collection bindings are resolved as UsdShade resolves them.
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
- a mesh's keyed points when its faces, or how many points it has, change over time. It is read at
  rest
- a blend shape's shapes in between, and one whose offsets do not match the mesh's points, which is
  read as a target that moves nothing
- a skin that does not fit its mesh, or whose skeleton has no bind for each joint, and joint
  influences that name no skeleton or are too few for the mesh. The mesh is read at rest
- a skeleton whose joints do not each follow the one above them, and an animation that does not hold
  a translation, a rotation and a scale for each of its joints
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
- a subset's face that the mesh does not have

### Materials in USD

A material's surface, displacement and volume are each read from its network in the `mtlx` render
context, or else from the universal one. A network is one of these:

- **MaterialX's definitions**, whose shaders' ids are the definitions' names. The stage holds the
  network or refers to a `.mtlx` file. OpenPBR Surface is read as it is, Standard Surface,
  `ND_UsdPreviewSurface_surfaceshader` and glTF PBR are translated onto it, and every other node
  is one of the material's patterns.
- **UsdPreviewSurface**, translated onto OpenPBR. Its displacement is the material's own.
  - A `UsdUVTexture` is a texture, with its scale, its bias, its wrap and its `sourceColorSpace`.
    One that feeds the normal gives the normal map's strength and which way its green points by
    its scale and bias.
  - A `UsdTransform2d` between a texture and its UVs is the texture's placement. `st` is the mesh's
    first UV set, and any other set is named.
  - Any other `UsdPrimvarReader` is an attribute.

A node graph's nodes are the material's own, and an input its interface gives takes what the
interface is given. A colour with no space is linear Rec. 709. A texture's file is the path the
stage resolves it to, or the stage's own path to it when there is no such file, with `<UDIM>` kept.

Left out, each with a note:

- a surface for another render context, such as `outputs:ri:surface`
- a surface written in a language of its own, such as OSL
- a node that is not one of these, and an input its definition does not declare
- the keys of an input, which is read at rest
- an occlusion, and a texture's `black` wrap, which is read as clamped
- an input in the namespace `moya:`, which moya alone reads

A material with no surface that is read is still in the scene, so what is bound to it stays bound. A
material that is a reference to another of the stage's, and adds nothing to it, is that material.

Background: [ADR-0326](../adr/scene/0326-interchange-files-carry-the-editors-openpbr-materials.md)

## Writing USD

`interchange::usd::write(scene, path, metresPerUnit, tools)`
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
- **Nodes.** Every node is a prim beneath one root `Xform`, `root`, which is the default prim and
  is marked `vertical3d:generated` in its `customData`. `read()` leaves it out. Blender imports it
  as an empty named `root`, which turns the scene to Blender's z up and scales it to metres. It
  must not have Blender's own mark: Blender drops a root with that, whatever its value, and the
  scene is then left on its back and unscaled. A name USD refuses has each character it refuses
  written as an underscore, and siblings of the same name gain `_1`, `_2` and so on. A node is
  placed by a translate, the rotate of its order and a scale, so the order reads back. Half a turn
  is written as 180 and never as -180, which is the same turn, so that a file does not depend on
  how the processor that wrote it rounds. Keys after the first each take the angle closest to the
  one before, which can be -180. A node that is not seen is `invisible`, and one seen and not
  rendered has the `guide` purpose.
- **Where the data goes.** A node's prim is its mesh, camera, light or curves where it can be.
  It cannot be when the mesh or curves are a gprim with children, which USD's validators refuse,
  or when the mesh is shared. That data goes in a child prim marked `vertical3d:holdsParent`,
  which `read()` takes as part of its parent. A node with nothing of its own is an `Xform`.
- **Shared meshes.** A mesh more than one node holds is written once, beneath the abstract prim
  `Prototypes`, as a `Mesh` within an `Xform`. Each node that holds it has a marked child that
  is an instanceable reference to it, so the stage shares it as instancing and `read()` gives it
  back as one mesh. Blender imports each as an instance of one collection.
- **Meshes.** Polygons wound counter-clockwise, which is USD's `rightHanded`, with
  `subdivisionScheme` `none` and an `extent`. Each is `doubleSided`, as the editor and moya draw
  it, so a material emits from both of its sides. Normals are the `normals` attribute, at
  `vertex` interpolation where every corner of a point agrees. The first UV set is `st`, and
  the first colour `displayColor`, with `displayOpacity` where any colour is not opaque. The
  other sets and every other attribute are primvars of their own names. An attribute on the
  corners is indexed, so each different value is stored once. Creases on edges are
  `creaseIndices`, `creaseLengths` and `creaseSharpnesses`, and creases on points are corners.
- **Targets.** Each is a UsdSkel `BlendShape` beneath the mesh, and the mesh names them all in
  `skel:blendShapes` by their own names. UsdSkel plays them only on a mesh beneath a `SkelRoot` and
  bound to a `Skeleton`, so the writer adds both, with one joint that does not move. The node's
  prim is the `SkelRoot` when the node has no children and nothing else to hold. Otherwise the
  `SkelRoot` is a marked child. The node's weights are a `SkelAnimation`, sampled on every frame of
  the timeline when they are keyed. A mesh that wears a skin has its targets on it instead, as
  below. The prototype of a shared mesh is a `SkelRoot`, and each
  instance is bound to an animation of its own beside it.
- **Skins.** The joints a skin names are a `Skeleton`, with the nodes between them. Joints beneath
  one topmost joint are in one skeleton, and so are those of several that one skin names. It is
  beneath the prim of the lowest node above them all.
  - `restTransforms` are the joints' placements. Keyed joints are in a `SkelAnimation` beneath the
    skeleton, sampled on every frame. It holds the weights of the meshes' targets as well. A target
    whose name another mesh of the skeleton has is played by a name of its own, and reads back by
    its first.
  - An animation holds a scale in half precision, about one part in two thousand. A joint that is
    not keyed keeps its scale exactly, since the animation does not name it.
  - Skins that bind the joints at one pose share the skeleton, each with a `geomBindTransform` of
    its own. A skin that binds one at another pose has a second skeleton beside the first, of the
    same joints and the same animation.
  - Every influence is written, and a point's weights are divided by their sum.
  - A mesh whose skin blends by dual quaternions has a `skinningMethod` of `dualQuaternion`. Meshes
    that follow one skeleton can each have their own method.
  - The lowest prim that holds the skeleton and all its meshes is a `SkelRoot`. It is `root` itself
    when they have no node in common.
  - A joint is no prim. When it holds something, is hidden, or has a node beneath it that is no
    joint, a prim stands where the joint does, by a matrix sampled on every frame, and holds those.
    `read()` takes the prim as part of the joint's node.
  - UsdSkel puts a point with no weight at the skeleton's origin. The writer adds a joint for such
    points that stands where the mesh's node does, and `read()` leaves it out.
  - Each node that wears a skin has a mesh of its own, and a mesh two of them hold reads back as
    two. A skin reads back named after its skeleton, which has the name of the first skin on it.
- **Keyed points.** `points` is sampled at each key's own time, with the `extent`, and with the
  `normals` where the key has them. The normals are at `vertex` interpolation only when the corners
  of every point agree at every key.
- **Materials.** Every material, worn or not, in the `Scope` `root/mtl`, as
  [below](#materials-written-as-usd). A scene with none has no such scope, and a mesh with none is
  bound to nothing.
- **Parts of a figure.** The prim of a node with a `part` has it as constant `int` primvars:
  `moya:figure`, `moya:order`, and `moya:lightless` with a value of 1 where the part lights nothing.
  moya draws the parts of one figure by their order, as
  [Hydra.md](../offline/Hydra.md) describes. They read back among the mesh's others.
- **Slots.** A mesh whose faces all wear one material is bound to it. In any other each material is
  bound to a `GeomSubset` of the `materialBind` family that holds the faces that wear it. A slot's
  name is not written, so a slot reads back named after its material. A shared mesh of one material
  is bound where each instance is. A shared mesh of several is bound in its prototype. A binding
  cannot leave a prototype, so the prototype has an `mtl` scope of materials that are each a
  reference to the one in `root/mtl`.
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

- each of the scene's `clips`, since a stage has one timeline
- each of its `constraints`, which a stage does not hold. The joints have their own keys alone
- a cut-out figure of `figures`. Its joints are written as the nodes they are, without its keys
- a skin that does not fit its node's mesh, or that has a matrix with no inverse. The mesh is
  written at rest
- a skin no node wears, and the influences of a mesh no node holds with a skin
- a closed NURBS curve other than a uniform cubic B-spline
- an attribute whose values do not match its parts
- the targets of a mesh that has keyed points too, since a reader need not play both
- how a target turns normals that differ at the corners of a point, since a blend shape has one
  offset for each point. The target moves the points alone
- a target that does not hold one offset for each point, which is written as one that moves nothing,
  and keyed points that do not match the mesh's
- keyed weights that do not match the targets of a mesh their node holds
- keys on a camera or light the node does not have, or on a lens its camera does not have, such
  as the extent of a perspective camera
- a second of a mesh, a camera, a light and curves on one node, which is written as a marked
  child, and so reads back as a node of its own beneath it

The stages the tests write are checked by OpenUSD's geometry, light, shading, skeleton and utility
validators,
as [Testing.md](../contributing/Testing.md) describes.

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

### Materials written as USD

A material has two networks, which are made with
[`tools`](#what-a-writer-writes-materials-with).

**For the `mtlx` render context**, the whole material as MaterialX's definitions, from the document
`materialx::write()` makes. Each node is a `Shader` whose id is its definition's name, and the nodes
that feed the shaders are in a `NodeGraph`. It reads back as the material it was written from. A
translation onto OpenPBR that MaterialX does not ship is written as the nodes it is made of, and a
mask as an `ND_ifgreatereq_float`. Without MaterialX's libraries this network is left out, with a
note.

**For the universal context**, a `UsdPreviewSurface` named `Preview`, which tools without MaterialX
read. It approximates the surface, and `read()` does not read it when the other is there:

- The base with its weight, the metalness, the roughness, the coat and its roughness, the emission
  with its luminance, the normal map and the displacement are UsdPreviewSurface's own inputs.
- A subsurface's colour is mixed into the base's by its weight.
- The index is the one whose reflectance is the specular's with its weight.
- What passes through makes the surface that much less opaque. Any other opacity is a `presence`,
  and a mask's cutoff is the `opacityThreshold`.
- An input fed by a pattern has its default, and every other input is left out, with no note.
- Blender 5.3 does not read a preview's `opacityMode`, so it imports a `presence` as a transmission.

**A material with a look** has the preview of `Look::preview`. When it is blended, the surface
shader of its network has `bool inputs:moya:blend = true`, by which moya lets what the surface
passes go straight on. MaterialX's definition has no such input, and other renderers do not read it.

**Names.** A texture's UV set and an attribute are named by the primvars they are written as. When
the meshes that wear a material hold it under different ones, the material reads the first mesh's,
with a note.

**Images** are copied into a directory beside the stage, named after it with `_textures`, or into
the package, with every tile of a set of them. One that cannot be read is named where it is, with a
note. An image already in the directory is replaced. On Windows the write waits up to two seconds
for a program that holds one open. The preview reads a PNG that the tools make in place of these: a
format other than PNG, JPEG or OpenEXR, a colour in a space other than sRGB or linear Rec. 709, and
a normal map with a strength or a green that points down. A `.usdz` holds no other format, so both
networks read the PNG there. A PNG holds values from zero to one.

**A colour that names no space** is written in linear Rec. 709, and the texture of one in sRGB,
since MaterialX takes a colour of no space as linear.

Background: [ADR-0326](../adr/scene/0326-interchange-files-carry-the-editors-openpbr-materials.md)
