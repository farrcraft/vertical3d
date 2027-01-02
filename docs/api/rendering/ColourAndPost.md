# Colour and post passes

The colour rules every app has to follow, and the full-screen passes that run after a scene is
drawn.

## Post passes and the colour grade

`renderer::FullScreen` draws one triangle covering a target, with a fragment shader you
supply as SPIR-V. Use it for any pass over a whole image: a blur, a tone map, a vignette.

```cpp
renderer::FullScreen::Spec spec;
spec.name = "vignette";
spec.fragment = vignetteSpirv;                // reads uv at location 0
spec.sources = 1;                             // images bound at set 1, bindings 0 upwards
spec.colour = swapchainFormat;                // what the pass draws into
renderer::FullScreen post(context->services(), spec);

resource::MaterialHandle source = post.source({sceneTexture});   // once, and again after a resize
colour->reads(scene);
post.submit(source, colour.get());
```

- uv runs from 0 at the top left to 1 at the bottom right.
- The images are bound at set 1, one combined image sampler per binding. Set 0 is declared and
  need not be read.
- A source binds the images as they are now. After a target is resized, or a texture released,
  make a new source.
- Release every source with `post.release(source)` before the `FullScreen` is destroyed.
- For values that change from frame to frame, set `spec.push` to the bytes of push constants the
  shader reads, up to 128, and give them with each draw:
  `post.submit(source, colour.get(), std::as_bytes(std::span(&values, 1)))`. A draw given another
  size throws.

### Grade

`renderer::Grade` is a colour grade built on `FullScreen`: every pixel is looked up in a 16×16×16
colour table.

```cpp
renderer::Grade grade(context->services(), {.colour = swapchainFormat, .strip = strip});   // once
resource::MaterialHandle source = grade.source(*scene);                         // again after a resize

colour->reads(scene);
grade.submit(source, colour.get());
```

- The table comes from a 256×16 strip image: sixteen slices of blue side by side, red across each
  and green down it. No strip, or one of the wrong size, gives the identity table.
- The table maps a colour as it is shown to the colour it is shown as. Grade a screenshot in an
  image editor, apply the same grade to the identity strip, and the frame grades the way the
  screenshot did.
- Either the scene or the target the grade draws into may be an `_SRGB` format. A scene in one
  is encoded before the lookup, and a result drawn into one is decoded before it is stored, so
  neither changes what the table means. A lit scene in an `_SRGB` target can be graded into a
  `UNORM` swapchain.
- **A scene in an `R16G16B16A16_SFLOAT` target is a float scene**, which holds linear light brighter
  than the screen can show. `grade.submit(source, colour.get(), exposure)` scales its light by an
  exposure in stops: 1 doubles the light and -1 halves it. The light is then shown through moya's
  display transform, within 4 of 255 in each channel, and graded as it is shown. White paint in
  white light is shown well below the screen's white, as in moya's pictures. The first float scene
  of a context makes a table of 16 MB on the GPU. Any other scene ignores the exposure.
- The scene is read one texel per pixel, so the grade must draw into a target the scene's size.
- `replace(texels)` changes the table from the next frame. Use it for a zone's own look, or lerp two
  tables yourself for a slow change. Call it before the frame's `submit()`. The texels are in the
  order `renderer::Grade::table()` returns. Sources keep their handles. The new table's upload does
  not wait for the GPU, and the old table is retired through the Ring. A lerp that replaces the
  table every frame makes and uploads a table every frame.
- `grade.release(source)` lets a source go. Destroying the grade releases its table and any
  source still held.

### Meter

`renderer::Meter` measures a float scene and moves an exposure towards the one it asks for. A lit
scene has one of its own, and
[An exposure that follows the scene](Lighting.md#an-exposure-that-follows-the-scene) says what the
settings mean. An app that composes its own passes does this:

```cpp
renderer::Meter meter(context->services(), scene, "scene");               // once
const auto exposure = meter.exposure();
std::vector<resource::MaterialHandle> sources;                            // again after a resize
for (uint32_t slot = 0; slot < exposure->images(); slot++) {
    sources.push_back(grade.source(*scene, *exposure, slot));
}

meter.submit(frame.get(), {.elapsed = seconds});                          // each frame
colour->reads(scene);
colour->reads(exposure);
grade.submit(sources[exposure->current()], colour.get());
```

- The exposure is a target of one texel, in stops, with an image for each frame in flight. It stays
  on the GPU. A meter needs a context with two frames in flight or more, and throws for one.
- The meter's passes are recorded after every pass that draws into the scene.
- **Call `submit()` once in every frame.** After a frame without it, the exposure starts at its
  goal.
- After the scene is recreated, call `meter.resize()` and make the grade's sources again.
- `meter.remove(frame)` takes the passes out of a frame that no longer follows the scene. Without it
  they go on being recorded.
- An exposure given to `grade.submit()` is ignored for a source that reads it from a target.

## Colour

**By default, colour is display space.** The swapchain uses a `UNORM` format, so the value a
shader writes is the value on screen. Every colour and texture in an unlit app is authored in
display space, and textures are uploaded as `UNORM` to match. Blending happens in display space.

**An app that writes linear light chooses the swapchain format.** Pass a format to the
`WindowRenderer` constructor:

```cpp
renderer_ = boost::make_shared<WindowRenderer>(logger(), VK_FORMAT_B8G8R8A8_SRGB);
```

- If the surface offers that format in a non-linear sRGB colour space, the swapchain uses it.
- Otherwise it falls back to the `UNORM` default and logs a warning.
- **Build pipelines against `renderer_->context()->colourFormat()`**, the format that was
  actually chosen, never against the format you asked for.
- **2D and ui colours stay display space on an `_SRGB` chain.** The quad renderer decodes a
  quad's colour to linear before an `_SRGB` target stores it, so the target's encode gives the
  authored colour back. A `#808080` quad shows as `#808080` on either kind of chain. A quad drawn
  into an `R16G16B16A16_SFLOAT` target is decoded too, since that target holds linear light. Into
  any other format a quad is written as it is.

**A lit scene works in linear light and draws into an `_SRGB` target**, which encodes the result
when it is stored. Its albedo textures are uploaded with `TextureFactory::Encoding::Srgb`, so they
are decoded to linear when sampled. `resource::MeshRegistry` does this for you. A glTF base colour
factor is already linear. Every other texture keeps the `Display` default. A lit scene can draw into
an `R16G16B16A16_SFLOAT` target instead, which stores the light as it is and
[keeps what is above white](Lighting.md#light-brighter-than-white).

Background: [ADR-0009](../../adr/rendering/0009-colour-display-space-unorm-swapchain.md),
[ADR-0066](../../adr/rendering/0066-lighting-light-in-linear-draw-to-srgb.md),
[ADR-0351](../../adr/rendering/0351-colour-a-generated-shader-fills-the-tone-table.md)
