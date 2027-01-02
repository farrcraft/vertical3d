# The renderers

The classes in `renderer/` that turn a canvas, lines, world quads or lit meshes into draw
items.

## The renderers

Each renderer in `renderer/` is built from a `renderer::Services` and a `Spec`. `Services` is the
device, ring, pipeline cache, resources, frame uniforms, uploader, textures and logger, and
`DeviceContext::services()` gives a context's. A renderer copies what it uses out of it and
never sees the context. The context owns the `Quad`, `Line` and `World` it builds, and holds them
by forward declaration, so neither includes the other. `frame::RenderTarget` is built from a
context, or from a device and a ring as `Lit` builds its map with no shadow. `Quad`, `Line` and
`World` take the colour and depth formats they draw into, and each of them compiles a variant per
depth state.

- `Quad`, `World` and `Lit` bind the textures they sample through the context's
  `resource::Textures`.
- `Lit` also takes the shadow map's format, its shaders and the front face.
- `FullScreen` takes its fragment shader, how many images it samples, how many bytes of push
  constants it reads, and the formats of the pass it draws in.
- `Grade` also takes the context's `renderer::ToneTable`, which is made with the context and holds
  nothing on the device until a grade reads a float scene.

| Renderer | Pipelines | Depth variant | Notes |
|---|---|---|---|
| `Quad` | 2 | neither tests nor writes | one vertex format (position, uv, colour, glyph, contrast); untextured quads sample white; the `text` push value selects a picture, the distance-field branch or the curve branch; into a format that holds linear light, `quad.frag` is compiled with `LINEARISE` and decodes before it writes |
| `Line` | 2 | tests and writes, unless the pass turns writing off | `LINE_LIST`, no index buffer; positions in world space through set 0 |
| `World` | 12 (normal, multiply and screen, each with and without a dark colour, and with and without depth) | tests, does not write unless the pass turns writing on | an additive picture is drawn by normal's, with its alpha written as 0; a vertex carries a glyph and a contrast, and the `mode` push value selects a picture, the curve branch or the distance-field branch, as `Quad`'s `text` does; into a format that holds linear light, `world.frag` is compiled with `LINEAR_TARGET` |
| `Lit` | cel, outline, shadow, and a skinned version of each | tests and writes | front face given at construction, clockwise by default; back faces culled (outline culls front); shadow pipeline has depth bias and a push constant, the cascade; built only when given a shadow format |
| `FullScreen` | 1 | neither | one triangle from three vertices and no vertex buffer; caller's fragment SPIR-V; push constants, if the spec declares any, given with each draw |

`DeviceContext` builds `Quad`, `Line` and `World` on first request against its colour format and
`depthFormat()`. `Quad` is lazy too, because `WindowContext` has no format until the
swapchain exists.

**Quad text.** A batch carries a text flag and a bands texture, and `Canvas` never merges across
either. The push constant's `text` value says how the fragment stage draws the batch. The three
values are stated once, in `renderer/internal/TextModes.h`, which the C++ and both fragment
stages include, so `World`'s `mode` takes the same numbers:

- `PICTURE` returns `colour * texel`, or for a coverage glyph, whose contrast is 0 or more, the
  colour with its alpha times the corrected coverage in the texel's alpha.
- `DISTANCE` thresholds the sampled distance. A vertex whose `glyph` is 0 is thresholded at
  0.5, with the distance's screen gradient for a one-pixel edge at any scale. Any other `glyph`
  is an effect's ramp. Its low 16 bits are the value at which the effect is whole, its high 16
  the value at which it is gone, and coverage fades between the two. `World` draws a field batch
  the same way, through the same `field.glsl`.
- `CURVES` finds the coverage from the glyph's curves. The batch's `texture` is the slot of its
  curves and `bands` the slot of its bands. A vertex's uv is the sample's place in em units, and
  its `glyph` is where the glyph's bands start, passed to the fragment stage flat. Both textures
  are float textures, read with `texelFetch`.

**Screen above white.** Screen scales what is behind a quad by one minus the quad's colour. An 8-bit
target clamps the colour before it blends, and a floating-point one does not, so a colour above
white would take light away. Into `R16G16B16A16_SFLOAT`, `World`'s screen pipelines write the colour
held between 0 and 1 as a second output, and blend with `ONE_MINUS_SRC1_COLOR`. That needs
`Device::dualSourceBlend()`. Without it, the shader holds the colour itself at white.

**Lit front faces are clockwise by default.** A model is wound counter-clockwise seen from
outside, and the cameras in `api/type` flip y into Vulkan clip space. A camera on
`Profile::Hand::DirectionCrossUp` also mirrors x, which reverses the winding again, so `Lit`
takes the front face in its `Spec`. All six pipelines cull by it.
`lighting::shadowLight()` builds its view the way `type::camera::Camera` does in the hand it is
given, so faces wind the same under the light and the shadow pipeline culls as the cel one does.

**`Lit::scene()`** writes the frame's slot: a uniform buffer (`SceneUniforms`, std140, matching
the `Scene` block in `lit.glsl`), the shadow map binding, and the palette storage buffer, and
empties the slot's objects. It waits on `Ring::waitFrame()` first, so it is called while the
frame is built and before the ring begins it. It also makes that slot the one `Lit::object()`
adds to, so the walks run after it. The palette and object buffers are one per frame in flight,
each a `vulkan::frame::Growing`, and the slot's set is written again when one grows. An
object buffer that grows keeps the objects already added, because the frame's draws name them
by index. A static
object has `firstJoint = 0`, and its pipeline ignores it.

