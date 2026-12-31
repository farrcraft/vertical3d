# Memory and resources

How GPU memory is allocated, how buffers, depth buffers and textures are made, and how a
resource is released while frames that use it may still be in flight.

## Depth buffers

`vulkan::frame::DepthBuffer` is a depth image, its view, and (when sampled) a sampler.

**The window's depth buffer.** `DeviceContext` owns one, sized by the context's extent. It is
allocated the first frame a pass on the swapchain asks for depth, and never otherwise, so a 2D
app pays nothing. When `describe()` gives the context a new extent, the depth buffer is replaced
by one of that size and the old one is retired through the ring.
`DeviceContext::depthFormat()` is known from the device before the image exists, so pipelines
can be built first. Every pass on the swapchain that tests depth shares this one image.

**Format choice.** `DepthBuffer::chooseFormat(physical, sampled)` returns the first of
`D32_SFLOAT`, `D32_SFLOAT_S8_UINT`, `D24_UNORM_S8_UINT` whose optimal-tiling features include
`DEPTH_STENCIL_ATTACHMENT`. With `sampled` true it also requires `SAMPLED_IMAGE`, which can give a
different answer: a device may draw depth into a format without letting a shader sample it.
`stencil()` says whether the format has a stencil aspect. Nothing uses the stencil aspect, and
every depth barrier names only the depth aspect: into `DEPTH_ATTACHMENT_OPTIMAL` or
`DEPTH_READ_ONLY_OPTIMAL`, and into and out of `TRANSFER_SRC_OPTIMAL` for a readback. For a
combined format each of those is valid only because the device enables
`separateDepthStencilLayouts`. Naming the stencil aspect with the first two would be an error,
because those layouts are depth-only.

**Sampled depth** is chosen at construction and cannot be switched on later, because it can
change the format. A sampled buffer:

- uses the sampled format list,
- adds `SAMPLED` and `TRANSFER_SRC` usage (the second so it can be captured),
- has a sampler clamped to a **white border**, so a shadow lookup outside the light's frustum
  reads as lit,
- filters with `NEAREST`, so each read is one stored depth. The cel shader averages a 3x3 set
  of comparisons itself, and a device need not support linear filtering of a depth format,
- is left in `DEPTH_READ_ONLY_OPTIMAL` by the recorder after its last writer. That layout allows
  the depth aspect to be sampled and depth-tested at the same time,
- is arrayed: its view is a 2D array view over every layer, read as a `sampler2DArray`, with one
  layer or several. Each layer also has a 2D view of its own, which a pass attaches to draw into
  that layer alone (`DepthBuffer::view(layer)`).

**Layers.** `memory::Image::Spec` takes a layer count and whether the image is arrayed. An image
of more than one layer is always arrayed. An arrayed image's `view()` is the array view, and
`layerView(n)` the 2D view of layer n. A depth buffer of more than one layer must be sampled,
since only a reader can tell its layers apart. Every barrier names all the layers of an image,
so a layered target changes layout in one barrier.

`pipeline::Texture::descriptor()` names `DEPTH_READ_ONLY_OPTIMAL` for a depth image wherever one
is sampled, a canvas included. The swapchain's depth buffer is never sampled.

A pass that samples a target's depth and draws into it in the same frame breaks the read-only
promise. The recorder cannot detect it; the validation layer reports it.

**Render targets** own a depth buffer per image slot, sized with the target. `frame::RenderTarget`
throws when it has no colour and no sampled depth, and when it has more than one layer and a
colour image or no sampled depth. Its images, on resize or destruction, are
retired through the ring rather than destroyed at once. A target of more than one image clears
every slot at construction and leaves it readable (`ready()`), so `previous()` is defined on the
first frame. `clear()` does the same for any target, every layer included.

## Memory

Every buffer and image gets memory from `vulkan::memory::Allocator`, owned by the `Device` and
built once the logical device exists.

