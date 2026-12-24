# Cut-Out Authoring — Rigs Made in the Editor

What the editor needs to make a cut-out rig with no other tool, and in what order. A cut-out rig is
a 2D figure of painted parts on a skeleton, as [Animation.md](../api/Animation.md#cut-out-rigs)
describes it. This roadmap is written for whoever decides what the editor works on next.

The engine plays and draws a rig. Its mixer plays several clips at once and reports their events, as
[AnimationMixing](../plans/completed/AnimationMixing.md) built it. IK, physics and the other
constraints pose a rig after its clips, as [Animation.md](../api/Animation.md#constraints)
describes. Their fixtures are made in Blender 5.3, with a script that writes the engine's glTF
extension. A game's own rigs are made the same way until the editor can make them. When this roadmap
is done, an artist takes a layered image to a rig that a game plays in the editor alone. Blender
stays an interchange partner: a rig made in Blender reads into the editor, and a rig the editor
exports reads into Blender as glTF.

## Glossary

- **Rig, slot, attachment, skin**: as [Animation.md](../api/Animation.md#cut-out-rigs) describes
  them. A slot is a place on a joint that shows one attachment at a time. An attachment is a
  region of an image or a mesh. A skin chooses the attachment for each slot.
- **Draw order**: the order a rig's slots are drawn in, back to front.
- **Deform key**: a key of a mesh's vertex offsets.
- **Onion skin**: faint copies of a figure at the frames around the current one, drawn so an
  animator can judge spacing.
- **Atlas**: one image that holds many parts, with a table of where each part sits.

## What exists

- **The engine holds, reads and draws a rig.** `v3d::animation::rig` holds 2D joints, slots,
  region, mesh, linked mesh and clipping attachments, skins, and clips that key the joints, the
  attachment shown, colours, deforms, sequences and the draw order.
  [Animation.md](../api/Animation.md#cut-out-rigs) describes it. `asset::media` reads it from glTF
  with the `V3D_rig` extension, as [Models.md](../api/Models.md#cut-out-rigs-in-gltf) states, and
  `canvas::Figure` draws it in the world with its blend modes, two-colour tint and clipping.
- **Blender makes rigs today.** Its exporter writes the joints, planes, meshes and keys, and a
  script writes what it does not: node visibility and `V3D_rig`.
  `api/asset/tests/generators/make_rig_fixtures.py` is that script for the engine's fixtures.
- **The editor keys scalar curves** on items' properties, with a timeline, a graph editor and auto
  key. [editor/Animation.md](../editor/Animation.md) describes them.
- **The editor holds meshes, curves, cameras, lights and groups** in a hierarchy. It has no joint,
  no skin and no 2D item.
- **The editor reads and writes glTF** through `api/interchange`. It reads no rig extension.
- **`api/brep` triangulates a polygon**, which a mesh traced from an image's outline needs.
- **`api/image` packs an atlas**, and imagetool's `--pack` writes one with its table. A region is a
  rectangle with no rotation, trimmed edge or pivot.
- **Nothing reads a layered image.** `api/image` reads flat images.
- **The production roadmap gives the editor joints and constraints.**
  [M7](production/m07-JointsAndSkins.md) brings joints, skins and weight painting.
  [M8](production/m08-ConstraintsIkAndClips.md) brings IK, constraints and clips, and bakes them to
  keys.

## The work, in order

Each section is the size of one plan. A section names the decisions that gate it and what it needs
first.

### 1. Rigs in the editor's scene

The editor's scene holds a rig as `api/animation` plays it: 2D joints with a
shear and a choice of what each inherits, slots, attachments, skins and the draw order. The outliner
shows them, the views draw a posed rig through the world canvas, and a draw order view reorders
slots. Every change
is a named command with undo. `api/interchange` reads and writes the engine's rig extension. A
rig made in Blender reads in, and every rig writes out. A figure also appears in moya's renders,
interactive and batch, and in the RIB and USD exports, with its parts in their draw order. The setup
pose is the rest each joint holds, and a joint's keys are measured from it, as
[ADR-0334](../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md)
decides.

- **Plan**: [CutOutRigs](../plans/CutOutRigs.md).
- **Gated by**: nothing. The rig is the editor's own records, translated into `api/animation`'s, as
  [ADR-0332](../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md) decides.
- **Needs**: M7's joints.

### 2. Images in

The editor reads a layered image into a rig's parts: one region attachment per layer, at the layer's
place, in the layer's order, each in a slot on one root joint. Layer names can mark a slot, a skin
or a mesh, as Spine's import reads tags in a layer's name. A plain image adds one region.

- **Gated by**: which layered formats are read, and by what. PSD is the format artists paint in.
  OpenRaster and layered TIFF are open. No reader is in the tree.
- **Needs**: section 1.

### 3. Meshes from images

A region becomes a mesh. The editor traces a hull from the image's alpha, with a detail and a
padding, and triangulates it through `api/brep`. The artist adds, moves and removes vertices and
inner edges. A linked mesh shares another mesh's shape and weights and shows another image.

- **Gated by**: nothing.
- **Needs**: section 1.

### 4. Weights

A mesh binds to joints. Automatic weights follow the mesh's shape rather than straight distance. The
artist paints weights with add, remove and replace brushes, smooths them, prunes small ones and
limits the joints a vertex follows. Two meshes that meet are welded to the same weights along their
edge. The painting tools are M7's, used on a 2D mesh.

A mesh can be bound at a pose other than the setup pose, and keeps where its joints stood then. The
engine's `rig::attachment::Vertices` holds points at the setup pose alone. [The plan of section
1](../plans/CutOutRigs.md#step-6--points-with-a-bind) gives those points a bind of their own, which
the glTF reader and writer carry.

- **Gated by**: nothing beyond M7.
- **Needs**: section 3 and M7's weight painting.

### 5. Keys a rig needs

The timeline keys what a rig holds beyond joints: the attachment a slot shows, the draw
order, a slot's colours, a mesh's deform, a sequence's frame, and events with their values. A
dopesheet shows every key of a rig on one row per slot and joint, and moves keys across rows. Onion
skin draws the figure at the frames around the current one, by frame or by key.

- **Gated by**: how the editor's curves hold a value that is not a number, such as an attachment
  or a draw order. ADR-0105 makes animation scalar curves on item properties.
- **Needs**: section 1.

### 6. Constraints, live

The artist adds IK, transform, path, physics and slider constraints to a rig and sees them solve as
the rig plays, through the solvers in `api/animation`. Physics plays in the views on the engine's
fixed step, and a frame scrubbed to is warmed up first. A constraint exports as itself, so a game
solves it, or bakes to keys, as M8 has it.

- **Gated by**: nothing.
- **Needs**: section 1 and M8's constraint tools.

### 7. Playing as a game plays

A preview area plays a rig's clips on layers through AnimationMixing's mixer, with weights, fades,
masks and additive layers. The artist sets fade times for pairs of clips and hears events, so the
rig is judged as a game will play it.

- **Gated by**: nothing.
- **Needs**: section 5.

### 8. Rigs out

The editor exports a rig as glTF with the engine's extension, and packs its images into an atlas.
The packer turns a part by a quarter turn where that fits better. It trims a part's empty edges
and keeps the offset, and keeps a pivot for each part. It pads each part's edge, and premultiplies
the atlas and marks it so, as the engine's packer does. `api/image` and imagetool gain the same
packing. A script exports every rig of a project headless, as the editor's other exports run.

- **Gated by**: nothing.
- **Needs**: sections 1 and 5.

## Done when

A figure painted as a layered image is read into the editor. It is given a mesh sleeve and weights,
and keyed with a hand swap, a change of draw order and a tint. It is given IK on its legs and
physics on its hair, and exported with its atlas. A demo plays it as the editor's preview does, and
moya renders it in a scene with 3D items.
Nothing in the work opens Blender. The same figure exported from the editor reads into Blender,
and one made in Blender reads into the editor.
