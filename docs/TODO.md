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

[] **FreeType 2.15.0 cannot be downloaded.** GitLab's archive no longer has the SHA512 that
vcpkg's port expects. A build that holds neither the package nor the archive fails, a cold run
in CI among them. Find out whether only the packing of the archive changed, and take a hash that
is checked against FreeType's own release.

[] **`moya_osl` may run partly in moya's copies of its libraries on macOS.** `hdMoya` did,
because it exported the symbols of the static libraries it links. `v3d_private_symbols()` stops
that, but `moya_osl` has to export its entry point, so it needs a list that keeps it. No build
with OSL has run on a Mac.

[] **`ports/hiprt` leaves an empty directory on a release-only triplet.** vcpkg warns of
`debug/lib` and installs the port. Remove the directory in `portfile.cmake`.

## Tests

[Testing.md](contributing/Testing.md) describes what the suites cover.

[] **moya.exe's process teardown on Windows ends without finishing.** In about one run in ten
that reads a USD file, `main` returns but the stdout buffer never reaches its redirected file,
though the exit status is the one `main` returned. A run that returns before it opens a stage
never loses its output. The likely cause is a DLL that faults while it unloads, OpenUSD or oneTBB,
which Windows ends silently. `main` flushes stdout before it returns, so no output is lost, but
the fault is still there and could hide a failure after a successful render. Run moya on a stage
64 times at once to reproduce it, and catch the fault under a debugger with first-chance
exceptions on.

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

[] **`moya` can hang while it exits, after a stage is rendered.** It happened once, in a Debug run
of every suite at once. The render was written and `main` had returned. Windows had ended the worker
threads, and OpenUSD's cleanup of its library then waited in TBB for them with no limit. The case
`the_paths_scenes_agree_with_their_rib_files` waits for the program, so the suite never ended. Have
`moya` end without that cleanup or wait for OpenUSD's work before `main` returns, and give the
suites a time limit in `ctest`.

## Known review findings

Defects a review found that the change under review did not introduce.
[Review.md](contributing/Review.md) says how this list is used: a reviewer reads it first and
does not report an entry again. Each entry names its class.

[] **Leak: a started FMOD event leaves 72 bytes behind.** In a build with `V3D_FMOD_ROOT`,
`fmod_events_test/the_fmod_backend_stops_an_event_it_started` run alone ends with the debug
heap reporting one 72 byte block. The other FMOD cases, each run alone, report none. The block
is allocated on the CRT heap, not FMOD's, so it is something `FmodEvents` or the case allocates
around `start()` and `stop()`.

[] **Leak: moya's edited scenes leave blocks behind.** In the Debug build, `v3dtest_moya`
run on `moya_scene*` or `moya_sceneclient*` ends with the debug heap reporting 11 blocks, and on
`moya_session` or `moya_kept*` 4 blocks, of 16 and 48 bytes. Each run gives the same count. A
render of a RIB file, `moya_foundation_a_colour_chart_renders_its_reference_test`, reports none,
so it is something an edited `scene::Scene` allocates and never frees.

[] **Semantics: a uniform parameter on a mesh is read as one value.** `rib::Declaration::elements`
gives one element to a uniform parameter whatever the primitive. RenderMan gives a uniform
parameter one value per face of a polygon mesh or subdivision mesh, so a uniform array passed to
`RiPointsPolygons` with several faces is read as its first value.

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

## Animation

[] **A model loaded by path loses its events.** `MeshRegistry` keeps a model's skeleton and clips
but not `Model::events()`, so a game cannot look up the event a `Fired` notice names without reading
the file again. The registry should keep the events beside the clips.

[] **A game cannot change an entity's pose before its constraints solve.** `advance()`, `animate()`,
`solve()` and `realtime::entity::poses()` sample the clips and solve in one call. A game that moves
an IK target to the ground has to step and solve with `api/animation` itself.