| `Allocator::Kind` | Behaviour |
|---|---|
| `Suballocated` (default) | Regions of larger blocks through the Vulkan Memory Allocator (VMA). Every app in the tree uses it. |
| `Direct` | One `vkAllocateMemory` per resource. Only the tests use it. |

A consumer chooses the kind in the `Device` constructor. `WindowRenderer` and `WindowContext`
take it too, and pass it to the device they build.

**Suballocation is the default because making device memory is slow, and limited.** A world
that streams makes buffers and images during play, and with one allocation each, making the
memory costs more than the upload. A device also caps live allocations at
`maxMemoryAllocationCount`, often 4096. A poll that fills the allocator's last block of a memory
type pays for a new one, which is the slowest poll a stream has.

Background: [ADR-0053](../../adr/rendering/0053-memory-optional-vma-suballocation.md),
[ADR-0110](../../adr/rendering/0110-memory-suballocate-by-default.md)

- A resource holds a `memory::Allocation` (block, offset, size, VMA handle), not a
  `VkDeviceMemory`. A suballocated region starts part way into a shared block, so mapping and
  freeing go through the allocator.
- **`Allocator::bind(buffer or image, properties, &allocation)` allocates and binds in one call.**
  A resource never chooses a memory type itself. **It never throws.** When no memory type has
  the properties it returns `VK_ERROR_FEATURE_NOT_PRESENT`, from either kind of allocator, and
  for an allocation that failed it returns that `VkResult`. A resource that made a buffer or an
  image destroys it when `bind()` fails, so nothing is left on the device.
- **A constructor that makes several handles destroys the ones it made before it rethrows.**
  Nothing runs the destructor of an object whose constructor threw. `Swapchain` and
  `Presenter` do this.
- `free()` on an allocation that names no memory does nothing, so a resource can free
  unconditionally.
- VMA is a private dependency. `Allocator.h` and `Allocation.h` declare its handle types
  themselves, and `vk_mem_alloc.h` is compiled in exactly one translation unit,
  [`VmaImpl.cxx`](../../../api/render/realtime/vulkan/memory/VmaImpl.cxx), with warnings and
  analysis off.
