# Frames

How a frame reaches the GPU: the frames in flight, recording passes into a command buffer, the
layout transitions between passes, and what is measured and captured along the way.

## Frames in flight, the presenter and the swapchain

Three classes split the work.

**`vulkan::frame::Ring`** needs only a device. It holds, per frame in flight (two by default):

- a command buffer,
- a fence that the frame's submit signals,
- a timestamp query pool (through `Timings`).

`frame()` is the slot being recorded. `waitFrame()` waits for that slot's last submit; anything
writing a per-frame resource before recording calls it. `begin()` waits on the fence, begins the
command buffer, reads the slot's timings, and collects retired objects. It does not reset the
fence: `submitting()` does that, immediately before the submit. A slot begun and abandoned before
its submit is begun again without being counted as a new frame: `begun()`, and so the collection
of retired objects, does not move. `turns()` does move, on every begin, every begin again and
every `skip()`, so per-frame state that restarts when a frame begins restarts for the retried
attempt too. `advance()` moves to the next slot after the submit. Every renderer and
`FrameUniforms` is built on the ring, not on the presenter, because pacing is not presenting.

**`vulkan::frame::Presenter`** adds what needs a swapchain. Every swapchain it presents is joined
to it as a `Presenter::Chain`, the context's own window's as much as any other, and every chain is
treated alike. A chain holds:

- an image-available semaphore per frame in flight,
- a render-finished semaphore per swapchain image, because presentation waits on it and
  presentation is tied to the image.

**The fence is shared.** The ring creates and waits on it; the submit in `Presenter::present()`
signals it. That submit passes `ring.submitting()`, which resets the fence and returns it, and
nothing else resets it. A submit that does not signal it leaves the next turn around the ring
waiting forever. `acquire()` waits on the ring's fence *before* acquiring, rather than leaving it
to `Ring::begin()`, because this slot's image-available semaphore may still be pending from its
last use. Because the fence stays signalled until the submit, a chain found out of date after
the wait, or a frame abandoned because recording threw, leaves nothing waiting on it.

**`vulkan::frame::Swapchain`** owns the images and views.

- `chooseFormat(formats, preferred)` returns the preferred format where the surface offers it in
  a non-linear sRGB colour space; otherwise a 32-bit `UNORM` format (`B8G8R8A8` or `R8G8B8A8`);
  otherwise the first offered. A missed preference logs a warning. The function needs no device
  and has a unit test.
- `choosePresentMode(modes, wanted)` takes the request's mode where the surface offers it and falls
  back as `frame::Present` describes, ending at FIFO, which every implementation offers. It needs no
  device and has a unit test. `frame::granted()` maps the chosen mode back to the request it
  answers, and `presenting()` holds that for the last build. The default request, `Uncapped`, is
  mailbox.
- `request(present)` changes the mode the next build asks for. `WindowContext::present()` calls
  it on its own window's swapchain, marks that chain stale and refreshes it.
  `WindowRenderer::present()` holds a change made after `initialize()` until the start of the next
  `renderFrame()`, which applies it and drops that frame.
- The images have `COLOR_ATTACHMENT` usage, plus `TRANSFER_SRC` where the surface's
  `supportedUsageFlags` include it. `copyable()` reports which.
- `recreate()` waits for the device to go idle, then rebuilds with the same requested format.
- A window with no area gets no swapchain. `create` leaves it empty and `valid()` is false, and
  its chain gives a frame no image. `roomFor(width, height)` asks the surface whether a swapchain
  built now would have an area, so a minimized window is not rebuilt every frame.

**Rebuilding.** A swapchain is rebuilt when acquire or present reports it out of date. That is
the only reliable trigger: a resize event can arrive before or after the driver notices, and on
some drivers not at all. `VK_SUBOPTIMAL_KHR` counts too: that frame is still drawn and presented,
and the swapchain is rebuilt before the next one. Either marks the chain `stale()`. `Presenter`
never recreates a swapchain itself. `WindowContext::refresh()` rebuilds a window's swapchain
when its chain is stale, or when it had no area and its surface has one again. It then calls the
chain's `reset()`, since a new swapchain can hold a different number of images. For the context's
own window it then describes the new extent to `DeviceContext`.

