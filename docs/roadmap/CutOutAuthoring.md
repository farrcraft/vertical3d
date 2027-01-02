# Cut-Out Authoring — Rigs Made in the Editor

What the editor needs to make a cut-out rig with no other tool, and in what order. A cut-out rig
is a 2D figure of painted parts on a skeleton, as [Animation.md](../api/Animation.md#cut-out-rigs)
describes it. This roadmap is written for whoever decides what the editor works on next.

When it is done, an artist takes a layered image to a rig that a game plays, in the editor alone.
Blender stays an interchange partner: a rig made in Blender reads into the editor, and a rig the
editor exports reads into Blender as glTF.

The work is divided into [milestones](#the-milestones), each the size of one plan, with the
decisions that gate it and a check that says when it is done.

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

- **The engine holds, reads and draws a rig**, and plays it. Its mixer plays several clips at once
  and reports their events, and constraints pose a rig after its clips.
  [Animation.md](../api/Animation.md#cut-out-rigs) describes it.
- **The editor's scene holds a rig as a figure**, which commands build from images. The views draw
  it through the engine, and its joints are posed and keyed there. The outliner, the properties
  editor and a draw order view show it and change it. moya renders it beside the scene's 3D items.
  [editor/Scene.md](../editor/Scene.md#figures) describes it.
- **A painted PSD becomes a figure**, and is read again after it is painted over.
  [editor/Scene.md](../editor/Scene.md#a-figure-from-a-painted-file) describes both.
- **A part is traced into a mesh** that follows its paint, and is shaped in the views.
  [editor/Scene.md](../editor/Scene.md#meshes-of-a-figure) describes it.
- **A mesh is weighed by its shape, painted and welded** to the meshes it meets, so that they bend
  as one. [editor/Scene.md](../editor/Scene.md#welds) describes welds.
- **glTF carries a rig** with the engine's `V3D_rig` extension, as
  [Models.md](../api/Models.md#cut-out-rigs-in-gltf) states. The editor imports a rig as
  a figure and exports a figure as a rig.
- **Blender makes the engine's fixtures.** A script writes what its exporter does not: node
  visibility and `V3D_rig`. It is `api/asset/tests/generators/make_rig_fixtures.py`.

Each milestone's document says what exists for it.

## The milestones

Each milestone is a document of its own in `cutout/`, and each is one plan's worth of work. It
says what exists in the tree for it, what it builds, the decisions that gate it, the milestones it
needs, and when it is done. When a milestone starts, it gets a plan in [plans/](../plans/), and
its document and this table link it.

The numbers begin with CO, because M and a number names a milestone of
[ProductionSuite.md](ProductionSuite.md).

| # | Milestone | What it builds | Gated by | Needs |
|---|---|---|---|---|
| CO1 | [Rigs in the editor's scene](completed/co01-RigsInTheScene.md), done by [CutOutRigs](../plans/completed/CutOutRigs.md) | 2D joints, slots, attachments, skins and a draw order in the scene, the views, the panels, glTF, and moya's renders | Nothing | [M7](completed/m07-JointsAndSkins.md)'s joints and weights |
| CO2 | [Images in](completed/co02-ImagesIn.md), done by [ImagesIn](../plans/completed/ImagesIn.md) | A layered image read into a figure's parts, and read again after it is painted | Nothing | CO1 |
| CO3 | [Meshes from images](completed/co03-MeshesFromImages.md), done by [MeshesFromImages](../plans/completed/MeshesFromImages.md) | Outlines traced from an image, triangles inside them, and meshes edited in the views | Nothing | CO1 |
| CO4 | [Weights](completed/co04-Weights.md), done by [FigureWeights](../plans/completed/FigureWeights.md) | Automatic weights and the weight brush on a figure's mesh, and meshes welded where they meet | Nothing | CO3, and M7's weight painting |
| CO5 | [Keys a rig needs](cutout/co05-KeysARigNeeds.md) | Keys for attachments, colours, the draw order, deforms, sequences and events, a dopesheet, and onion skin | How a curve holds a value that is not a number | CO1, and CO3 for deforms |
| CO6 | [Constraints, live](cutout/co06-ConstraintsLive.md) | IK, transform, mapping, path, physics and slider constraints, solved as a rig plays | Nothing | CO1, and [M8](production/m08-ConstraintsIkAndClips.md)'s constraint tools |
| CO7 | [Playing as a game plays](cutout/co07-PlayingAsAGamePlays.md) | A preview of a rig's clips on layers through the engine's mixer | Nothing | CO5, and M8's clips |
| CO8 | [Rigs out](cutout/co08-RigsOut.md) | Rigs exported with a packed atlas, by a script for a whole project | Nothing | CO1, CO5 |

## The order

CO1, CO2, CO3 and CO4 are done. CO5 can start at once. CO6 and CO7 also wait for M8 of the
production roadmap.

```
CO1 Rigs in the scene ──┬──> CO2 Images in
                        ├──> CO3 Meshes ──> CO4 Weights
                        ├──> CO5 Keys (deforms after CO3) ──┬──> CO7 Playing (after M8)
                        │                                   └──> CO8 Rigs out
                        └──> CO6 Constraints (after M8)
```

## Decisions it needs

Each is an ADR, written before the milestone it gates starts.

| Decision | Gates |
|---|---|
| How the editor's curves hold a value that is not a number. It amends or replaces part of [ADR-0105](../adr/editor/0105-editor-animation-is-scalar-curves-on-item-properties.md) | CO5 |

## Done when

A figure painted as a layered image is read into the editor. It is given a mesh sleeve and
weights, and keyed with a hand swap, a change of draw order and a tint. It is given IK on its legs
and physics on its hair, and exported with its atlas. A demo plays it as the editor's preview
does, and moya renders it in a scene with 3D items. Nothing in the work opens Blender. The same
figure exported from the editor reads into Blender, and one made in Blender reads into the editor.
