# Light Above White — A Floating-Point Scene, an Exposure and a Tone Map

Drafted 2026-12-28 against `1395fb64c`. This plan takes up
[RT1](../../roadmap/completed/rt01-LightAboveWhite.md), the first milestone of the
[realtime rendering roadmap](../../roadmap/RealtimeRendering.md). When it closes, an app can ask for a
lit scene that keeps light brighter than the screen can show. An exposure scales that light, and a
tone map brings it into range before the colour grade. The tone map gives the colours moya's
display transform gives. An app that asks for nothing new draws the same bytes as before.

The steps are ordered so that an app has the new target early, at
[step 3](#step-3--the-floating-point-target). Physically based materials, glow, anti-aliasing and
fog build on that step.

The plan starts from these accepted records:

* [ADR-0009](../../adr/rendering/0009-colour-display-space-unorm-swapchain.md): colours that are not
  lit are authored in display space.
* [ADR-0066](../../adr/rendering/0066-lighting-light-in-linear-draw-to-srgb.md): the lit pipelines work
  in linear light and draw into an sRGB target. [Step 1](#step-1--the-record-and-the-table) amends
  it.
* [ADR-0324](../../adr/scene/0324-images-production-formats-through-openimageio-colour-apart.md):
  OpenColorIO is linked by a colour library of its own, which games do not carry.

---

## Terms

* **Exposure**: a factor that scales a scene's light before the tone map, given in stops. One stop
  doubles the light.
* **Tone map**: the curve that brings a scene's light into the range a screen shows.
* **Display transform**: the conversion moya writes an 8-bit picture through. It is the default view
  of the built-in OpenColorIO configuration, ACES 2.0 for a standard screen.
* **Tone shader**: that transform as GLSL, which OpenColorIO generates and
  `api/render/shaders/tone/aces.glsl` holds. It stops at the light the screen gives off, before the
  screen's clamp and encoding.
* **Tone table**: the tone shader's results in a 3D table of linear half floats, 128 entries a side,
  which the GPU fills. It maps a scene's linear Rec. 709 light to the screen's.
* **Shaper**: the curve that maps light to a place in the tone table. It is logarithmic, so dark and
  bright light each get a share of the table. `api/render/shaders/tone/shaper.glsl` holds it.
* **Grade table**: the 16×16×16 table `renderer::Grade` looks a displayed colour up in.
* **Float scene**: a lit scene whose target is `R16G16B16A16_SFLOAT`.

---

## What the survey found

The tree was read at `1395fb64c`. Nothing here has been built or measured.

**`LitScene` already takes a colour format.** `Spec::colour` is documented as having to be sRGB, and
`frame::RenderTarget` accepts any format. The cel shaders write linear light and clamp nothing
themselves. The sRGB target cuts light off at white.

**The grade would misread a float scene.** `Grade::source()` chooses its shader by
`encodesSrgb()`. That is false for a float format, so the scene would be read as display values and
the grade table would clamp it.

**World quads and quads would misread it too.** `renderer::World` and `renderer::Quad` make the same
choice by the same function. In a float scene, a world's text would get the wrong weight and its
colour glyphs would not be decoded to linear light. A quad's colour would not be decoded either.

**Bright colours reach the shader.** A particle's colour comes from a track of floats, and a world
vertex holds floats. Neither is clamped on the way.

**One blend mode goes wrong above white.** Screen scales what is there by one minus the source
colour. A float target does not clamp that factor, so a source above 1 would subtract light.

**`FullScreen` has no push constants**, so a pass built on it cannot be given an exposure.
`frame::DrawItem` and `Recorder` carry them already.

**`TextureFactory::volume()` takes 8 bits a channel.** That is too coarse for a tone table whose
result is graded afterwards.

**A target can keep its last frame.** `RenderTarget::Spec::images` gives one image for each frame in
flight, and `previous()` names the one drawn before. Each starts cleared and readable. An exposure
that moves over time can be held in such a target.

**There are no compute passes.** Measuring a scene's brightness has to be done by drawing.

**No game may link `v3dlib_colour`.** `CMakeLists.txt` refuses it through `v3d_refuse_links()`. The
library also builds only with the manifest's `moya` feature. The realtime renderer therefore cannot
run OpenColorIO, and cannot need it to build.

**White paint is not white through moya's view.** [TODO.md](../../TODO.md) records that moya shows it
as 180 of 255. A float scene at an exposure of 0 stops will show the same.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0351 | Which tone map a float scene is shown through, and how it agrees with moya's | [1](#step-1--the-record-and-the-table) |

The owner approved these on 2026-12-28, from the draft of this plan. Step 1 records the first two:

* **The tone map is moya's own display transform, sampled into a table.** A formula such
  as AgX needs no table, and does not match moya.
* **The tone table agrees with OpenColorIO within 4 of 255 in each channel**, for linear Rec. 709
  colours from black to the top of the table, which is 128 times white.
* **The table is filled on the GPU, by a committed shader that OpenColorIO writes.** It has 128
  entries a side, and is made for an app's first float scene. The owner chose this on 2026-12-30,
  after step 1's measurements, over a committed table and a tolerance of 2.
* **Exposure, tone map and grade are one pass.** The grade's shader applies the three in that order,
  so a float scene needs no second full-size target.
* **An exposure that follows the scene's brightness is part of this plan**, as
  [step 5](#step-5--an-exposure-that-follows-the-scene).

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-and-the-table) | The record and the tone shader | `docs/adr`, `api/colour`, `api/render` | **0351** | done 2026-12-30 |
| [2](#step-2--the-tone-map-in-the-grade) | The tone map in the grade | `renderer`, `vulkan/memory`, `shaders` | 0351 | done 2026-12-30 |
| [3](#step-3--the-floating-point-target) | The floating-point target | `lighting` | 0351, 0066 | done 2026-12-31 |
| [4](#step-4--world-quads-and-particles-as-light) | World quads and particles as light | `renderer`, `vulkan/pipeline`, `vulkan/device`, `shaders` | — | done 2026-12-31 |
| [5](#step-5--an-exposure-that-follows-the-scene) | An exposure that follows the scene | `renderer`, `lighting`, `shaders` | — | done 2026-12-31 |
| [6](#step-6--the-cost-a-demo-and-the-documents) | The cost, a demo and the documents | `demos/diorama`, `docs` | — | done 2026-12-31 |

`shaders` is `api/render/shaders`. The other paths without a root are under `api/render/realtime`.

## What blocks what

```
1 Table ──> 2 Tone map ──> 3 Float target ──┬──> 4 Quads as light ──┬──> 6 Cost, demo, documents
                                            └──> 5 Following ───────┘
```

* **Step 1 depends on nothing.**
* **Steps 4 and 5 each need only step 3.** Both change `renderer`, so they take turns, in either
  order.
* **RT3, RT6 and RT7 need step 3.** A spark or a sign drawn as a quad needs step 4 as well. None
  needs step 5.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each step builds the objects it changes in the
  `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** `v3dtest_render` and `v3dtest_render_device` pass, with no message from the
  validation layer. Each step with code adds cases, and `failsfirst.ts` is run on the branch before
  it is pushed.
* **A default scene is unchanged.** Its picture is captured before step 2 on one device. After each
  step the same device draws the same bytes.
* **A float scene costs an app nothing until it asks for one.** No pass, target, pipeline or table
  is made for it.
* **Every driver.** The cases run on CI's software driver, and on the driver the macOS release
  ships.
* **No golden image holds a lit picture.** A case checks values worked out by hand, or compares
  with OpenColorIO's.

---

## Step 1 — The record and the table

Write ADR-0351, which amends ADR-0066. Research first how established engines hold their tone map
and how each keeps it in agreement with an offline renderer.

* **A tool writes the tone shader.** It links `v3dlib_colour`, and has OpenColorIO generate GLSL
  from linear Rec. 709 through the default view of the default display, as far as the light the
  screen gives off. It writes the tables that shader samples as constant arrays, so the shader
  binds nothing. It is C++, since it calls the library, and is built only where the library is.
* **The shader is committed**, so a build without OpenColorIO has it.
* **The shaper is written down once**, in a file each shader that fills or reads the table includes.

**Done when** a case in the colour suite generates the shader again and finds the committed one
equal to it, within rounding. A case on a device finds that the shader gives OpenColorIO's CPU
answer. A second one fills a table with it, looks up colours that lie between the entries, and
finds each within 4 of 255 of that answer. The cases cover greys, saturated colours and the
brightest light the table holds.

**State, 2026-12-30: done.** `colour_displaylight`, in
`api/colour/tools/displaylight`, writes `api/render/shaders/tone/aces.glsl`.
`api/render/shaders/tone/shaper.glsl` holds the shaper, `log2(c / 0.02 + 1)` scaled to the top.
The cases are in `DisplayLightTest.cxx` of the colour suite and `ToneTest.cpp` of the render
device suite. `ToneTest.cpp` is built where the colour library is. Nothing in the renderer uses
the two shader files until step 2.

On one AMD GPU, 196,608 colours gave these worst errors, of 255. The table was read with weights of
8 bits, worked out in the shader. A sampler's own filter is not checked until step 2.

| Colours | The tone shader | Between the table's entries |
|---|---|---|
| Greys | under 0.02 | 0.1 |
| Any colour | under 0.02 | 2.4 |
| Saturated | under 0.02 | 2.4 |
| Near pure blue | under 0.02 | 2.5 |
| Up to white | under 0.02 | 0.8 |
| With a channel at the top | under 0.02 | 0.1 |

The sizes were compared on the CPU first, at millions of colours. The top is the brightest linear
value the table holds.

| Table | Top | Worst error, of 255 | Colours over 2 |
|---|---|---|---|
| 32, 10-bit display values | 16 | 13.8 to 19.5 | 1.2 to 2.2% |
| 48, the same | 16 | 11.4 to 14.5 | 0.4 to 0.6% |
| 64, the same | 16 | 8.6 to 9.5 | about 0.2% |
| 64, the same | 128 | 12.6 to 13.6 | 0.2 to 0.3% |
| 96, linear half floats, unclamped | 16 | 2.9 to 3.6 | under 0.1% |
| 128, the same | 16 | 1.9 to 2.0 | almost none |
| 128, the same | 32 | 2.2 to 2.3 | 0.001% |
| 128, the same | 128 | 2.9 to 3.2 | 0.06 to 0.25% |

The errors are in very saturated colours, worst near pure blue. Greys are within about 0.3 at 64.
With a top of 16, grey stops at 249 of 255. It reaches 255 with a top of 128.

## Step 2 — The tone map in the grade

* **`FullScreen` takes push constants**, declared in its spec and given with each draw. A pass that
  declares none is built as it is now.
* **The renderer fills the tone table**, a 3D image in `R16G16B16A16_SFLOAT`. Vulkan requires every
  device to draw into that format and to filter it. A full-screen pass that includes
  `tone/aces.glsl` and `tone/shaper.glsl` draws the entries. Vulkan's portability subset, which
  macOS drivers may be limited to, lets a device refuse to draw into a slice of a 3D image. Drawing
  every slice into one flat picture, and copying that into the 3D image, works on every device.
  `api/render/tests/shaders/tone_fill.frag` draws such a picture.
* **The tone table is filled for the first float source**, and not before. One table serves every
  grade of a device.
* **`Grade` reads a float scene.** Its shader gains a stage that applies the exposure, the shaper
  and the tone table, then clamps the light and encodes it. The result is a display value, which the
  grade table then maps as it maps any other. There is one variant for a `UNORM` output and one for
  an sRGB one.
* **Light that is not a number or is below 0** is given as black, so one bad pixel cannot spread
  once glow is added.

**Done when** known linear colours, drawn through the pass on a device, match OpenColorIO's answer
within 4 of 255 and one step of rounding, for both kinds of output. An inverting grade table
inverts the tone-mapped picture. The existing cases of `PostTest.cpp` pass unchanged.

**State, 2026-12-30: done.** `renderer::ToneTable` holds the table. The context
makes it with nothing on the device, and `renderer::Services` carries it to every grade. Its first
`texture()` call draws the slices with `tone/fill.frag` and copies them with a new
`TextureFactory::volume()`. `FullScreen::Spec::push` declares push constants, and `submit()` takes
them. `Grade::source()` takes a target in `R16G16B16A16_SFLOAT`, and `Grade::submit()` takes an
exposure in stops, 0 by default. Step 3 passes the shot's exposure there.

The cases are in `ToneTest.cpp`, which compares with OpenColorIO, and `ToneGradeTest.cpp`, which
needs no colour library. Both draw through `support/FloatScene`. The case that worked out a
sampler's weights in a shader is replaced by one that draws through the grade itself.

On one AMD GPU, the same 196,608 colours through the grade gave these worst errors, of 255. Each
includes the rounding to 8 bits.

| Colours | Into `UNORM` | Into sRGB |
|---|---|---|
| Greys | 0.7 | 0.7 |
| Any colour | 2.8 | 2.8 |
| Saturated | 2.6 | 2.6 |
| Near pure blue | 3.0 | 3.1 |
| Up to white | 0.9 | 0.9 |
| With a channel at the top | 0.6 | 0.6 |

The render device suite's pictures were captured on that GPU before the step. All 113 are the same
bytes after it, `lit_scene.png`, the full lit scene at its defaults, among them.

## Step 3 — The floating-point target

* **`LitScene::Spec::colour` accepts `R16G16B16A16_SFLOAT`.** Any other format that is not sRGB is
  refused with a reason, where today it draws a wrong picture.
* **`Shot` gains an exposure in stops**, which is 0 by default. An sRGB scene ignores it, and its
  comment says so.
* **`resize()` and `draw()` need no new rule**, since the pass that grades the scene is the same
  one.

**Done when** the milestone's own scene is drawn: a surface many times brighter than white beside a
dim one, each with detail in its texture. Lowering the exposure separates the bright surface's
tones, and raising it separates the dim one's. In an sRGB scene the bright surface's tones are all
one value.

**State, 2026-12-31: done.** `LitScene::Spec::colour` takes an `_SRGB` format
or `R16G16B16A16_SFLOAT`, and any other throws. `Shot::exposure` is handed to the grade. The files
are `LitScene.h` and `LitScene.cpp`, the new `LitFloatTest.cpp` in the render device suite and its
line in `api/render/tests/CMakeLists.txt`. The documents are Lighting.md, ColourAndPost.md and
Renderers.md. Lighting.md says that world quads are not yet right in a float scene, and step 4 takes
that out. The objects of both sources are clean in the `verify` tree, and the changed files pass the
syntax check with GCC and Clang.

The test scene has a surface 32 times brighter than white beside one a 32nd of white, with the same
four greys in the texture of each. On one AMD GPU, the smallest step between neighbouring greys, of
255, was:

| Exposure | Bright surface | Dim surface |
|---|---|---|
| −5 stops | 33 | 0 |
| 0 stops | 3 | 1 |
| 5 stops | 0 | 33 |

In an sRGB scene all four greys of the bright surface are 255. Every picture the render device suite
drew before the step is the same bytes after it, `lit_scene.png` among them.

## Step 4 — World quads and particles as light

* **A format says whether it holds linear light.** A second function in `Formats.h` answers that for
  the sRGB formats and the float one. `encodesSrgb()` keeps its meaning.
* **`World` and `Quad` choose their shaders by it.** Text in a float scene then has its display
  weight, and colour glyphs and quads are decoded.
* **Screen is bounded.** Its factor stays between 0 and 1 for a source above white, and its result
  for a source at or below white does not change.
* **The other blends are checked above white**, each against a value worked out by hand.

**Done when** a spark at 8 times white, drawn in a float scene and shown at −3 stops, matches one at
white shown at 0 stops. World text at an exposure of 0 has the same coverage in a float scene as in
an sRGB one. No blend mode darkens what is behind a source brighter than white, except multiply by
a colour below 1.

**State, 2026-12-31: done.** `vulkan::pipeline::holdsLight()` says whether a format holds linear
light, and `Quad`, `World` and `LitScene` ask it. The shader define `ENCODED_TARGET` is now
`LINEAR_TARGET`. The new cases are `WorldLightTest.cpp` and `LitSparkTest.cpp` in the render
device suite, with others in `TextBlendTest.cpp`, `CurveTextTest.cpp` and `FormatsTest.cpp`.
`support/Light` reads a float target without the tone map.

* **Screen blends from two colours.** `World`'s screen pipelines for a float target write the
  colour held between 0 and 1 as a second output, and what is behind is scaled by one minus
  that. This needs the device feature `dualSrcBlend`, which is asked for where it is offered. A
  device without it holds a screened colour at white. The one GPU here has the feature, so the
  other path was checked by turning the feature off in `Device.cxx` for one run. No test does
  that.
* **Text brighter than white has white text's coverage**, in a float target only.
* **Light behind that is already above white can come out darker under screen**, whose result at
  or below white does not change. The cases check a background up to white, and
  [LinesAndWorldQuads.md](../../api/rendering/LinesAndWorldQuads.md#world-quads-and-sprites) says
  to use additive over brighter light.

On one AMD GPU a white spark at 0 stops and one at 8 times white at −3 stops give the same
bytes, for normal, additive and screen. Half covered world text is 129 of 255 in an sRGB target
and in a float one. All 133 pictures the render suites drew before the step are the same bytes
after it.

## Step 5 — An exposure that follows the scene

* **Full-screen passes measure the scene.** The first writes the logarithm of each pixel's
  brightness into a smaller target, and each one after averages it down, to a single pixel.
* **The exposure is held in a target of one pixel**, with an image for each frame in flight. Each
  frame it moves from `previous()` towards the exposure the average asks for.
* **The app gives the rate, the limits and an offset in stops.** The rate for brightening and the
  rate for darkening are separate. The step in time is an argument, so a paused game's exposure
  holds still.
* **A first frame does not fade in.** With nothing before it, the exposure starts at its goal. The
  first frame after an app says the view was cut starts there too.
* **It is off by default**, and a fixed exposure makes none of these passes.

**Done when** a scene that steps from dim to bright settles at the exposure worked out by hand. It
takes the same time at 30 frames a second as at 120, within a tolerance the step states. Two runs
give the same bytes on one device. A resize does not disturb it.

**State, 2026-12-31: done.** `Shot::follow` turns it on, and holds the time, the cut, the two rates
and the limits. `Shot::exposure` is the offset. The new `renderer::Meter` holds the passes and the
exposure. `Grade::source()` has a form that reads its exposure from a target. The shaders are
`meter/measure.frag` and `meter/follow.frag`. The cases are `MeterTest.cpp` and
`LitFollowTest.cpp` in the render device suite.

* **The goal brings the average to middle grey, 0.18.** The average counts every pixel once, at any
  size. The offset is added before the limits, so an app never goes past them.
* **The exposure closes on its goal exponentially**, by a rate per second. The tolerance is 0.001
  stops at any time after a step of 10 stops. On one AMD GPU, 30 and 120 frames a second were at
  most 0.000006 apart.
* **A frame that leaves the scene out starts the exposure again**, since `previous()` then holds
  nothing of the last frame's. A scene drawn every second frame therefore never fades.
* **A resize can change the average by its last bit**, since the passes add in another order.

All 147 pictures the two suites drew before the step are the same bytes after it. Step 6 has the
cost to measure.

## Step 6 — The cost, a demo and the documents

* **The cost is recorded here**: the GPU time of the lit pass, the grade and the measuring passes at
  1920 × 1080 on a named GPU, for an sRGB scene and a float one.
* **Diorama gains a setting for a float scene**, off by default, with an exposure.
* **The documents.** [ColourAndPost.md](../../api/rendering/ColourAndPost.md) and
  [Lighting.md](../../api/rendering/Lighting.md) say how to ask for a float scene and what an exposure
  means. [Renderers.md](../../internals/realtime/Renderers.md) describes the passes.
  [Colour.md](../../api/Colour.md) says how to make the table again.
  [CHANGELOG.md](../../../CHANGELOG.md) names the feature.
* **The roadmap.** RT1 and the limits listed in
  [RealtimeRendering.md](../../roadmap/RealtimeRendering.md#what-exists) are brought up to date.

**Done when** a reader can turn an sRGB scene into a float one from Lighting.md alone, and diorama
draws both.

**State, 2026-12-31: done.** `LitCostTest.cpp` in the render device suite measures the cost, and
prints it. It draws a hundred cubes that cast shadows, on a ground that fills the view, with one
shadow map of 2048 texels. Each scene is drawn for up to 2 seconds with no wait between frames, and
the median of each pass is kept. These are milliseconds of GPU time at 1920 × 1080, on a Radeon
RX 6600 with driver 32.0.12033.1030, in the `x64-Debug` build. The runs agreed to 0.002.

| Pass | sRGB | Float | Float, followed |
|---|---|---|---|
| Shadow map | 0.008 | 0.008 | 0.008 |
| Lit | 0.161 | 0.172 | 0.173 |
| First measuring pass | — | — | 0.125 |
| The other five, and the exposure | — | — | 0.018 |
| Grade | 0.043 | 0.048 | 0.048 |
| All | 0.212 | 0.228 | 0.372 |

* **Diorama changes between the two scenes while it runs.** L changes the scene, and = and - move
  the exposure by half a stop. Both are kept in the player's settings. The default is an sRGB scene.
* **`Village` draws without a window.** It was split out of diorama's `Renderer`, and takes a device
  context and a pass. The new `diorama_device` suite draws the village through it in both scenes.
* **The village has no light above white**, so its float scene is darker at 0 stops. At 1 stop its
  average is 177 of 255, against 185 in sRGB.
* **Not checked:** the keys and the change of scene in diorama's own window. No window was opened.

---

## Not in this plan

* **Glow**, which is [RT6](../../roadmap/realtime/rt06-Glow.md). It adds its light before the tone map.
* **Materials that emit**, which are [RT3](../../roadmap/realtime/rt03-PhysicallyBasedMaterials.md).
* **Screens brighter than a standard one**, and a choice of tone maps.
* **The editor's views**, which are drawn as they are now.

## Outcome

Closed on 2026-12-31, with every step done. An app asks `LitScene` for a floating-point target, and
light above white is kept until the grade shows it. The exposure is fixed or follows the scene, and
the tone map gives the colours of moya's display transform. World quads, particles and text are drawn
into such a scene as light.

* **How it was held.** The render device suite compares the tone map with OpenColorIO, within 4 of
  255. It draws the roadmap's scene of a bright surface beside a dim one. The pictures of an sRGB
  scene were the same bytes after each of steps 2 to 5.
* **What it costs.** On a Radeon RX 6600 at 1920 × 1080, a floating-point scene takes 0.228 ms where
  an sRGB one takes 0.212. An exposure that follows the scene takes it to 0.372.
* **What a device can lack.** Without `dualSrcBlend`, a colour blended by screen stops at white.
* **What was not checked.** Diorama's keys, and its change of scene, were not tried in its window. The
  `diorama_device` suite draws the village both ways with no window.