**A frame abandoned after its acquire.** When recording throws, the images acquired for the frame
are never presented, and the semaphores their acquires signal are never waited on. Each chain
holds its image, and `holding()` says so. The next `acquire()` gives the held image again rather
than acquiring on a semaphore that is still signalled, and the ring begins the slot again. A chain
that holds an image is not rebuilt until the image is presented, and `reset()` throws while it
holds one.

### Every window

**Every window is drawn by the one device.** `WindowContext::attach(window)` makes a surface for
another window, checks that the device's present queue can present to it with
`Device::presents()`, and builds a swapchain on it in the context's format. A surface that cannot
be presented to, or that does not offer that format, is refused, and `attach()` throws
`device::Refused`, which `WindowRenderer::open()` returns as a failure. The
device stays the one picked for the first window's surface.

**Every window is one chain among the others.** `WindowContext` keeps its own window as an
`Attached`, `own()`, beside those `attach()` added, and joins each to the presenter. In each frame:

- `acquire()` takes an image of each chain in the order they were joined. A chain that is stale,
  has no area or reports out of date gives no image and sits the frame out, and the others are
  drawn without it. The images taken are listed in `Acquisition::taken`. Only when no chain gives
  an image does `acquire()` return `Skip`, and the ring skips the frame.
- Every image is drawn into with the one command buffer.
- `present()` submits once, waiting on every image's available semaphore and signalling every
  image's finished semaphore, and presents every swapchain in one `vkQueuePresentKHR`. Each
  swapchain's own result is read from `pResults`, and a chain that is out of date or suboptimal is
  marked `stale()`.
- `WindowContext::refresh()` rebuilds each window's swapchain that needs it, as above.

A minimized window therefore skips only itself. `Presenter::leave()` waits for the device before a
chain's semaphores go. The context's own window is never detached.

Background: [ADR-0155](../../adr/rendering/0155-rendering-one-device-presents-to-every-window.md)

### What `WindowRenderer::renderFrame()` does

1. A present mode asked for since the last frame is applied through `WindowContext::present()`, and
   the frame is dropped.
2. `Presenter::acquire()` waits on the frame's fence, takes an image of each window that has one,
   and begins the command buffer. `Skip`, when no window gave an image, drops the frame.
3. For each image taken, it fills a `frame::Recorder::Target` with the swapchain image, view,
   extent and format. `frame::Recorder::record()` records that window's frame into it: the
   renderer's own `frame()` for its own window, and an `Output`'s frame for another. When a pass
   on the swapchain tests depth, a depth buffer is added. The renderer's own window takes the
   context's. Another window takes one its `Output` keeps, made when a pass of its frame first
   tests depth and replaced through the ring when the swapchain's extent changes.
4. If `capture()` named a file and the renderer's own window gave an image, `Capture::record()`
   copies it, which the recorder left in `PRESENT_SRC_KHR`. A swapchain that is not `copyable()`
   drops the request instead, since `Capture` throws for it, and the frame returns that failure
   once it is presented.
5. `Presenter::present()` ends the buffer, submits it with `vkQueueSubmit2`, and presents.
6. With a capture recorded, `Ring::waitIdle()` waits for the submit and `Capture::write()` writes
   the file, and the request is cleared whether or not the write succeeded. The frame returns
   the write's failure. The submit stands when presenting reports a swapchain out of date, so the
   file is written in that case too.
7. `frame::Frame::reset()` drops what each pass holds for one frame, its items and its scene set,
   in every window's frame, and
   `WindowContext::refresh()` rebuilds each window's swapchain that needs it.

A frame dropped at step 1 or 2, or one the renderer's own window sat out, never reaches step 4, so
a capture request waits for a frame that presents that window.

`beginFrame()` calls `renderFrame()` itself when the window has no area, so a minimized app still
turns the loop over.

## Recording a frame

`frame::Recorder` is the only code that writes draw commands into a command buffer.

`frame::Recorder::record(commands, frame, target, resources, uniforms, timings)`:

1. Transitions the swapchain image (if any) for drawing, and the window's depth image if a pass
   on the swapchain uses depth.
