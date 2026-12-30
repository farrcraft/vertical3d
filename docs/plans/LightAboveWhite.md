# Light Above White — A Floating-Point Scene, an Exposure and a Tone Map

Drafted 2026-12-28 against `1395fb64c`. This plan takes up
[RT1](../roadmap/realtime/rt01-LightAboveWhite.md), the first milestone of the
[realtime rendering roadmap](../roadmap/RealtimeRendering.md). When it closes, an app can ask for a
lit scene that keeps light brighter than the screen can show. An exposure scales that light, and a
tone map brings it into range before the colour grade. The tone map gives the colours moya's
display transform gives. An app that asks for nothing new draws the same bytes as before.

The steps are ordered so that an app has the new target early, at
[step 3](#step-3--the-floating-point-target). Physically based materials, glow, anti-aliasing and
fog build on that step.

The plan starts from these accepted records:

* [ADR-0009](../adr/rendering/0009-colour-display-space-unorm-swapchain.md): colours that are not
  lit are authored in display space.
* [ADR-0066](../adr/rendering/0066-lighting-light-in-linear-draw-to-srgb.md): the lit pipelines work
  in linear light and draw into an sRGB target. [Step 1](#step-1--the-record-and-the-table) amends
  it.
* [ADR-0324](../adr/scene/0324-images-production-formats-through-openimageio-colour-apart.md):
  OpenColorIO is linked by a colour library of its own, which games do not carry.

---

## Terms

* **Exposure**: a factor that scales a scene's light before the tone map, given in stops. One stop
  doubles the light.
* **Tone map**: the curve that brings a scene's light into the range a screen shows.
* **Display transform**: the conversion moya writes an 8-bit picture through. It is the default view
  of the built-in OpenColorIO configuration, ACES 2.0 for a standard screen.
* **Tone table**: that transform sampled into a 3D table, from linear Rec. 709 light to the values
  a screen is sent.
* **Shaper**: the curve that maps light to a place in the tone table. It is logarithmic, so dark and
  bright light each get a share of the table.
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

**White paint is not white through moya's view.** [TODO.md](../TODO.md) records that moya shows it
as 180 of 255. A float scene at an exposure of 0 stops will show the same.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0351 | Which tone map a float scene is shown through, and how it agrees with moya's | [1](#step-1--the-record-and-the-table) |

The owner approved these on 2026-12-28, from the draft of this plan. Step 1 records the first two:

* **The tone map is moya's own display transform, sampled into a committed table.** A formula such
  as AgX needs no table, and does not match moya.
* **The tone table agrees with OpenColorIO within 2 of 255 in each channel**, for linear Rec. 709
  colours from black to the top of the table.
* **Exposure, tone map and grade are one pass.** The grade's shader applies the three in that order,
  so a float scene needs no second full-size target.
* **An exposure that follows the scene's brightness is part of this plan**, as
  [step 5](#step-5--an-exposure-that-follows-the-scene).

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-and-the-table) | The record and the tone table | `docs/adr`, `api/colour`, `api/render` | **0351** | open |
| [2](#step-2--the-tone-map-in-the-grade) | The tone map in the grade | `renderer`, `vulkan/memory`, `shaders` | 0351 | open |
| [3](#step-3--the-floating-point-target) | The floating-point target | `lighting` | 0351, 0066 | open |
| [4](#step-4--world-quads-and-particles-as-light) | World quads and particles as light | `renderer`, `vulkan/pipeline`, `shaders` | — | open |
| [5](#step-5--an-exposure-that-follows-the-scene) | An exposure that follows the scene | `renderer`, `lighting`, `shaders` | — | open |
| [6](#step-6--the-cost-a-demo-and-the-documents) | The cost, a demo and the documents | `demos/diorama`, `docs` | — | open |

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
  [Linting.md](../contributing/Linting.md#analysing-a-change) has it.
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

* **A tool samples the display transform.** It links `v3dlib_colour`, goes from linear Rec. 709 to
  ACEScg and through the default view of the default display, and writes the table. It is C++, since
  it calls the library, and is built only where the library is.
* **The table is committed**, and compiled into `v3dlib_render`. A build without OpenColorIO then
  has it.
* **The size is measured.** Try 32, 48 and 64 entries a side and several ranges for the shaper. Keep
  the smallest table that meets the tolerance, and record the error of each in this plan.
* **The shaper is written down once**, where the tool, the shader and the tests can each use it.

**Done when** a case in the colour suite samples the transform again and finds the committed table
equal to it, within rounding. A second case looks up colours that lie between the table's entries,
as the shader will, and finds each within the tolerance of OpenColorIO's answer. The cases cover
greys, saturated colours and the brightest light the table holds.

## Step 2 — The tone map in the grade

* **`FullScreen` takes push constants**, declared in its spec and given with each draw. A pass that
  declares none is built as it is now.
* **`TextureFactory` makes a 3D texture of 10 bits a channel**, in `A2B10G10R10_UNORM_PACK32`.
  Vulkan requires every device to filter that format.
* **`Grade` reads a float scene.** Its shader gains a stage that applies the exposure, the shaper
  and the tone table. The result is a display value, which the grade table then maps as it maps any
  other. There is one variant for a `UNORM` output and one for an sRGB one.
* **The tone table is uploaded for the first float source**, and not before.
* **Light that is not a number or is below 0** is given as black, so one bad pixel cannot spread
  once glow is added.

**Done when** known linear colours, drawn through the pass on a device, match OpenColorIO's answer
within the tolerance and one step of rounding, for both kinds of output. An inverting grade table
inverts the tone-mapped picture. The existing cases of `PostTest.cpp` pass unchanged.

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

## Step 6 — The cost, a demo and the documents

* **The cost is recorded here**: the GPU time of the lit pass, the grade and the measuring passes at
  1920 × 1080 on a named GPU, for an sRGB scene and a float one.
* **Diorama gains a setting for a float scene**, off by default, with an exposure.
* **The documents.** [ColourAndPost.md](../api/rendering/ColourAndPost.md) and
  [Lighting.md](../api/rendering/Lighting.md) say how to ask for a float scene and what an exposure
  means. [Renderers.md](../internals/realtime/Renderers.md) describes the passes.
  [Colour.md](../api/Colour.md) says how to make the table again.
  [CHANGELOG.md](../../CHANGELOG.md) names the feature.
* **The roadmap.** RT1 and the limits listed in
  [RealtimeRendering.md](../roadmap/RealtimeRendering.md#what-exists) are brought up to date.

**Done when** a reader can turn an sRGB scene into a float one from Lighting.md alone, and diorama
draws both.

---

## Not in this plan

* **Glow**, which is [RT6](../roadmap/realtime/rt06-Glow.md). It adds its light before the tone map.
* **Materials that emit**, which are [RT3](../roadmap/realtime/rt03-PhysicallyBasedMaterials.md).
* **Screens brighter than a standard one**, and a choice of tone maps.
* **The editor's views**, which are drawn as they are now.
