# CO2. Images In

Milestone 2 of the [cut-out authoring roadmap](../CutOutAuthoring.md). A painted, layered image
becomes a figure's parts, each at its place and in its order.

- **Plan**: [ImagesIn](../../plans/ImagesIn.md).
- **Gated by**: which layered formats are read, and by what.
- **Needs**: [CO1](../completed/co01-RigsInTheScene.md).
- **Leads to**: nothing. [CO3](co03-MeshesFromImages.md) can start without it.

## What exists

- **Plain images become parts.** Create > Figure Images gives each chosen file a slot and a region
  on the selected joint, in the order of the files' names. A script's come in the order it gives.
- **An image file is a record of the scene**, and a region shows a part of it: the whole image or
  a rectangle. [editor/Scene.md](../../editor/Scene.md#figures) describes the record. No part is a
  layer yet.
- **Nothing reads an image's layers.** `api/image/production` reads a PSD file's merged picture,
  and in a file of layers the channels that are in none, as
  [ProductionImages.md](../../api/ProductionImages.md) states.
- **An image saved again is shown again** in the views.

## What it needs

- **A reader of layered images**, giving each layer's name, place, order, visibility, opacity and
  pixels, with the groups they are in.
- **A figure made from one**: a region for each layer, at the layer's place and in its order, each
  in a slot on one root joint. It is one change, with one undo.
- **Names that mark a layer** as a slot, a skin or a mesh, as Spine's import reads tags in a
  layer's name.
- **The file read again after it is painted**: a layer keeps its part, a new one gains a slot, and
  one that is gone is marked missing with its attachment kept.
- **Commands for an image's record**: its name, its path, its pixels to a unit and its parts.
- **The same from a script**, headless.

## Decisions

- **Which layered formats are read, and by what.** PSD is the format artists paint in. OpenRaster
  and layered TIFF are open.
- **How a layer is matched when its file is read again**, by its name or by an id the file holds,
  and where its pixels are kept.
  [ADR-0339](../../adr/editor/0339-editor-one-record-for-each-image-file-holds-its-parts.md) gives
  a part an id that a later read keeps.

## Done when

A figure painted in layers reads in and looks as its picture does, with each part in its own slot.
Its file is painted over, given a new layer and a renamed one, and read again. The poses, the keys
and the regions the artist moved are kept.
