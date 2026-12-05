# Frames, passes and targets

How an app builds what it draws each frame: a frame made of passes, the image each pass draws
into, and what happens when the window changes size. The objects named here are introduced in
[README.md](README.md).

## A frame and its passes

An app builds a frame during `render()` and draws it once at the end with `renderFrame()`. This is
the whole of a 2D app's drawing, taken from
[examples/starter](../../../examples/starter/src/AppEngine.cxx):

```cpp
std::expected<void, v3d::type::Failure> AppEngine::render() {
    glm::ivec2 size;
    const std::expected<bool, v3d::type::Failure> begun = renderer_->beginFrame(&size);
    if (!begun || !*begun) {
        return begun.transform([](bool) {});    // the frame failed, or the window has no area
    }
    canvas_.resize(size.x, size.y);
    canvas_.clear();
    canvas_.rect(glm::vec2(40.0F, 40.0F), glm::vec2(size.x - 40.0F, size.y - 40.0F),
        glm::vec4(0.9F, 0.4F, 0.2F, 1.0F));

    boost::shared_ptr<frame::Pass> pass = renderer_->frame()->pass(WindowRenderer::colourPass);
    renderer_->quads()->submit(canvas_, pass.get());

    return renderer_->renderFrame();
}
```

`renderFrame()` records the frame, presents it, and empties every pass ready for the next frame.
It returns `std::expected<void, type::Failure>`, with why the frame failed: the device refused
it, as when it is lost or out of memory, or a capture could not be written. An app returns that
from its `render()`, and the loop ends with the reason.
A pass keeps its settings (target, clear colour, camera, depth) across frames. Only its draw
items are dropped.

### The colour pass

Every frame has a pass named `WindowRenderer::colourPass` (`"colour"`). It draws into the window and
clears to the colour set with `WindowRenderer::clearColour()`. A 2D app usually needs nothing else.

### Adding passes

`frame::Frame::pass(name)` returns the pass with that name, creating it at the end of the list if
there is none. More drawing means more passes, not a different kind of frame. An editor draws
one pass per viewport of the same scene; a shadow map is a pass into an offscreen target.

A pass stays in the frame until `frame::Frame::remove(name)` takes it out. A pass in the frame is
recorded every frame, even when nothing was submitted to it, so a pass that clears goes on
clearing its viewport. When what a pass drew goes away, such as a closed viewport, remove its
pass. A pass created later is recorded after every pass already in the frame. A pass that has
to stay last, such as a ui drawn over the views, is therefore removed and asked for again
whenever a new pass is added.

A pass has these settings:

