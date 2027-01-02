# CO2. Images In

Milestone 2 of the [cut-out authoring roadmap](../CutOutAuthoring.md). A painted, layered image
becomes a figure's parts, each at its place and in its order.

- **Plan**: [ImagesIn](../../plans/completed/ImagesIn.md), done on 2026-12-31.
- **Gated by**: nothing. The layered formats and their reader are decided.
- **Needs**: [CO1](co01-RigsInTheScene.md).
- **Leads to**: nothing. [CO3](../cutout/co03-MeshesFromImages.md) can start without it.

## What exists

- **A reader of layered files** gives each layer of a PSD or PSB, with the groups they are in.
  [ProductionImages.md](../../api/ProductionImages.md#the-layers-of-a-psd) describes it.
- **A figure is made from one**, as one undo. Each layer has a slot and a region at its place and in
  its order, on one root joint.
  [editor/Scene.md](../../editor/Scene.md#a-figure-from-a-painted-file) has the rules.
- **Tags in the names of layers and groups** choose a slot or a skin, make a mesh or leave a layer
  out.
- **The file is read again after it is painted.** A layer keeps its part, a new one gains a slot,
  and one that is gone is marked missing with its attachment kept. A wrong match is corrected by
  hand. [editor/Scene.md](../../editor/Scene.md#reading-a-painted-file-again) says how a layer finds
  its part.
- **Commands change an image's record**: its name, its path, its pixels to a unit and its parts.
- **The menus, the properties editor and a headless script** each do all of this.
- **An example script** makes a figure from a painted file and reads the file again:
  `vertical3d/data/scripts/examples/robin.ts`.

## What it needs

Nothing. Drawing clipping groups, adjustment layers and layer effects is not part of it. The editor
names them when it reads a file.

## Decisions

- **Which layered formats are read, and by what**, is decided by
  [ADR-0354](../../adr/scene/0354-images-layered-psds-through-a-reader-of-our-own.md): PSD and PSB,
  by a reader of the tree's own.
- **Where a layer's pixels are kept** is decided by
  [ADR-0355](../../adr/editor/0355-editor-each-layer-is-kept-as-a-png-of-the-project.md).
- **How a layer is matched when its file is read again** is decided by
  [ADR-0356](../../adr/editor/0356-editor-layers-match-by-id-name-then-pixels.md), which
  [ADR-0359](../../adr/editor/0359-editor-an-id-alone-matches-one-leftover-layer.md) amends.
- **How a part's frame changes** is decided by
  [ADR-0357](../../adr/editor/0357-editor-a-layers-frame-only-grows.md).

## Done when

A figure painted in layers reads in and looks as its picture does, with each part in its own slot.
Its file is painted over, given a new layer and a renamed one, and read again. The poses, the keys
and the regions the artist moved are kept.
