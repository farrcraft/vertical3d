# Cut-Out Figures — Painted Parts on a Skeleton, Drawn in the World

Drafted 2026-12-20 against `87b8c393`. When this plan closes, a game can animate a 2D figure as
painted parts on a skeleton, as cut-out animation tools do, and draw it standing in the world. A
rig is read from glTF with an extension of the engine's own. It holds slots, and each slot shows
one attachment at a time. An attachment is a region of a sheet, or a mesh that bends across
joints. A skin swaps the attachments for another figure on the same rig. Its clips key the joints,
which attachment each slot shows, each slot's colour, and the order the slots are drawn in.
`canvas::World` draws a textured triangle list with premultiplied alpha, four blend modes, a
two-colour tint and clipping polygons. `canvas::DepthOrder` keeps a figure's parts together and in
their order wherever the depth sort puts the figure.

Cozy, a game built on the engine, asked for the work in two handoffs written against `87b8c393`.
One asks for a textured triangle list and a group in the world canvases. The other asks for a
cut-out rig read from glTF. Cozy takes its look from games that animate their figures this way
in Spine, whose runtime licence rules it out. The plan takes both handoffs, with these changes:

* **The reader is in `api/asset/media`, not `api/animation`.** The handoff puts the whole rig in
  `api/animation`. The engine reads glTF for a game in `api/asset/media`, whose loader already turns
  a glTF skin and its actions into a `Skeleton` and `Clip`s, and `api/animation` reads no file. The
  rig and its playing stay in `api/animation`. [Step 11](#step-11--the-reader).
* **The engine draws a rig.** The handoff leaves the game to place a rig's parts on the canvas.
  Every game that uses a rig would write the same few lines, so the canvas takes a posed rig's
  parts as a group. [Step 12](#step-12--drawing-a-rig).
* **The rig holds what Spine's figures are drawn with.** A survey of Spine 4.3 found that figures
  made in it rely on per-slot blend modes, a two-colour tint, clipping attachments, keyed colour
  and premultiplied alpha. The handoff asks for none of them. The record of step 2 decides which
  of them the rig holds, and steps 3, 4, 7 and 8 give the canvas what they draw with.
* **Blender stands in for the editor.** Fixtures and a game's first rigs are made in Blender 5.3
  and exported by its own glTF exporter, with a script that writes the engine's extension. The
  editor is to make rigs without Blender. [CutOutAuthoring](../../roadmap/CutOutAuthoring.md) is the
  roadmap for that, and the extension is a format the editor can write as Blender's script does.
  Blender stays an interchange partner after the editor can make rigs.

[AnimationMixing](../AnimationMixing.md) plays several clips on one rig at once, and
[AnimationConstraints](../AnimationConstraints.md) solves IK, physics and the other constraints on a
rig's joints. Both read their parts of a rig from the extension this plan's record defines.

---

## What the survey found

The tree was read at `87b8c393`.

**`DepthOrder` sorts quads one at a time.** `into()` sorts by key, furthest first. At equal keys it
puts distance-field effects first, then groups by texture and by glyph bands, and keeps the order
added only within those. A figure whose parts all sample one sheet keeps its order under one key. A
figure whose parts span two sheets is split by texture, so its far arm can be drawn over its body.
Giving each part a slightly different key interleaves it with whatever stands at nearly the same
depth.

**`canvas::World` takes only quads.** Every entry point adds four corners and calls the private
`fan()`, which indexes them as two triangles. The vertex and index streams, the batches and the
private `open()` and `vertex()` already handle any number of vertices against one texture, under the
current transform and tint. `Canvas` adds laid-out vertices and triangles for text in the same way.

**`canvas::World` blends with straight alpha and one tint.** `renderer::World::Blend` is `Alpha` or
`Additive`. A vertex carries one colour, which multiplies the texture. The canvas clips only to a
rectangle, through the scissor of `ClipStack`. Nothing premultiplies a texture's colour by its
alpha.

**`api/animation` has what a rig moves by.** `Skeleton` holds joints parent first, each with a rest
translation, rotation and scale. `Clip` keys them, step, linear or cubic, and `sample()` fills a
`Pose`. `blend()` mixes two poses and `palette()` gives each joint's matrix. `Track<T>` keys a value
of any type, so it can key a slot's attachment and a draw order over time. Nothing holds a slot,
an attachment or a skin, and the only 2D animation is `SpriteClip`, a run of whole frames.

**The glTF loader reads skins and clips for a game.** `api/asset/media/loader/Gltf.cpp` builds a
`model::Model` with a `Skeleton` and its `Clip`s from a glTF skin, reading positions, texture
coordinates, joints and weights, through `interchange::GltfFile`. It reads no extension, and it
drops morph targets.

**The libraries already link as the work needs.** `v3dlib_render` links `v3dlib_animation`
publicly, so the canvas can take a posed rig. `v3dlib_asset_media` links `v3dlib_animation`
privately.

**glTF holds most of a rig in standard form.** A part is a textured plane skinned to its joint, or
weighted across two. A clip is the armature's action. `KHR_node_visibility` shows or hides a node,
and `KHR_animation_pointer` keys that visibility over time, which is an attachment swap.
`KHR_materials_variants` names sets of materials a primitive can switch between, which is a skin
whose attachments keep their shapes. A morph target keyed by a weight is a deform key.
Nothing standard holds which planes form one slot, the draw order, a change of draw order over
time, a blend mode, a two-colour tint or a clipping polygon. `api/interchange` reads
`KHR_node_visibility` and `KHR_animation_pointer` for the editor. Which of these Blender 5.3's
exporter writes is not known.

**What Spine's figures hold.** Spine 4.3's skeleton holds bones with five ways of inheriting from
the parent, and a shear. A slot holds a colour, an optional dark colour for a two-colour tint, and a
blend mode of normal, additive, multiply or screen. Its attachments are regions, meshes, linked
meshes that share a mesh's shape and weights, bounding boxes, clipping polygons, paths and points.
A region or mesh can show a numbered sequence of images. A skin maps slots to attachments, and can
own bones and constraints that exist only while it is shown. A clip keys a mesh's vertex offsets,
which Spine calls a deform. Its packer writes premultiplied atlases.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0312 | How a depth order keeps a run of parts together and in order | [1](#step-1--the-record-a-group-in-the-depth-order) |
| 0313 | What a cut-out rig holds, where it lives, and the file it is read from | [2](#step-2--the-record-a-cut-out-rig) |
| 0314 | How the world canvas blends: premultiplied alpha, blend modes and a two-colour tint | [3](#step-3--the-record-blending-in-the-world-canvas) |
| 0315 | How the world canvas clips a part to a polygon | [4](#step-4--the-record-clipping-in-the-world-canvas) |

Each record step researches how established tools make the choice, and the owner chooses among the
options before the record is drafted. A record that a later step shows is not needed is listed as a
number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-a-group-in-the-depth-order) | The record: a group in the depth order | `docs/adr` | **0312** | done |
| [2](#step-2--the-record-a-cut-out-rig) | The record: a cut-out rig | `docs/adr` | **0313** | done |
| [3](#step-3--the-record-blending-in-the-world-canvas) | The record: blending in the world canvas | `docs/adr` | **0314** | done |
| [4](#step-4--the-record-clipping-in-the-world-canvas) | The record: clipping in the world canvas | `docs/adr` | **0315** | done |
| [5](#step-5--triangle-lists-in-the-world) | Triangle lists in the world | `api/render/realtime/canvas` | — | done |
| [6](#step-6--groups-in-the-depth-order) | Groups in the depth order | `api/render/realtime/canvas` | 0312 | done |
| [7](#step-7--blending-in-the-world) | Blending in the world | `api/render/realtime`, `api/image`, imagetool | 0314 | done |
| [8](#step-8--clipping-in-the-world) | Clipping in the world | `api/render/realtime/canvas` | 0315 | done |
| [9](#step-9--the-rig) | The rig | `api/animation` | 0313 | done |
| [10](#step-10--rigs-made-in-blender) | Rigs made in Blender | `api/asset/tests` | 0313 | done |
| [11](#step-11--the-reader) | The reader | `api/asset/media` | 0313 | done |
| [12](#step-12--drawing-a-rig) | Drawing a rig | `api/render/realtime/canvas` | 0312 to 0315 | done |
| [13](#step-13--the-documents) | The documents | `docs` | — | done |

## What blocks what

```
5 Triangle lists ──┬─────────────────────────┐
1 ADR ─────────────┴──> 6 Groups ────────────┤
3 ADR ────────────────> 7 Blending ──────────┤
4 ADR ──────────(5)──> 8 Clipping ───────────┤
2 ADR ──┬──> 9 Rig ──────────────┬──> 11 Reader ─┴──> 12 Drawing ──> 13 Documents
        └──> 10 Blender fixtures ┘
```

Steps 1 to 5 depend on nothing. Step 5 needs no record: a triangle list is a quad with more
corners, under the same transform, tint and batching. Step 6 needs its record and the triangle
lists, so a group can hold a bent part. Step 7 needs its record. Step 8 needs its record and the
triangle lists, since a clipped quad is a triangle list. Step 9 needs its record. Step 10 needs the
record's choice of extension, and answers what Blender writes before the reader is built. Step 11
reads step 10's files into step 9's rig. Step 12 draws a rig read by step 11 through steps 6 to 8.
Step 13 reads the documents as a whole.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each commit builds the objects of the files it
  changes in the `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** `v3dtest_animation`, `v3dtest_asset_media`, `v3dtest_image`, `v3dtest_render`
  and `v3dtest_render_device` pass. Each step with code adds cases, and `failsfirst.ts` is run on
  the branch before it is pushed, to show that each new case fails without it.
* **No picture changes, but where a record says so.** A quad, glyph or field added to `World` or
  `DepthOrder` draws as before, and every committed reference image still compares byte for byte.
  Step 7 moves both canvases to premultiplied blending. Where a picture of a straight texture
  moves by a rounding step, step 7 says which reference images change and why, and commits them
  again. diorama and the 2D demos run and look as before. A device test this plan adds commits its
  own reference image, which CI checks across drivers.
* **The demo that draws world quads runs.** diorama runs with no validation message.

---

## Working beside the open plans

[MacosHomebrew](../MacosHomebrew.md), [MoyaOptix](../MoyaOptix.md), [CiPackagesAndTiers](../CiPackagesAndTiers.md),
[AnimationMixing](../AnimationMixing.md) and [AnimationConstraints](../AnimationConstraints.md) are open.

* **This plan changes nothing in `api/interchange`.** The runtime loader reads through
  `interchange::GltfFile`, and the glTF writer there does not change it.
* **The extension is shared.** The record of step 2 defines the engine's glTF extension for a rig.
  AnimationMixing adds event keys to it, and AnimationConstraints adds constraints. Each adds its
  part through its own record, as an amendment that names the fields it adds.
* **This plan takes ADR-0312 to ADR-0315.** AnimationMixing takes 0316 and 0317, and
  AnimationConstraints 0318 and 0319. A plan drafted after them numbers from 0320.
* **Each commit names its paths.** Other plans' documents are often staged while in progress, so a
  commit of this plan's work is made with `git commit -- <paths>` and takes nothing else.

---

### Step 1 — The record: a group in the depth order

**Done.** The record answers three questions. It reads how Unity's Sorting Group, Godot's
`CanvasGroup` and relative `z_index`, and Spine's and DragonBones' runtimes keep a figure's parts
together.

* **A group or a second key.** A group is a run of entries under one key that the sort moves as one
  item and draws in the order added, as Unity's Sorting Group does. A second key orders entries
  that share the first, as Unity's order in layer and Godot's `z_index` do. A second key leaves two
  figures at one key free to interleave. The record weighs which keeps a figure whole and what each
  costs a caller.
* **How a group is made.** Opened and closed on the `DepthOrder`, or built as a value and handed
  over. Whether a group can hold a glyph or a field, so a name tag is part of a figure, as the
  handoff asks.
* **How a group's textures become batches.** A group of two textures costs at least two batches.
  Whether a group's runs may merge with the batches of its neighbours in the sort.

**Decided, on 2026-12-20**, in
[ADR-0312](../../adr/rendering/0312-rendering-a-figure-sorts-as-one-group.md):

* **A group, sorted as one item.** Unity's Sorting Group, Godot's y-sorted subtree, Phaser's
  Container and every Spine runtime sort a figure this way. A second key, as Bevy and Defold
  have, lets two figures at one key interleave.
* **Opened and closed on the `DepthOrder` under one key**, as the world canvas brackets its
  transforms. A group holds quads, triangle lists, glyphs and fields, drawn in the order added.
  The tie-breaks at equal keys, fields first and grouping by texture, do not reach inside a
  group, so a caller adds a label's effects before its glyphs. Groups do not nest.
* **Batches merge only where they meet.** A group's first and last runs extend the batches beside
  them when they share a texture, as `World::open()` already does. Nothing is reordered across a
  group's edge.

### Step 2 — The record: a cut-out rig

**Done.** The record answers six questions. It reads how Spine 4.3, DragonBones, Unity's 2D
Animation package and Godot's `Skeleton2D` and `Polygon2D` hold a rig, and what Blender 5.3's glTF
exporter writes.

* **What a rig holds.** Slots in a rest draw order, each on one joint and showing one attachment or
  none. Attachments that are a region placed by an offset, a turn and a size, or a mesh with uvs and
  weights. Skins that map slots to attachments. Clips with a track per slot of the attachment shown
  and a track of draw order.
* **What else a slot and an attachment hold.** For each of these the record says whether the rig
  holds it, and the extension's field for it:
  * a slot's colour and dark colour, each keyable, for a two-colour tint
  * a slot's blend mode
  * keyed vertex offsets on a mesh, as Spine's deform keys and glTF's morph targets hold
  * a linked mesh, which shares another mesh's vertices, uvs and weights and shows another image
  * a sequence, which shows numbered images in turn on a region or a mesh
  * a clipping polygon and the slot where its clipping ends
  * a bounding polygon, for hit tests, and a point, for placing an effect
  * bones and constraints that a skin owns, which exist only while the skin is shown
* **How a joint inherits.** Spine lets a bone ignore its parent's rotation, scale or reflection, and
  keys the choice. `Joint` always inherits the whole transform, and holds no shear. The record says
  whether a rig's joints are the `Skeleton` as it is, or a 2D form that turns about one axis and
  chooses what it inherits. glTF stores the full rotation either way.
* **Where it lives.** The rig and its playing in `api/animation`, headless. The reader in
  `api/asset/media` beside the glTF loader.
* **The file.** glTF, as the handoff asks. Spine's format is ruled out by its runtime licence.
  DragonBones' format is open and has an MIT runtime, but its editor is no longer kept up. A
  format of the engine's own needs an exporter for every tool. The record says which parts of a rig
  use `KHR_node_visibility`, `KHR_animation_pointer`, `KHR_materials_variants` and morph
  targets. It says what the engine's extension holds: at least the slots, the draw order and its
  changes, and the fields above that the standard extensions do not hold. The extension describes
  a rig, not Blender's objects, so the editor can write it as well as Blender's script does.
* **A reader that does not know the extension.** A figure in its rest pose with every attachment
  showing is what the handoff expects. The record says whether the rest visibility the standard
  extensions give changes that.

**Decided, on 2026-12-20**, in
[ADR-0313](../../adr/scene/0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md):

* **A rig holds what a Spine 4.3 skeleton holds.** Slots in a rest draw order, each on one
  joint, with a colour and a dark colour, both keyable, and a blend mode of normal, additive,
  multiply or screen. Region, mesh and linked mesh attachments, each of which can show a
  sequence. Clipping attachments with an end slot, inside or outside. Bounding boxes, points,
  and the path attachments AnimationConstraints lays joints along. Skins that map slots to
  attachments and can own joints and constraints. Clips with joint, attachment, colour, deform,
  sequence and draw order tracks.
* **Joints are 2D.** A translation, one angle, a 2D scale and a shear, and a keyable choice of
  inheriting everything, translation only, no rotation or reflection, no scale, or no scale or
  reflection, as Spine's five are. Spine, DragonBones, Godot and Rive all hold 2D joints this way.
  A rig's joints are not the `Skeleton`'s, which has no shear and always inherits everything.
* **Where it lives.** The rig and its playing in `api/animation`, headless. The reader in
  `api/asset/media` beside the glTF loader.
* **The file is glTF, standard wherever a standard field holds a fact exactly.** Joints are
  nodes, with the full rotation glTF stores. A region is a textured plane and a mesh a skinned
  mesh. Rest visibility is `KHR_node_visibility`. A deform key is a morph target keyed by its
  weight. Every key that is not a joint's goes through `KHR_animation_pointer`: an attachment
  swap as keyed visibility, and a slot's colours and draw order as pointers into the engine's
  extension.
* **The engine's extension holds the rest**: slots and their rest order, skins, blend modes,
  dark colours, linked meshes, sequences, clipping, bounding boxes, points, paths, shear and
  inheritance. It describes a rig, not Blender's objects. `KHR_materials_variants` is not used,
  since it is not keyed and a skin changes shapes as well as materials.
* **A reader that does not know the extension** sees the figure in its setup pose with only the
  attachments it shows, since rest visibility is standard. It draws the parts by depth rather
  than in the draw order.
* **Blender.** Its exporter writes node visibility but does not key it, and does not write the
  extension. The script of step 10 writes both.

### Step 3 — The record: blending in the world canvas

**Done.** The record answers three questions. It reads how Spine's runtimes, Unity's sprite
shaders, Godot's `CanvasItem` materials and Dear ImGui and Skia composite 2D parts.

* **Premultiplied or straight alpha.** Premultiplied alpha filters cleanly at a part's edge and
  lets one blend state draw both normal and additive parts. It needs every texture the world canvas
  samples to be premultiplied when it loads or when it is packed. The record says which, and what
  happens to a texture made with straight alpha.
* **Which blend modes, and how they batch.** Spine's four are normal, additive, multiply and
  screen. Each mode a batch changes to is a pipeline bind. The record says whether a mode is a
  pipeline per mode or one pipeline with premultiplied colour, and how a change of mode splits a
  batch.
* **The two-colour tint.** A dark colour is added where the texture is dark, and the light colour
  multiplies as the tint does now. The record says whether every world vertex carries the second
  colour, or a second vertex format does.

**Decided, on 2026-12-20**, in
[ADR-0314](../../adr/rendering/0314-rendering-the-canvases-blend-premultiplied-alpha.md):

* **Both canvases blend premultiplied.** The 2D canvas changes with the world canvas, since they
  share a fragment stage and sample the same textures.
* **A texture records whether it is premultiplied.** `image::Pack` and imagetool's `--pack`
  premultiply the atlases they write and say so. A texture loaded from a straight image stays
  straight, and the shared fragment stage premultiplies it after sampling, so it draws as it
  does now. glTF material textures stay straight, and the lit renderer is untouched. The tint is
  applied premultiplied.
* **Three pipelines.** Normal and additive share one, with an additive part's alpha written as
  zero, as spine-unity does. Multiply and screen have one each. A batch is cut where the
  pipeline changes. A submission's `Blend` choice becomes the same per-entry choice.
* **The dark colour is a second vertex format**, with its own pipelines, as every Spine runtime
  makes it. A part with no dark colour uses the current vertex.

### Step 4 — The record: clipping in the world canvas

**Done.** The record answers two questions. It reads how Spine's runtimes clip on the CPU, how
Unity's `SpriteMask` and Godot's `clip_children` use a stencil or an offscreen target, and how
Skia clips a path.

* **On the CPU or on the device.** Spine cuts each triangle against a convex polygon, and splits a
  concave polygon into convex ones first. A stencil clips any shape on the device, at the cost of a
  stencil attachment and passes that write it. The record says which the world canvas uses, and
  whether it clips the inside, the outside, or both, as Spine 4.3 does.
* **What a clip covers.** A Spine clip covers the slots after its own, up to an end slot. The record
  says how a group in the depth order opens and closes a clip, and whether a clip can cover
  entries outside a group.

**Decided, on 2026-12-20**, in
[ADR-0315](../../adr/rendering/0315-rendering-world-parts-are-clipped-on-the-cpu.md):

* **On the CPU, as Spine's runtimes clip.** A concave polygon is triangulated and merged into
  convex pieces, and each triangle is cut against each piece, with its uvs and colours
  interpolated. Inside keeps what the pieces cover, and outside keeps the rest, as Spine 4.3
  does. A polygon that crosses itself is refused. No pass gains a stencil, and a clipped part
  batches as any other.
* **A clip lives in one group.** It opens at an entry of a group and closes at its end entry, or
  at the group's end. Clips do not nest, and a clip never covers an entry outside its group.

### Step 5 — Triangle lists in the world

**Done.** `canvas::World::triangles()` takes a list of `World::Point`s, three indices for each
triangle, one colour and a texture. A list whose indices name a point it does not have, or are not
whole triangles, draws nothing, so it cannot pair another entry's vertices. `WorldCanvasTest` and
the device suite's `WorldTrianglesTest` are its cases.

`canvas::World` takes a textured triangle list against one texture: vertices with a
position and a uv each, and indices into them. The current transform and tint apply to it as they do
to a quad's corners. The list extends the open batch when its texture matches, as a quad does. A
quad keeps its own entry points and draws as before.

**Done when** a test draws a triangle list and finds its vertices transformed and tinted, its
indices offset into the stream, and its batch shared with a quad of the same texture. A device test
draws a strip of four triangles that samples a texture where its uvs put it.

### Step 6 — Groups in the depth order

**Done.** `DepthOrder::triangles()` takes a list under a key, and `group(key)` and `close()`
bracket a group. An entry added while a group is open takes the group's key. At equal keys a
group sorts by its first entry's texture and never as a field. The sort stays a strict order, and
two groups at one key are drawn as their first entries would be. Opening a group closes one
left open. `DepthOrderTest` has the cases.

`DepthOrder` takes a triangle list under a key, sorted as a quad is, and the group
step 1 decides. A group sorts among single entries by its key and draws its entries in the order
they were added, whatever their textures. `size()` and `clear()` count and drop a group's entries.

**Done when** tests find that a group of two textures sorted among single quads stays whole and in
order. Two groups at one key do not interleave. A triangle list sorts by its key. Every existing
`DepthOrder` case passes unchanged.

### Step 7 — Blending in the world

**Done.** `image::Image` carries an alpha mark, and `premultiply()` and `unpremultiply()` change
an RGBA image and mark it. `image::pack()` premultiplies a sheet of 32 bits, copying a sprite
already premultiplied as it is, and `SpriteSheet::premultiplied()` writes and reads the mark in
`sprites.json`. `imagetool --unpack` divides it back out. `resource::Textures::premultiplied()`
records the mark of an image, or of a request asked for premultiplied. `picture.glsl` is the
canvases' shared premultiplying, which `quad.frag` and `world.frag` use, and both pipelines
blend premultiplied. A world picture takes a `World::Paint`, its colour, dark colour and blend,
and its vertex colour is premultiplied, an additive one with alpha 0. A picture with a dark
colour goes into `darkVertices()`, drawn by `dark_world.vert` and `dark_world.frag` from the
same buffer after the plain vertices. `renderer::World` builds twelve pipelines, three blends by
two formats by depth, and `submit()` takes no blend. `DepthOrder` keeps the paint and groups
equal keys by pipeline, and `component::Particles::blend` paints an emitter's particles. No
committed reference image moved. `WorldPaintTest` commits `world_paint.png`, which blends only
channels and factors of 0 or 1, as Testing.md now allows for a reference.

**Done when** tests find a batch cut where the pipeline or the vertex format changes and nowhere
else, normal and additive entries in one batch, and a dark colour reach the vertices. A device test
draws a part in each of the four modes and with a two-colour tint over a known background, against
a committed reference image. A premultiplied texture and its straight original draw alike. Every
committed reference image of the 2D and world canvases still compares, or the step says which moved
by a rounding step and commits it again.

### Step 8 — Clipping in the world

**Done.** `canvas::PolygonClip` cuts a polygon into triangles by clipping ears, merges them
into convex pieces, and cuts a triangle against the pieces, giving each kept corner as weights
over the triangle's corners. `World::clip()` takes the polygon in the plane z = 0 of the current
transform times a matrix, so step 12 gives a slot's polygon in the figure's own space.
`World::cut()` replaces each entry's triangles as it is added. `DepthOrder::clip()` and
`unclip()` record a clip within the open group, and the group's end closes it.
`PolygonClipTest`, `WorldCanvasTest`, `DepthOrderTest` and the device suite's `WorldClipTest`,
with its reference `world_clip.png`, are its cases.

`canvas::World` clips the entries step 4 names to a polygon, as the record decides. A
convex and a concave polygon both clip, inside or outside as the record says.

**Done when** tests find a quad cut by a convex polygon into the triangles inside it, with
interpolated uvs, and a concave polygon clip as its convex parts do. A device test draws a clipped
part against a committed reference image.

### Step 9 — The rig

**Done.** `v3d::animation::rig` in `api/animation/rig` holds a `Rig` of `Joint`s, `Slot`s,
`Image`s, attachments and `Skin`s, a `Clip` of tracks, and a `Pose` of one figure.
`rest()`, `sample()` and `blend()` make poses, `world()` places the joints, `parts()` gives what a
pose draws, and `outline()` places a bounding box, point or path. The attachments are in
`rig::attachment`. A mesh's points are in the rig's space at the setup pose, as a glTF skinned
mesh's are, and move by each joint's change from its setup pose. A deform track weights a mesh's
targets, as glTF's morph weights do. Sampling and drawing skip an index the rig lacks rather
than check a rig as a whole, so step 11 refuses a file whose indices do not hold. `RigTest` has
the cases.

`api/animation` holds what step 2 decides: a rig of 2D joints, slots and attachments,
skins, and clips. A joint has a translation, one angle, a 2D scale, a shear and a keyable choice
of what it inherits, and is posed in the rig's own 2D space, not through the `Skeleton`. A clip
adds attachment, colour, deform, sequence, inheritance and draw order tracks to the joint
channels. Playing a rig samples a clip into a pose, and blends two
poses as `blend()` does. It gives each visible slot's part in draw order, in the figure's own 2D
space, with its texture region, colours and blend mode. A region gives its four corners, and a mesh
gives its vertices moved by their offsets and then by their weighted joints. A clipping attachment
gives its polygon where its clip starts and ends. The library reads no file and draws nothing.

**Done when** the handoff's cases pass. A two-bone arm sampled at a time puts its hand where the
clip says. An attachment track swaps a part. A draw order track reorders two parts. A mesh vertex
weighted half to each of two bones lands between them. A skin swap keeps the pose. Blending two
clips blends the joints and takes the attachments and draw order of the clip with more weight.
Each field the record adds has a case. A keyed colour and a deform key change at their times. A
linked mesh moves with its source. A sequence shows its frame at a time. A joint that does not
inherit its parent's rotation keeps its own.

### Step 10 — Rigs made in Blender

**Done.** `api/asset/tests/generators/make_rig_fixtures.py` builds `rigs/figure.glb` and
`rigs/effects.glb` in Blender 5.3 and exports them with its own exporter. The owner named the
extension `V3D_rig` on 2026-12-20. A rig's slots and skins are at the top of the file, and a
joint's or attachment's own fields on its node, as the owner chose and as VRM lays out its own.
[Models.md](../../api/Models.md#cut-out-rigs-in-gltf) states the extension in full. Blender 5.3
writes no node visibility at all, at rest or keyed, and its bones run along their own y. The script
writes the rest visibility, and turns each joint a quarter about z so that its x runs along the
bone, keeping every node, key and inverse bind matrix where it was. The effects rig also has a
linked mesh, a sequence, a bounding box, a point, a path and a keyed shear and inheritance. Both
files pass the Khronos validator with no error.

A Blender script beside `api/asset/tests/generators/make_blender_fixture.py` makes the
fixtures the reader is tested on. It exports them with Blender 5.3's own exporter. The rig has a
body, a head, and two arms on two-bone chains. One hand has two attachments, and one sleeve is a
mesh across the elbow. The rig has a second skin, and a clip that swaps the hand, passes the far arm
behind the body, and keys a slot's colour. A second fixture holds the fields the record adds that
the first does not show, such as a clipping polygon, a multiply slot and a deform key.

Blender's exporter writes shape keys as morph targets and its armature's action. It writes no
node visibility, and nothing of the engine's extension. The script writes both after the export,
as step 2's record has them. The script is the stopgap that
[CutOutAuthoring](../../roadmap/CutOutAuthoring.md) replaces for a game's own rigs. The fixtures stay
as the test of what Blender writes.

**Done when** the fixtures are committed with the script that makes them, and
[Models.md](../../api/Models.md) says what Blender writes and what the script adds.

### Step 11 — The reader

**Done.** `asset::media::loader::GltfRig` reads a file's `V3D_rig` rigs and their clips into a
`kind::Rig`, registered for `.gltf` and `.glb` beside the model loader. A manager now takes,
for `load<T>()`, the loader of kind `T` among those registered for an extension, so a rig's file
is a model to `load(name)` and a rig to `load<kind::Rig>(name)`. Every point is taken into the
rig's space at the setup pose, through the joint as the rig sets it up, shear included. A
region's image is the rectangle its quad's uvs span and a mesh's the rectangle its uvs span, so a
linked mesh shows its own. A texture stored in the file is named by its image's name and arrives
decoded. Rotation keys run on from key to key. Visibility keys become a slot's attachment track,
the slots' order keys one key of the whole order at each time, and sequence keys one track. A
count that does not match its points is found by the file's own check before the reader's.
`GltfRigTest` reads both fixtures, plays them to the poses the script keyed, and refuses twelve
broken files. [Models.md](../../api/Models.md#reading-a-rig) states the rules.

`api/asset/media` reads a glTF file and the rig's extensions into a rig, its skins and its
clips, as a new kind of asset beside the model. A file it cannot read is refused with the reason,
as the loader refuses other files. It refuses a rig whose indices do not hold. A joint's parent
comes after it, or a slot, skin, attachment or track names what the rig lacks. A mesh's uvs,
triangles, weights or targets do not match its points, or a linked mesh's source is not a mesh. A
file without the engine's extension reads as the record of step 2 says.

Blender writes a joint's rotation keys as quaternions about z, and a turn past half a circle
wraps, as the figure's raised arm does from 180° to -110°. The reader turns them into angles that
run on from key to key, as a rig's rotation keys hold them.

**Done when** the step 10 fixtures read into rigs whose slots, attachments, skins and tracks match
what the script made, and play to the poses Blender gives at the same times. A file with a broken
extension is refused with its reason.

### Step 12 — Drawing a rig

**Done.** `canvas::Figure` draws the parts `rig::parts()` gives, placed in the world by a matrix,
onto a `World` or into a `DepthOrder` as one group under a key. The caller gives the texture of
each of the rig's images. A region becomes a quad and a mesh a triangle list, painted with the
part's colours and blend. The parts between a clip's start and end are cut to its polygon,
placed by the same matrix. `FigureTest` has the cases without a device. The device suite's
`WorldFigureTest` draws both fixtures at two times of their clips, behind a single quad at a
further key. It checks chosen pixels rather than a committed reference image, since a turned and
magnified texture is not identical on every driver and Testing.md allows no reference of it. The
pixels show the far arm over the body at the start and behind it at the end, the body tinted, the
sleeve bent, the hand swapped and the multiply part cut to its mask.

The canvas takes a played rig's parts as one group under a key. Each region becomes a
quad and each mesh a triangle list, against its part's texture, with its slot's colours and blend
mode, and clipped where a clipping attachment says. A matrix the game gives places the figure's 2D
space in the world. The game still chooses the clip, the time and the key.

**Done when** a device test draws each step 10 fixture at two times among single quads at its key,
against a committed reference image. The pictures show the sleeve bent, the far arm behind the
body, a slot tinted and a part clipped.

### Step 13 — The documents

**Done.** The documents were read as a whole. Animation.md, Models.md, Assets.md, Canvas.md,
Images.md and Imagetool.md already stated their rules from the steps that changed them, and
Animation.md now links to the reader and to the drawing. LinesAndWorldQuads.md said nothing of how
a triangle list sorts, and its depth order left out the grouping by pipeline that step 7 added. It
now states both. CutOutAuthoring described the rig through this plan and from before it. It now
names what the engine holds, reads and draws, and how Blender makes rigs until the editor can.
The changelog already recorded every change. The plan moves to `completed/`.

[Animation.md](../../api/Animation.md) gains a section on rigs: slots, attachments, skins,
tracks and playing them. [Models.md](../../api/Models.md) states what the glTF reader takes from a rig
and what it refuses, and [Assets.md](../../api/Assets.md) names the new kind.
[LinesAndWorldQuads.md](../../api/rendering/LinesAndWorldQuads.md) says when a group is needed
and when one key on every quad is enough, how triangle lists sort, and how the world canvas blends
and clips. [Canvas.md](../../api/rendering/Canvas.md) says that the 2D canvas blends premultiplied and
how a straight texture is drawn. [Images.md](../../api/Images.md) and [Imagetool.md](../../Imagetool.md)
say where a texture is premultiplied and how it is marked. The changelog records the rig, the
triangle lists, the groups, the blend modes and the clipping.
[CutOutAuthoring](../../roadmap/CutOutAuthoring.md) states what the plan left for the editor.

**Done when** each document states its rule in full and the plan moves to `completed/`.