2. Walks `frame::Frame::ordered()`. For each pass:
   - if it draws into a target and is that target's first writer this frame, opens the target;
   - opens a timing span under the pass name;
   - writes the pass camera into the next `FrameUniforms` slot;
   - begins rendering (`vkCmdBeginRendering`), sets viewport and scissor, records the items, and
     ends rendering;
   - closes the timing span;
   - if it is the target's last writer, closes the target.
3. Transitions the swapchain image into `Target::finalLayout`.

`finalLayout` defaults to `PRESENT_SRC_KHR`. That layout is only valid where `VK_KHR_swapchain` is
enabled, so a headless frame names another, usually `SHADER_READ_ONLY_OPTIMAL`. A frame given
no image is one whose every pass has its own target.

**Pass order.** `frame::Frame::ordered()` places every pass that writes a target before every pass
that `reads()` it, and otherwise keeps creation order. Passes into the same target, the swapchain
included, always keep creation order. A pass that reads its own target is reading `previous()` and
is ordered only by creation. A cycle throws. `frame::Frame::order(nodes)` is the same ordering over
plain identities, so it is unit tested without a device.

**Binding.** The recorder remembers what the last item bound: pipeline, set 0, set 1, set 2,
vertex and index buffers with offsets, and the scissor. It binds only what changes, so a run of
quads sharing a texture costs one bind.

**Scissor.** An item with `scissored` set gets a dynamic scissor clamped to the pass region. An
item without one gets the pass region back. A clip rectangle off the top or left of the image is
cut; one turned inside out cuts the draw to nothing. A NaN left or top edge is taken as the
image's edge, and a NaN right or bottom edge cuts the draw to nothing. Every edge is held within
2^24 pixels, far past any image, so each converts to an integer exactly (`renderer/Clip.h`).

**`frame::Recorder::check(pass, pipeline, into)`** runs each time a pipeline is bound. It throws,
naming the pass, when:

- the pipeline's layout declares a set 2 and the pass names no `scene()`;
- the pipeline was built with depth bias and the pass names no `depthBias()`;
- the pipeline's colour format differs from what the pass draws into;
- the pipeline was built for a depth format and the pass attaches no depth, because it does not
  test depth or its target has none;
- the pass attaches depth and the pipeline's depth format differs from the target's.

A format is compared only where both sides state one. Vulkan would otherwise read whatever set was
left bound, draw at the last bias set, or (for formats) report a validation error per draw. The
check needs no device and has a unit test.

**Set 2 and depth bias** belong to the pass. The recorder binds `frame::Pass::scene()` once per
pass, only for pipelines whose layout declares a third set, so a quad in a lit pass binds nothing
extra. `frame::Pass::depthBias()` is recorded with `vkCmdSetDepthBias` whenever a pipeline built
with `Builder::depthBias(true)` is bound, and ignored for other pipelines.

**Depth writing** is set the same way. Whenever a pipeline built with
`Builder::depthWriteDynamic(true)` is bound, the recorder calls `vkCmdSetDepthWriteEnable` with
`frame::Pass::depthWrite()`, or with the pipeline's own value when the pass names none. It sets the
state even when the pass names nothing, because a pipeline that declares the state and draws
without it set is a validation error. Other pipelines ignore the pass's choice.

**`frame::DrawItem::record`** is an escape hatch: a callback the recorder calls instead of issuing
its own draw. It exists for work the item fields cannot describe. Reaching for it routinely means
the item model needs extending.

Background: [ADR-0004](../../adr/rendering/0004-rendering-submit-draw-items-as-data.md),
[ADR-0064](../../adr/rendering/0064-lighting-lit-passes-use-the-shared-recorder.md),
[ADR-0068](../../adr/rendering/0068-rendering-order-passes-by-what-they-read.md)

## Layout transitions

Every layout transition is a synchronization2 barrier built by a named function in
[`vulkan/memory/Barriers.h`](../../../api/render/realtime/vulkan/memory/Barriers.h). Each function
decides the stages and access masks on both sides, so two places moving an image the same way
cannot disagree. Add a function there rather than writing a barrier inline.

