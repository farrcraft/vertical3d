# Images In — A Layered PSD Becomes a Figure

Drafted 2026-12-30 against `c8827a6cd`. This plan takes up [CO2](../../roadmap/completed/co02-ImagesIn.md)
of [Cut-Out Authoring](../../roadmap/CutOutAuthoring.md), for release 0.5.0. When it closes, a figure
painted in layers reads into the editor with each layer in its own slot. The file can be painted
over and read again, and the poses, the keys and the regions the artist moved are kept.

The plan follows these records:

* [ADR-0339](../../adr/editor/0339-editor-one-record-for-each-image-file-holds-its-parts.md): one
  record for each image file holds its parts, and a part keeps its id when the file is read again.
* [ADR-0338](../../adr/editor/0338-editor-a-cut-out-figure-is-an-item-that-holds-its-rig.md): a figure
  is an item that holds its rig.
* [ADR-0324](../../adr/scene/0324-images-production-formats-through-openimageio-colour-apart.md):
  production formats are read through OpenImageIO. [Step 1](#step-1--the-records) amends it.

## What the survey found

The tree was read at `c8827a6cd`, and OpenImageIO's PSD reader at 3.2.1.2, the version installed.

* **OpenImageIO gives part of a layer.** Each layer is an image of its own, with its pixels, its
  place and its short name. The reader drops groups, visibility, opacity, the blend mode, masks,
  Unicode names and layer ids.
* **Whatever shows a figure expects an image file and a rectangle of it.** That holds for the
  engine's rig, the views, moya, and the glTF, USD and RIB exports. None can show a layer of a PSD.
* **A layer's bounds usually follow its paint**, so most repaints change them. ADR-0339 has a region
  keep its size, which would squeeze or move the art.
* **An `image::Area` cannot be negative**, and a layer can start outside its canvas.
* **No command changes an image file's record**, as [TODO.md](../../TODO.md) lists.

**What writes a layer's id.** The exporters' sources were read on 2026-12-30, and
files saved by Krita 5.3.5, GIMP 3.2.8 and PhotoCraft 0.25.0 after them.

* **Krita** writes a layer's Unicode name and its group, and no id. A layer renamed there can only
  be matched by its pixels, or by hand.
* **GIMP** writes an id, which is the layer's place in the stack at each export. The files it saved
  showed this, and not the id it holds, as its source had been read to say.
* **PhotoCraft** keeps the ids of a PSD it opened, and gives a new layer the lowest free one, which
  can be a deleted layer's. It numbers a document that began there by place at each export.
* **Photoshop** cannot be run here. The PhotoCraft Corpus holds 258 PSD files made by it, under MIT
  or Apache 2.0.

## Decisions

The owner approved these on 2026-12-30. Step 1 writes them as records.

* **PSD and PSB are read.** OpenRaster and layered TIFF are not.
* **The layers are read by a reader of the tree's own**, in `api/image/production`, for RGB and grey
  files. The rival reads the layer records itself and takes the pixels from OpenImageIO. It loses
  the masks.
* **Each layer is written as a PNG** in a folder of the project, named by its content. The PSD stays
  the source. What shows a figure is unchanged, and an undo finds the pixels it had.
* **A layer is matched in four passes**: by its id and name together, by a name that one layer has,
  by pixels identical to those of one missing layer, and by its id. The last is used only when one
  new layer and one missing part are left, and no layer matched by its name has another id than
  before. The console names the layer it matches. This allows for a renamed layer, for a program
  that numbers its layers again at each save, and for one that writes no ids. A command corrects a
  wrong match.
  [ADR-0359](../../adr/editor/0359-editor-an-id-alone-matches-one-leftover-layer.md) records this
  rule, which amends ADR-0356.
* **A layer's frame grows and never shrinks.** When it grows, the regions that show it and the UVs
  of its meshes are changed so that the art stays where it was.

## What blocks what

* **Steps 2 and 3 need step 1.** Step 4 needs nothing.
* **Step 5 needs 2 and 3**, step 6 needs 5, and step 7 needs 4 and 5.
* **Step 8 needs 6 and 7**, and step 9 needs all of them.

Lane 2 takes step 2, and lane 1 takes the rest.

## How every step is verified

* `ctest`, the changed objects in the `verify` tree and the review gates pass, as
  [Testing.md](../../contributing/Testing.md) and [Linting.md](../../contributing/Linting.md) describe.
* Each new case fails without its change.
* A command has a case for its undo, and one that runs it from a script.

## The steps

### Step 1 — The records

Write the records for the decisions above: the formats and their reader, where a layer's pixels
are kept, and how a layer is matched and framed. The first amends ADR-0324.

Read files saved by Krita, GIMP and PhotoCraft, each before and after a layer is renamed. Read
Photoshop's files from the PhotoCraft Corpus. Confirm what the survey found of their ids. A finding
that goes against the matching rule goes to the owner.

**State, 2026-12-30: the records are accepted.** They are
[ADR-0354](../../adr/scene/0354-images-layered-psds-through-a-reader-of-our-own.md),
[ADR-0355](../../adr/editor/0355-editor-each-layer-is-kept-as-a-png-of-the-project.md),
[ADR-0356](../../adr/editor/0356-editor-layers-match-by-id-name-then-pixels.md) and
[ADR-0357](../../adr/editor/0357-editor-a-layers-frame-only-grows.md), which amends ADR-0339. The
samples from Krita, GIMP and PhotoCraft were read later that day. They changed how a layer is
matched, which ADR-0359 records.

### Step 2 — The layer reader

The reader gives the canvas and its layers in order, with the groups they are in. A layer has its
id, its Unicode name, its bounds, its visibility, its opacity, its blend mode, its mask and its
pixels.

* It reads 8, 16 and 32 bit channels, stored raw, in RLE or in ZIP.
* It names what it cannot give: clipping groups, adjustment layers and layer effects.
* A damaged file is refused with a reason. A fuzz target covers the reader.
* The fixtures come from `make_image_fixtures.ts`. The cases compare a layer's pixels with
  OpenImageIO's.

**State, 2026-12-30: done.**

* **An artboard is a group with `Omission::Artboard`**, by its `artb` block. `artd` is a block of
  the whole file, and `abdd` was in no file read, so neither marks a group.
* **The samples from Krita, GIMP and PhotoCraft are read rightly.** Step 5 made figures from them.
* **The reader** is in `api/image/production/layer/`. `layer::read()` and `layer::decode()` give a
  `Painting`, which [ProductionImages.md](../../api/ProductionImages.md#the-layers-of-a-psd) describes.
* **The manifest names zlib**, in the `moya` feature, for the ZIP channels. CI's package build has
  to run before its other workflows pass.
* **The layers' cases** are in `tests/layer/ReadTest.cxx`, and `psd_layers.ts` writes their files.
  OpenImageIO does not put the bytes of 16 and 32 bit samples from plain ZIP in order. Those layers
  are checked against the values the fixtures are made from instead.
* **Two public collections of Photoshop files were read once, outside the tree.** All 487 RGB and
  grey files read. The 648 layers that OpenImageIO could give were equal.

### Step 3 — Layers in the scene

`image::Part` gains a layer's id, its name, its frame, its PNG and a mark for a missing one.

* The document saves them, and reads one saved before them.
* Save As takes the PNGs to the new project.
* `figure::Source` gives the engine a layer's PNG as the image.
* PNGs that neither the document nor its history names are removed. The step decides when.

**State, 2026-12-30: done.** Steps 4 and 5 can start.

* **The records** are `Layer` and `Frame` in `src/scene/image/`. A layer names its PNG by its path
  from the project's directory, so a command and its undo name it alike in every project.
* **`store/Layers.cxx` copies and removes the PNGs.** They are in `assets/layers/`, which
  `store::Layers::DIRECTORY` names. Step 5 writes them there. Each needs a name of at least 32
  hexadecimal digits in lower case, or no save removes it.
* **A save removes the unused PNGs.** `Scene::layersNamed()` holds each layer the scene has had
  since it was opened, and a save keeps all of them for the history. The first save after a
  project is opened again therefore removes what the last session left. It also keeps what the
  project's other scenes and recovery databases name, and removes nothing when one of them cannot
  be read.
* **The files changed** are in `vertical3d/` and `docs/editor/`. The new cases are in
  `tests/store/LayersTest.cxx` and beside those of the code each tests.

### Step 4 — Commands for an image's record

Commands set a record's name, its path, its pixels to a unit and its parts, and remove a record that
nothing shows. Each has an undo. This closes the entry in [TODO.md](../../TODO.md).

**State, 2026-12-30: done.** Step 7 needs step 5 as well.

* **The changes** are in `src/command/image/`, and `Document::image()` does one. `setParts()` sets
  every part with its layer, for the steps that read a painted file. A part with an id of 0 takes a
  new one.
* **The commands** are `image::rename`, `path`, `pixels_per_unit`, `remove`, `add_part`,
  `rename_part`, `place_part` and `remove_part`, in `src/app/rig/ImageCommands.cxx`. They are on no
  menu, which step 8 decides.
* **A record with layers keeps its size** when its path changes, because its file is not read.
* **The cases** are in `tests/command/image/ImageTest.cxx` and
  `tests/app/rig/ImageCommandsTest.cxx`.
* **The manual's page of commands** does not list these yet. Step 9 writes it.

### Step 5 — A figure from a PSD

One command makes a slot and a region for each layer on one root joint, at the layer's place and in
its order. It is one undo.

* A hidden layer has its slot, which shows nothing.
* A layer's opacity, with that of its groups, goes to the colour's alpha.
* A blend mode the engine does not have becomes Normal, and the console names the layer.
* The figure is compared with the PSD's merged picture, in a view and in moya, within a tolerance
  the step sets. The fixture uses blend modes the engine has.

**State, 2026-12-30: done.** The command is `create::figure_from_psd`, with a `file`, a `name` and
the `pixels` to a unit. [Scene.md](../../editor/Scene.md#a-figure-from-a-painted-file) has its rules.

* **The code.** `src/scene/exchange/painted/` turns a `Painting` into layers, then into an
  `exchange::Import`. `Document::createFigureFrom()`, in `src/document/Painting.cxx`, joins the
  steps. `store::Layers::keep()` writes a PNG, and names it by a hash of its pixels.
* **The console names what a figure does not show.** `document::Done::notes` holds it for the
  journal, and any other command can use that.
* **The opacity is the region's**, so that step 6 can put several layers in one slot.
* **For step 6.** A `painted::Layer` does not hold its groups, whose tags the step needs.
* **For step 7.** `figure::Records::painted()` puts new parts in place of a record's old layers.
  The command refuses a file while a figure shows one of its layers.
* **The fixture** is `layers/painted.psd`, which `psd_painted.ts` makes with its merged picture. A
  view has to be within 2 of 255 at each pixel, and was equal. In moya, the mean of each area of
  one colour has to be within 4, because its pixels are noisy.
* **The fixture multiplies and screens with black and white alone.** moya blends in ACEScg, where a
  saturated colour gives another result.
* **The samples from Krita, GIMP and PhotoCraft each made the right figure.** The three
  `before.psd` files gave the same five PNGs. Put together, the layers of all the samples are within
  1 of the merged picture. For the files GIMP exported from its own documents, that holds when
  they are blended in linear light, as GIMP does.
* **OpenImageIO opens no PSD that has a group**, because a group's record has no size. Such a file
  cannot be shown whole, as an image of one part.

### Step 6 — Tags in a layer's name

`[slot:name]`, `[skin:name]`, `[mesh]` and `[ignore]` are read from the names of layers and groups,
after [Spine's import](https://esotericsoftware.com/spine-import-psd). A tag on a group applies to
the layers in it.

**State, 2026-12-30: done.** [Scene.md](../../editor/Scene.md#tags-in-a-layers-name) has the rules.

* **The code** is in `src/scene/exchange/painted/`. `Tags` reads a name, `layersOf()` applies the
  tags of the groups, `Arrangement` chooses the slots and the skins, and `traced()` makes a mesh's
  geometry. `figureOf()` puts them together, and its notes go to the console with the reader's.
* **`command/Import.cxx` keeps the skin a figure wears.** The figure arrives in the skin whose
  layers the file shows. No figure read from glTF names one, so those still wear the default skin.
* **`[mesh:name]` makes a mesh of its own**, with a note. Spine links it to another mesh.
* **For step 7.** `painted::Layer::name` is the whole name, tags included, and is what
  `image::Layer::name` keeps to match by. `Layer::called` is the name without them. A layer that is
  new finds its slot by its tags, then by its name, as `Arrangement` does.
* **The fixture** is `layers/tagged.psd`, which `psd_painted.ts` makes with its merged picture. A
  view and moya are held to it within the tolerances of `painted.psd`.
* **The cases** are in `tests/scene/exchange/painted/`, `tests/document/PaintedFigureTest.cxx`, and
  the two `PaintedFigureTest.cxx` of the render and the device suites.

### Step 7 — The file read again

A command reads the file again as one undo. The console says when a PSD has changed on disk.

* A layer that is matched keeps its part, and what shows it.
* A new layer gains a slot beside its neighbours in the order.
* A layer that is gone is marked missing, and its attachments are kept.
* A figure is posed, keyed and has regions moved. Its file is then painted over, given a new layer
  and a renamed one, and read again. The poses, the keys and the moves are kept.
* [Scene.md](../../editor/Scene.md#figures) states how a layer is matched.
* The samples from Krita, GIMP and PhotoCraft are in `out/tools/psd-samples/`, which git ignores.

**State, 2026-12-30: done.** The command is `image::read_again`, with an `image`.
[Scene.md](../../editor/Scene.md#reading-a-painted-file-again) has its rules.

* **The code** is in `src/scene/exchange/painted/again/`, and changes no scene. `Match` finds the
  part of each layer, and `framed()` puts a layer in its frame. `follow()` keeps the paint in place
  when a frame grew, and `Newcomers` places the new layers. `Reading` puts these together.
  `Document::readAgain()` writes the PNGs, and `command/image/Reread` holds the change.
* **The console** names each layer matched by its paint or its id alone, and each that is new or
  missing. `view::figure::Images` reports a painted file that changed on disk.
* **For step 8.** A command that matches by hand can fill `Match::part` itself, and use the rest as
  it is. A new layer that a read already gave a slot leaves that slot to be removed. The mark of a
  missing layer is `image::Layer::missing`.
* **A matched layer's tags, opacity, blend mode and visibility are not read again**, because the
  artist can have changed what they set. Neither is the order of the layers.
* **A canvas that grew to the left or at the top moves every layer**, since places are measured from
  its top left corner. The console says that the size changed. Nothing corrects it.
* **The fixture** is `layers/repainted.psd`, which is `painted.psd` after an artist worked on it. A
  view of the figure is within 2 of 255 of its merged picture once it is read again.
* **The samples** of Krita, GIMP and PhotoCraft were read again through `vertical3d-headless`. A
  layer that was deleted and one that was added are taken for one, by the id alone, where the
  program gives the new layer the old id. The console names it, and step 8 corrects it.
* **The cases** are in `tests/scene/exchange/painted/again/`, `tests/document/PaintedAgainTest.cxx`
  and beside those of the commands, of the image watch and of the device suite.

### Step 8 — Panels and scripts

The menu makes a figure from a PSD and reads one again. The properties editor shows a part's layer
and whether it is missing, and matches a layer by hand. Every command runs headless.

**State, 2026-12-30: done.** [Scene.md](../../editor/Scene.md#reading-a-painted-file-again) has the
rules for a layer matched by hand.

* **The menus** have Create > Figure from PSD and Modify > Figure Image > Read Painted File Again.
  `image::read_again` without an `image` now takes the painted file the selection shows.
* **The commands** are `image::match_layer`, with a `part` and the part `from` whose layer it takes,
  and `image::split_layer`, which makes a part's layer a new one. Both read the file again.
  `painted/again/ByHand` corrects the matches, and `Document::reread()` does all three commands.
* **A part that a read added goes** when the part it was taken from gets its layer. `supersedes()`
  tells one by its document id, which is above those of the attachments that showed the other.
* **The properties editor** has the Layer list and Read Again under Images, in `AttachmentRows`.
* **One trace.** `scene/figure/mesh/Retrace` finds the outlines and gives them to a mesh, for
  `region::trace` and for a layer tagged `[mesh]`.
* **The cases** are in `tests/document/PaintedAgainTest.cxx`, and beside those of the image
  commands, the figure commands and the properties editor.
* **For step 9.** The manual lists neither the two menu items nor the `image` commands, and its page
  on figures does not have the Layer list.

### Step 9 — The documents

An example script, the manual's page on figures, the reference documents and the changelog. The
roadmap's check for CO2 is run from start to finish.

**State, 2026-12-31: done.**

* **The example** is `data/scripts/examples/robin.ts`, which reads the folder `robin` beside it.
  `tests/fixtures/make_robin_files.ts` writes that folder with `psd_layers.ts`. A second PSD stands
  for the first after an artist worked on it.
* **The roadmap's check for CO2** is that example and its cases. `tests/document/RobinFilesTest.cxx`
  runs the script with and without the second read. The poses, the keys, the part ids and the
  unchanged parts are alike. `tests/device/RobinPictureTest.cxx` holds a view to each file's merged
  picture within 2 of 255, before and after the read. The check found no defect.
* **A traced mesh does not follow paint that reaches past its outline.** The script traces it again
  with `region::trace`. The manual says that such paint does not show. The entry for the trace
  belongs to step 8 of [MeshesFromImages](../MeshesFromImages.md).
* **The manual** has the painted file in CutOutFigures.md, and the menu items and the `image`
  commands in their lists. The rest of the changes are in Scripting.md and ProductionImages.md.

## What this plan leaves out

* **The tags `[bone]` and `[merge]`.** A figure's joints are drawn in the editor.
* **Drawing clipping groups, adjustment layers and layer effects.** They are reported, and a file
  that uses them does not match its picture.
* **CMYK, Lab and indexed files.** They are refused with a reason.

## Outcome

Closed on 2026-12-31, with every step done. The editor makes a cut-out figure from a layered PSD or
PSB file, with each layer in its own slot, at its place and in its order. Tags in the layers' names
choose slots and skins, make meshes and leave layers out. The file is read again after it is
painted, and the poses, the keys and the regions the artist moved are kept.

* **How it was held.** The example `robin.ts` makes a figure, keys it, and reads its file again
  after it was painted over, given a new layer and a renamed one. A view is within 2 of 255 of the
  file's merged picture before and after.
* **What turned out differently.** Files saved by Krita, GIMP and PhotoCraft showed that an id alone
  does not name a layer. ADR-0359 amends the rule that ADR-0356 had set for matching.
* **What was left open.** These are in [TODO.md](../../TODO.md): a PSD with a group cannot be read
  as a whole image, and a canvas that grew to the left or at the top moves every layer.
* **What it did not take up.** Clipping groups, adjustment layers and layer effects are named when
  a file is read, and are not drawn.
