# Models

This page is for someone writing an app against the api. It covers `model::Model`, the geometry,
materials, skeleton, constraints, clips and events a model file gives, and the glTF loader that
builds one.
Drawing a model is in [rendering/](rendering/README.md). Terms are defined in the
[glossary](README.md#glossary).

`v3dlib_model` holds `model::Model`, and depends on `animation`. The loader is in
`v3dlib_asset_media`.

- [Three things called a mesh](#three-things-called-a-mesh)
- [model::Model](#modelmodel)
- [Skeleton](#skeleton)
- [Loading glTF](#loading-gltf)
- [Cut-out rigs in glTF](#cut-out-rigs-in-gltf)
- [Events in glTF](#events-in-gltf)
- [Constraints in glTF](#constraints-in-gltf)

## Three things called a mesh

| Type | What it is |
|---|---|
| `brep::BRep` | Half-edge topology the editor models with. See [editor/](../editor/README.md). |
| `model::Model` | Interleaved vertices, indices, materials and parts: what a model file loads into. |
| The renderer's mesh | Two device buffers, made from a `model::Model`. See [rendering/](rendering/README.md). |

## model::Model

`model::Model` ([api/model/Model.h](../../api/model/Model.h)) holds one vertex array and one index
list for a whole file, so a model is one upload.

- **`Vertex`** is a position, a normal and a uv, interleaved: 32 bytes. This layout is an
  agreement between the loader and whatever pipeline draws it. The device does not check it;
  a device mesh takes bytes and a count, and the stride belongs to the pipeline.
- **`Material`** is a base colour and `baseColourTexture`, the name the file gave its image.
  The model names the image and does not hold its pixels. The app loads the image through the
  asset manager. An image embedded in the file arrives decoded on the asset instead; see
  [Loading glTF](#loading-gltf).
- **`Part`** is a range of the index list (`firstIndex`, `indexCount`) and a material index.
  Every index is in exactly one part, and a loaded model has at least one. Draw a model as one
  draw per part.
- **`skeleton()`, `influences()` and `clips()`** are empty for a static model. A skinned model
  has a `Skeleton`, one `Influence` per vertex in a separate array parallel to the vertices,
  and its animation clips.
- **`events()`** defines what the clips' event keys name, as
  [Animation.md](Animation.md#events) describes. It is empty for a file that defines none.
- `vertexBytes()` is the size of the vertex array, for creating a device buffer. `empty()` is
  true when there is no geometry.

## Skeleton

`animation::Skeleton` ([api/animation/Skeleton.h](../../api/animation/Skeleton.h)) is the list
of joints a skinned model is bent by.

- **Every parent comes before its children.** A pose can therefore be made global in one pass
  from the front.
- Each `Joint` has a name, a parent index (or -1), a rest translation, rotation and scale local
  to its parent, and an `inverseBind` matrix. The inverse bind takes a vertex from model space
  into the joint's space as it stood when the model was bound.
- `root` is the transform above the root joints, such as an armature's scale. No clip animates
  it.
- `constraints` pose the joints after the clips have, in the order they are listed.
  [Animation.md](Animation.md#constraints) describes them. It is empty for a file that gives none.
- An `Influence` names up to four joints and their weights, which sum to one.

## Loading glTF

The glTF loader ([api/asset/media/loader/Gltf.h](../../api/asset/media/loader/Gltf.h)) reads
`.gltf` and `.glb` files into an `asset::media::kind::Model`. Its `model()` is a `model::Model`,
described [above](#modelmodel). It merges the whole file into one model for drawing. To read a
file as a scene that keeps its nodes, cameras and lights apart, use
[interchange](Interchange.md) instead.

### What the loader builds

- **One model per file**, with one vertex array and one index list. The loader walks the file's
  scene from its root nodes and merges every mesh a node names, placed by the node's world
  matrix. Normals are turned by that matrix's inverse transpose.
- The scene is the file's default scene, or its first, or every root node when it has none.
- **A mesh named by two nodes is merged twice.** A file that reuses one mesh many times makes a
  larger upload than the file.
- **Primitives that share a material become one part**, in the order the loader reaches them.
  Parts are in the order their materials first appear. A primitive with no material uses a
  default one.
- Positions are required. Normals and uvs are read where a primitive has them, and are zero
  where it does not.
- A primitive with no indices gets a sequential run, so the model is always indexed.
- Triangle strips and fans become triangle lists, wound as glTF winds them. A primitive of
  points or lines is left out with a note, because a model holds triangles.
- A file that does not read or parse is refused, and the reason says which.
- **The file and every buffer it names are read through `asset::readFile`**, as any other asset
  is. A buffer's uri is resolved beside the file, with its percent-escapes decoded, so
  `external%20buffer.bin` is the file `external buffer.bin` next to the `.gltf`.
- **A file that fails validation is refused with that reason.** The loader validates before it
  reads an accessor, so an accessor that runs past its buffer view, or an index past the last
  vertex, rejects the whole file.
- **What the file holds that the model cannot is noted.** `kind::Model::notes()` lists it, a
  line each with the reason, and the loader logs each line as a warning. It is empty when the
  model holds the whole file.

### Materials and textures

**Only the base colour is read**, from the metallic-roughness model.

- **A texture the file names arrives as a name**, in `Material::baseColourTexture`. The name is
  the file's uri with its percent-escapes decoded, so `my%20texture.png` arrives as
  `my texture.png`. It is relative to the model file. It is resolved through the asset
  manager and uploaded by whoever draws the model: the renderer's `MeshRegistry` does this for
  a model it loads. The model never holds the pixels of a named texture.
- **A texture the file embeds arrives decoded.** A `.glb` stores images in its own buffer, and a
  `.gltf` may inline one as a data uri, whose `data:image/png` or `data:image/jpeg` prefix
  states its type when the file gives no `mimeType`. Neither has a name to give, so the loader
  decodes it and `kind::Model::baseColourImage(material)` returns it. It is null for a named
  texture or no texture.
- An embedded image in a format glTF does not allow, one that does not decode, or one with
  neither a buffer view nor a uri, costs the model that texture. The note names the material
  and the reason, and the model still loads.

### Skins and animation

- **The first skin** any mesh in the scene is bound to becomes the model's skeleton. Its joints
  are reordered so that every parent comes before its children.
- **Nodes between two joints are folded into the lower one.** A group that stands between a joint
  and the nearest joint above it moves, turns and scales that joint, at rest and in a clip. The
  skeleton's root is the place of what the first root joint is under, and what another root joint
  is under is folded into it in the same way. A joint has no shear, so a shear that such a node
  gives is left out, with a note, and the joint takes the nearest turn.
- **A skin with fewer inverse bind matrices than joints is refused** with a reason, and so is
  one whose inverse bind matrices are not 4x4 matrices. A skin with no inverse bind
  matrices binds each joint by the identity.
- Every vertex gets an influence. **Four influences per vertex are read**, and a second set of
  joints and weights is dropped.
- **A weight given to a joint the skin does not have is left out**, with a note. The
  vertex's other weights are scaled to sum to one. A vertex left with no weight follows the
  first root.
- **A skinned mesh is placed by its joints, not by its node.**
- **An unskinned mesh in a skinned file follows the nearest joint above it rigidly**, or the
  first root joint if it is under none. It stands where its node puts it while that joint is
  at rest. It does not move with the keys of a node between two joints, and a note says so.
- **Every animation in the file becomes a clip**, keeping the channels that animate the
  skeleton's joints and the nodes folded into them. The keys of any other node are left out, with a
  note. A file with no skeleton has no clips.
- **Keys stay as the file has them** on a joint with no node between, and on one below still nodes
  that scale every axis alike. Any other joint that has a node between it and the one above is
  sampled into linear keys of its translation, rotation and scale. They are at each of the file's
  keys, and at 60 a second between them, or at fewer in an animation longer than about 18 minutes.
  A stepped key stays a step.
- **The model's events, and each clip's keys of them**, are read from the engine's extension, as
  [Events in glTF](#events-in-gltf) describes. The keys of a file with no skeleton are left out,
  with a note.
- **The skeleton's constraints, and each clip's keys of them**, are read from it too, as
  [Constraints in glTF](#constraints-in-gltf) describes.

### Drawing a model

A `model::Model` holds no device resources. To draw it, register it with the renderer's
`MeshRegistry`, which uploads it once per path. [rendering/](rendering/README.md) covers that.

## Cut-out rigs in glTF

A cut-out rig, as [Animation.md](Animation.md) describes it, is stored in glTF. Standard glTF
holds every fact it can hold exactly, and the engine's extension `V3D_rig` holds the rest. A
viewer without `V3D_rig` support shows the figure in its setup pose with the attachments it
shows at rest, and plays its joints.

### What standard glTF holds

- **The rig's space** is the space of the node that holds its root joints. The figure lies in
  that space's xy plane, with y up and +z toward the viewer.
- **A joint is a node.** Its translation, rotation and scale are the joint's, read in the xy
  plane. Its rotation turns about z alone. **A joint's x axis runs along its bone**, so its length
  is measured along x.
- **A region is a node with a mesh of one quad**, a child of its slot's joint. The node places
  it. The quad's extent gives its size, and its uvs give the rectangle of the texture it shows.
  The material's base colour texture is the texture, and its base colour factor is the
  attachment's colour.
- **A mesh is a node with a mesh of triangles**, skinned to the rig's joints, or a child of its
  slot's joint when it is not weighted. Its uvs, texture and colour are read as a region's. Its
  morph targets are its deform targets.
- **Rest visibility is `KHR_node_visibility`.** Every attachment node with a mesh is hidden,
  but the setup attachments of the first skin.
- **Each animation is a clip.** A joint's translation, rotation and scale are keyed on its node,
  and a deform weight by the mesh node's `weights`. Every other key is a
  `KHR_animation_pointer` channel. A channel that names no node keys nothing, and is ignored.

### The extension

`V3D_rig` at the top of the file lists the rigs. Each refers to nodes by index.

```json
"extensions": { "V3D_rig": { "rigs": [ {
    "name": "figure",
    "joints": [ 2, 3, 4 ],
    "slots": [ { "name": "hand", "joint": 4, "attachment": "open",
                 "color": [ 1, 1, 1, 1 ], "dark": [ 0, 0, 0 ], "blend": "normal", "order": 0 } ],
    "skins": [ { "name": "default", "attachments": [ 5, 6 ], "joints": [ ] } ]
} ] } }
```

- **`lit`** says whether a scene's lights light the figure. It may be left out, and the figure then
  shows its own colours. A game may ignore it.
- **`joints`** lists the joint nodes, each parent before its children. A joint's parent is the
  nearest joint above its node.
- **`slots`** are in the setup draw order, the back first. `joint` is the slot's joint node.
  `attachment` names the attachment shown at rest, and is left out for none. `color` defaults to
  white, and multiplies every part the slot shows in straight RGBA. `dark` is left out for a slot
  tinted by colour alone. `blend` is `normal`, `additive`, `multiply` or `screen`, and defaults
  to `normal`. `order` defaults to the slot's index.
- **`skins`** are the rig's skins, the default first. `attachments` lists the nodes of the
  attachments the skin gives. `joints` lists the joint nodes the skin owns, and `constraints` the
  constraints, by index.
- **`events`** are what the rig's clips report, and may be left out.
  [Events in glTF](#events-in-gltf) lists their fields.
- **`constraints`** pose the rig's joints after its clips, and may be left out.
  [Constraints in glTF](#constraints-in-gltf) lists their fields.

`V3D_rig` on a joint node holds what a node's transform cannot. Each field is optional.

| Field | Holds | Default |
|---|---|---|
| `shear` | the turn of the x and y axes, in radians | `[0, 0]` |
| `inherit` | what the joint takes from its parent: 0 everything, 1 translation only, 2 no rotation or reflection, 3 no scale, 4 no scale or reflection | 0 |
| `length` | the bone's length along x | 0 |

`V3D_rig` on an attachment node gives its `type`, its `slot` by index, and its `name` among the
slot's names. A skin gives the slot that name through this node. The other fields depend on the
type.

| `type` | The node | Its fields |
|---|---|---|
| `region` | a mesh of one quad | `sequence` |
| `mesh` | a mesh of triangles | `rectangle`, `sequence` |
| `linkedMesh` | a mesh, for a viewer, whose material gives the texture and colour | `source`: the mesh node it takes its points, uvs, triangles, weights and targets from. `deform`: whether its source's deform keys bend it, default true. When false, the `weights` of its own node do. `rectangle`, `sequence` |
| `clipping` | no mesh | `vertices`. `end`: the last slot clipped, by index, or -1 for the end of the order, default -1. `outside`: whether the parts outside are kept, default false |
| `boundingBox` | no mesh | `vertices` |
| `point` | no mesh, placed by its transform | none |
| `path` | no mesh | `vertices`: in handle, point and out handle of each point. `lengths`: each curve's length. `closed`, default false. `constantSpeed`, default true |

- **`vertices`** is an accessor of `VEC2` floats in the node's xy plane. Optional `joints` and
  `weights` accessors weight them, four to a vertex, as `JOINTS_0` and `WEIGHTS_0` do, with
  `joints` indexing the rig's `joints`.
- **`inverseBindMatrices`** binds weighted `vertices` in a pose of their own, as a skin's matrices
  bind a mesh. It is an accessor of `MAT4` floats, one for each of the rig's `joints` in their
  order. The vertices are then in the space the matrices are measured from, and the node's
  transform does not move them. Without it they are placed by their node, and bound at the setup
  pose.
- **`rectangle`** is the part of its texture a mesh stands for: an object with the `min` and `max`
  of a rectangle in the texture's uvs. The mesh's uvs lie within it. Without it a mesh stands for
  the part its uvs span.
- **`sequence`** holds `frames`, each a `texture` index with the `min` and `max` of its rectangle
  in uvs. `frame` is the frame shown at rest, `mode` how the frames run, and `delay` the seconds
  each is shown. The modes are 0 hold, 1 once, 2 loop, 3 pingpong, 4 once reversed, 5 loop
  reversed and 6 pingpong reversed. The node's own material shows the setup frame.
- **The space an attachment is placed in is its joint's as the rig poses it**, with the joint's
  shear and inheritance. A viewer without the extension places it without them.

### What a clip keys through pointers

| Pointer | Type | Keys |
|---|---|---|
| `/nodes/{}/extensions/KHR_node_visibility/visible` | bool, `STEP` | the attachment a slot shows. The slot shows the attachment made visible, and none when its shown attachment is hidden |
| `/extensions/V3D_rig/rigs/{}/slots/{}/color` | float4 | a slot's colour |
| `/extensions/V3D_rig/rigs/{}/slots/{}/dark` | float3 | a slot's dark colour |
| `/extensions/V3D_rig/rigs/{}/slots/{}/order` | int, `STEP` | the draw order. The slots are drawn by rising order, and slots of equal order in the setup order |
| `/extensions/V3D_rig/rigs/{}/constraints/{}/{field}` | the field's, a bool as `STEP` | a number or a switch of a constraint, as [Constraints in glTF](#constraints-in-gltf) lists |
| `/nodes/{}/extensions/V3D_rig/shear` | float2 | a joint's shear |
| `/nodes/{}/extensions/V3D_rig/inherit` | int, `STEP` | what a joint inherits |
| `/nodes/{}/extensions/V3D_rig/sequence/frame` | int, `STEP` | the frame a sequence starts from |
| `/nodes/{}/extensions/V3D_rig/sequence/mode` | int, `STEP` | how a sequence's frames run from the key |
| `/nodes/{}/extensions/V3D_rig/sequence/delay` | float, `STEP` | the seconds each frame is shown |

A bool is keyed as unsigned bytes and an int as any integer type that is not normalized, as
`KHR_animation_pointer` requires.

### Reading a rig

`asset::media::registerLoaders()` registers `loader::GltfRig` for `.gltf` and `.glb` beside the
model loader. A caller reads a file's rigs by asking for a `kind::Rig`; `load(name)` with no
kind reads the same file as a `kind::Model`.

It reads them through `interchange_rig`, as
[the interchange reader](Interchange.md#rigs-in-gltf) does.

```cpp
auto loaded = assets()->load<v3d::asset::media::kind::Rig>("figure.glb");
const auto& figure = loaded.value()->figures()[0];   // .rig, .clips
```

- **Each rig in `V3D_rig` is one `kind::Rig::Figure`**, an `animation::rig::Rig` and its clips, in
  the order the extension lists them. Its attachments are the nodes its skins list, each read
  once however many skins list it.
- **A joint's setup is its node's translation, rotation and scale** where its node is a child of
  its parent joint's or of the rig's space, and the transform between the two otherwise. Only the
  first form plays the node's keys. The keys of a joint with a node between it and its parent
  are left out, and noted.
- **A skinned mesh keeps its skin's binds.** Its points and its deform targets' offsets are as the
  file has them, and each joint that weights a point has [a bind](Animation.md#cut-out-rigs) from
  the skin's inverse bind matrix. The points stand at the setup pose where glTF skins them, whatever
  pose they were bound in. A joint's shear and what it inherits are not in its node, so its bind
  takes up the difference they make at the setup pose. The same holds for `vertices` with
  `inverseBindMatrices`.
- **Any other point is in the rig's space at the setup pose.** One with no weights, and a region or
  a point attachment, is placed in its slot's joint's space by the file, and that space is the
  joint's as the rig sets it up, shear included. A deform target's offsets turn with their points.
- **A region's image is the rectangle its quad's uvs span.** The quad's least x and greatest y
  show the image's top left, as a texture's rows run down, and a region whose uvs run another way
  is refused. A mesh's image is its `rectangle`, or else the one its uvs span. Each point's uvs run
  from 0 to 1 across it, so a linked mesh shows its own rectangle through its own mesh's uvs. A
  sequence's frames give its images instead.
- **A mesh's deform targets are named by its `extras.targetNames`.** One the file does not name has
  an empty name. A name that is taken is numbered, as `wave_1`.
- **A texture is named by its uri**, for a texture in another file, **or else by its image's
  name**. An image with no name, or with one another image has, is "image N" for the file's image
  N. The pixels of a texture stored in the file arrive decoded on `kind::Rig::texture(name)`.
- **Each animation that keys a rig is one clip of it**, under the animation's name. A joint's
  rotation keys become angles about z. Each is turned the short way from the one before, and the
  first from the setup angle. A turn past half a circle so runs on, from 180° to 250° rather
  than to -110°.
- **A slot shows the attachment a visibility key makes visible**, and none once the one it shows
  is hidden. Where a key makes two of a slot's attachments visible at one time, the slot shows
  the one listed last. **The slots' order keys become one key of the whole draw order** at each
  of their times, each slot holding its last order key, or its order at rest before its first.
  A sequence's mode, frame and delay keys become one key at each of their times in the same way.
- **What no rig holds is left out and noted.** That is a key of a node that is not a joint or
  an attachment, and a node's own keys of anything but a joint's transform or a mesh's weights.
  It is also a pointer outside `V3D_rig` and `KHR_node_visibility`. Each note is on
  `kind::Rig::notes()`.

A file is refused with the reason, and loads as nothing, when:

- it has no `V3D_rig`, or a field of it is of the wrong type
- a joint comes before its parent, is listed twice, or the root joints do not share one parent
- a slot stands on a node that is not a joint, shows at rest a name no skin gives it, or has an
  order at rest below the slot before it
- a skin lists a node with no attachment, gives a slot two attachments of one name, or owns a
  node that is not a joint
- an attachment is on a slot the rig lacks, has a type the rig does not hold, or a clipping
  polygon ends at a slot the rig lacks
- a region is not one quad of one primitive, or a mesh is not one primitive of triangles with
  positions and uvs
- a mesh's `rectangle` is not an object with a `min` and a `max`, is empty, or does not hold all of
  the mesh's uvs
- a mesh's triangles, weights or targets do not match its points, or it is weighted to a node
  that is not a joint. A count that does not match is found by the file's own check first.
- `inverseBindMatrices` are given with no weights, or do not give a matrix to each of the rig's
  joints
- a linked mesh's source is not one of the rig's meshes
- a sequence shows a texture the file lacks, or at rest a frame it lacks
- a key names a slot or a node the file lacks, or keys `V3D_rig` on a node that is not a joint
  or an attachment with a sequence
- a key holds an inheritance, a mode, a frame or an order out of range, or keys a whole number
  or a choice as a cubic spline
- a channel's times do not rise, or its values are not the width its pointer keys
- an event or an event key is broken, as [Events in glTF](#events-in-gltf) lists
- a constraint, a key of one or a reset is broken, as
  [Constraints in glTF](#constraints-in-gltf) lists

### What Blender writes

Blender 5.3's exporter writes the armature, the planes and skinned meshes, their materials and
textures, shape keys as morph targets, and each NLA track as a clip of the joints' and shape keys'
keys. It writes no node visibility and nothing of `V3D_rig`, and its bones run along their own y.
`api/asset/tests/generators/make_rig_fixtures.py` makes the asset suite's rigs in Blender and
then turns each joint a quarter about z so that x runs along the bone, keeping every node, key
and inverse bind matrix where it was. It writes the rest visibility, the extension, the nodes of
the attachments that have no Blender object, and the pointer keys. It writes each marker on
Blender's timeline as a key of the event the marker is named for, at the marker's frame. A marker
holds a name and a frame alone, so the values a key overrides are written by the script.
[The interchange writer](Interchange.md#rigs-written-as-gltf) writes rigs in the same form.

## Events in glTF

glTF has no field for a timed event, so `V3D_rig` holds the events of a model and of a rig, as
[Animation.md](Animation.md#events) describes them. The extension at the top of the file defines
them: a model's in `events`, and a rig's in the `events` of its entry in `rigs`. A file with a model
alone has no `rigs`.

```json
"extensions": { "V3D_rig": {
    "events": [ { "name": "land", "integer": 1 } ],
    "rigs": [ { "name": "figure",
                "events": [ { "name": "swish", "sound": "sounds/swish.wav", "volume": 0.5 } ] } ]
} }
```

`V3D_rig` on an animation keys the events in the same two places. Entry N of its `rigs` keys the
events of the file's rig N, and is an empty object for a rig with no keys.

```json
"animations": [ { "name": "walk", "extensions": { "V3D_rig": {
    "events": [ { "time": 0.25, "event": 0, "integer": 3 } ],
    "rigs": [ { "events": [ { "time": 0.5, "event": 0 } ] } ]
} } } ]
```

| Field | On | Holds | When left out |
|---|---|---|---|
| `name` | an event | its name, which no other event of the same model or rig has | the file is refused |
| `sound` | an event | the path of an audio event's sound, which the loader does not open | not an audio event |
| `time` | a key | the seconds into the clip | the file is refused |
| `event` | a key | an index into the `events` of the key's model or rig | the file is refused |
| `integer` | both | a whole number of 32 bits | 0 |
| `number` | both | a number | 0 |
| `text` | both | a string | empty |
| `volume` | both | the sound's volume, 1 for unchanged | 1 |
| `balance` | both | the sound's balance, from -1 on the left to 1 on the right | 0 |

- **A value left out of a key is its event's**, and one left out of an event is the table's.
- **Keys are listed in the order of their times.** Two can share a time.
- **A volume and a balance are read as the file gives them**, and are not held to the ranges above.
- **A clip lasts until its last key**, an event's included. An animation that keys only a rig's
  events is a clip of that rig.
- **Each loader reads its own.** A file loaded as a `kind::Model` gives the model's events, and one
  loaded as a `kind::Rig` gives its rigs'.

A file is refused with the reason, and loads as nothing, when:

- an event has no name, or another event's name
- a key names no event, has no time or a negative one, or comes before the key listed before it
- a field is of the wrong kind, or a number is outside the range of the type that holds it
- an animation keys more rigs than the file has

## Constraints in glTF

`V3D_rig` holds the constraints of a model's skeleton and of a rig, as
[Animation.md](Animation.md#constraints) describes them. A model's are in `constraints` at the top
of the extension, and a rig's in the `constraints` of its entry in `rigs`. They solve in the order
they are listed. A file with a model alone has no `rigs`.

```json
"extensions": { "V3D_rig": { "constraints": [
    { "name": "leg", "type": "ik", "joints": [ 11, 10 ], "target": 2, "pole": 4, "tip": [ 0, 0.96, 0 ] },
    { "name": "tail", "type": "path", "joints": [ 9, 8, 7, 6 ], "target": 5, "turn": "chain", "vertices": 30 },
    { "name": "ear", "type": "physics", "joint": 0, "tip": [ 0, 0.4, 0 ], "strength": 60 }
] } }
```

A joint is named by its node's index. Every constraint has these fields:

| Field | Holds | Default |
|---|---|---|
| `type` | `ik`, `chainIk`, `transform`, `mapping`, `path`, `physics` or `slider` | none, and it has to be given |
| `name` | what an editor shows | empty |
| `weight` | how much of the constraint shows, from 0 to 1 | 1 |
| `on` | whether it solves | true |

The others depend on the type. A field marked `*` has to be given. "Vector" is three numbers for a
model and two for a rig.

| `type` | Field | Holds | Default |
|---|---|---|---|
| `ik` | `joints`* | one joint, or two with the second below the first | |
| | `target`* | the joint to reach for | |
| | `pole` | the joint a chain of two bends towards, and that the `side` of one joint faces. A model's alone | none |
| | `side` | the direction in a single joint's own space that turns to face the pole, a vector. A model's alone | none, and the joint makes the shortest turn |
| | `tip`* | the chain's end, in its last joint's space. A model's alone | |
| | `length` | the chain's end along its last joint's x. A rig's alone | the joint's `length` |
| | `softness` | how soon the chain slows as it straightens | 0 |
| | `bend`, `compress`, `stretch`, `uniform` | the solver's switches | true, false, false, false |
| `chainIk` | `joints`* | the joints that bend, each below the one before it | |
| | `target`* | the joint to reach for | |
| | `pole` | the joint the chain bends towards. A model's alone | none |
| | `tip`* | the chain's end, in its last joint's space. A model's alone | |
| | `length` | the chain's end along its last joint's x. A rig's alone | the joint's `length` |
| | `softness` | how soon the chain slows as it straightens | 0 |
| `transform` | `joints`* | the joints that follow | |
| | `target`* | the joint they follow | |
| | `targetSpace`, `jointSpace` | `world` or `local` | `world` |
| | `translation`, `scale` | the weight of each axis, a vector | ones |
| | `rotation`, `shear` | a weight. `shear` is a rig's alone | 1 |
| | `offsetTranslation`, `offsetScale` | what moves and what multiplies the place the joints follow, along the target's own axes, each a vector | zeros, ones |
| | `offsetRotation` | a quaternion as x, y, z and w for a model, radians for a rig | no turn |
| | `offsetShear` | two numbers in radians. A rig's alone | zeros |
| | `add` | whether the joints add the target's movement from rest to their own | false |
| `mapping` | `source`*, `joint`* | the joint read, and the joint posed | |
| | `sourceProperty`, `jointProperty` | `translationX`, `Y` or `Z`, `rotationX`, `Y` or `Z`, or `scaleX`, `Y` or `Z` for a model. `translationX`, `translationY`, `rotation`, `scaleX`, `scaleY` or `shearY` for a rig | `translationX` |
| | `sourceSpace`, `jointSpace` | `world` or `local` | `local` |
| | `inputStart`, `inputEnd`, `outputStart`, `outputEnd` | the range read, and the range it gives | 0, 1, 0, 1 |
| | `add`, `clamp` | the solver's switches | false, true |
| `path` | `joints`* | the joints laid, each after any joint above it | |
| | `target`* | the joint the curve moves with. A model's alone | |
| | `vertices`* | an accessor of `VEC3` floats in the target's space: the in handle, the point and the out handle of each point. A model's alone | |
| | `closed`, `axis` | whether the curve is closed, and the axis of a joint that is turned along it. A model's alone | false, `[0, 1, 0]` |
| | `slot`* | the slot whose path attachment is followed, by index. A rig's alone | |
| | `positionMeasure`, `spacingMeasure` | `fraction` or `length` | `fraction`, `length` |
| | `turn` | `tangent` or `chain` | `tangent` |
| | `position`, `spacing` | where the first joint stands, and how far apart they are | 0 |
| | `translation`, `rotation` | the weight of each axis, a vector, and a weight | ones |
| | `offset` | the angle added to each joint, in radians. A rig's alone | 0 |
| `physics` | `joint`* | the joint that springs | |
| | `tip`* | a point along it, in its space. A model's alone | |
| | `inertia`, `strength`, `damping`, `mass`, `wind`, `gravity`, `limit` | the spring's tuning, in the units of [the solver](Animation.md#springing-a-joint) | the solver's |
| | `translation` | the weight of each axis, a vector | zeros |
| | `rotation`, `scale`, `shear` | weights. `shear` is a rig's alone | 1, 0, 0 |
| `slider` | `animation`* | the animation it slides through, by its index in the file | |
| | `source`, `sourceProperty`, `sourceSpace` | the joint that moves it, as a mapping's | none, and `time` moves it |
| | `reference` | the time of the frame that `add` measures the change from | 0 |
| | `time` | the time shown without a source | 0 |
| | `inputStart`, `inputEnd`, `timeStart` | the range read, and the time it starts from | 0, 1, 0 |
| | `timeEnd` | the time it ends at | the animation's end |
| | `add`, `loop` | the solver's switches | false |

- **A model's constraints name joints of its first skin**, the one its skeleton is read from. The
  [interchange writer](Interchange.md#constraints-written-as-gltf) gives that skin a joint for each
  target it lacks, which no point follows.
- **A skin of a rig owns constraints** by listing their indices in its own `constraints`.
- **What a constraint measures from rest is worked out by the reader**, and is in no field. That is
  the place of a transform's target. On a model it is also the turn of each joint a mapping or a
  slider's source names. Each is read with no constraint solved.
- **Each loader reads its own.** A file loaded as a `kind::Model` gives the model's constraints, and
  one loaded as a `kind::Rig` gives its rigs'.
- **A model's path in a chain has a joint at its end.** A skeleton's joint has no length of its own,
  so each is as long as the distance to the next one listed.

### Keying a constraint in a file

A clip keys a field with a pointer, `/extensions/V3D_rig/constraints/{}/{field}` for a model and
`/extensions/V3D_rig/rigs/{}/constraints/{}/{field}` for a rig. A number is keyed as a float, a
vector as a `VEC2` or a `VEC3`, a quaternion as a `VEC4`, and a switch as a bool with `STEP`. These
fields can be keyed:

| `type` | Fields |
|---|---|
| every one | `weight`, `on` |
| `ik` | `softness`, `bend`, `compress`, `stretch`, `uniform` |
| `chainIk` | `softness` |
| `transform` | `translation`, `rotation`, `scale`, `shear`, each `offset`, `add` |
| `mapping` | `inputStart`, `inputEnd`, `outputStart`, `outputEnd`, `add`, `clamp` |
| `path` | `position`, `spacing`, `translation`, `rotation`, `offset` |
| `physics` | the spring's tuning, `translation`, `rotation`, `scale`, `shear` |
| `slider` | `time`, `inputStart`, `inputEnd`, `timeStart`, `timeEnd`, `add`, `loop` |

`V3D_rig` on an animation puts springs at rest, in `resets` for a model and in the `resets` of the
rig's entry in `rigs`. `constraint` is left out for every spring.

```json
"animations": [ { "name": "land", "extensions": { "V3D_rig": {
    "resets": [ { "time": 0.5, "constraint": 2 } ],
    "rigs": [ { "resets": [ { "time": 0 } ] } ]
} } } ]
```

A clip lasts until its last key, a constraint's and a reset's included. A slider's clip is the whole
clip of its animation, which also stays in the file's list of clips.

A file is refused with the reason, and loads as nothing, when:

- a model has constraints and no skeleton
- a constraint is of no type listed above, lacks a field it needs, or has a field of the wrong kind
- a constraint names a node that is not a joint, or lists one twice
- a target or a pole is one of the joints posed, or below one
- an `ik` has more than two joints, or its second does not stand below its first
- a `chainIk` lists a joint that does not stand below the one before it
- a path lists a joint before one above it, its points make no curve, its axis has no direction, or
  no skin gives its slot a path
- a slider names an animation the file lacks, or one that keys no joint of the model or nothing of
  the rig
- a skin lists a constraint its rig lacks
- a key names a constraint the file lacks or a field that cannot be keyed, or its values do not
  match the field
- a reset has no time or a negative one, comes before the one listed before it, or names a
  constraint that is not of the type `physics`

`api/asset/tests/generators/make_constraint_fixture.py` writes such a file from Blender. It turns an
IK constraint on two bones, a Copy Transforms constraint and a Spline IK constraint into the
extension's, and Blender's exporter bakes any other into its bone's keys. The script prints which
those are. Blender has no spring, so the script sets one up itself.

Background: [ADR-0069](../adr/scene/0069-models-material-parts-over-one-vertex-buffer.md),
[ADR-0317](../adr/scene/0317-animation-clips-key-named-events-with-default-values.md),
[ADR-0318](../adr/scene/0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md)
