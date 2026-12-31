# TODO

This file lists open work that no open plan in [plans/](plans/) covers. It is for anyone looking
for something to pick up.

An entry is something **missing or unfinished** in the code. When an entry is done, delete it.
Do not tick it or mark it done. Everything here is open.

Two kinds of item do not belong here:

- **A finished feature that nothing calls yet.** It is not missing anything. Describe it in the
  document that owns the subject.
- **An option that was considered and rejected.** It is not unfinished. Record it in the ADR
  that made the decision.

Each entry states the gap in the code, not who is waiting for it. Every entry is ready to pick
up. None waits for a game, a scene or a second caller to need it first.

An open plan or roadmap may order entries from here. An entry it orders moves into it and leaves
this file, and the section the entry left names the plan or roadmap that now holds it.

## Build

[] **`moya_osl` may run partly in moya's copies of its libraries on macOS.** `hdMoya` did,
because it exported the symbols of the static libraries it links. `v3d_private_symbols()` stops
that, but `moya_osl` has to export its entry point, so it needs a list that keeps it. No build
with OSL has run on a Mac.

[] **`ports/hiprt` leaves an empty directory on a release-only triplet.** vcpkg warns of
`debug/lib` and installs the port. Remove the directory in `portfile.cmake`.

## Tests

[Testing.md](contributing/Testing.md) describes what the suites cover.

[] **Two things need a window or a sound card to test:** `Feature::Window`, and whether
`audio::Player` is audible. SDL's dummy audio driver tests what the mixer is told, not what is
heard. A software Vulkan driver does not help with either.

[] **Dynamic debugging has not been stepped through.** `x64-Debug` builds with
`V3D_DYNAMIC_DEBUGGING`, so Visual Studio's debugger should run the unoptimised copy of each
function it steps into. Nobody has yet stepped into an optimised function there and seen its
locals and lines as in an unoptimised build. Only a person at Visual Studio can check it.

[] **Some rendering cannot be checked against a reference picture.** A reference image may hold
only what the Vulkan specification determines exactly. Blending, filtered sampling, multisampling
and text are therefore checked only by a silent validation log and by spot checks. Checking them
more strongly needs a second Vulkan implementation to compare against, and this tree has none.

[] **`moya_bench_a_short_pass_times_every_scene_test` fails on a busy machine.** It checks that
each scene's rates in `moya_bench`'s short pass are above 0. A short pass traces 1024 coherent
rays, and the table prints a rate in millions of rays a second to two places. A trace that takes
longer than about 0.2 s prints `0.00`, and the case fails. It failed for "large triangles" in a
Debug run of every suite at once, and passed when `moya_tools` ran alone. The case reads the
rounded cell, so it cannot tell a slow trace from one that traced nothing.

[] **The `render` suite crashed once on macOS.** In `whole.yml`'s macOS job on `3dd69a773` it ended
with SIGTRAP after 0.7 seconds and printed nothing, so the case is not known. It had passed on the
commit before in CI, and nothing under `api/render` had changed. Run it many times on a Mac to find
the case, and have the job keep a crash report.

## Known review findings

Defects a review found that the change under review did not introduce.
[Review.md](contributing/Review.md) says how this list is used: a reviewer reads it first and
does not report an entry again. Each entry names its class.

[] **Leak: a started FMOD event leaves 72 bytes behind.** In a build with `V3D_FMOD_ROOT`,
`fmod_events_test/the_fmod_backend_stops_an_event_it_started` run alone ends with the debug
heap reporting one 72 byte block. The other FMOD cases, each run alone, report none. The block
is allocated on the CRT heap, not FMOD's, so it is something `FmodEvents` or the case allocates
around `start()` and `stop()`.

[] **Drift: a class's definitions spread over files named for something else.** Conventions.md
"Size" asks for a class to be split rather than spread. `Eraser` is defined in
`api/script/internal/EraserExpressions.cxx` and `EraserTypes.cxx`, `ui::Immediate` in the
`api/ui/Immediate*.cpp` files, and the editor's area layout in `vertical3d/src/view/AreaLayout.cxx`.
Some may be nested classes, which the rule allows.

