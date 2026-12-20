# Models

This page is for someone writing an app against the api. It covers `model::Model`, the geometry,
materials, skeleton and clips a model file gives, and the glTF loader that builds one. Drawing a
model is in [rendering/](rendering/README.md). Terms are defined in the
[glossary](README.md#glossary).

`v3dlib_model` holds `model::Model`, and depends on `animation`. The loader is in
`v3dlib_asset_media`.

- [Three things called a mesh](#three-things-called-a-mesh)
- [model::Model](#modelmodel)
- [Skeleton](#skeleton)
- [Loading glTF](#loading-gltf)
- [Cut-out rigs in glTF](#cut-out-rigs-in-gltf)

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
  at rest.
- **Every animation in the file becomes a clip**, keeping the channels that animate the
  skeleton's joints. A file with no skeleton has no clips.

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
  `KHR_animation_pointer` channel.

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

- **`joints`** lists the joint nodes, each parent before its children. A joint's parent is the
  nearest joint above its node.
- **`slots`** are in the setup draw order, the back first. `joint` is the slot's joint node.
  `attachment` names the attachment shown at rest, and is left out for none. `color` defaults to
  white, and multiplies every part the slot shows in straight RGBA. `dark` is left out for a slot
  tinted by colour alone. `blend` is `normal`, `additive`, `multiply` or `screen`, and defaults
  to `normal`. `order` defaults to the slot's index.
- **`skins`** are the rig's skins, the default first. `attachments` lists the nodes of the
  attachments the skin gives. `joints` lists the joint nodes the skin owns.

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
| `mesh` | a mesh of triangles | `sequence` |
| `linkedMesh` | a mesh, for a viewer, whose material gives the texture and colour | `source`: the mesh node it takes its points, uvs, triangles, weights and targets from. `deform`: whether its source's deform keys bend it, default true. `sequence` |
| `clipping` | no mesh | `vertices`. `end`: the last slot clipped, by index, or -1 for the end of the order, default -1. `outside`: whether the parts outside are kept, default false |
| `boundingBox` | no mesh | `vertices` |
| `point` | no mesh, placed by its transform | none |
| `path` | no mesh | `vertices`: in handle, point and out handle of each point. `lengths`: each curve's length. `closed`, default false. `constantSpeed`, default true |

- **`vertices`** is an accessor of `VEC2` floats in the node's xy plane. Optional `joints` and
  `weights` accessors weight them, four to a vertex, as `JOINTS_0` and `WEIGHTS_0` do, with
  `joints` indexing the rig's `joints`.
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
| `/nodes/{}/extensions/V3D_rig/shear` | float2 | a joint's shear |
| `/nodes/{}/extensions/V3D_rig/inherit` | int, `STEP` | what a joint inherits |
| `/nodes/{}/extensions/V3D_rig/sequence/frame` | int, `STEP` | the frame a sequence starts from |
| `/nodes/{}/extensions/V3D_rig/sequence/mode` | int, `STEP` | how a sequence's frames run from the key |
| `/nodes/{}/extensions/V3D_rig/sequence/delay` | float, `STEP` | the seconds each frame is shown |

A bool is keyed as unsigned bytes and an int as any integer type that is not normalized, as
`KHR_animation_pointer` requires.

### What Blender writes

Blender 5.3's exporter writes the armature, the planes and skinned meshes, their materials and
textures, shape keys as morph targets, and each NLA track as a clip of the joints' and shape keys'
keys. It writes no node visibility and nothing of `V3D_rig`, and its bones run along their own y.
`api/asset/tests/generators/make_rig_fixtures.py` makes the asset suite's rigs in Blender and
then turns each joint a quarter about z so that x runs along the bone, keeping every node, key
and inverse bind matrix where it was. It writes the rest visibility, the extension, the nodes of
the attachments that have no Blender object, and the pointer keys. The editor is to write rigs
in the same form.

Background: [ADR-0069](../adr/scene/0069-models-material-parts-over-one-vertex-buffer.md)