| Call | Effect | Default |
|---|---|---|
| `clearColour(colour)` / `keepColour()` | Clear the target before drawing, or draw over what is there. | Clears |
| `depth(bool)` | Test depth. 2D passes do not; they rely on drawing order. | Off |
| `depthWrite(optional<bool>)` | Whether lines and world quads write depth. Other pipelines ignore it. | Each as built |
| `target(renderTarget)` | Draw into an offscreen target instead of the window. | The window |
| `reads(renderTarget)` | Declare that this pass samples a target another pass draws. | None |
| `viewport(glm::vec4(x, y, w, h))` | The region of the target to draw into, in pixels. Zero width or height means all of it. | All |
| `camera(view, projection)` | The camera for every item in the pass. | Identity |
| `sort(bool)` | Record items in sort-key order instead of submission order. | Off |
| `scene(set)` / `depthBias(...)` | Used by the lit pass. See [The lit pass](Lighting.md#the-lit-pass). | None |

Rules:

- **The first pass to draw into a target in a frame should clear it.** A pass that keeps colour
  draws over whatever the previous pass left. Depth is cleared exactly when colour is.
- **Leave sorting off for 2D.** An unsorted pass draws items in the order they were submitted,
  which is painter's order. Sorting groups items by pipeline and texture, which would put a
  panel on top of the text drawn on it.
- **Turn sorting on for a depth-tested scene with many objects.** Grouping lets the renderer
  skip rebinding the same pipeline and texture. The sort is stable, so equal keys keep their
  submission order.
- **Turn depth writing off for translucent lines that share edges.** Lines write depth by
  default, so the first of two lines on a shared edge hides the second, and draw order decides
  the colour. `depthWrite(false)` keeps the depth test and drops the write. Lines and world
  quads follow it; lit meshes always write. A wireframe view leaves it unset, so a near line
  hides a far one.
- **A layer only matters in a sorted pass.** `submit(canvas, pass, layer)` takes a layer, and a
  sorted pass draws lower layers first. An unsorted pass ignores it.

### Pass order

Passes are recorded in the order they were created, with one exception. A pass that names a
target in `reads()` is recorded after every pass that draws into that target. A scene pass that
reads a shadow map can therefore be created first and still draw second.

- Passes that draw into the same target, the window included, keep their creation order.
- A pass that samples a target without naming it in `reads()` is recorded where it was created,
  and reads whatever the target holds at that point.
- Two passes that each read what the other draws throw `std::runtime_error`.
- A pass that names its own target in `reads()` is reading that target's previous frame. That
  orders nothing.

Background: [ADR-0068](../../adr/rendering/0068-rendering-order-passes-by-what-they-read.md)

## Choosing a target

A pass draws into the window unless it names a `frame::RenderTarget`. A render target
is an offscreen image that a later pass can sample.

```cpp
namespace frame = v3d::render::realtime::frame;
auto context = renderer_->context();

// colour and depth, the size of a scene view
auto scene = boost::make_shared<frame::RenderTarget>(*context,
    frame::RenderTarget::Spec{.width = width, .height = height, .colour = VK_FORMAT_R8G8B8A8_SRGB, .depth = true});

// depth only, sampled later: a shadow map
auto map = boost::make_shared<frame::RenderTarget>(*context,
    frame::RenderTarget::Spec{.width = 2048, .height = 2048, .colour = VK_FORMAT_UNDEFINED, .depth = true,
        .sampledDepth = true});
```

The constructor is `frame::RenderTarget(context, spec)`. A `Spec` names the width and height, the
colour format, whether there is depth and whether it is sampled, how many images, and how many
layers. A target needs a size, and a colour format or sampled depth.

- **Size and format are yours.** A target does not follow the window. An app that wants one the
  window's size calls `recreate(width, height)` when `beginFrame()` reports a new size.
  `recreate()` throws on a zero dimension or a failed allocation, and the target then keeps its
  old images and size.
- **`VK_FORMAT_UNDEFINED` for colour means no colour image.** Such a target must have sampled
  depth, or the constructor throws; a target with nothing to read is useless.
- **`sampledDepth` can change the depth format.** Not every depth format can be both drawn into
  and sampled. A pipeline that draws into the target must be built against
  `target->depthFormat()`.
- **A pass that both samples a target's depth and draws into it is not allowed.** The renderer
  does not detect it; the validation layer reports it.
- **A depth-only target can have several layers**, as a shadow map with a layer per cascade
  does. It needs sampled depth and no colour, or the constructor throws. A pass draws into one
  layer, set with `frame::Pass::layer(n)`, and recording a pass whose layer the target lacks throws.
  Every pass that draws into the target clears its own layer, and the target is moved into its
  drawing layout once, before the first of them, and made readable once, after the last.
- **Sampled depth is read as an array of layers**, a `sampler2DArray`, whether it has one layer
  or several. Layer n is the third coordinate's n.
- **`clear()` clears every image and layer** to transparent black and the far plane, and leaves
  them readable, as though a pass had drawn into them. A target read before any pass draws into
  it then reads something defined.

### Sampling a target

After the last pass that draws into a target, the target is left readable. To draw it, register
it with `resource::Textures`:

```cpp
resource::TextureHandle sceneTexture = renderer_->textures()->texture(*scene);   // its colour
resource::TextureHandle shadowMap = renderer_->textures()->depthTexture(*map);   // its depth
```

`texture()` and `depthTexture()` return the white texture for a target with nothing of that
kind to read. Registering the same image again returns the handle it already has, so calling
either every frame costs nothing. That handle is shared by everything that registered the
image, and releasing it releases it for all of them.

**Register again after a resize.** A registration keeps the target's old images alive and goes
on drawing them. After `recreate()`, release the old handle and register the target again.

### Reading last frame

A target built with `images` equal to the ring's frames in flight
(`context->ring()->framesInFlight()`) holds one image per frame. A pass draws into the current
one, and `previous()` is what the frame before drew. This is how a pass reads its own last
frame, for trails or feedback effects.

- Register each slot once: `textures->texture(*target, slot)` for every slot.
- Each frame, draw with the handle for `target->previous()`.
- Every slot starts cleared to transparent black and readable, so `previous()` can be read on the
  first frame.

### Pipelines and formats must match

A pipeline is built for one colour format and one depth format. **A pipeline drawn into a pass
with different formats throws `std::runtime_error` naming the pass.** The renderers
`WindowRenderer` gives you are built for the window's format. To draw into a target of another
format, build that renderer yourself against the target's formats (see
[The lit pass](Lighting.md#the-lit-pass) for an example with `World`).

## Reading a frame back

An app on `WindowRenderer` captures its window with one call:

```cpp
renderer_->capture("frame.png");   // the next frame that presents is written to frame.png
```

- **The file holds the next frame that is presented.** It is copied after the frame is recorded
  and before it is presented. A frame that is skipped, because the window has no area or the
  chain is being rebuilt, keeps the request for the next one.
- **A request is answered once.** The frame that tries to write the file clears the request, and
  that `renderFrame()` returns why the file could not be written.
- **`capture()` returns a failure when the chain cannot be copied out of**, and nothing is
  requested. The chain has `TRANSFER_SRC` usage only where the surface supports it. A chain
  rebuilt without it before the frame fails that frame. `capture()` before `initialize()`
  throws `std::logic_error`.
- The captured frame waits for the device to go idle before it reads the copy back, so it does
  not overlap the next frame.

`vulkan::frame::Capture` does the copy. Code that records frames itself, such as a headless
context or a device test, uses it directly. It copies a drawn image into CPU memory and writes it
as a PNG.

It takes two calls, because a GPU submit has to complete between them:

```cpp
vulkan::frame::Capture capture(context->device(), context->ring(), logger);
vulkan::frame::Capture::Source source;
source.image = target->image();
source.extent = target->extent();
source.format = target->format();
source.layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;   // where the recorder left it
capture.record(commands, source);    // into the frame's command buffer, after recording
// ... submit, and wait for that submit to complete ...
capture.write("frame.png");
```

- A swapchain image can be captured with `record(commands, swapchain, imageIndex)` after the
  frame is recorded and before it is presented. **This needs `swapchain.copyable()`.** The chain
  is built with `TRANSFER_SRC` usage only where the surface supports it, and otherwise the call
  throws `std::runtime_error`.
- The image is returned to the layout it arrived in, so a captured frame presents normally.
- **A capture recorded and never written costs a copy and is thrown away silently.**
- A source with `depth` set copies depth instead of colour, and `capture.depth()` returns one
  float per pixel. Only `VK_FORMAT_D32_SFLOAT` can be read this way.
- The readback buffer is allocated on the first `record()`. A larger source replaces it, and
  the old one is retired through the ring, because a copy recorded earlier may still be writing
  into it.

Testing with captures is covered in [contributing/Testing.md](../../contributing/Testing.md).

## Resize and minimize

- **`beginFrame(&size)` is how an app learns the window size.** No resize event reaches a
  renderer. Resize canvases, and recreate targets that track the window, when the size changes.
- **When the window is minimized, `beginFrame()` returns false.** It has already presented an
  empty frame. Draw nothing and return. Drawing starts again on its own when the window has an
  area.
- The swapchain is rebuilt when the GPU reports it out of date. A frame may be dropped when this
  happens; the next one draws at the new size.
- The renderers `WindowRenderer` gives you keep working across a resize. Their pipelines do not need
  rebuilding.

## Other windows

`WindowRenderer::open(window)` draws to another created window as well as the renderer's own. It
returns an `Output`, whose `frame()` is built for that window as `frame()` is for the renderer's
own, with a colour pass named `colourPass`.

```cpp
const boost::shared_ptr<WindowRenderer::Output> output = renderer_->open(second);
output->frame()->pass(WindowRenderer::colourPass);   // add passes and items as usual
renderer_->renderFrame();                              // draws and presents both windows
renderer_->close(output);                              // before the window is destroyed
```

- **Everything is shared.** Every window is drawn by the one device, so a texture, a pipeline or a
  glyph page made for one can be drawn in any of them. The other window takes the renderer's
  colour format.
- **Every window is presented in the same frame.** The slowest window paces them all.
- **Another window has a depth buffer of its own,** made the first frame one of its passes tests
  depth and made again whenever its swapchain changes size. `Output::depth()` returns it, or null
  before a pass has tested depth.
- **`open()` returns a failure** when the device cannot present to the window, its surface does
  not offer the renderer's format, or the device refuses what the window needs. Before
  `initialize()` it throws `std::logic_error`.
- **Close a window before it is destroyed.** `close()` waits for the device. `shutdown()` closes
  every window still open.
- A window that is minimized, or whose swapchain goes out of date, sits out the frames until it
  is rebuilt, and the other windows go on. The renderer's own window is one of them: while it is
  minimized, the windows `open()` opened are still drawn.
- **A frame that fails or throws while it is recorded** can be followed by another. The next
  `renderFrame()` draws into the images the failed one acquired.

## Vsync

`WindowRenderer::present(mode)` sets how the window's images are presented. A settings screen
calls this vsync. `presenting()` says which mode the driver granted.

| `frame::Present::` | Presents | Falls back to |
|---|---|---|
| `Uncapped` | as fast as the device draws, without tearing (mailbox). The default | `Vsync` |
| `Vsync` | one image a refresh, waiting for the display (FIFO) | nothing: every driver offers it |
| `AdaptiveVsync` | as `Vsync`, but a late image is shown at once and may tear (FIFO relaxed) | `Vsync` |
| `Immediate` | as soon as it is drawn, tearing (immediate) | `Uncapped`, then `Vsync` |

- **It is a request.** A driver need not offer every mode. Ask, then read `presenting()`, and show
  the player what was granted rather than what was asked.
- Asked before `initialize()`, the swapchain is built with it. Asked after, the next
  `renderFrame()` rebuilds the swapchain to take it, as a resize does, and draws nothing that
  frame. `presenting()` reports the new mode from then on.
- Each build of the swapchain logs the mode it was granted, so the log says which one a run used.
- The format does not change with the mode, so pipelines built against the swapchain keep working.