- The allocator is destroyed before the device. See
  [ownership](README.md#object-chain-and-ownership).

Background: [ADR-0053](../../adr/rendering/0053-memory-optional-vma-suballocation.md)

## Buffers and streaming

| Class | Memory | Use |
|---|---|---|
| `memory::Buffer` | Host visible, coherent, mapped for its whole life | Geometry rewritten every frame; readback |
| `memory::DeviceBuffer` | Device local, filled by staging copy | Geometry built once and drawn many times |
| `resource::Mesh` | Two `memory::DeviceBuffer`s: vertices, and indices when indexed | Static geometry an app owns |

- **A `Buffer` never changes size.** Whatever outgrows one makes a new one and retires the old
  one through the ring. `vulkan::frame::Growing` does that for a buffer a frame fills. It doubles
  until the content fits, and can keep the bytes already written. It says whether it replaced
  the buffer, so a caller that names it in a descriptor writes the descriptor again.
  `StreamRing` and `Lit` grow through it, and `Capture` replaces its readback the same way.
  `Buffer::read()` is slow (coherent, not cached), so use it for one-off readback only.
- `DeviceBuffer::upload()` submits its copy and returns, so no frame may be reading the buffer.
  The constructors are its only callers, and fill a buffer nothing has read.
- **`memory::Uploader::submit(record, keep)` does not wait.** It records a command buffer of its
  own, submits it on the graphics queue and returns. `keep`, the staging buffer, is retired
  through the ring with the command buffer, so both are freed once the frame being recorded has
  finished. That frame's fence covers every submission made before it.
- **An upload ends in a barrier.** The queue orders the copy before every later submission, but
  only a barrier makes its writes visible to them. A buffer's barrier reaches every stage, and a
  texture's leaves it in `SHADER_READ_ONLY_OPTIMAL` for the fragment shader.
- An upload does not mean any frame has finished. An object a frame may still read is retired
  through the ring.
- **An upload copies into an object no frame is reading, unless it waits for the readers on the
  device.** Every upload copies into a buffer or an image just made, except a texture's region
  update. Its copy begins with `forRegionUpload`, a barrier whose first scope is the fragment
  shaders of every submission made before it on the queue. The device waits for them, and the
  host never does.
- Nothing an upload holds is freed until frames are begun, so code that uploads and never draws,
  such as a test, holds every staging buffer until the context is destroyed.
- Command buffers are reused once their frame has finished, from a pool the retirements share, so an
  `Uploader` may be destroyed while its uploads are in flight. `frame::RenderTarget` makes one of
  its own for its layout transitions this way. Uploads are made from the thread that begins frames.
- The object an upload fills is retired through the ring too, never destroyed while the copy may
  still run. `resource::MeshRegistry` retires the meshes it still holds when it is destroyed.
- `resource::Mesh` is filled once. Changing geometry means building a new mesh, because a refill
  would have to wait for every frame still drawing the old one. `resource::Mesh::describe(&item)`
  fills an item's buffers, index type and counts.

Background: [ADR-0108](../../adr/rendering/0108-memory-an-upload-is-its-own-submission-freed-by-the-ring.md)

**`vulkan::frame::PerFrame<T>`** is a list of entries for each frame in flight, which each frame
takes from the front with `next()`. `StreamRing` keeps its buffer pairs in one, and
`FrameUniforms` its cameras. It waits for nothing, so a caller writes an entry only after
`Ring::waitFrame()`, or while recording a frame that has waited.

**`vulkan::frame::StreamRing`** is how the renderers stream per-frame geometry. It keeps a list of
`Growing` pairs per frame in flight.

- `claim(vertexBytes, indexBytes)` waits on the frame's fence (`Ring::waitFrame()`), then returns
  the next pair in the current frame's list, growing it as needed. That is the fence `acquire`
  waits on anyway, so it costs nothing extra.
- `PerFrame` starts a frame's list again the first time an entry is taken after the ring has
  begun, begun again, skipped or advanced (it compares `Ring::turns()`). A frame begun again
  after an abandoned attempt reuses that attempt's claims. A claim takes a held pair or appends
  one. Nothing has to be told a frame
  ended, so a renderer an app builds itself reuses its buffers the same way. `WindowRenderer` calls
  `Ring::skip()` for a frame it does not draw, out of date or with no swapchain, so the claims
  of a run of skipped frames reuse one frame's buffers rather than piling up.
- **Each submission gets its own pair.** Appending several canvases into one buffer would break,
  because growing it replaces the allocation and invalidates the handle earlier items hold.
- A buffer the content outgrows is replaced by one twice the size, and the old one is retired
  through the ring.
- `held()` is the busiest frame's claim count times the frames in flight, and does not grow with
  the number of frames run.

Starting sizes: `Quad` 64 KiB of vertices and 32 KiB of indices; `World` 64 KiB and 16 KiB;
`Line` 64 KiB with no index buffer.

Background: [ADR-0010](../../adr/rendering/0010-meshes-owned-by-the-app-that-built-them.md)

## Resources and deferred destruction

`resource::Resources` owns everything a draw item names by handle: pipelines (with their
layouts), materials and textures. It is built on `resource::Registry<Tag, T>`
([`Registry.h`](../../../api/render/realtime/resource/Registry.h)).

**Handles.** `resource::Handle<Tag>` ([`Handle.h`](../../../api/render/realtime/resource/Handle.h))
holds a 32-bit slot and a 32-bit generation. The tag keeps `resource::PipelineHandle`,
`resource::MaterialHandle`, `resource::TextureHandle` and `resource::MeshHandle` distinct types. A
released slot is reused by a later `add()` with its generation incremented, and `resolve()` refuses
a handle whose generation is stale. A handle can therefore never come to name whatever fills its
slot next. Only the slot is a sort order.

**Deferred destruction.** Releasing a handle hands the objects behind it to the ring as a
callback (`Ring::retire()`). `vulkan::frame::Retirement` stores each callback with the last frame
that may name the released object, `Ring::recording()`. While a frame is begun and not yet
submitted, that is the frame being recorded. Between a submit and the next begin, it is the frame
about to be begun. `Ring::begin()` runs every callback whose frames have finished: a frame has
finished once `framesInFlight` more frames have begun, because beginning a frame waits on the
fence of the slot's previous use. `Ring::drain()` waits for the device and runs everything left,
and the context calls it as it is destroyed. The ring's own destructor does the same, for a ring
that no retired object holds.

**Every release goes through the ring, except the swapchain's.** A material, a texture, a set, a
descriptor pool, an outgrown stream or readback buffer, a target's images and the window's depth
buffer are all retired, so nothing waits for the device to release them.
`Swapchain::recreate()` is the one exception, and waits for the device before it destroys the old
chain. The presentation engine may still hold an image after every fence the ring waits on has
signalled, and Vulkan 1.3 gives no fence for a present. The other device waits release nothing:
a capture's readback, the ring's destructor, and shutdown.

**A release and the items already queued.** A draw item names its material by handle, and the
recorder resolves it when the frame is recorded. A release therefore cannot take effect at
once:

- A released material goes on resolving until the frame `Ring::recording()` named at the release
  is submitted. Items queued before the release draw with it. It resolves to nothing after.
- A released texture resolves to nothing at once. A texture is resolved only to write a
  descriptor, and that descriptor may be bound after the frame. Its image lives until the frame
  has finished.
- A released material or texture keeps its slot until its callback runs. `textureCount()` counts
  a released texture until then.
- Releasing a handle already waiting in the ring returns false.

As a result, a mesh, a texture or a post source released after its items are queued and before
`renderFrame()` is drawn by that frame. The callbacks share `resource::Resources`' registries
through a shared pointer, because the ring outlives `resource::Resources` and may run them after it
is destroyed.

- **Anything driving frames must call `Ring::begin()`,** or nothing retired is ever collected. A
  device test counting live allocations has to run the ring that far first.
- A released material returns its descriptor set to its `DescriptorPool` the same way. Its owner
  hands the set back only when `resource::Resources::release()` returned true, so a set is never
  handed back twice.
- A `DescriptorPool`'s destructor retires its Vulkan pools and layout the same way, so a set from
  a destroyed `FullScreen` lives until the frames binding it have finished.
- `resource::Resources::release(TextureHandle)` does not release a material naming the texture;
  whoever made the material does that. `resource::Textures::release()` releases both.
- A released pipeline goes on resolving until the frame being recorded is submitted, as a
  material does, and is destroyed once that frame has finished.
- `resource::Resources`' destructor destroys the pipelines still registered, but for those a
  release has queued, which their retirement destroys. Textures and materials still
  registered are destroyed with the registries `resource::Resources` shares with pending releases,
  once the ring has run those releases. A material's descriptor set is freed with the pool it came
  from.

**What is registered for a render target shares its images.** A `pipeline::Texture` holds its
image through a shared pointer, so whichever of the target and the registration lets go last
frees them. After `frame::RenderTarget::recreate()` the old registration still names the old
images, so it must be released and the target registered again.

**Meshes are outside `resource::Resources`.** An app's `resource::Mesh` belongs to whatever built
it. `resource::MeshRegistry` is a separate registry with the same slot-and-generation handles: an
entry holds a `resource::Mesh`, its parts and an optional skin. Releasing an entry retires its mesh
through the ring and drops each albedo's user count, releasing the albedo with its last user. The
registry's destructor destroys remaining meshes at once, so it must run after the device is idle.

Background: [ADR-0061](../../adr/rendering/0061-resources-explicit-release-generational-handles.md),
[ADR-0065](../../adr/rendering/0065-meshes-shared-registry-keyed-by-path.md)

## Textures

`resource::Textures` lives on `DeviceContext` and is built with it, so a context that draws no quads
(a headless one, or one only loading meshes) can still register textures. It owns:

- the `memory::TextureFactory`, which copies through the context's one `Uploader`;
- the `pipeline::TextureArray`, set 1's one set and its layout, which every textured pipeline
  declares, and the one material that binds it;
- the 1×1 white texture, alive as long as the context;
- the map from texture to slot, keyed by the whole handle so a handle reused after a release
  never finds an old slot.

**Every texture is registered through `resource::Textures`.** `resource::Resources` takes a
texture only from it, so no texture a draw reads by slot can be missing one. A texture a renderer
binds through a set of its own registers with `unslotted()`: a volume, which the array cannot
hold, or an image sampled with the renderer's own sampler. `renderer::Grade` registers its table
and its scene that way. It takes no slot, and `slot()` throws for it rather than giving the
white texture's. `release()` releases it like any other.

A slot is taken when a texture is registered and given back when it is released. The array
frees a released slot through the ring, so a frame queued before the release still reads the
texture there, and hands out the lowest free slot first. A slot nothing holds names whatever it
named last, which no draw reads.

**A requested texture fills behind its handle.** `request(path)` registers a handle that names
the white texture's image and has no slot of its own, so `slot()` gives the white texture's.
The image is decoded on the worker. `poll()` uploads it, takes a slot for it, and puts it
behind the handle with `resource::Resources::replace()`, which retires the white entry it replaced
through the ring. Items queued before the poll were given the white slot and draw white, and
every one submitted after reads the texture's. A texture made and then refused a slot is
retired through the ring rather than destroyed, because its upload may still be running.

**Both stores stream through one `resource::UploadQueue`.** `resource::Textures` and
`resource::MeshRegistry` each post a request's decoding to the worker through it, and their `poll()`
is its `poll()`. It holds what has arrived, in the order it was posted. It skips a handle the store
no longer waits for, uploads at least one value, and stops once the bytes reach the budget. A
completion holds it weakly, so a result that arrives after its store is gone is dropped. A failure
is a job that threw or an upload that threw, and it reaches the store once. The store logs it, keeps
the handle's stand-in until it is released, and frees the path so that a later request reads the
file again. The stand-in is the white texture for a texture, and nothing for a mesh.

`Quad`, `World`, `Lit`, `renderer::Grade` and `resource::MeshRegistry` all take
`resource::Textures`, so one uploaded atlas serves every primitive from one pool.

`TextureFactory`:

- uploads `UNORM` by default (`Encoding::Display`), or `_SRGB` with `Encoding::Srgb`;
- gives a single-channel image (`R8_UNORM`) a view swizzled to `(1, 1, 1, R)`, so a coverage
  mask or a glyph atlas samples as white with alpha and the shader needs no branch for it;
- can create a 3D texture from raw texels, which `renderer::Grade` uses for its table, or from a
  picture a pass drew its slices into, which `renderer::ToneTable` uses for its own;
- makes one `pipeline::Sampler` per distinct `Sampler::Spec` it is asked for, and hands each
  texture the shared one. The default spec's sampler is made when the factory is, and a volume
  texture is always read through it. The specs are kept in a list and searched, since a scene
  names only a few.

`resource::Textures::depthTexture(target)` and `texture(target)` return the white texture for a
target with nothing of that kind to sample. A descriptor written against an image without sampled
usage is undefined. `Lit::scene()` takes the white texture as no shadow map. `release()` never
releases the white texture, so such a handle can be released like any other.

Background: [ADR-0082](../../adr/rendering/0082-textures-owned-by-the-device-context.md)
