# Textures and meshes

How images and models get onto the GPU, how an app refers to them, and how it lets them go.

## Textures

`resource::Textures` (from `renderer_->textures()` or `context->textures()`) uploads images and
makes them drawable.

```cpp
boost::shared_ptr<resource::Textures> textures = renderer_->textures();
std::expected<resource::TextureHandle, type::Failure> sprite = textures->texture(image);  // a v3d::image::Image
std::expected<resource::TextureHandle, type::Failure> atlas =
    textures->texture(pixels, width, height, 1);                        // raw bytes; 1 channel for a glyph atlas
uint32_t slot = textures->slot(*sprite);                                // for a DrawItem of your own
textures->release(*sprite);                                             // see Releasing resources
```

- **`texture()` returns why the device refused it**, as when memory runs out or every slot of
  the array is taken. An app that can draw without the texture logs the reason and goes on.

- A texture is uploaded as display-space `UNORM` unless you pass
  `TextureFactory::Encoding::Srgb` (see [Colour](ColourAndPost.md#colour)).
- A single-channel image is read as a coverage mask: white, with the channel as alpha.
- **A texture is read linear and clamped to the edge** unless you pass a
  `vulkan::pipeline::Sampler::Spec` as the last argument. The default suits an atlas and a
  sprite. A surface meant to tile names a repeating address mode:

  ```cpp
  vulkan::pipeline::Sampler::Spec tiling;
  tiling.address = VK_SAMPLER_ADDRESS_MODE_REPEAT;
  TextureHandle floor = textures->texture(image, TextureFactory::Encoding::Srgb, tiling);
  ```

  One sampler is made for each distinct spec and shared by every texture that names it. A
  texture is always read through its own sampler.
- `white()` is the 1×1 white texture. It is never released.
- An upload returns without waiting for the copy, and the texture is drawn from the next frame
  on.
- **`update(handle, at, pixels)` copies pixels into a region of a texture** made by
  `texture()`, or by `request()` once its image has arrived, while frames are drawing it:

  ```cpp textures->update(atlas, glm::uvec2(x, y), { .data = glyph, .width = w, .height = h, .channels = 1 }); ```

  It returns without waiting. The frames submitted before it draw what the texture held, and
  the device waits for them to finish sampling it before it copies. The frame being recorded and
  every later one draw the new pixels. The rest of the texture is kept, and so is its slot. The
  pixels have the texture's channels: 1 for a coverage mask, 3 or 4 for colour. It returns false
  and copies nothing for the white texture, a render target's image, a request still waiting, a
  handle unset or released, or a region not inside the texture.
- **Every texture is a slot in one array**, bound at set 1, which holds a few thousand textures
  or as many as the device allows, whichever is fewer. `capacity()` says how many. `texture()`
  returns a failure for one more than that.

A canvas names textures by `resource::TextureHandle`, and the renderers turn each into its slot when
they submit. A `frame::DrawItem` of your own names `material()`, the one material that binds the
array and is the same for every texture. It hands its shader `slot(texture)`, in a push constant or
in data it reads per object. **Read the slot each frame rather than keeping it**, because a texture
filled or replaced later moves to another slot. A shader declares the array as
`layout(set = 1, binding = 0) uniform sampler2D textures[]` and reads `textures[slot]`, with
`GL_EXT_nonuniform_qualifier` enabled. An index that may differ between the fragments of one draw,
such as one read per instance, is wrapped in `nonuniformEXT()`. An unset or released handle's slot
is the white texture's.

- **A float texture holds data rather than a picture.** `texture(texels)` takes four 32 bit floats
  a texel, as `TextureFactory::Texels`, and makes a texture a shader reads as stored with
  `texelFetch`, through a sampler that filters nothing. `update(handle, at, texels)` copies floats
  into a region of one, as an update of pixels does, and refuses a texture not made from floats.
  The curves text is drawn from are kept this way.

## Meshes and the mesh registry

`resource::MeshRegistry` turns a model into GPU buffers once and hands back a
`resource::MeshHandle`. A hundred props drawn from one file are one upload.

```cpp
resource::MeshRegistry meshes(logger(), renderer_->context(), assets());
std::expected<resource::MeshRegistry::Loaded, type::Failure> crate =
    meshes.load("models/crate.gltf");                             // relative to the asset root
resource::MeshHandle floor = meshes.add("floor", model);         // a model::Model built in code
const resource::MeshRegistry::Entry* entry = meshes.resolve(crate->handle);  // null once released
meshes.release(crate->handle);
```

- `load()` reads glTF. Asking for the same path again returns the same handle.
- **`load()` returns why a model could not be loaded**: the file is not a model, it holds no
  geometry or no parts, or the device refused the upload. A model that loads comes with its
  `notes`: what the glTF loader left out of the file, and each albedo drawn white, each with
  why. A model loaded before is not read again and has none.
- `add()` registers a model built in code under a name. Names and paths share one namespace.
  It can take an image per material where you have pixels instead of a file name.
- **Reading and decoding are separate from uploading.** `resource::decodeModel(assets, path)` reads
  a glTF file and decodes the albedo each material uses, and makes no device call. It returns a
  `resource::DecodedModel`, or why the file is not a model. `add(decoded)` uploads one without
  reading any file. `load(path)` is the two together, and skips decoding an albedo an entry
  already uploaded. A decoded model carries the notes `load()` returns, and an albedo that did
  not load says why in `missing`.
- An entry is drawn one *part* at a time. A part is a range of the indices, an albedo texture
  and a base colour, and is one draw.
- A texture a model names that cannot be found is drawn white, and named in the notes.
- Parts that name the same image share one texture, across all entries.
- A model with a part outside its indices or materials is refused. `load()` returns why, and
  `add()` of a model built in code throws `std::runtime_error`.
- The vertex layout is `model::Model::Vertex`: position, normal and uv, 32 bytes. A model with a
  skeleton is uploaded as `resource::MeshRegistry::SkinnedVertex`, 56 bytes, which adds four joint
  indices and four weights.
- `clip(handle, name)` returns the index of a skinned entry's animation clip, for the `clip` of an
  `animation::Mixer::Start` ([Animation.md](../Animation.md#mixer)).
- A skinned entry's `skin` keeps the model's `skeleton`, `clips` and
  [`events`](../Animation.md#events), for whatever plays the model. An event key's `event`, and that
  of a mixer's `Fired` notice, is an index into `events`. The `skin` of a static model's entry is
  null.

### Requesting a mesh

A registry made with an `asset::Worker` can request a path instead of loading it. The model is
decoded on the worker thread and uploaded by a later `poll()`, so a load costs the frame only
its upload.

```cpp
resource::MeshRegistry meshes(logger(), renderer_->context(), assets(), worker_);
resource::MeshHandle tree = meshes.request("models/tree.glb");  // resolves to nothing for now

void MyApp::tick(unsigned int delta) {
    worker_->poll();  // the decoded models arrive
    meshes.poll();    // and are uploaded, up to a byte budget
}
```

- **A requested handle resolves to nothing until a poll uploads it.** A draw skips such a
  handle, so a model still loading is not drawn. Asking for the path again returns the same
  handle.
- **`poll(budget)` uploads in request order**, at least one model when any is ready, and stops once
  the vertex, index and albedo bytes reach the budget. The default is
  `resource::MeshRegistry::DEFAULT_UPLOAD_BUDGET`, 1 MiB, the same as a texture poll's, which keeps
  a poll inside an eighth of a 60 Hz frame on the machine it was measured on. The rest wait for the
  next poll.
- **`pending(handle)` is true while a request is decoding or waiting for a poll.** A handle that
  is not pending and resolves to nothing failed or was released.
- **A file that cannot be read or uploaded is reported in the log**, since nothing waits on a
  request. Its handle resolves to nothing from then on, and the path can be requested again. The
  notes of a model that is uploaded are logged as warnings.
- **Releasing a pending handle** drops what the worker decodes for it.
- **`load()` of a pending path** uploads it at once under the same handle.
- `count()` leaves out pending requests, and `pending()` counts them.
- A registry made without a worker throws `std::logic_error` from `request()`.

### Requesting a texture

`resource::Textures` can request an image by path in the same way, once it is told where to read
from and what to decode on.

```cpp
textures->requestFrom(assets(), worker_, logger());
resource::TextureHandle sky = textures->request("textures/sky.png");  // draws white for now

void MyApp::tick(unsigned int delta) {
    worker_->poll();     // the decoded images arrive
    textures->poll();    // and are uploaded, up to a byte budget
}
```

- **A requested handle can be drawn at once, and draws white until a poll uploads it.** Its
  slot is the white texture's until then, and the texture's own from the next draw submitted
  after the poll. A canvas or a mesh naming the handle needs no change when it fills.
- **`poll(budget)` uploads in request order**, at least one image when any is ready, and stops
  once the texel bytes reach the budget. The default is `resource::Textures::DEFAULT_UPLOAD_BUDGET`,
  which `resource::MeshRegistry` shares.
- Asking for a path again returns the same handle, uploaded or not.
- **A file that cannot be read or uploaded is reported in the log**, and its handle draws white
  until it is released. The path is freed, so asking for it again reads the file again as a new
  handle.
- **Releasing a pending handle** drops what the worker decodes for it, and the path can be
  requested again as a new handle.
- `request()` takes the same encoding and sampler as `texture()`. Without `requestFrom()` it
  throws `std::logic_error`.

A registered mesh is drawn by the [lit pass](Lighting.md#the-lit-pass). Geometry an app builds
and draws itself (voxel's chunks, for instance) is a `resource::Mesh` owned by the app. A
`frame::DrawItem` refers to its buffers directly and is valid only while the mesh is alive.
`resource::Mesh::describe(&item)` fills an item's geometry fields.

## Releasing resources

**Release a handle once nothing more will be queued with it. Items queued before the release are
still drawn by their frame.** The GPU object behind the handle lives on until no frame in flight
can use it. A handle holds a slot and a generation. A released slot is reused with a new
generation, so an old handle never comes to mean something else. A released texture handle
resolves to nothing at once. A released material handle goes on resolving until the frame being
recorded at the release is submitted, so items queued before the release draw with it. It
resolves to nothing after that.

| Resource | Release with |
|---|---|
| A texture, and its material | `textures->release(handle)` |
| A registered mesh | `meshRegistry.release(handle)`. Its albedos go with the last entry naming them. |
| A post pass source | `fullScreen.release(source)`, `grade.release(source)` |
| A target registration after a resize | `textures->release(handle)`, then register again |
| A pipeline you registered | `resources->release(handle)`. A renderer of the api releases its own when it goes. |
| Your own `resource::Mesh` | Yours. Keep it alive while any draw item names it. |

**Release the renderer in `release()`.** The engine calls an app's `release()` before it
destroys the window. The GPU device keeps the window's surface alive, so the renderer must be gone
by then or the surface leaks. In `release()`:

1. Call `renderer_->shutdown()`. It waits for the GPU to finish everything in flight.
2. Drop everything you built from the context: a `resource::MeshRegistry`, a `Lit`, a
   `renderer::Grade`, your render targets and your own renderers.

`resource::MeshRegistry` may be destroyed while its meshes are still being uploaded or drawn. It
releases each one, which is destroyed once its last frame has finished, or with the context. The app
lifecycle is described in [engine/](../engine/README.md).