The shadow map binding holds a 2D array view, a layer per cascade. With no map, it holds a map of
one layer and one texel that `Lit` owns, cleared to the far plane at construction. The binding
therefore always has a view of the kind the shader reads. Each cascade is drawn by a pass into its
own layer, and the shadow pipelines read the cascade's matrix by the index a draw pushes.

**Skinned vertex.** `resource::MeshRegistry::SkinnedVertex` is `model::Model::Vertex` (32 bytes)
followed by `model::Model::Influence`: four joints as unsigned shorts and four float weights, 56
bytes in all.

**`FullScreen` sources** are allocated from its own `DescriptorPool`, one binding per source. A
depth image is bound in `DEPTH_READ_ONLY_OPTIMAL`. A source must be released before the `FullScreen`
goes, since the set belongs to its pool.

**`renderer::Grade`** holds two `FullScreen`s, one for a scene
that holds display values and one for an `_SRGB` scene, which is read decoded. Both are built for
the grade's target, so they decode the result before an `_SRGB` target stores it. A source belongs
to the one that matches its scene's format. A third, for a float scene, is built by the first
source in `R16G16B16A16_SFLOAT`. It also binds the tone table, and pushes the exposure as the
factor the light is multiplied by. A fourth is built by the first source that takes its exposure
from a target. It binds that target in place of the push constant. `renderer::Grade` keeps a map
from the handle a caller holds to the current material; `replace()` creates a new table, rebinds
every source to new materials, and retires the old table and materials through the ring.
`replace()` uploads through `Uploader::submit`, which does not wait for the upload.
`renderer::Grade`'s destructor releases its table and every source still in the map, before its
`FullScreen` goes. `source()` releases the scene's registration if binding the material throws.

**`grade.frag` compiled with `FLOAT_SCENE`** does the whole of a float scene's display in one
pass, so the scene needs no second full-size target:

1. The light is multiplied by the exposure. A channel that is not a number or is below 0 becomes
   black, so a bad pixel stays one.
2. `shaped()` gives the light's place in the tone table, and the sampler filters between entries.
   Light past the table's top is read as the top.
3. The result is clamped to 0 to 1 and encoded as sRGB. The grade's own table is then looked up by
   that value, as for any other scene.

**`lighting::LitScene`** takes an `_SRGB` format or `R16G16B16A16_SFLOAT` for its target, and
refuses any other when it is built. The lit shaders write linear light and clamp nothing, so they
are the same for both. Only the grade differs, and `draw()` hands it the shot's exposure. The first
shot that follows the scene makes a `Meter` and a grade source for each slot of its exposure. A
shot that does not follow it removes the meter's passes from the frame.

`LitCostTest.cpp` in the render device suite prints the GPU time of each pass of an sRGB scene, a
float one and one whose exposure follows it, at 1920 by 1080. Run it by hand to measure a change:

```
v3dtest_render_device.exe --run_test=a_lit_scene_is_timed_in_each_kind_of_target --log_level=message
```

**`renderer::Meter`** moves an exposure after a scene's brightness, all on the device:

- `meter/measure.frag` makes each square of 4 by 4 texels into one, until one is left. The first
  pass takes the logarithm of each pixel's brightness, and the rest are compiled without `SCENE` and
  average. At 1920 by 1080 the targets are 480×270, 120×68, 30×17, 8×5, 2×2 and 1×1.
- A texel holds a sum in red and the share of it that lies inside the scene in green. A square at
  the edge can reach past it, so red over green is the exact average at any size. The targets are
  `R32G32_SFLOAT`. That keeps the sum's precision, and every device can draw into it.
- `meter/follow.frag` draws the exposure into the current slot of an `R32_SFLOAT` target of one
  texel. It reads the last average, and `previous()` for the exposure of the frame before. It goes
  `1 - exp(-rate * elapsed)` of the way to its goal, so two half steps go as far as one whole one.
- A frame that was built and never submitted leaves its time and its cut to the next. `Meter` sees
  that `Ring::recording()` has not moved. When it has moved by more than one, the previous slot does
  not hold this scene's last exposure, and the exposure starts at its goal.
- `resize()` builds new targets. The next `submit()` removes the old passes and asks for new ones,
  because a pass keeps every target it was told it reads. The exposure's own target is kept.
- `renderer/internal/MeterLayout.h` holds the 4, for the C++ and the shader.

**`renderer::ToneTable`** is one 3D image of 128 half-float entries a side, shared by every grade of
the context and kept as long as the context. The first `texture()` call fills it:

- A `FullScreen` built from `tone/fill.frag` draws the 128 slices into one flat picture of 2048 by
  1024, and `TextureFactory::volume()` copies them into the 3D image. Vulkan's portability subset
  lets a device refuse to draw into a slice of a 3D image, and every device can do this.
- Both are submissions of the context's `Uploader`, ahead of the frame being built, and nothing
  waits for them. The picture and the pipeline are retired through the ring.
- The table's size and the picture's columns are in `renderer/internal/ToneLayout.h`, which the C++
  and the shaders both include. `tone/shaper.glsl` says where the entries are.

Background: [ADR-0005](../../adr/rendering/0005-2d-one-batched-quad-pipeline.md),
[ADR-0011](../../adr/rendering/0011-rendering-lines-as-a-world-space-primitive.md),
[ADR-0036](../../adr/text/0036-text-sdf-glyphs-through-the-quad-shader.md),
[ADR-0042](../../adr/rendering/0042-rendering-world-space-sprites.md),
[ADR-0071](../../adr/rendering/0071-skinning-joint-matrices-in-one-storage-buffer.md),
[ADR-0351](../../adr/rendering/0351-colour-a-generated-shader-fills-the-tone-table.md)
