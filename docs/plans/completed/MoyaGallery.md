# Moya Gallery — Showcase Renders in the Manual

Drafted 2026-12-15 against `147080bc`. This plan takes up section 15 of
[the moya rebuild roadmap](../../roadmap/MoyaRebuild.md). When it closes, the moya manual has a
gallery page that shows what moya renders. Its pictures cover OpenPBR's lobes, glass, metal, a
coat and thin film; area, IES, dome and many lights; volumes, subsurface scattering and hair; and
depth of field, motion blur and displacement. Each picture is rendered by `scripts/pictures.ts`
from a RIB scene under `docs/manual/moya/scenes/`, and links its scene and the manual page that
explains what it shows.

The plan changes no part of the renderer by design. It adds scenes, the data files they read, a
test that every scene in the manual still renders, and a page. A defect a scene shows in moya is
fixed in a commit of its own, with a case that fails first, before the picture is committed.

No step needs a record. Every choice here is a file layout, a size or a picture's content, which
[sdlc.md](../../sdlc.md#2-decide) says are not ADRs.

## What the survey found

The tree was read at `147080bc`.

* **`scripts/pictures.ts` renders five moya pictures**, each a `Render` of a RIB scene with an
  optional directory of shaders. It copies the scene into `out/pictures/` with that directory put
  first on `Option "searchpath" "shader"`, and runs `moya --file <copy> --output <image> --silent`
  from moya's own directory. A picture is rendered at the size and the samples its scene names.
  `--build` chooses the build, `out/build/x64-Debug` by default, and `--only` one picture.
* **The manual's pictures are small.** Each scene is 320 by 240 at 8 by 8 or 16 by 16 samples,
  and each PNG is about 100 KB. They are in `docs/manual/moya/images/`, and their scenes in
  `docs/manual/moya/scenes/`, with two MaterialX documents in `scenes/shaders/`.
* **`scripts/tests/pictures.test.ts` checks the list**: each picture is a PNG under `docs/`, each
  source file exists, no two pictures share an image, and the shader search path. Nothing renders
  a manual scene in a test, so a change to moya that breaks one is found only when
  `pictures.ts` is run again. `pictures.ts` is not a gate.
* **A scene names no data file today.** Textures have `Option "searchpath" "texture"`. An IES
  profile and an OpenVDB file are named by a path, and the references name them as `data/...`,
  relative to the directory moya runs from. `pictures.ts` gives a render no way to bring a data
  file.
* **The tree holds no environment image.** A dome light takes `lightColorMap`, an EXR image in
  latitude and longitude, and every reference's dome is a constant colour. The test data hold an
  IES profile, `paths.ies`, and two OpenVDB files Blender simulated, `blender_smoke.vdb` and
  `blender_fire.vdb`.
* **A PNG holds the grainy picture alone.** The denoised beauty is written only to an EXR file,
  so a gallery picture is clean by its sample count, not by denoising.
* **Glass is opaque to a shadow ray** unless it is marked as a caster and MNEE is on, as
  [Caustics.md](../../manual/moya/Caustics.md) says. A picture of glass that shows its light marks
  it.
* **The references already hold each subject at test size**: `materials-lobes`,
  `materials-surfaces`, `reference-glass`, `caustics-*`, `paths-ies`, `paths-standard`,
  `volumes-smoke`, `volumes-fire`, `volumes-fog`, `volumes-marble`, `volumes-skin`,
  `volumes-hair`, `reference-focus`, `reference-motion` and `materials-displaced`. A gallery scene
  may start from one, at a size and a sample count that show it well.
* **A Debug build is slow.** RunningAndTesting.md says a Debug build renders the test scene in
  seconds that a Release build renders in a fraction of. `out/build/x64-Release` exists here.
* **`moya --width` and `--height` replace a scene's size**, so a test can render a scene small.
  No option replaces its samples.
* **Every page under `docs/` is listed in `docs/SUMMARY.md`**, which `scripts/summary.ts`
  checks. The manual's README lists its pages in a table.

## The steps

| | What | Where | State |
|---|---|---|---|
| [1](#step-1--size-samples-and-time) | Size, samples and time | this plan | done |
| [2](#step-2--data-files-beside-a-scene) | Data files beside a scene | `scripts/pictures.ts` | done |
| [3](#step-3--a-sky-for-the-dome) | A sky for the dome | `docs/manual/moya/scenes/data` | done |
| [4](#step-4--every-manual-scene-renders-in-a-test) | Every manual scene renders in a test | `moya/tests` | done |
| [5](#step-5--materials-and-glass) | Materials and glass | `docs/manual/moya/scenes` | done |
| [6](#step-6--lights) | Lights | `docs/manual/moya/scenes` | done |
| [7](#step-7--volumes-subsurface-and-hair) | Volumes, subsurface and hair | `docs/manual/moya/scenes` | done |
| [8](#step-8--the-camera-and-displacement) | The camera and displacement | `docs/manual/moya/scenes` | done |
| [9](#step-9--the-gallery-page) | The gallery page | `docs/manual/moya` | done |
| [10](#step-10--the-documents) | The documents | `docs` | done |

## What blocks what

```
1 Size and time ──────────────> 5 Materials and glass ──────────┐
2 Data files ──> 3 Sky ───────> 6 Lights ───────────────────────┤
2 Data files ─────────────────> 7 Volumes, subsurface and hair ─┼──> 9 Gallery page ──> 10 Documents
1 Size and time ──────────────> 8 Camera and displacement ──────┘
2 Data files ──> 4 Manual scenes test
```

Step 1 fixes the size and the budget every picture is made to. Step 2 lets a scene read an IES
profile, an OpenVDB file or an image, which steps 3, 6 and 7 need. Step 4 holds every manual
scene, the five that exist and each new one, to rendering without a logged problem. Steps 5 to 8
make the pictures in any order. Step 9 gathers them on one page, and step 10 checks that the
documents read as a whole.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, every review gate,
  oxlint, oxfmt and the type check stay clean. The verify preset builds on each step with C++.
* **The suites.** `node --test "scripts/tests/*.test.ts"` passes, and so does moya's suite.
  `failsfirst.ts` is run on each change that adds cases, to show that each new case fails without
  it.
* **No picture changes.** The committed reference renders in `moya/tests/data/` give the same
  bytes after every step, since no step changes the renderer. A step that fixes a defect a scene
  shows says which references that fix moves, and why.
* **Each picture is made by the script.** `node scripts/pictures.ts --build out/build/x64-Release
  --only <image>` writes the picture that is committed, and running it again writes the same
  bytes.
* **Each picture is looked at.** The step reads each new PNG and says what it shows. A picture is
  committed only when it shows its subject clearly: no fireflies, no visible grain in a smooth
  area, and nothing that reads as a defect.

---

### Step 1 — Size, samples and time

Measure what a gallery picture costs, and fix the numbers the later steps make each picture to.

* Render three references in `out/build/x64-Release` on the CPU: `volumes-smoke` and
  `caustics-ball`, which cost the most, and `materials-lobes`, which costs the least. Render each
  at 960 by 540, at 64, 256 and 1024 samples a pixel, with adaptive sampling at its default.
* Record each render's time, its PNG's size, and the sample count at which grain stops showing.
* Fix in this plan: the size of a gallery picture, the most time one may take in Release on this
  machine, and the most bytes one PNG and all of them together may take. The starting proposal is
  960 by 540, ten minutes and 1 MB, and 12 MB together. The measurements replace it.
* State: the numbers, and which reference set each.

**Found, on 2026-12-15**, at `6adb9f61` in `out/build/x64-Release` on the CPU device, on a Ryzen 7
5800X of 16 threads with AVX2. Each reference was rendered with its `Format` and `PixelSamples`
replaced and nothing else changed, so adaptive sampling was off, its default. The renders and
their copies of the scenes stay in the scratchpad.

| Reference | 64 samples | 256 samples | 1024 samples |
|---|---|---|---|
| `materials-lobes` | 39 s, 400 KB | 116 s, 245 KB | 423 s, 200 KB |
| `caustics-ball` | 46 s, 401 KB | 175 s, 324 KB | 792 s, 263 KB |
| `volumes-smoke` | 75 s, 477 KB | 256 s, 352 KB | 865 s, 224 KB |

* **Time grows with the samples**, by 3.5 to 4.5 times for four times the samples.
* **A PNG shrinks as the samples grow**, since grain costs a PNG its bytes. None was over
  480 KB.
* **Smoke is clean at 1024 samples**, and shows a faint grain at 256 inside the puff alone.
* **Light through glass is not cleaned by samples.** `caustics-ball` sparkles around both its
  caustics at 1024 samples, and `materials-lobes` sparkles on the floor beside its glass sphere,
  which is not a caster, at 256 and less at 1024. A picture of glass marks it as a caster, lights
  it with a large light, and is judged by its look at the samples it can afford.
* **Blender's OpenVDB files print a warning.** OpenVDB writes `unsupported VDB file format
  (expected version 224 or earlier, got version 225)` to the console on reading
  `blender_smoke.vdb`, since Blender wrote it with a newer OpenVDB than vcpkg's. The grid is read
  and renders. moya does not log it, so step 4's case does not see it.

**The numbers each later step makes a picture to:**

* **Size: 960 by 540.** It is twice the manual's other pictures across, and wide enough for a
  row of five objects.
* **Samples: the fewest that show no grain, at most 1024.** A picture of a smooth subject starts
  at 256, since `volumes-smoke` set it. Adaptive sampling is used where a picture has large
  smooth areas.
* **Time: at most 15 minutes in Release on this machine.** `volumes-smoke` and `caustics-ball` at
  1024 samples, 14.4 and 13.2 minutes, set it. The 10 minutes proposed hold neither at 1024.
* **Bytes: at most 768 KB a PNG, and 8 MB for every picture under `docs/manual/moya/images/`.**
  `volumes-smoke` at 64 samples, the grainiest render and the largest at 477 KB, set the first
  at 512 KB. Step 6 raised it: `gallery-area-lights.png` is clean to the eye at 1024 samples and
  707 KB, since PNG cannot compress the noise of a level or two left across large smooth
  gradients. The total is the limit that holds the manual's size.

### Step 2 — Data files beside a scene

Let a picture's scene read an image, an IES profile or an OpenVDB file committed beside it.

* Find how moya resolves each kind of path: a texture and a `lightColorMap` through the texture
  search path, an `iesProfile`, and the file a `Volume` request names. Write each rule into this
  step.
* A `Render` in `pictures.ts` takes an optional directory of data, as it takes one of shaders.
  The script gives the scene that directory by the rule each kind of file follows, so a scene
  names a data file by its bare name. It changes nothing outside `out/pictures/`.
* The data of every gallery scene go in `docs/manual/moya/scenes/data/`. A file the test data
  hold already, such as `paths.ies`, is copied there rather than read from `moya/tests/data/`, so
  the manual's scenes stand on their own.
* Cases in `pictures.test.ts`: each data directory exists, and the text the script adds for it,
  as the shader search path is checked.
* State: each rule, and what the script does for it.

**Found, on 2026-12-15**, at `d857ef49`:

* **A texture and a `lightColorMap`** are looked for through `scene::found()`. An absolute name
  is read as it is. A relative one is looked for in each directory of
  `Option "searchpath" "texture"` in order, or in moya's working directory with no search path.
* **An `iesProfile`** becomes the light's `iesFile`, which `light::internal::Profiles::load()`
  opens as named. A relative name is read from moya's working directory, with no search path.
* **The file a `Volume "blobbydso:impl_openvdb"` names** is opened as named by
  `volume::read()`, so a relative name is read from moya's working directory too.
* **What the script does.** `pictures.ts` runs moya from moya's own directory, so a relative
  name reaches none of the three. A `Render` takes `data`, a directory, and `withData()`
  replaces each quoted string in the copy of the scene that is the bare name of a file in that
  directory with the file's absolute path. One rule serves every kind, since each opens an
  absolute name as given. A longer path, such as `data/paths.ies`, is kept.
* **Checked by hand** in `out/build/x64-Release`: `paths-ies` and `volumes-smoke`, each naming
  its file by its bare name, render with `paths.ies` and `blender_smoke.vdb` read and nothing
  logged. Without the replacement, moya logs that neither file can be opened.
* **For step 4.** The case that renders every manual scene replaces bare names by the same rule,
  since no search path reaches an IES profile or an OpenVDB file.

### Step 3 — A sky for the dome

Commit an environment image for the dome light's picture, made by a script in the tree.

* Blender renders its procedural sky, which has no licence attached to it, to a latitude and
  longitude EXR image. The generator is a Python script beside the image, run by Blender, as the
  test data's `make_blender_*.py` are. It is the one kind of Python the tree allows.
* The image is as small as the picture needs: 1024 by 512 at half float, with a visible sun and
  a horizon, unless step 1's numbers call for another size.
* moya's `--maketexture` turns it into a tiled, mipmapped EXR, if the dome reads one faster.
* State: the image's size and bytes, and how the generator is run.

**Found, on 2026-12-15**, at `c59cb8da`:

* **The image.** `docs/manual/moya/scenes/data/sky.exr` is 1024 by 512, RGB at half float with
  ZIP compression, 373171 bytes. It is Blender's multiple scattering sky with its sun disc, the
  sun 30 degrees above the horizon in the middle of the image. Below the horizon is the model's
  dark ground.
* **Its brightness.** At a strength of 1 the sun reaches about 1.6 million, which half float
  cannot hold, so the sky is rendered at a strength of 1/32. The sun's brightest texel is then
  46144, the sky beside the horizon about 0.45 and the zenith a blue of about 0.12. A dome of
  intensity 1 gives a level floor an irradiance of about 2.3, four fifths of it from the sun, so
  a white floor shows about 0.7.
* **The generator.** `make_blender_sky.py` beside it renders the sky through an equirectangular
  camera in Cycles, at 64 samples on the CPU, and is run by Blender 5.3 from the root of the tree,
  as its header says. A render writes its date and its time into the EXR header, so the script
  saves the pixels through a new image, and two runs write the same bytes.
* **Its orientation in a scene.** The image's middle faces the dome's +z and its top the dome's
  +y. In a RIB scene with +y up, the dome is placed under `Rotate -90 1 0 0`, inside a
  `TransformBegin` block, since an `AttributeEnd` turns off a light made inside its block.
* **No texture is made by hand.** A render makes the image into a tiled, mipmapped texture and
  keeps it between renders, and a dome reads its texels directly, so `--maketexture` gains
  nothing.
* **Checked by hand** in `out/build/x64-Release`: a floor, a mirror sphere and a red sphere under
  the dome alone, at 480 by 270 and 64 samples, render in 2.4 s with nothing logged. The sky
  shows behind them with its horizon level, the sun casts sharp shadows across the floor, the
  sky fills them with blue, and the mirror shows the sun. The mirror's reflection of the sun
  sparkles on the floor at that count, which step 6's picture has to meet.
* Testing.md names the generator among the Blender ones, and says a Blender generator may make a
  data file of the manual.
* **Step 6 left the sun's disc out of the image**, and a scene gives the sun as a distant light,
  as step 6 says. The sky alone gives a level floor an irradiance of about 0.4.

### Step 4 — Every manual scene renders in a test

Hold every RIB file under `docs/manual/moya/` to rendering, so a change to moya that breaks one
fails a test rather than the next run of `pictures.ts`.

* A case in moya's suite finds every `.rib` file under `docs/manual/moya/`, and renders each at
  64 by 36 with its shaders and data directories on the search paths. It fails when a render
  logs a warning or an error, writes no image, or names a request moya does not read.
* It runs in a ctest part of its own, so its time is seen apart from the rest of the suite.
* `failsfirst.ts`: the case fails when a manual scene names a request moya logs as not read.
* Each of steps 5 to 8 adds its scenes to what this case renders by adding the files. The case
  needs no list.

**Found, on 2026-12-15**, at `e66c1b80`:

* **The case.** `moya_manual_every_scene_renders_test` in `moya/tests/ManualTest.cxx` finds every
  `.rib` file under `docs/manual/moya/`, which the suite reads where it is through the definition
  `V3D_MOYA_MANUAL`. It renders each in process on the CPU, through the scene client and the RIB
  reader as moya does, at 64 by 36 and 4 samples a pixel. It writes each picture as PNG to the
  temporary directory. A line logged at warning or above fails it, as does a frame that does not
  render, a file that is not read or a picture not written.
* **Its directories.** A scene's `shaders` directory and its `data` directory are the ones beside
  it. The case puts the first on the shader search path, and replaces bare names of the second's
  files by `pictures.ts`'s rule, so a scene renders here as `pictures.ts` renders it. No scene
  names a data file yet.
* **Its part.** The case is the `moya_manual` part, labelled `renders`. The five scenes take
  about 5 s in Debug.
* **Covers the base.** The scenes are in the base, so the case passes there. Its comment says how
  it was checked. A request moya does not read, added to `focus.rib`, fails it. Taking the shaders
  directory off the search path fails it too, since moya then logs that `stripes` and `ripple`
  are RI's own shaders.
* `Heard` takes the least level it collects, and gives every line it collected.
* RunningAndTesting.md says what the part renders and what fails it.

### Step 5 — Materials and glass

Two pictures, each a scene under `docs/manual/moya/scenes/` and a `Render` in `pictures.ts`.

* **`gallery-materials.png`**: a row of spheres on a soft studio floor under a large rect light
  and a dim dome. Base diffuse, a smooth metal, a rough metal, a coat over red, sheen, and a
  thin film, each named in the caption. It links [Materials.md](../../manual/moya/Materials.md).
* **`gallery-glass.png`**: three shapes of smooth glass, one of them tinted, each marked as a
  caster, with guiding and MNEE on, so each shows its caustic. It links
  [Caustics.md](../../manual/moya/Caustics.md).

**Found, on 2026-12-15**, at `0c9d58bc`, in `out/build/x64-Release` on the CPU:

* **`gallery-materials.png`** is six spheres on a studio cove. They are diffuse with no specular
  layer, a smooth and a rough metal, a clear coat over red, fuzz over blue, and a thin film of
  index 2.4 over a metal. A large rect light above and in front, a strip light on the left and
  a dome of 0.1 light them. It takes 1024 samples a pixel with `PixelVariance 0.01`, 5.5 minutes
  and 484 KB, and two runs write the same bytes.
* **The sky is not used here.** Under `sky.exr` the metals reflect its sun onto the cove, which
  sparkles at 1024 samples. A constant dome does not.
* **A thin film shows little over a dark base**, since it colours only what the surface reflects.
  Over a metal at index 2.4 it gives a clear tint, as on anodised titanium.
* **Rough glass and a dispersive crystal were left out of `gallery-glass.png`.** Their light is
  found only by chance, and sparkled at 1024 samples under every light tried: a sphere light of
  radius 0.1, 0.3 and 0.6, and a rect light. The four spheres together took 10 minutes and
  566 KB at radius 0.3. The crystal's colours stay in the manual's `caustics.png`.
* **A caster sparkles where light reaches a point along more than one route**, which
  Caustics.md states. A glass cube, whose light enters through its top and its back, showed no
  patch, only sparkle. An upright cylinder sparkled under its line. The sparkle of a ball's
  caustic grows with the size of its light: a point light gives a clean spot, and a sphere light
  of radius 0.6 a sparkling one.
* **Glass also reflects a light onto the floor**, which MNEE does not find, so any light with a
  shape speckles the whole floor. A point light is never met by chance, so it leaves none.
* **`gallery-glass.png`** is a ball squashed to a lens, a ball and a tinted ball, each a caster,
  under a point light behind and above them and a dome of 0.1. It takes 1024 samples a pixel with
  `PixelVariance 0.01`, 9.8 minutes and 476 KB, and two runs write the same bytes.
* **For step 6.** `gallery-dome.png` puts metal and glass under the sky, and the sun they
  reflect onto the floor sparkled here at 1024 samples.

### Step 6 — Lights

Three pictures.

* **`gallery-area-lights.png`**: a rect, a disk, a sphere and a cylinder light, each over an
  object, showing the soft shadow each casts, beside a wall lit through `paths.ies`. It links
  [Lights.md](../../manual/moya/Lights.md).
* **`gallery-dome.png`**: metal, glass and diffuse objects lit by the sky of step 3 alone, which
  the camera sees behind them. It links [Lights.md](../../manual/moya/Lights.md).
* **`gallery-many-lights.png`**: a few hundred small coloured lights over a scene, sampled by the
  light tree, with the light count in the caption. It links
  [Lights.md](../../manual/moya/Lights.md) and [Quality.md](../../manual/moya/Quality.md).

**Found, on 2026-12-15**, at `a4ef11a1`, in `out/build/x64-Release` on the CPU:

* **A disk light lit what it could not reach.** Seen from within about a hundredth of its plane,
  its spherical ellipse's in-plane semi-axis cancelled to zero and its solid angle came out as
  2 pi. A back wall level with a disk light facing down showed a bright line, and points behind
  it sparkled. `bb0cdfed` fixed it with a case that fails first: a cone whose shorter semi-axis
  is under a twentieth of its longer is sampled by area. moya's suite passes, so no reference
  moved past its tolerance.
* **`gallery-area-lights.png`** is four posts, each under one of a rect, a disk, a sphere and a
  cylinder light hung just above and behind it. Each light is turned a little towards the camera
  and held to a cone of 50 degrees, so each post casts its own soft shadow inside its own pool.
  Three lamps shaped by `paths.ies` and turned towards the back wall throw a scallop down it. The
  camera looks level through a window moved down, so the posts stand upright. It takes 1024
  samples a pixel, 281 s and 707 KB.
* **A lamp close to a wall makes sparkle.** At 0.15 from the wall, the small bright patch it lit
  was found by the floor only by chance. At 0.5 it is not.
* **Shadows cross between neighbours.** Without cones, each post took a shadow from every light,
  and its own did not read.
* **At 16 samples a pixel the full scene showed an arch of light on the wall** that no light
  alone or in a pair made, and that was gone at 64. It is a correlation of the sampler's pattern
  at very low counts, and no picture renders at that count.
* **The sky's sun could not light glass or metal cleanly.** The sun the metals reflected and the
  glass refracted onto the floor sparkled at 1024 samples, with guiding, and under a sun 3
  degrees across as under one of half a degree. MNEE does not follow a dome. `sky.exr` is now
  made without the sun's disc. A scene gives the sun as a distant light of no angle instead, 30
  degrees up where the turned image's middle faces, of intensity 4.69 and colour [1 0.82 0.583].
  That is the disc's irradiance on a surface facing it, summed by Blender over the image with the
  disc less the image without it. A path never meets that light, so a smooth
  metal reflects none of it onto the floor, and MNEE finds what the glass refracts. A rough
  metal still reflects it through the light samples it takes, so the metals are smooth.
* **`gallery-dome.png`** is a diffuse, a gold and a chrome sphere and a ball of glass, a caster,
  on a floor under the sky and its sun, the sky seen behind them to the horizon. It takes 1024
  samples a pixel, 279 s and 321 KB.
* **`gallery-many-lights.png`** is a grid of 285 small sphere lights 0.12 above a dark floor,
  whose hue turns across each row, among three white spheres that each take the colours around
  them. Lights that would lie inside a sphere are left out of the grid of 20 by 15. It takes 1024
  samples a pixel, 177 s and 423 KB.
* **Each picture is written by `pictures.ts` in Release, and two runs write the same bytes.**
  The `moya_manual` part renders the three scenes in Debug with nothing logged.
* `paths.ies` is copied into `docs/manual/moya/scenes/data/`.

### Step 7 — Volumes, subsurface and hair

Three pictures.

* **`gallery-volumes.png`**: Blender's smoke and fire from OpenVDB files, and a beam of light
  through fog. It links the volume requests in [Rib.md](../../manual/moya/Rib.md).
* **`gallery-subsurface.png`**: marble, skin and wax under a light behind them, so light shows
  through their thin parts. It links [Materials.md](../../manual/moya/Materials.md).
* **`gallery-hair.png`**: a lock of hair of each of three melanin concentrations under a key
  light and a light behind them. It links [Curves.md](../../manual/moya/Curves.md).

**Found, on 2026-12-15**, at `2a77a408`, in `out/build/x64-Release` on the CPU:

* **The test fixtures' grids are too coarse for a gallery picture.** Blender simulated
  `blender_smoke.vdb` and `blender_fire.vdb` at a resolution of 32. At 960 by 540, moya's
  trilinear lookup showed the fire's voxels as steps along its edges. `make_blender_smoke.py` and
  `make_blender_fire.py` in `docs/manual/moya/scenes/data/` simulate at a resolution of 96, with
  vorticity, and keep only the grids the scene reads. `smoke.vdb` is a plume of 24 frames,
  127 KB, and `fire.vdb` a fire of 15 frames, 326 KB, stopped before its flame reaches the top
  of the domain. Blender writes them at OpenVDB's format 225, as it wrote the test fixtures, so
  OpenVDB prints its version warning on reading each, and moya does not log it.
* **`gallery-volumes.png`** is the plume under a spot light, the fire glowing by `fire.mtlx`, and
  a spot light's beam through a ball of thin fog, on a dark floor. It takes 1024 samples a pixel,
  9.7 minutes and 573 KB. The fire's light reaches the floor only by chance, and leaves a faint
  grain there at 1024 samples.
* **`gallery-subsurface.png`** is marble, skin and wax, each with a thinner part: a marble ball
  and a slab, a head whose ears stand out from it on a body, and a thick and a slender candle. A
  rect light directly behind the row faces the camera, which does not see it, so each thin part
  glows. A rect light is sized by its transform; `width` and `height` are not its parameters. It
  takes 1024 samples a pixel, 4.4 minutes and 457 KB.
* **`gallery-hair.png`** is three locks of 400 hairs, fair, auburn and dark by their melanin.
  Each is gathered at the top and drawn into clumps towards the tips. A rect key light and a
  light behind them light the locks before a dark dome. A scratch script wrote the curves, and
  the scene holds them, 210 KB of text. A wall behind the locks sparkled, since it took the key
  through fair hair only by chance, so there is none. Tracing the curves costs the time, not the
  paths through fair hair. At 256 samples a pixel the fair lock showed grain along its strands,
  and 576 took 15.8 minutes. It takes 400 samples a pixel, 8.4 minutes and 398 KB.
* **Each picture is written by `pictures.ts` in Release, and two runs write the same bytes.**
  The `moya_manual` part renders the three scenes in Debug with nothing logged.

### Step 8 — The camera and displacement

Two pictures.

* **`gallery-camera.png`**: a row of objects with one in focus and the rest blurred by depth of
  field, and a spinning object blurred by its motion over the shutter. It links
  [Camera.md](../../manual/moya/Camera.md).
* **`gallery-displacement.png`**: a subdivision surface displaced by a MaterialX graph into a
  shape whose silhouette shows the displacement. It links
  [Displacement.md](../../manual/moya/Displacement.md).

**Found, on 2026-12-15**, at `6a10cf6f`, in `out/build/x64-Release` on the CPU:

* **A bound in object space came out a rounding short.** The scene client took a bound into
  object space through the inverse of the object's transformation times that transformation.
  Under `Scale 1.4 1 1.4` that held a bound of 0.08 a few ulps under it, so a displacement as
  long as its bound, as Displacement.md says to set it, was logged as beyond it. `f8fed526`
  keeps a bound in object space as given, with a case that fails first. moya's suite passes.
* **`gallery-camera.png`** is five spheres in a row from near on the left to far in the middle,
  on a checked cove, through a lens of radius 0.15 focused on the third. A pinwheel on a stick
  stands on the plane of focus, its four blades turning 40 degrees while the shutter is open, so
  its stick is sharp and its blades are smeared. The checks are a `Pattern` of
  `ND_checkerboard_color3` reading the cove's `st`. A `vector2` input of a `Pattern` is typed
  `float[2]` in RIB. It takes 1024 samples a pixel, 453 s and 504 KB.
* **`gallery-displacement.png`** is a pumpkin of ten lobes, a column of eight flutes that turn
  two fifths of a turn up it, and a rock of fractal noise. Each is a cube or a stack of boxes that
  subdivision rounds. `displaced.mtlx` in `docs/manual/moya/scenes/data/` gives the three
  materials. A sharp crease of `|sin|` was cut into steps by the triangles, a sawtooth along the
  pumpkin's top and dots along the column's flutes, so each crease is rounded. The pumpkin's
  lobes fade toward its stem from 0.4 off its axis, since they crowd together there. MaterialX
  1.39's `atan2` takes `iny` and `inx`. It takes 1024 samples a pixel, 419 s and 484 KB.
* **Each picture is written by `pictures.ts` in Release, and two runs write the same bytes.**
  The `moya_manual` part renders both scenes in Debug with nothing logged. The pictures under
  `docs/manual/moya/images/` take 4.9 MB together.

### Step 9 — The gallery page

Gather the pictures on one page of the manual.

* `docs/manual/moya/Gallery.md` shows each picture with a caption that says what it shows and
  the features it uses. The line under each names its scene and links the page that explains it.
* The manual's README lists the page in its table, and `docs/SUMMARY.md` lists it under the moya
  manual.
* A case in `pictures.test.ts`: each render's image is shown by a page under `docs/` that links
  its scene.

**Found, on 2026-12-15**, at `8cef64b7`:

* **`docs/manual/moya/Gallery.md`** shows the ten gallery pictures, each under a heading, with a
  caption of what it shows and the features it uses. The line under each links its scene, names
  the data files it reads, and links the page and section that explain it. The page is a type of
  its own in the manual's table, after the tutorial, and `docs/SUMMARY.md` lists it after the
  tutorial.
* **How to render a scene.** Every file a gallery scene reads resolves from the folder moya runs
  in, so the page says to run moya from `scenes/data`. Checked in `out/build/x64-Release` at 64 by
  36: `gallery-dome`, `gallery-volumes`, `gallery-displacement` and `gallery-area-lights` render
  from there with their files read.
* **The case.** `pictures shows each render on a page that links its scene` in
  `pictures.test.ts` reads the links of every page under `docs/`, leaving out frozen records, and
  fails unless one page links both a render's image and its scene. `failsfirst.ts` reads only
  Boost.Test cases, so it was checked by hand: without `Gallery.md` it fails on
  `gallery-materials.png`. The Tutorial passes it through its link to `first.rib`.

### Step 10 — The documents

Check that the documents read as a whole, then close the plan.

* Conventions.md says that a gallery picture is rendered in a Release build, and how a scene
  brings data files. The comment at the top of `pictures.ts` says the same.
* Testing.md and RunningAndTesting.md describe the case of step 4.
* The roadmap's section 15 is done, and links this plan where it moves.
* This plan gets its Outcome and moves to `completed/`, and the plans README moves its row.

**Found, on 2026-12-15**, at `fe29348c`:

* **Conventions.md states the rules for moya's pictures**: a Release build renders them, a scene's
  shaders and data are in the directories beside it, its data files are named by their bare
  names, and each image is shown on a page that links its scene. It also states step 1's numbers
  for a gallery picture. The header of `pictures.ts` says to render with
  `--build out/build/x64-Release`.
* **A Debug build and a Release build write the same bytes.** `first.png` and `focus.png` were
  rendered in both and compared.
* **Four of the manual's older pictures had drifted.** `first.png`, `stripes.png`, `ripple.png`
  and `focus.png` came out of both builds other than as committed in November, with the same
  look and a different grain, since moya's sampling has changed since. They are rendered again in
  Release, and two runs write the same bytes. `caustics.png` was unchanged. Running `pictures.ts`
  over the tree now changes no picture.
* **Testing.md says what the `moya_manual` part holds**, beside the moya references, and links
  RunningAndTesting.md, which already described it in full at step 4.
* The roadmap's section 15 is done and links the gallery. `docs/SUMMARY.md` no longer lists the
  plan, as it lists no completed plan.

## Outcome

Closed on 2026-12-15. The moya manual has a gallery of ten pictures at 960 by 540: OpenPBR's
materials, glass with its caustics, area and IES lights, the sky on a dome, 285 small lights,
smoke, fire and fog, marble, skin and wax, three locks of hair, depth of field with motion blur,
and displacement. `pictures.ts` renders each from a RIB scene in the manual, and a scene names
the images, IES profiles and OpenVDB files it reads by their bare names. Blender makes the sky,
the smoke and the fire from generators beside them. A test renders every scene of the manual
small, and another holds each picture to a page that links its scene.

* **What turned out differently.** The budget grew to 15 minutes and 768 KB a picture, and 8 MB
  for all of them. The sky lost its sun's disc, since moya cannot light glass and metal cleanly
  through a dome's sun, and a scene gives the sun as a distant light. Rough glass and a
  dispersive crystal were left out of the glass picture, since their light is found only by
  chance. The test fixtures' smoke and fire were too coarse, so the manual has its own. Two
  defects the scenes showed in moya were fixed with cases that fail first: a disk light seen from
  near its plane lit what it could not reach, and a displacement bound in object space was
  rounded short under a scale.
* **What was left open.** Nothing. The fire's light leaves a faint grain on the floor of the
  volumes picture at 1024 samples, which was accepted. OpenVDB prints a warning on reading each
  file Blender writes, which moya does not log.
