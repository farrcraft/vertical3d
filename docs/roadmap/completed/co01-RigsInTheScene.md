# CO1. Rigs in the Editor's Scene

Milestone 1 of the [cut-out authoring roadmap](../CutOutAuthoring.md). The editor's scene holds a
rig as `api/animation` plays it: 2D joints, slots, attachments, skins and a draw order. An artist
builds one from images, poses it and keys its joints.

- **Plan**: [CutOutRigs](../../plans/completed/CutOutRigs.md), done on 2026-12-29.
- **Gated by**: nothing. What a rig is in the editor is decided.
- **Needs**: the joints and weights of [M7](../production/m07-JointsAndSkins.md).
- **Leads to**: every other milestone of this roadmap.

## What exists

- **The engine holds, reads and draws a rig.** `v3d::animation::rig` holds the joints, slots,
  attachments, skins and clips, as [Animation.md](../../api/Animation.md#cut-out-rigs) describes.
  `canvas::Figure` draws a posed rig in the world.
- **The editor's scene holds a figure**, with its 2D joints, slots, attachments, skins and draw
  order. An attachment is a region of an image, a mesh, a linked mesh, a clip, a bounding box, a
  point or a path. [editor/Scene.md](../../editor/Scene.md#figures) describes them.
- **Commands build and change a figure**, each with undo, from a script or a menu. The views draw
  it through the engine, and a click on a part selects its joint.
- **The panels show a figure.** The outliner lists its joints, slots and attachments, the properties
  editor edits them, and a draw order view reorders its slots.
- **A rig goes in and out as glTF**, with the engine's `V3D_rig` extension, as
  [Interchange.md](../../api/Interchange.md#rigs-in-gltf) describes. The editor's import makes a
  figure of each rig, with one of its clips. Its export writes each figure as a rig, with one clip
  of its joints' keys. A figure made in Blender reads in, and goes out to Blender again.
- **moya renders a figure** in the render view, in a batch and from the RIB and USD exports. Its
  parts are in the order the views draw them, whatever their blend modes, and it stands among the
  scene's 3D items. [editor/Rendering.md](../../editor/Rendering.md) describes it.
- **An example script makes a figure from images**, with every part this milestone asks for:
  `vertical3d/data/scripts/examples/lamplighter.ts`.

## What it needs

Nothing. The keys, constraints, tracing, painting and atlases a figure still lacks are the work of
the milestones after this one.

## Decisions

- **Where the editor's rigs live** is decided by
  [ADR-0332](../../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md). They
  are the editor's own records, translated into `api/animation`'s.
- **What a joint's keys are measured from** is decided by
  [ADR-0334](../../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md).
  The setup pose is the rest each joint holds.

[The plan](../../plans/completed/CutOutRigs.md#decisions) lists the records it added.

## Done when

A script makes a figure from images in the headless editor, with a slot of each blend mode, a
weighted sleeve, a second skin and a keyed pose. The engine draws the exported figure as the
editor does. A figure made in Blender reads in, is changed, and reads into Blender again. The
views, both of moya's renders and the USD stage agree on which part is in front.