| Function | From → to | Used for |
|---|---|---|
| `colourForDrawing` | `UNDEFINED` → `COLOR_ATTACHMENT_OPTIMAL` | swapchain image and target colour before the first pass |
| `colourAfterDrawing` | `COLOR_ATTACHMENT_OPTIMAL` → `SHADER_READ_ONLY_OPTIMAL` or `PRESENT_SRC_KHR` | after the last pass |
| `depthForDrawing` | `UNDEFINED` → `DEPTH_ATTACHMENT_OPTIMAL` | depth before the first pass |
| `depthForSampling` | `DEPTH_ATTACHMENT_OPTIMAL` → `DEPTH_READ_ONLY_OPTIMAL` | sampled depth after its last writer |
| `forUpload`, `uploadedForSampling` | `UNDEFINED` → `TRANSFER_DST` → `SHADER_READ_ONLY_OPTIMAL` | texture uploads |
| `forRegionUpload`, `uploadedForSampling` | `SHADER_READ_ONLY_OPTIMAL` → `TRANSFER_DST` → `SHADER_READ_ONLY_OPTIMAL` | a region of a texture frames may be sampling, keeping the rest |
| `forReadback`, `afterReadback` | any → `TRANSFER_SRC` → back | frame capture |
| `record(commands, {...})` | | records several as one dependency |

Every transition into an attachment layout starts from `UNDEFINED` and discards the contents.
A region upload starts from `SHADER_READ_ONLY_OPTIMAL` and keeps them.
Nothing carries between frames, so the first pass to use an image in a frame must clear it.

**A target costs one pair of barriers per frame** however many passes draw into it: opened before
its first writer and closed after its last. After closing, colour is in
`SHADER_READ_ONLY_OPTIMAL` and sampled depth in `DEPTH_READ_ONLY_OPTIMAL`, so every later pass can
read it. A target with no colour image has only its depth moved. Its depth image is moved if any
pass of the frame that writes the target uses depth, whichever passes are first and last.

## Timings and statistics

**GPU timings.** The ring owns a `vulkan::frame::Timings`: a timestamp query pool per slot, with
room for 64 spans a frame. `Ring::begin()` reads what the slot timed on its last use (its fence has
signalled, so this never waits) and resets the queries in the new command buffer. The recorder
writes a timestamp either side of every pass, under the pass name. `WindowRenderer::timings()`
therefore reports the frame that is as old as the ring is deep. A caller recording its own
commands into the ring's buffer may `open()` and `close()` spans of its own; spans do not nest.
A graphics family with zero `timestampValidBits` leaves timings off, and every call does nothing.

**CPU statistics.** `engine::Statistics::scope(name)` times a span of the frame on the CPU into
its own row, and `ui::shell::StatisticsOverlay` draws a line per span it is given.

## Frame capture

`vulkan::frame::Capture` copies an image into a host-visible `Buffer` and writes a PNG. Its use is
in
[api/rendering/FramesAndTargets.md](../../api/rendering/FramesAndTargets.md#reading-a-frame-back).
Inside:

- `record()` takes a `Capture::Source` (image, extent, format, layout, depth flag), so one code
  path reads a swapchain image or a target. The swapchain overload fills one in from an acquired
  image in `PRESENT_SRC_KHR`. That is the only point a chain image may be read: after recording,
  before present, while acquired. It throws when the chain is not `copyable()` or the index is
  outside the chain.
- The image goes to `TRANSFER_SRC` and back to the layout it arrived in. **The barrier back
  differs by destination.** Returning a chain image to `PRESENT_SRC_KHR` needs nothing made
  visible, because the semaphore presentation waits on orders it. Returning a target to a layout
  a later command in the same submit may sample or draw into has no such semaphore, so the
  transition must be complete and visible before them.
- Target colour images and sampled depth images carry `TRANSFER_SRC` usage so they can be copied.
- `convert()` swaps BGRA to RGBA and writes alpha opaque. It needs no device and is unit tested.
- A depth source must be `D32_SFLOAT`, since its copy is exactly the float a test compares; any
  other depth format throws.

Background: [ADR-0054](../../adr/project/0054-testing-golden-images-hold-only-spec-exact-output.md)