[] **Prose: the reasons in failures do not follow the rules for messages.** A log line, a refused
command or a moya report often ends in one, such as "carries named, a string, which a connection
cannot carry, so it is left out". Rewrite the reasons passed to `v3d::type::fail()`, and the notes
and reports that moya, the importers and the exporters collect, by
[the rules](contributing/Conventions.md#messages). Suites of moya and the editor match the text of
many, so change each with its test. `scripts/prose.ts` reads only the messages passed to a logging
call. Have it read these too once they are rewritten.

[] **Defect: a PSD with a layer group cannot be read as a whole image.** OpenImageIO refuses it with
"[Layer Record] invalid image width 0", because a group's record has no size. The files Krita, GIMP
and PhotoCraft save with a group are therefore refused by `image::production::read()`, imagetool and
an image file's record. Read the merged picture in `api/image/production`, beside the layer reader,
or patch OpenImageIO's reader in its port.

[] **Two classes find the nearest place on a mesh.** `brep::Surface` in `api/brep/Surface.h` and the
editor's `scene/deform/wrap/Nearest` each do it with a tree of boxes. Use the first in the editor.

## Animation

[] **A game cannot change an entity's pose before its constraints solve.** `advance()`, `animate()`,
`solve()` and `realtime::entity::poses()` sample the clips and solve in one call. A game that moves
an IK target to the ground has to step and solve with `api/animation` itself.

[] **A cut-out part whose clip moves over it keeps the cut of one frame in a USD export.** Writing
each frame's cut needs faces that change over time in `interchange::Mesh` and in the USD writer,
and a rule for motion blur between frames that have different points.

[] **A linked mesh on another slot than its source loses its source's deform keys in a glTF
export.** The engine bends such a mesh by keys of the source in the linked mesh's own slot.
`V3D_rig` has no node for those keys, so `Clips.cxx` in `api/interchange/rig/write/internal`
leaves them out with a note. A linked mesh that is written as a mesh of its own keeps them. Found
by reading the code, and no test shows it yet.

## Offline rendering

Open work on moya. [offline/](offline/README.md) describes it.

[] **`out/build/cuda` does not link `hdMoya`.** The tree reads the headers of x64-Debug's dynamic
OIDN before those of the static OIDN it links, so `v3dtest_moya_cuda` cannot be built there. Give
the static headers the first place.

[] **An image saved while a render makes its texture can leave a wrong texture.** Found by reading
the code, and no test shows it yet. `Textures::madeFrom()` hashes the image, and `make()` then
reads it again. If the image changes between the two, the new picture's texture is kept under the
old picture's name, and a later render of the old picture reads it. Hash the bytes that are read,
or hash again before the texture is moved into place.

[] **moya's Blender add-on renders a cut-out figure without its marks.** Blender's USD import drops
the `moya:` primvars and MaterialX. The add-on then has the order of the parts only from the gap
between them, so from behind they are drawn in the wrong order, and every blend mode is drawn as
normal. Read the marks from the stage's file, or say in `docs/manual/moya/Blender.md` what is not
shown.

[] **A render cannot choose its display view.** `moya` writes a picture through the default view,
which shows white paint as 180 of 255. The colour configuration has a view named "Un-tone-mapped"
that shows paint as it is, which a flat 2D film needs.

[] **The spectrum table is in four binaries.** The table that turns RGB into spectra is 9.4 MB, and
`moya.exe`, `hdMoya.dll` and the editor's two executables each link a copy. Ship it once.

[] **Path guiding barely lowers the guided room's error.** `moya_bench`'s table of sampling
renders a closed room lit by the sun through a gap in its ceiling, at 256 samples. Guided, with
the field frozen at 128, its relative error is a hundredth below its unguided twin's at the same
samples, and the same at equal time. The SD-tree's paper reports much lower error at equal time
in scenes lit through small openings. Find whether the field learns the gap's light: read the
field's leaves and quadtrees after training, and the share of the guided bounces that draw from
the field. `moya/bench/Baseline.md` has the
run to measure a change against.

[] **A manifold walk makes a sample three times as costly in the caustic ball.**
`moya_bench`'s table of sampling renders a glass ball marked as a caster under a small sphere
light, at 256 samples. Walked, it has two fifths less error than its twin with walks off at the
same samples. It takes three times as long, so at equal time its error is nearly twice its
twin's. Profile a
walked render to find where the time goes: the walks that fail, the Newton steps a walk takes, or
the shadow rays that reach the ball. `moya/bench/Baseline.md` has the run to measure a change
against.

[] **moya's CPU traversal is several times slower than Embree's.** On a million
triangles `moya_bench` traces 11 to 12.5 million rays a second. Embree's paper gives 38 to 59
million on an older processor with half the cores. The build with spatial splits is five to
seven times slower. Most of a ray's cost does not grow with the scene: 32 triangles
trace at 8.5 million a second, and coherent rays come no faster than incoherent ones. Inside the
path tracer a traversal runs at the rate the benchmark measures, about 20 million a second. The
cost is therefore in the traversal itself, not in the launch or the copies of the rays and hits.
Profile a traversal to find where its cost goes, and then the build. ADR-0193's cost is that
this traversal reaches Embree's speed. In the path tracer over a lit room of a million
triangles, traversal takes 31 to 33 percent of the time, so a traversal twice as fast makes that
render about a fifth faster. [Traversal.md](offline/Traversal.md#speed) has the
figures, and `moya/bench/Baseline.md` the run to measure a change against.

[] **The GPU misses coherent rays the CPU meets.** `moya_bench`'s coherent rays come straight
down onto the million small triangles and onto the instanced patches, and the CPU meets every
one. HIP RT meets 99.9 and 99.8 percent of them on the RX 6600, so one to two thousand rays of a
million pass through a surface with no hole. A ray that falls through a shared edge or vertex is
the likely cause, if HIP RT's hardware test is not watertight where moya's is. Find which rays
miss, from `view::trace()` on both devices, and where on their triangles they cross.
[Traversal.md](offline/Traversal.md#speed) describes the rays.

[] **Moya's own primitives trace slower on the GPU than on the CPU.** A primitive HIP RT does not
test in hardware is a box whose custom function runs moya's test. In `moya_bench` on the RX 6600,
the curves trace at 3.19 and 2.06 million rays a second, coherent and incoherent, against 4.71 and
4.37 at AVX2. The moving grid's incoherent rays trace at 0.22 million, against 8.49 on the CPU,
though its coherent rays run at 26.49. An incoherent ray at a random time meets the boxes of
every time segment it crosses, and each box tests its primitive. Profile the custom function and
count the boxes a ray tests. `moya/bench/Baseline.md` has the figures.

[] **The subsurface room renders slower on the GPU than on the CPU.** `moya_bench`'s subsurface
room renders at 0.472 million samples a second on the RX 6600, against 0.801 at AVX2, where every
other room is faster on the GPU. The walk below the statue's surface runs in the surface stage,
so the stage may wait on its longest walks while most of its threads have finished. Measure the
stage's time for the paths that walk and for those that do not, and consider a stage of its own
for the walk.

[] **A session on the GPU builds volumes for a scene with none.** `moya_bench`'s painted room has
no medium, and on the CPU its volumes take no time. On the GPU they take about 31 milliseconds
from nothing and after each edit that makes the surfaces again, an eighth of the time to a first
picture after an instance move. Find what the build makes on the GPU for no volume, and make
nothing.

[] **A shader input keeps six significant digits.** `material::compile()` writes each input of a
node to MaterialX through `mx::toValueString()`, whose default precision is six digits, and the
program reads the value back from that text. An edit in a later digit changes nothing a render
shows. Write the inputs at `max_digits10`, through MaterialX's `ScopedFloatFormatting`, and
check the reference renders, whose values then change in their seventh digit.

[] **A camera move gathers the prototypes again.** `moya_bench`'s painted room, a million
triangles, takes 310 to 580 milliseconds from a camera move to its first picture in the Release
build. Nearly all of it is `accel::Assembler::update()`. It gathers every geometry into new
prototypes, placing each from the cache by copying its points, then lays the assembly out again,
though no hierarchy is built. Keep the prototypes and the assembly when every edit since the last
update leaves them as they were. A camera's edit can change them, since a subdivision surface is
diced from a camera, so the rule has to know which camera each surface is measured from.
`moya/bench/Baseline.md` has the figures, and the edits table measures a change.

[] **Texture lookups take three quarters of a textured render.** `moya_bench`'s textured room
has a coated OpenPBR surface whose colour and roughness are one image. It renders at under a
fifth of the lit room's samples a second, and 75 percent of its time is in texture lookups. The
material reads the image twice at each shading point, and a filtered lookup reads each of its
texels through the host's tile cache by a function call. Profile a lookup to find where its cost
goes: the call, the cache's search, or the texels a filter reads. `moya/bench/Baseline.md` holds
the run to measure a change against.

[] **The lit room's samples come a sixth slower than before materials.** `moya_bench`'s lit room
ran at 1.97 to 2.07 million samples a second before the materials plan, and runs at 1.64 to 1.71
after it, beyond a run's noise of a tenth. Its traversal runs at the rate it did, so the time is
in the integrator's other stages. Every surface there is diffuse, so the layered BSDF and the
specular samples the plan added are the place to look. Bisect the plan's commits with the
benchmark to find the one that slowed it.

[] **The volumes plan slowed scenes that hold no medium.** `paths-room.rib`, a diffuse room
under a dome, rendered at 512 by 384 in a Release build, takes about 10 percent longer after the
plan than at `da1fdf28`, before it. `moya_bench`'s lit room shows the same. A bisect puts 3
percent at step 10, 4 at step 11 and the rest after step 13, so no one change holds it. A light
sample copied the path's media into its shadow ray twice, which no longer happens, and that
recovered about a third. The rest, about 7 percent, is not in the size of what a sample or a
shading point builds. A BSDF of half as many closures, and a media stack of one entry, each
render that scene no faster. It is in the code the path's loop runs, so profile it. Build both
commits with symbols, record the scene with `xperf`'s CPU sampling from an elevated prompt, and
compare where each spends its time.

[] **A mesh light's cut-away parts still light the scene.** A camera or indirect ray passes
through where an emitting material is cut out, but a light sample draws a point anywhere on the
light's triangles and gathers its whole radiance there. The light's power, and the light tree's
bounds, count the cut-away area too. A light sample needs to carry the opacity at the point it
draws. A light's power needs to come from its opacity over each triangle, as a shaded light's
estimates come from the program. [Integrator.md](offline/Integrator.md#surfaces-that-are-cut-out)
states the rule for every other ray.

[] **A split's step is sharp.** `splitlr` and `splittb` give one value below their center and
the other from it on. MaterialX's implementations smooth the step over a pixel, by the screen
derivatives of the coordinate the split reads. The coordinate is any value a node gives, so the
shading point's footprint in `st` measures it only when the split reads `st` itself. Smoothing
the step needs the program to carry each value's change across the footprint, or to run again
at the footprint's edges. [Patterns.md](offline/Patterns.md#ramps-and-splits) states the rule.

[] **An image read at a scaled coordinate filters over the wrong footprint.** A lookup filters
over the shading point's footprint in `st`, whatever coordinate its image node reads. A
tiledimage, or any node that scales its coordinate, reads more texels than that footprint covers,
and aliases by the scale. The fix is the one a split's step needs: the program carrying each
value's change across the footprint, or running again at its edges.
[Textures.md](offline/Textures.md#looking-up-a-texture) states the rule.

[] **A pass's records of what its samples cover grow with the picture.** A render of a
Cryptomatte layer or a deep file gives each camera sample of a pass a record of 32 bytes, in one
device buffer of every pixel's samples. A 3840 by 2160 picture at 16 samples a pass needs 4.2 GB
for it. The host merges the records after the pass, so a buffer of a band of rows, merged band by
band, would bound it. `integrate::internal::Records` owns the buffer.

[] **A compositing reference holds each channel to the beauty's error.** A pixel keeps the
standard error of its beauty alone, so `moya/tests/support/References.cxx` compares every channel
within five of those errors. A channel of little light, such as a caustic, is held far more loosely
than its own noise would allow. A channel's own error, kept by the film for the channels a test
compares, would hold each to its own noise.

[] **A quadric has no `st`.** RI gives each quadric parametric coordinates, `s` around it and
`t` along it, which a pattern or a texture reads. moya holds a quadric's constant and
uniform primvars alone, so a node that reads `st` on a sphere reads nothing, and a striped or
textured sphere renders in its plain colour. A quadric hit needs to give its `st` from the
angle and height it was hit at, as RI defines them for each quadric.
[Surfaces.md](offline/Surfaces.md) states the rule as it stands.

[] **A quadric met from far away is found imprecisely.** A cone, a cylinder, a paraboloid and a
hyperboloid are met by a quadratic in the distance along the ray. Its constant term is the ray's
origin squared less the shape's radius squared, which cancels in float when the origin is far
from the shape. A ray from 10 units away met a cone 5e-4 off its surface near its apex, where the
radius is 0.025, so the normal there was 2% wrong. From 3 units away the same hits were within
1e-5. MNEE's walk reads the normal and its derivatives at such a hit. Moving the ray's origin
near the shape before the quadratic is solved, and refining the root once, would keep the error
near float's own.

[] **MNEE walks one chain, through plain glass, from a surface.** A walk finds the chain its seed
leads to. Light can reach a receiver along more than one chain, as past a glass ball's focus, and
then a point light's caustic holds only one of them, as does a zero-angle distant light's. Zeltner
and others' specular manifold sampling finds the others by seeding again. A dispersive caster, a
volume light and a receiver in a medium take no walk. A prism casts no caustic of a point light, a
glowing medium casts none through glass, and fog behind glass is lit by BSDF samples alone.
[Lights.md](offline/Lights.md#caustics-through-glass) states the rules as they stand.

[] **A pixel can be black under `lightSampling` `bsdf` where its light is plain.** The scene is
a glass ball of radius 0.5 and index 1.5 over a floor a unit below it. A sphere light of radius
0.5 lies three units above it. The camera looks from (0, 1.5, -3.5), turned 32 degrees down, at
32 by 32 pixels. Pixel (14, 10) holds no light in all 1024 samples of frame 0 under `bsdf`, where
`mis` gives it 0.18 with an error of 0.007. Frame 64 gives it its light. The BSDF's draws for that
pixel's paths are likely correlated across bounces on frame 0. Which dimensions are reused needs
finding.

[] **A hair is darker than its model.** One wide `ND_chiang_hair_bsdf` fibre with an absorption of
0.5, under a uniform dome, returns about 0.17 of the light at its centre line when round and 0.24
when flat. A single scattering by the model gives about 0.39 by hand. The likely cause, which
nobody has traced, is that a ray leaving the fibre meets the same fibre again, though the model
already accounts for the whole path through it. Find the cause, decide how a hair's rays pass over
the fibre they leave, on every device, and render the hair references again. Then make the curves
of the manual's `gallery-hair.rib` round, render its picture, and correct the note on hair in
`Curves.md`.

[] **An OSL glass with no medium closure encloses nothing.** A closured material encloses a medium
only when its group may give `medium_vdf` or `anisotropic_vdf`. A group of a refracting
`dielectric_bsdf` alone is no closed surface, so a path inside it is in the air. A glass of it in
water bends by its own index rather than by the ratio of the two. A MaterialX tree of the same
dielectric encloses a medium of its index. A group that may give a refracting closure needs to
enclose a medium of the index its closures give where a path crosses in.

## Editor

Open work on the editor app. [editor/](editor/README.md) describes the editor. Every command on
the menu has a handler. Each group below is a piece of work of its own, in any order.
[MoyaRebuild](roadmap/MoyaRebuild.md#9-interactive-rendering) holds taking an edit into a render
that is running.

[] **A painted file whose canvas grew to the left or at the top moves every layer when it is read
again.** Places are measured from the canvas's top left corner. The console says that the size
changed, and nothing corrects it.

[] **Moving a mirrored item flattens it.** `manipulator::Target::move()` holds each scale at 0.01 or
above, on every move and turn. An item with a scale of -1 on an axis therefore gets 0.01 there when
it is moved. Found by reading the code, and no test shows it yet.

[] **Auto key may miss a lattice point dragged back to where it was held.**
`command/lattice/Held.cxx` takes a point that ends exactly at the value the lattice holds as
unmoved, so a drag there from a keyed value would set no key. Found by reading the code, and no
test shows it yet.

[] **Auto key can key an axis a drag did not move.** `tool::Transform` compares a dragged item with
the placement it holds, not with the one shown. Where a curve drives one axis, dragging another can
key both. A 2D joint is compared with its shown pose, and is right. Found by reading the code. Write
a case that fails, and compare every item with what is shown.

[] **Reading a painted file again moves every layer when its canvas grew at the left or top.**
A layer's place is measured from the top left corner of the canvas. The console says that the size
changed, and nothing corrects the places. Offer to keep the layers where they were.

[] **No command shows a rectangle of an image in a region.** `image::add_part` gives a record a part
that is a rectangle, and `region::images` makes regions of whole files only. Add a command that
sets the part a region shows, with undo.

[] **The editor once did not exit after its window closed.** One of 66 scripted runs that asked for
the platform's file dialog was still running 15 seconds after it logged "Shutting down engine...".
The cause is not known. Take the threads' stacks if it happens again.

[] **No texture set exported by Painter itself has been read.** The `painter-openpbr` preset in
`api/material/textures/presets/` uses the names of OpenPBR's inputs. They are not confirmed against
Substance 3D Painter, and the robot's set is baked by Blender in the same names. Export a set from
Painter with its OpenPBR preset and read it. Correct the preset if its names or channels differ.

[] **A project that is moved loses its textures.** A material names each texture by its whole path,
because `render::Networks` takes a relative one from the working directory. A relative path should
be taken from the project's directory, and a texture under it stored that way. Save As has the same
gap: the new project's materials name the images in the old project's `assets/textures/`.

[] **A mesh with materials on only some faces loses its colours on the others.** A render shows
the bare faces in moya's mid grey, not in the mesh's colour layer or white. moya's `Cs` replaces the
base colour of every material on a mesh, so the editor sends no `Cs` for such a mesh. Either `Cs`
colours only the faces with no material, or the editor sends the bare faces a matte material that
reads the colour layer. Found by reading the code, and no test renders it yet.

[] **A shaded view draws one colour two ways.** It encodes a material's base colour for the display,
and draws a mesh's colour layer as stored. The same linear value looks darker in the layer than in
a material. `ShadedPass`'s case for the layer expects the stored values. Encode the layer as
materials are encoded.

[] **An item with no material renders darker from its USD export.** The editor and the RIB export
give it the default matte. The USD export binds it to nothing, and hdMoya shades it as a surface of
no material, in mid grey. No test compares the two. Give both the same look.

[] **A script cannot open or make a project.** `project::save`, `project::import_scene` and
`project::export_scene` are the only project commands a script can run. File > Open and File >
Save As choose through the platform's file dialog, which a headless run does not have. A
script that works on several projects, or saves a new one where it chooses, needs commands that take
a directory.

[] **A camera refused without a view does not say what is missing.** With no active view,
`create::perspective::camera` and `create::ortho::camera` need every parameter. One left out is
refused as "there is no active view", which names no parameter. A perspective camera also has to be
given `extent`, which only an orthographic one uses, and an orthographic one `fov`. Name what is
missing, and ask only for what the kind of camera uses.

[] **Two user settings have no widget.** The interpolation of new keys and the frames a batch
renders at once are set only by `timeline::new_key_interpolation` and `render::batch_processes`,
from a script or the console. Each needs a control in the editor.

[] **A clicked button keeps the focus ring.** A press on a retained button gives it the focus, so
a workspace tab or the search keeps the focus colour's outline after a click, until a press
lands elsewhere. A ring is wanted when the keyboard moved the focus, and not after a click, as
a browser's `:focus-visible` decides.

[] **A maximised orthographic view loses its x axis colour and its selection outline.** Front,
maximised with Ctrl+Space, draws the grid's x axis grey rather than red, and a selected cube's
face without its amber edges. The same view in the quad draws both. The cause is not known: the
grid's major lines at the larger size, or the depth bias between the shaded face and its edges,
are where to start.

[] **NURBS surfaces.** The editor models polygon meshes only. A NURBS surface kind of item
would be made by revolving, lofting or sweeping curves, and trimmed by curves on it. It needs an
ADR on how it relates to meshes, and moya's `NuPatch` and `TrimCurve` have empty bodies.

[] **An undo of a weight group's new name leaves its lock behind.** The lock and the chosen group go
by name, so both stay on the name that is gone, and the group is not locked.

[] **The weight brush's Radius reads 1 until the brush meets a mesh.** Its first size comes from the
first mesh it is used on, and the properties editor shows it before that.

[] **Posing a large figure for the views is slower than for a render.** A figure of 200 slots takes
about 4.7 ms a frame beyond the evaluation, where making the surfaces for a render takes 2.3. Find
what `view::figure::Figures` does more.

[] **`region.weigh()` gives a misleading message.** Where a point's only joint is the one named, a
weight such as 0.75 changes nothing, and the command says that everything is as asked already. Have
it say that the point has no other joint to share with. The message is made in
`command/figure/Change.cxx`.

[] **`scripts/pictures.ts` cannot make two of the manual's pictures.** It has no kind for a
picture rendered from an editor's script. `lamplighter.png` was made by running `lamplighter.ts`
headless, then rendering its RIB file in `moya.exe` with `Format 800 600 1` and `PixelSamples 16
16`. `cat.png` was made from `cat.ts` in the same way, at frame 73, with a floor, a wall and a light
added.

[] **A shaded view is slow to draw a large mesh that changes shape.** A skin of 50,000 points takes
160 to 230 ms a frame after its evaluation, and the same shape drawn again takes 0.6 ms. Only the
points and normals change, so find what of making and uploading the triangles can be kept.

[] **A kept shape has its own copy of the skin's weights.** At 52 joints a point that is about 20 MB
a frame, so a range of 99 frames does not fit in what is kept for playback, and is evaluated again.
Have the shapes share the layers that a deformer does not change.

[] **moya shades an exported skin a little differently from the editor.** The editor finds the
normals of the bent points. `moya.exe` turns the USD file's rest normals with the joints, and one
pixel of the cat's frame 73 differs by 8.7 standard errors. Without normals in the file the two
agree. Leave the normals of a skinned mesh out of the USD export where the editor would find them.

[] **The manual's pages on figures and characters have not been followed with the mouse.** Scripts
ran the same steps. Untried by hand are the file dialogs for images, drags in the draw order and the
outliner, Draw Joints, the weight brush, and the panels for joints, skins and weights. Follow both
pages in the editor, and take new pictures of it, since `first-scene.png` lacks two of the shelf's
tools.

[] **Rounding can change the angles the editor keys near a quarter turn.** `eulerNear()` in
`vertical3d/src/scene/Properties.cxx` splits a turn between the first and the last axis by an exact
comparison when the middle angle is a quarter turn. The pose on the key is the same either way, but
the motion between keys is not. Found by reading and not reproduced. In the same file `changed()`
compares with `!=`, so auto key may key a value that a drag only rounded. Reproduce each with a
last-bit difference, then make the choice steady.