[] **A rig's slot holds the deform weights of one mesh.** When a clip keys deforms for two meshes in
one slot, `rig::sample()` keeps the last channel's weights, whichever mesh the slot shows. The other
mesh is drawn without its deform, and so it is under a slider. Found by reading the code, and no
test shows it yet.

[] **A point with no weight in a weighted mesh lands at the rig's origin.** `docs/api/Animation.md`
says that a point with no influences moves with its slot's joint. The code does so only when the
whole mesh has no weights. A point whose weights are all zero should follow the slot's joint too.

[] **A node between two joints loses its transform in the glTF loader.** `loader/Gltf.cpp` in
`api/asset/media` takes the nearest joint above a joint as its parent, and the joint's rest from its
own node alone. A group between the two that is moved, turned or scaled is left out, so the rig
loads in the wrong pose. A clip's keys on such a group are left out too. Found by reading the code,
and no test shows it yet.

## Offline rendering

Open work on moya. [offline/](offline/README.md) describes it.

[] **`out/build/cuda` does not link `hdMoya`.** The tree reads the headers of x64-Debug's dynamic
OIDN before those of the static OIDN it links, so `v3dtest_moya_cuda` cannot be built there. Give
the static headers the first place.

[] **Two statements about varying emission are out of date.** `docs/offline/Materials.md` and the
comment on the compiler in `moya/libmoya/material/Compile.h` say that an emission input that varies
over a surface gives its default. `docs/offline/Lights.md` says it is shaded where it is met, and a
test render with a ramp agrees. Check the code, and correct the two.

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

[] **A render product's file is read at the first frame alone.** moya.exe renders a range of
frames through one delegate, and the delegate does not read a settings prim's products again when
the frame moves. A `productName` with a time sample for each frame writes every frame to the
first frame's file. `moya/Stage.cxx` numbers only the `--output` file and the file a stage with no
product writes. The products need reading at each frame, as UsdRender lets `productName` vary.

[] **hdMoya warns of primvars a mesh never authored.** A mesh with no `normals`, `velocities` or
`accelerations` logs a warning for each, that the primvar has no value and is left out. The stage's
scene index names those primvars with no value, so a stage of many meshes fills the log. A
primvar with no value needs leaving out without a warning.

[] **`ReadArchive` is not read.** moya skips it with a warning, so a RIB file cannot take in
another, and an asset used by many scenes is copied into each. Read the named file in place, in the
current graphics state. Find it along `Option "searchpath" "archive"`, or beside the file that names
it.

[] **RIB cannot ask for a round curve.** moya draws round and flat curves, and a USD stage chooses
with `primvars:moya:profile`. The RIB client makes flat ribbons alone. MaterialX's hair BSDF is
modelled on a round fibre, so hair written in RIB is shaded on the wrong shape. Let a `Curves`
request choose, and say in `docs/manual/moya/Curves.md` which shape the hair BSDF expects.

[] **`Hydra.md` says a stage cannot reference a `.mtlx` file.** It says that the port builds no
`usdMtlx` file format. The port builds it, as `docs/contributing/Dependencies.md` says. Correct the
line in `docs/offline/Hydra.md`, and show such a reference in `docs/manual/moya/Usd.md`.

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

[] **Moving a mirrored item flattens it.** `manipulator::Target::move()` holds each scale at 0.01 or
above, on every move and turn. An item with a scale of -1 on an axis therefore gets 0.01 there when
it is moved. Found by reading the code, and no test shows it yet.

[] **Auto key can key an axis a drag did not move.** `tool::Transform` compares a dragged item with
the placement it holds, not with the one shown. Where a curve drives one axis, dragging another can
key both. A 2D joint is compared with its shown pose, and is right. Found by reading the code. Write
a case that fails, and compare every item with what is shown.

[] **No command changes an image file's record.** A figure's regions show image files the scene
keeps a record of. No command changes a record's name, path, pixels to a unit or parts, or
removes one that no region shows. Add both, with undo.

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
