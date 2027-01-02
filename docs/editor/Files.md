# Projects, scene documents, importing and exporting

How a project is laid out, and how its scene is saved and loaded. How another tool's scene is
imported, and how a scene is exported as glTF, as USD, and as RIB for the offline renderer.

## Projects

A project is a directory, held by `v3d::editor::store::Project`:

```
<project>/
  project.json     the manifest
  scenes/          scene documents; the first one listed is the one the editor edits
  assets/          textures and imported source files, as ordinary files
    textures/      images an import found within a file, which a save does not make
    layers/        the layers of painted files as PNGs, which a save does not make
  cache/           data that can be rebuilt; safe to delete
  renders/         pictures the renderer writes
  autosave/        recovery data
  presets/         presets of the project's own, which a save does not make
```

The manifest is a JSON document, written atomically by `asset::writeDocument`:

```json
{
  "version": 1,
  "format": "v3d-project",
  "name": "untitled",
  "scenes": ["scenes/main.v3d"]
}
```

- `version` is the manifest's format version, `Project::VERSION`. An older manifest is
  migrated forward one version at a time by `asset::readForward`, and a newer one is refused.
- `format` must be `v3d-project`, so a JSON file that is not a manifest is refused.
- `scenes` lists at least one scene, each a path relative to the project directory. A path that
  is absolute, or that climbs out of the directory with `..`, is refused. Each platform refuses
  the same paths: one that starts with a drive letter is absolute, and a `\` separates directories
  as a `/` does, on macOS and Linux too. `scene::image::File::inProject()` is the check.

A file the project refers to is named by its path relative to the project directory. A save
makes every directory of the layout that is missing, then writes the scene, then the manifest,
so a manifest never names a scene that was not written.

Background: [ADR-0100](../adr/editor/0100-editor-a-project-is-a-directory-with-a-manifest.md)

## Scene documents

A scene document is a SQLite database, read and written by `v3d::editor::store::Scene` through
`v3dlib_database`. The extension is `.v3d`.

**The header.** The database's `application_id` is `0x56334453` ("V3DS"), so a database another
program wrote is refused. Its `user_version` is the version of the tables,
`store::Scene::SCHEMA_VERSION`, which is 11.

**The tables.** All fifteen are `STRICT`, so a value of the wrong type is refused as it is written.

| Table | Column | Holds |
|---|---|---|
| `meta` | `key`, `value` | `next_id`: the document id the next new item is given. `rate`, `start`, `end` and `frame`: the timeline, each of which keeps its default when it is missing. `auto_key`: 1 when an edit sets a key, and off when it is 0 or missing. `length_unit`: the unit of length, by its symbol (`mm`, `cm`, `m`, `km`, `in` or `ft`), which is metres when it is missing. `render_width`, `render_height` and `render_samples`: the render settings, each of which keeps its default when it is missing. `render_device`: the device that renders, `cpu` or `gpu`, which is the CPU when it is missing. A document that names another device is refused. A key the build does not read, such as the `render_hider` an older build wrote, is passed over |
| `items` | `id` | The item's document id, the primary key |
| | `position` | The item's place in the scene's order, from 0 |
| | `kind` | `mesh`, `camera`, `light`, `group`, `curve`, `joint`, `joint2d`, `figure` or `lattice` |
| | `type_version` | The version of the kind's payload and blobs |
| | `tx`, `ty`, `tz` | The translation |
| | `rx`, `ry`, `rz`, `rw` | The rotation, a quaternion |
| | `sx`, `sy`, `sz` | The scale |
| | `payload` | A JSON object of what the kind adds. The table checks that it is JSON |
| | `parent` | The document id of the item's parent, or `NULL` for an item with none. It references `items(id)`, checked when the write commits |
| | `name` | What the item is called, which may be empty |
| | `views` | 1 when the item itself is shown in the views, and 0 when it is hidden |
| | `renders` | 1 when the item itself is shown in renders, and 0 when it is left out |
| `buffers` | `item` | The item the blob belongs to. Deleting the item deletes its blobs |
| | `role` | What the blob is |
| | `count` | How many entries it holds |
| | `data` | The entries, as little-endian arrays |
| `curves` | `owner` | The document id of the item the curve drives. It references `items(id)`, checked when the write commits |
| | `property` | The path of the property it drives, such as `rotation.y` |
| | `type_version` | The version of its keys, `store::Scene::CURVE_VERSION`, which is 1 |
| | `count` | How many keys it has |
| | `keys` | 20 bytes a key: the frame, value, in slope and out slope as floats, then the interpolation (0 step, 1 linear, 2 Bezier) and whether it is automatic as a byte each, then two bytes of padding |
| `geometry` | `id` | The geometry's id, which a mesh's payload names, the primary key |
| | `type_version` | The version of its blobs, `store::Scene::GEOMETRY_VERSION`, which is 4 |
| `geometry_buffers` | `geometry` | The geometry the blob belongs to. Deleting the geometry deletes its blobs |
| | `role`, `count`, `data` | As in `buffers`: what the blob is, how many entries it holds, and the entries |
| `materials` | `id` | The material's id, a UUID as text in lower case, the primary key |
| | `name` | What the material is called |
| | `type_version` | The version of its payload, `store::codec::MaterialCodec::VERSION`, which is 2 |
| | `payload` | A JSON object of what the material holds. The table checks that it is JSON |
| `deformers` | `id` | The deformer's id, which no item and no other deformer of the document has, the primary key |
| | `item` | The mesh item whose stack it is in. Deleting the item deletes its deformers |
| | `position` | Its place in the stack, from 0 for the first to run |
| | `name` | What the deformer is called |
| | `kind` | The name of its kind |
| | `enabled` | 1 when it is on, and 0 when it is off |
| | `type_version` | The version of its payload, `store::Scene::DEFORMER_VERSION`, which is 2 |
| | `payload` | A JSON object whose `numbers` holds one number for each of its kind's settings, by the setting's name. A skin's also has `skinning`: its `method`, `linear` or `dual_quaternion`, and its `binds`, each with a `group`, the document id of its `joint` and a `matrix` of twelve numbers, the first three rows of each column in turn. A blend shape's also has `target`, the name of the target it adds, or an empty one for none. A lattice deformer's also has `item`, the document id of the lattice it bends by, or 0 for none. A wrap's also has `item`, the id of the mesh it follows, or 0, and `binding`: `null` when it is not bound, or `mesh` and `surface`, how the two were numbered as 16 hexadecimal digits each, and `mirrored`, a boolean. The table checks that it is JSON |
| `deformer_buffers` | `deformer` | The deformer a blob belongs to. Deleting the deformer deletes it. Only a wrap that is bound has any |
| | `role` | `rest`, where each vertex of the surface was, three floats each, or `places`, one for each point of the mesh: three 32 bit vertex numbers and the share of each as a float |
| | `count` | How many entries `data` holds |
| | `data` | The entries, little-endian |
| `constraints` | `id` | The [constraint](Scene.md#constraints)'s id, which nothing else of the document has, the primary key |
| | `position` | Its place in the order, from 0 for the first to be solved |
| | `name` | What the constraint is called, which no other is |
| | `kind` | The name of its kind: `ik`, `aim` or `parent` |
| | `enabled` | 1 when it is on, and 0 when it is off |
| | `type_version` | The version of its payload, `store::Scene::CONSTRAINT_VERSION`, which is 1 |
| | `payload` | `items`, a list of the document ids of the items it poses, in order. `target` and `pole`, each the document id of an item, or 0 for none, which the document need not hold. `numbers`, an object with one number for each of its kind's settings, by the setting's name. The table checks that it is JSON |
| `images` | `id` | The image file's id, a UUID as text in lower case, the primary key |
| | `name` | What the image file is called |
| | `type_version` | The version of its payload, which is 1, as is that of each table below but `image_parts` and `skins`, which are 2 |
| | `payload` | `path`, `size` as two whole numbers of pixels, and `pixels_per_unit`, above zero |
| `image_parts` | `image` | The image file it is a part of. Deleting the file's row deletes its parts |
| | `id` | The part's document id, which with `image` is the primary key |
| | `position` | Its place among the file's parts, from 0 |
| | `name`, `type_version` | What it is called, and the version of its payload |
| | `payload` | `area`: `null` for the whole image or a layer, or the left, the top, the width and the height of a rectangle in pixels. `layer`: `null` for a part of the image itself, or a layer of a painted file, whose fields are [below](#layers-of-painted-files). Version 1 has `area` alone, and reads as a part that is no layer |
| `slots` | `figure` | The figure item it is in. Deleting the item deletes its slots, and so its attachments, and its skins |
| | `id` | Its document id, which with `figure` is the primary key |
| | `position` | Its place in the setup draw order, from 0 at the back |
| | `name`, `type_version` | What it is called, and the version of its payload |
| | `joint` | The document id of the 2D joint it stands on. It references `items(id)`, checked when the write commits |
| | `payload` | `shows`, the name of the attachment shown at rest, or empty. `colour`, four numbers. `dark`, three numbers or `null`. `blend`: `normal`, `additive`, `multiply` or `screen` |
| `attachments` | `figure`, `id`, `position`, `name`, `type_version` | As in `slots`. The position is its place among the figure's attachments |
| | `slot` | The id of its slot, in the same figure |
| | `kind` | `region`, `mesh`, `linked`, `clip`, `box`, `point` or `path` |
| | `payload` | `translation`, `scale` and `size` as two numbers each, `rotation` in degrees, `colour` as four numbers, `images`, a list of the ids of image parts, and `shown`, the place in the list of the one shown at rest. A mesh has `geometry`, the id of its geometry, and `binds` in place of the first four: a list of objects, each with a weight `group`, a `joint` by its id and a `matrix` of six numbers, its three columns of x and y. It has `welds` too, a list of objects, each with the id of the mesh it takes weights from, its `source`, and a `distance`. A linked mesh has `source`, the id of the mesh it takes its shape from, in place of those four. The other kinds have none of these but what follows. A clip has a mesh's `geometry` and `binds`, `end`, the id of its end slot or 0, and `outside`, a boolean. A box has `geometry` and `binds`. A point has `translation` and `rotation`. A path has `closed` and `constant_speed`, two booleans, `points`, `binds` and `weights`. Each of its points is an object of `position`, `left` and `right`, two numbers each, with the `left_type` and the `right_type` of its handles: `free`, `aligned`, `vector` or `automatic`. Each of its binds is a `joint` and a `matrix`. Its weights are a list for the left handle, the point and the right handle of each point in turn, each of objects with a `joint` and a `weight`, or empty for a path that was never bound |
| `skins` | `figure`, `id`, `position`, `name`, `type_version` | As in `slots`. The skin at position 0 is the default one |
| | `payload` | `attachments`, a list of the ids of the attachments it holds. `joints`, a list of the document ids of the joints it owns. `worn`, a boolean, true for the one skin the figure wears and for none when that is the default one. Version 1 has `attachments` alone, and reads as a skin that owns no joint and is not worn |

**The kinds**, a mesh and a figure at version 3 and the others at version 2. Every kind's payload
holds `order`, the item's rotation order, as `XYZ`, `XZY`, `YXZ`, `YZX`, `ZXY` or `ZYX`, beside what
the table gives:

| Kind | Payload | Blobs |
|---|---|---|
| `mesh` | `geometry`, the id of the geometry it shows, and `materials`, an object that holds the id of the material on each slot, by the slot's name. A slot with none has no entry | None |
| `camera` | `projection` (`perspective` or `orthographic`), `fov` in degrees, `extent`, `clipping` as `[near, far]` | None |
| `light` | `type` (`point`, `distant` or `spot`), `colour` as three numbers, `intensity`, `cone` and `delta` in radians | None |
| `group` | `{}` | None |
| `figure` | `lit`, a boolean, whether the scene's lights light it. Its slots, attachments and skins are rows of their own | None |
| `joint` | `rest_translation` and `rest_scale` as three numbers each, the scale zero on no axis, `rest_rotation`, a quaternion as x, y, z and w, `length`, zero or more, and `axis`, one of `x`, `y`, `z`, `-x`, `-y` and `-z`. The row's own translation, rotation and scale are measured from the rest | None |
| `joint2d` | `translation` and `scale` as two numbers each, `rotation`, an angle, and `shear`, two angles, all in degrees. `rest_translation`, `rest_scale`, `rest_rotation` and `rest_shear` hold the rest the same way, the scale zero on no axis. `length`, zero or more, `inherit`, one of [the five choices](Scene.md#2d-joints), and `rig_name`, empty for a joint its rig names as the item is. The row's own translation, rotation and scale are not read | None |
| `curve` | `renders`, a boolean, `width`, above zero, and `resolution`, a whole number from 1 to 1024 | `curves`: 6 unsigned 32-bit integers each, the type (0 poly, 1 Bezier, 2 Catmull-Rom, 3 NURBS), whether it is closed, whether it is weighted, the order, the number of points and the number of knots. `points`: 3 floats each, a Bezier point as its position then its left and right handle. `handles`: 2 bytes per Bezier point, the left and right handle type (0 free, 1 aligned, 2 vector, 3 automatic). `weights`: a float per point of a weighted NURBS curve. `knots`: the floats of each NURBS curve's own knots |
| `lattice` | `counts`, three whole numbers from 2 to 16, `interpolation` (`trilinear` or `bspline`), and `offsets`, three numbers for each point in the order [the points are numbered](Scene.md#lattices) | None |

**Each kind has a codec.** `Codec` in `src/store/codec/Codec.h` writes and reads what a kind adds:
its name, its version, its payload and its blobs. `MeshCodec`, `CameraCodec`, `LightCodec`,
`GroupCodec`, `CurveCodec`, `JointCodec`, `FlatJointCodec`, `FigureCodec` and `LatticeCodec` are the
nine.
`codecOf(kind)` finds one by kind, and `codecNamed(name)` by the name a row carries. `store::Scene`
writes and reads what every item shares, and hands the rest to the codec. A codec's `read()` returns
the item, or a `type::Failure` that says why the row is not one. A new kind of item is a new codec,
returned from `codecOf()`. `codecOf()` switches on every kind, so a kind with no codec does not
compile. `codecs()`, the list of every codec, is built from it.

**A mesh's geometry is a record of its own.** Each `BRep` the scene's mesh items show is one row
of `geometry`, and each mesh item's payload names it. Mesh items that share a `BRep` name one
record, and read back sharing one `BRep`. A geometry no mesh item shows is not written, and a
shared one saves its attributes once. A geometry is these blobs:

- `vertices`: 3 floats each, the point.
- `edges`: 4 unsigned 32-bit integers each, the vertex, face, pair and next.
- `faces`: 3 floats and an unsigned 32-bit integer each, the normal and the first half edge.
- `attribute 0`, `attribute 1` and on: one blob for each of the mesh's attributes, numbered in the
  order the mesh holds them. Each starts with three unsigned 32-bit integers. The first is the
  domain: 0 point, 1 edge, 2 face, 3 corner. The second is the type: 0 Bool, 1 Int, 2 Float, 3
  Float2, 4 Float3, 5 Float4, 6 Uv, 7 Color, 8 Weights. The third is the length of the name in
  bytes. The name follows, in UTF-8. Then come the values, `count` of them, one for each part of the
  domain. A Bool is a byte of 0 or 1, an Int a signed 32-bit integer, and the others but Weights 1,
  2, 3 or 4 floats. A Weights is three arrays, of unsigned 32-bit integers but for the last. The
  first is how many groups each point is in, and `count` is how many points there are. The second is
  the groups of every point in turn, each a place in `groups`. The third is the weights in the same
  order, as floats.
- `slots`: the names of the material slots, in order. Each is its length in bytes, an unsigned
  32-bit integer, then the name in UTF-8. The attribute `material` holds the slot each face is in.
- `groups`: the names of the [weight groups](Scene.md#weights), in order, as `slots` holds its
  names.

**A material is a record of its own.** `MaterialCodec` writes and reads its payload. Every material
the scene holds is written, though no item uses it. The payload has four fields:

- `surface`, `displacement` and `volume`: the terminal's shader, or `null` for none. A shader is
  `definition`, `version`, `inputs` and `position`.
- `nodes`: the pattern nodes by their names, each with `definition`, `inputs` and `position`.

`position` is where the [pattern graph](Scene.md#panels) shows the shader or the node: two
numbers, or `null` when it was never moved.

`inputs` holds the inputs an artist set, by their names, and no other. Each is an object of one
field, which says what feeds the input:

| Field | Holds |
|---|---|
| `constant` | `type`, MaterialX's name for the type, such as `color3`. `value`: a boolean, a number, an array of 2 to 4 numbers or a string, as the type has it. `colour_space`, which may be empty |
| `texture` | `file`, `colour_space` and `uvs` as strings. `wrap_u` and `wrap_v`: `repeat`, `clamp` or `mirror`. `filter`: `linear`, `closest` or `cubic`. `offset` and `uv_scale`, two numbers each. `rotation` in radians. `channel`: `all`, `red`, `green`, `blue` or `alpha`. `scale` and `bias`, four numbers each. `normal_scale`. `green`: `up` or `down` |
| `attribute` | `name`, the mesh attribute's |
| `output` | `node` and `output`, the pattern node's name and its output's |

**Each curve item stores its own curves.** Two items that share a `curve::Curves` are written
with a copy each, and read back as two.

**The parent is checked at commit.** A changed row is deleted and written again, and its children
still name it while that happens, so the reference is `DEFERRABLE INITIALLY DEFERRED`. The placement
in a row is the item's local placement, which is measured in its parent's space.

**Topology is stored index for index.** The vertices, edges and faces are the geometry's own
arrays, so a save and an open renumber no vertex, half edge or face. `BRep::INVALID_ID` is stored
as it is. The edges' numbers are not stored: an open numbers them from the pairs with
`BRep::numberEdges()`. An attribute on edges is written in that order, so each value reads back
on the edge it was on.

**Not stored:**

- **The run's ids.** An item's `id()` means nothing in another run. Its document id is
  stored instead.
- **Selection.** It describes what the user is doing, not what the document holds.
- **A vertex's edge.** Nothing in the editor sets it.

**Reading.** `store::Scene::read` replaces the whole scene, in the saved order, with the saved
document ids and parents, and nothing comes back selected. It returns a `type::Failure`, and
leaves the scene untouched, if any of the following is true. The reason names the document, then
the item or the other record at fault, then what is wrong with it. A null scene is a
caller's bug and throws `std::invalid_argument`.

- the file is not a database, or its `application_id` is not the editor's
- its schema version, or the type version of any record, is newer than this build's, or is one no
  build wrote
- an item's kind is not one this build reads
- a payload is missing a field its version defines, has one it does not define, or has a value
  of the wrong type or out of range. An `order` that is not one of the six is out of range
- a mesh names a geometry the document does not hold, or a mesh at version 2 or 3 has
  blobs of its own
- a mesh gives a material to a slot its geometry does not have, or names a material the document
  does not hold
- a geometry lacks one of its three blobs, or the `slots` or `groups` blob its version has, or has
  a blob its version does not define. An attribute's blob that is out of the numbering counts as one
- a blob's `count` does not fill it exactly, a number in it is not finite, or a Bool is neither 0
  nor 1
- an attribute's domain or type is not one there is, its name is empty or another attribute's,
  or it does not hold one value for each part of its domain
- the geometry fails `BRep::validate()`
- a geometry is one no mesh names, and no mesh, clip or box of a figure either, or a blob belongs to
  no geometry
- a curve item's blobs do not hold as many points, handles, weights and knots as its curves say,
  a type or handle type is not one there is, or `curve::validate()` refuses a curve
- a blob belongs to an item whose kind writes none
- `next_id` is missing or is not above every id the document holds
- an item's parent is not an item the document holds, or an item is its own ancestor
- a curve drives a property its owner does not declare, has no keys, or is newer than this build's
  curves
- a curve's keys do not fill their blob, are not finite, do not rise in frame, or have an
  interpolation that is not step, linear or Bezier
- a material's id is not a UUID in lower case, or is the nil one
- a deformer's kind is not one this build has, its item is not a mesh, its name is empty or
  another's in the stack, or its id is not one the document has given
- a deformer lacks a number for one of its kind's settings, has one for a setting there is not, or
  has one outside the setting's range
- a skin binds what is not a [joint](Scene.md#joints), a weight group its mesh's geometry does not
  have, or one group twice, or its method is not one of the two
- a blend shape's target is not one its mesh's geometry has
- a lattice's counts are not from 2 to 16, or its offsets are not one for each of its points
- a deformer bends by an item that is not a [lattice](Scene.md#lattices) of the document, or a
  [wrap](Scene.md#wraps) follows one that is not a mesh
- a wrap's binding is not whole, has a place on a vertex it does not hold, or has a number that is
  not finite. One that no longer fits its meshes is read
- a constraint's kind is not one this build has, its name is empty or another's, its id is not one
  the document has given, or it breaks one of [the rules of a constraint](Scene.md#constraints). A
  target or a pole the document does not hold is read, and the constraint is idle
- an image file's id is not a UUID in lower case, or its path is empty
- an image file's size or its pixels to a unit are not above zero, or a part's rectangle is not
  within the size
- a part is both a rectangle and a layer, a layer's frame has no pixels, or its PNG is not named by
  a path within the project
- a figure's slot stands on an item that is not one of the figure's joints
- a slot, an attachment or a skin breaks one of [the rules of a figure](Scene.md#figures), such as a
  region that shows an image part the document does not hold
- a skin of a figure owns a joint that is not in its figure, or one joint twice, or the figure wears
  two skins
- a mesh, a clip, a box or a path of a figure is bound to a joint of another figure, or a linked
  mesh has a source that is not a mesh
- a mesh of a figure is welded to what is not a mesh of the figure, to one mesh twice or in a loop,
  or by a distance below zero
- a clip ends at its own slot, or at one its figure does not have
- an id of an image part, a slot, an attachment or a skin is another record's, or is not one the
  document has given
- the timeline's rate is not a positive number, its range runs backwards, or its frame is
  outside the range
- the unit of length is a symbol this build does not have

A material's values are not checked against its shader's ranges, so a document with one out of range
reads. A material whose name an earlier one has reads with a number after its name, and the next
save writes that name. An image file reads the same way. An image file that is missing from the disk
does not stop a read, since its record is all a read needs.

**Writing.** `store::Scene::write` writes in one transaction. A write that fails at any point leaves
the document as the last save left it, and a document the write was making is removed. It returns
a `type::Failure` that names the document and gives the database's reason. A
database that is not a scene document, or that this build could not read, is refused rather than
overwritten.

**A save writes only what changed.** A `store::Scene` remembers the document it last wrote or read,
and for each item in it the item itself, its revision, its place in the order and its parent. A
write to that document:

- writes the row and the blobs of each item that is new, or whose revision has moved. A figure's
  slots, attachments and skins are written with it
- gives a new `position` and `parent` to each item whose place or parent alone changed, and writes
  nothing else of it. A parent belongs to the scene rather than to the item, so a change of parent
  does not move the item's revision
- deletes the row of each item the scene no longer holds, which takes its blobs with it
- writes the row and the blobs of each geometry that is new, or whose `BRep::changes()` has moved,
  and deletes the row of each geometry no mesh shows any more, a figure's included. A geometry the
  document holds keeps its id, and a new one takes an id above every id the store remembers
- writes the row of each curve that is new or whose keys changed, and deletes the row of each
  curve the scene no longer has. A curve belongs to the scene rather than to its item, so a key
  does not move the item's revision
- writes the row of each material that is new or differs from the one saved, and deletes the row of
  each the scene no longer holds
- does the same for each image file, whose parts are written with it
- writes the row of each constraint that is new, differs from the one saved or has another place in
  the order, and deletes the row of each the scene no longer holds. The first item a constraint
  poses holds its numbers, so a changed number writes that item's row too
- writes `next_id`, the timeline, the render settings and the unit of length

An item's material is written only for a slot its geometry has, and only when the scene holds the
material.

A material that would not read back as it is stops the write, and the reason names it. A constant
whose value is not of its type is one, and so is a number that is not finite.

A write to any other path, a document the store has neither written nor read, is written whole:
everything it held is deleted and every item is written. The next write after a write that
failed is written whole too, because the document may no longer hold what the store remembers.
`store::Scene::written()` says what the last write did.

An item's revision is `Item::revision()`, which [Scene.md](Scene.md#the-scene) describes. A change
that does not move it is not saved.

**Versions.** Two versions are kept apart:

- The schema version covers the tables. A change to a table is a new schema version, with a step
  that migrates the version before it.
- Each kind's type version covers its payload and its blobs. Any change to what a kind stores is a
  new version of that kind, with a step that migrates the version before it. A reader refuses a
  field its version does not define, so an older build refuses a newer document rather than
  dropping the fields it cannot read.

Schema version 1 has no `parent` column, and versions 1 and 2 have no `curves` table. Versions 1 to
3 have no `name` column, and versions 1 to 4 have no `views` or `renders` column. Versions 1 to 5
have no `geometry` or `geometry_buffers` table, and versions 1 to 6 have no `materials` table.
Versions 1 to 7 have no `deformers` table. Versions 1 to 8 have none of the tables from `images` to
`skins`, and so hold no figure. Versions 1 to 9 have no `deformer_buffers` table, and so hold no
wrap. Versions 1 to 10 have no `constraints` table, and so hold no constraint. A read takes an
older document as it is. Every item of a version 1 document is at the top of the scene, and nothing
in a version 1 or 2 document is animated. Every item of a version 1 to 3 document has an empty
name, and every item of a version 1 to 4 document is shown in the views and in renders. A version 1
to 6 document has no materials, and no mesh of a version 1 to 7 document is deformed. The first
write to it adds what it lacks and sets the version to 11, in the same transaction as the rest of
the write.

The geometry is at version 4, and a mesh and a figure at version 3. The other kinds, the materials,
the deformers, the image parts, and a figure's attachments and skins are at version 2. The curves,
the constraints, the image files and the slots are at version 1. A mesh of a figure at version 1
has no `welds`, and reads as one with no weld. The other kinds of attachment have the same fields
at both versions. An image part at version 1 has no `layer`, and its row is written at version 2
when its image file changes. A skin at version 1 has no `skinning`, and reads as one that follows
no joint. A material at version 1 has no `position` on its shaders and nodes, and reads with none.
Its row is written at version 2 when the material changes. A geometry at version 1 has its three
blobs alone, and reads with no attributes, so every face is flat. One at version 2 has no `slots`
blob, and reads with no material slots. One at version 3 has no `groups` blob and no weights, and
reads with no weight groups. A mesh at version 2 has no `materials`, and reads with none on any
slot. A figure at version 2 has no `lit`, and reads as one that is not lit. The first write to the
document writes every geometry at an older version again at version 4, under its id, whether it
changed or not. A row at version 1 of its kind has no `order` in its payload, and its item turns in
`XYZ`. A mesh at version 1 has an empty payload and holds its geometry's three blobs in `buffers`,
so each one reads back with geometry of its own. A read takes such a row as it is. The first write
to the document writes every row at an older version again at its kind's version, whether its item
changed or not.

**Reading sets the frame.** Once a document is read, its timeline's frame is the current one,
and no edit is pending. A read changes no item's values, which
[Animation.md](Animation.md#evaluating-a-frame) describes.

Background: [ADR-0101](../adr/editor/0101-editor-a-scene-document-is-a-sqlite-database.md),
[ADR-0102](../adr/editor/0102-editor-scene-records-are-rows-with-json-payloads.md),
[ADR-0103](../adr/editor/0103-editor-items-have-persistent-document-ids.md),
[ADR-0104](../adr/editor/0104-editor-the-scene-evaluates-a-hierarchy-of-items.md),
[ADR-0105](../adr/editor/0105-editor-animation-is-scalar-curves-on-item-properties.md),
[ADR-0218](../adr/editor/0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md),
[ADR-0339](../adr/editor/0339-editor-one-record-for-each-image-file-holds-its-parts.md)

### Layers of painted files

A part of an image file can be a layer of a painted file. Its pixels are in a PNG of the project, in
`assets/layers/`, and whatever shows the part reads that PNG. The painted file is not needed to
show, render or export the scene. The payload's `layer` holds what the painted file said of the
layer when it was last read:

| Field | Holds |
|---|---|
| `id` | The number the painted file gives the layer, or `null` when it gives none |
| `name` | The layer's name in the painted file |
| `frame` | The rectangle of the painting its PNG covers: the left, the top, the width and the height in pixels. The left and the top are below zero for one that starts before the canvas |
| `image` | The PNG, by its path from the project's directory. It cannot be a whole path, nor climb out of the directory, by the [manifest's rule for a scene](#projects) |
| `missing` | `true` when the painted file no longer had the layer |

- **A PNG is named by its content**, as at least 32 hexadecimal digits in lower case. A layer
  painted again therefore has another PNG, and an undo finds the pixels it had.
  `store::Layers::keep()` writes one, and takes the name from the size, the channels and the pixels.
  Layers that are alike share a PNG.
- **A PNG has 8 or 16 bits a channel**, as the painted file has. The layers of a file of 32 bits are
  linear, and are kept as sRGB in 16 bits, without what is above white.
- **Save As copies the PNGs to the new project**: those of every layer the scene has had since it
  was opened. An undo after it therefore finds them. A PNG that is not there is left out, and the
  log names it. The painted files stay where they are.
- **A save removes the PNGs that nothing uses.** It runs once the scene is saved. An autosave, an
  open and a render remove nothing.
- **What a save keeps** is the PNG of every layer the scene has had since it was opened, because the
  history can put any of them back. One whose layer has gone is therefore removed by the first save
  after the project is opened again. It also keeps each that a material or an image file names
  directly, and each that another document in `scenes/` or `autosave/`, or in the manifest, names.
- **Nothing is removed when one of those documents cannot be read.** The save still succeeds, and
  the log says why the PNGs are kept.
- **A file in `assets/layers/` with any other kind of name** is never removed.

Background: [ADR-0355](../adr/editor/0355-editor-each-layer-is-kept-as-a-png-of-the-project.md)

## Open, Save and Save As

- The current project starts as the directory `Vertical3D/project` in the user's documents
  folder, which `engine::documentsPath()` gives. A save makes it. An editor with no identity,
  as in a test, starts it beside the executable instead.
- **Open** (Ctrl+O, or File > Open) shows the platform's file dialog, filtered to `.json`, to
  pick a project's manifest. A successful open makes that project current and clears the history.
- **Save** (Ctrl+S, or File > Save) writes to the current project without asking.
- **Save As** (File > Save As) shows the platform's save dialog. The name typed is a new project
  directory, which must not exist yet. A successful write makes it the current project. The images
  a figure shows stay where they are, and the scene names them from the new project. The PNGs of
  [layers](#layers-of-painted-files) are copied to it.
- **A save that fails is refused**, Save, Save As and the Save answer alike. `Project` and
  `Document` return the store's `type::Failure`. The notice gives its reason, which names the
  file or directory that could not be written, and a script that saved stops there. The project
  stays dirty.
- **An open that fails is refused** the same way. The notice gives the reason, which names the
  manifest or the scene, and the document is left as it was.

**Choosing a file.** Every menu item that needs a file asks for it through
`app::project::FileChoice` in `src/app/project/`, which shows the platform's dialog with
[`ui::shell::FileDialog`](../api/ui/ShellComponents.md#filedialog). The items are Open, Save As,
each import and export, the images of a figure, and the export and import of a workspace.

- **The command returns while the dialog is up.** `Controller::tick()` calls
  `FileDialog::update()`, which carries out the rest of the command once the user has answered.
- **The dialog starts in the directory that holds the project**, or in the project's own for an
  export. A directory that does not exist is replaced by the nearest above it that does.
- **A name typed with none of the format's extensions is given the first.** The platform asks before
  it answers with a file that exists. It is not asked about the name an extension makes, so the
  editor's prompt asks before that one is replaced.
- **A cancel does nothing.** A dialog that fails, or one asked for while another is up, is refused
  with the reason.
- **A script passes a path instead.** A headless editor has no dialog.

**Autosave.** While the project has unsaved changes, the editor autosaves it every 60 seconds
(`Document::autosaveInterval`). An autosave writes the scene's changes into a recovery
database, `autosave/<scene file>` in the project directory, and never into the scene's document.
It goes through a store of its own, so after the first it writes only what changed since the
last autosave.

- **A save removes the recovery database**, because the document then holds everything it did.
  Discard at the prompt that asks before discarding removes it as well, and so does a close
  with nothing unsaved.
- **A close with changes still unsaved keeps it.** That is what a crash leaves too.
- **Recovery is offered** when the recovery database is newer than the scene's document, or
  has no document beside it: after a project is opened, and at startup for the default
  project. Recover reads it into the scene and leaves the project dirty, because the document
  does not hold it. A recovery that fails is refused with its reason, and the scene is left as it
  was. Discard removes it.
- **An autosave that fails** is logged as a warning with its reason, and the next one tries again.
  Nothing asked for it, so no notice is shown. A startup script waits for the answer, as
  [Scripting](Scripting.md) says.

**The dirty flag.** The project is dirty when the history is anywhere but where it was at the last
save or open. The window caption names the project directory, and ends in ` *` when it is dirty.
[Commands and undo](CommandsAndUndo.md#the-saved-position) states the rule.

**Asking before discarding.** Open, the quit command (Escape, or the menu) and closing the window
all ask first when the project is dirty. A prompt offers three answers:

- **Save** writes the project to its current directory and then continues. A write that fails
  stops the open or the quit, and the project stays dirty.
- **Discard** continues without writing.
- **Cancel** does nothing.

A clean project does not ask. A close that arrives while the prompt is up is ignored. The prompt
is `ui::shell::Prompt`, driving the `prompt` container laid out in `data/vgui.json`. Its three
buttons send `project::prompt::answer0` to `answer2`. The tools still take clicks beside it.

Open asks before it shows the file dialog. The editor's other windows take changes while the dialog
is up, so changes made to a clean project by then are asked about before the chosen project is read.

## Importing

File > Import > glTF (`project::import::gltf`) chooses a `.gltf` or `.glb` file, and File >
Import > USD (`project::import::usd`) a `.usd`, `.usda`, `.usdc` or `.usdz` stage. Either puts
the file's scene into the document as one change, which one undo takes out again. The items at
the top of the import become the selection. `Document::importScene()` does the work, so anything
that calls it gets the same import. A script imports a file it names through
`project::import_scene`, as [Scripting.md](Scripting.md#commands-a-script-can-run) describes.

File > Import > Texture Set reads images into a material instead, as [Texture sets](#texture-sets)
describes.

The file is read by `interchange::gltf::read()` or `interchange::usd::read()`, described in
[api/Interchange.md](../api/Interchange.md), and `editor::importScene()` in
`src/scene/exchange/Import.h` makes the items from either:

- **Kinds.** Each node becomes one item: a mesh, a camera, a light or a curve when it carries
  one, in that order, and a group when it carries none. A node that carries more than one
  becomes the first, with the others as its children. Each item takes its node's name, with a
  number after it when another item has it, as [Scene.md](Scene.md#the-scene) says, and its
  node's rotation order.
- **Meshes.** A mesh is built with `brep::build::mesh()`. glTF stores only triangles, so each pair
  that was a quad is joined back into it, unless the two hold different values where they meet.
  USD keeps the file's polygons. Nodes that share a mesh give items that share one geometry. A
  mesh that cannot be built, such as one with three faces on an edge, leaves its node a group.
- **Attributes.** Each value a file gives a point, a face or the whole mesh is put on every
  corner it covers, so welding a file's split points keeps each corner's own.
  - **Normals** light the mesh as the file lit it, through `brep::setNormals()`: faces flat or
    smooth, edges sharp, and a custom normal on each corner the flags do not derive. A mesh
    without normals has every face flat.
  - **UV sets and colours** are layers on the corners. The first UV set is named `uv` and the
    first colour `color`, and the others keep the file's names. A colour the file holds on its
    points or for the whole mesh goes back onto the points when every corner at each point holds
    the same.
  - **Other attributes** are layers of their own type, flags, whole numbers or one to four
    floats, under the file's names. One the file holds on its points or for the whole mesh goes
    back onto the points as a colour does.
  - **Creases** go on the edges and vertices the file's points became.
  - **Left out, with a note:** an attribute that does not hold one value for each part of its
    domain, and one whose name another attribute of the mesh has. The names of the layers the
    editor gives a meaning are taken too, such as `material`, `weights`, and those of targets and of
    a held shape. A crease at points no edge joins is left out too.
- **Materials.** Each material of the file becomes one of the scene's, as
  [below](#imported-materials).
- **Joints.** A node that a skin names becomes a [joint](Scene.md#joints), and any other stays the
  kind it was. A mesh, a camera or a light that the node holds goes beneath the joint.
  - The joint rests where the file places its node, and its keys are measured from that rest. A
    scale of zero on an axis is no rest. The joint then rests at a scale of 1 there and is scaled to
    zero from it.
  - A file holds no bones, so `lengthen()` in `src/scene/exchange/Joints.h` gives each joint a
    length and an axis. The bone runs to where the first joint directly beneath it rests, along the
    axis nearest to it. A joint with none beneath it takes both from the joint above it.
- **Skins.** `exchange::Skins` gives a mesh that wears a skin its [weight groups](Scene.md#weights),
  and its item a [skin](Scene.md#skins) that follows the joints.
  - The geometry has a group for each of the skin's joints, named after it, with a number when two
    joints share a name. A point's weights are its shares, which sum to one. A point the file gives
    no weight is in no group, and stays with the mesh.
  - The bind is the file's, whatever pose the joints rest in, so the mesh shows as the file poses
    it. The method is the file's too.
  - Two nodes that show one mesh with two skins give two items of one geometry. The groups have the
    names of the first skin's joints, and each item binds them to its own.
  - A file splits a point for its normals or UVs, and welding makes it one again. Points in one
    place that follow different joints, such as those of two closed lips, stay apart.
  - A joint whose matrix is not finite moves nothing, and a skin that does not fit its mesh is left
    out. Each has a note.
- **Cut-out figures.** A glTF file can hold cut-out rigs, as
  [api/Models.md](../api/Models.md#cut-out-rigs-in-gltf) describes. The classes of
  `src/scene/exchange/cutout/` make each one a [figure](Scene.md#figures).
  - The node above the rig's first joints becomes the figure, under the rig's name. A figure item is
    made when no node stands there, or when that node is a joint of another figure.
  - Each joint's node becomes a [2D joint](Scene.md#2d-joints) beneath the joint above it in the
    rig. Its rest is where the rig's setup has it. A scale of zero on an axis is no rest, so the
    joint rests at 1 there and is posed to zero. A node between two joints stays beneath the first.
    The joints come into the scene in the rig's order, which need not be that of the nodes.
  - The slots, attachments and skins become the figure's, with the figure's light switch. A point
    that follows several joints keeps its weights, and each joint its bind. The points are moved
    into the space of the slot's joint, and the binds with them.
  - An image a rig shows part of becomes an image file with a part for it. A part is whole pixels. A
    region that is not shows the nearest that is. A mesh shows the smallest part that holds its own,
    and its UVs are drawn in to match. A file the scene has a record of already gains the parts it
    lacks. The import is refused when a part the scene has is outside the image as it is now.
  - The keys of one clip go on the joints, measured from their rests. It is the figure's first, or
    the one a script names. An angle past half a turn is kept.
  - Geometry has at most one triangle on each side of an edge. A triangle that would be another is
    turned over, or gets points of its own, with a note.
  - **Left out, with a note:** the other clips, constraints and events, and the keys of slots, of
    what joints inherit, of a mesh's shape, of sequences and of the draw order. An attachment whose
    image is in no file is left out too. Names that two joints, slots or skins share are numbered.
- **Blend shapes.** `exchange::shape::Shapes` gives a mesh's geometry a
  [target](Scene.md#blend-shapes) for each of the file's, under the same name. Each item of the mesh
  has a blend shape for each target, with its node's weight and the weight's keys. The blend shapes
  run before a skin, as both formats play them.
  - A file keys every weight of a node when it keys one. A weight whose keys all hold one value
    therefore has that value and no curve.
  - Points in one place that a target moves apart stay apart, as those that joints part do.
  - A target's turns of the normals are not read, since a blended mesh's normals follow its points.
  - A weight is held from -10 to 10. A target without an offset for each point, or keys that do not
    match the targets, are left out. Each has a note.
- **Cameras and lights.** A file's camera or light points along -z and the editor's along +z, so
  each is turned half a turn about its own y. Its children and its keys are turned back, so they
  stay where the file put them. A perspective angle is taken across the picture's shorter side.
  A lens or an emission outside the editor's ranges is replaced by a new camera's or light's.
- **Curves.** A node's curves become one curve item that renders, at the file's width, or at a
  new curve's width when the file gives none, because curves a file holds are ones its tool
  draws.
- **Keys.** A key at a time in seconds goes on the frame at that time, at the timeline's rate. A
  rotation's keys become Euler angles, each set the one closest to the key before. Linear and
  step keys keep their interpolation. A cubic spline becomes Bezier keys, with the file's
  tangents as slopes for a translation or a scale, and automatic slopes for a rotation. Keys on
  a node's camera or light go on its camera or light item. A yfov goes on `lens.fov`, taken
  across the picture's shorter side, and a magnification's height on `lens.extent`. A clipping
  goes on `lens.near` and `lens.far`, and a colour on `emission.red`, `.green` and `.blue`. An
  intensity goes on `emission.intensity`. A cone goes on `emission.cone` and on
  `emission.delta`, the outer cone less the inner. A weight goes on its blend shape's `weight`, with
  the file's tangents as slopes. The timeline's range is not changed.
- **Units.** A file is read in metres, a USD stage scaled by its own `metersPerUnit`. Every length
  is then scaled into the document's unit of length by `interchange::rescale()`: points, positions,
  targets' offsets, translation keys, the moves of a skin's binds, curves and their width, and a
  camera's clipping and extent. A figure's joints, bones, attachments and keys are scaled too.

Background: [ADR-0140](../adr/editor/0140-editor-a-project-names-its-unit-of-length.md),
[ADR-0332](../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md),
[ADR-0334](../adr/editor/0334-editor-a-joint-is-keyed-from-its-rest-each-skin-keeps-its-bind.md)

What the file holds that the editor cannot, such as points keyed at each frame or a mesh of lines,
is logged as a warning, one line each, and the outcome counts them. A file that cannot be read, or
that holds neither an item nor a material, is refused, and the document is left as it was.

Background: [ADR-0122](../adr/editor/0122-editor-import-gltf-and-usd-as-scenes-of-items.md)

### Imported materials

A file's materials are read as OpenPBR's, as [api/Interchange.md](../api/Interchange.md) describes.
`look::importMaterials()` in `src/scene/look/Imported.h` makes them the scene's:

- **Every material is kept**, whether a mesh wears it or not, under the name the file gives it. A
  name that is taken gains a number, as [Scene.md](Scene.md#materials) says. Each has a new id, so
  a file imported twice gives two of each.
- **Slots.** A mesh's slots become its geometry's, and each face is in the slot it was in. Each item
  of the mesh wears the material the file gives each slot. Triangles in different slots are not
  joined into a quad.
- **UVs and attributes.** An import names a mesh's first UV set `uv` and its first colour `color`,
  so what reads them by the file's names reads those layers. A texture that names a UV set its mesh
  does not have reads the first, because Blender renames that set in a stage and not in its
  materials. When meshes that share a material would each need another name, the file's name is
  kept, and a note says so.
- **A surface that is not read**, such as one in OSL, leaves a material of OpenPBR's defaults. The
  mesh still wears it, and it can be edited.
- **A value that is not finite** is left out with a note, since a document cannot save it.

**A texture names its file where it is**, by its whole path, and nothing is copied. An image with
no file of its own, inside a `.glb`, a `.usdz` or a data URI, is written into the project's
`assets/textures/` folder, and the texture names it there. The import makes the folder when the
project does not have it.

- `keepImages()` in `src/document/HeldImages.h` writes them. Only an image that a material names or
  a figure shows is written.
- A file's name for an image is not trusted, and no image is written outside the folder. A character
  that a file name cannot have becomes `_`, those between directories among them.
- A file already there with the same bytes is used as it is. One with other bytes is left alone,
  and the new image's name gains `_1`, `_2` and so on.
- Undoing the import leaves the images, so that a redo finds them. A project saved under a new name
  still names them in the folder they were written to.
- An image that cannot be written refuses the import.

Background: [ADR-0326](../adr/scene/0326-interchange-files-carry-the-editors-openpbr-materials.md)

### Texture sets

File > Import > Texture Set (`project::import::textures`) chooses one image of a texture set. The
whole set is read into a new material, named for the set, which every selected mesh then wears on
every face. It is one change, and one undo takes it back. `Document::readTextures()` does the work.
It takes a folder too, and can also:

- read by a preset it is given the name of;
- read one set of a folder that holds several, by its name, without which such a folder is refused;
- read into one of the scene's materials, whose other inputs it leaves alone.

A script does each of these with `material::read_textures`, as
[Scripting.md](Scripting.md#materials) describes.

**The presets** are the library's defaults and the project's own, each a `.json` file in
`presets/textures/` in the project's directory. A project's preset that has a default's name takes
its place, and any other is used only by name. One that is not sound is logged as a warning, and
stops no other. [api/Materials.md](../api/Materials.md#texture-sets) describes
the document and how a set is found.

**What is left out**, such as an ambient occlusion, is logged as a warning, and the notice counts
the notes.

**A colour is in the space** its file states, or else its preset's. The editor uses the built-in
colour configuration, which has no file rules to follow.

**A texture names its file by its whole path**, since a render takes a relative one from the working
directory.

Background: [ADR-0325](../adr/scene/0325-materials-texture-sets-are-read-and-written-by-presets.md)

## The scene an export writes

`editor::exportScene()` in `src/scene/exchange/Export.h` makes an `interchange::Scene` from the
document, for a writer to write. It is the import reversed, so importing the scene it makes gives
the document's items back, where they were at every frame.

- **Nodes.** Each item becomes one node, parents before their children, with its name, its flags,
  its placement and its rotation order. A mesh's node names a mesh, a camera's a camera, a light's a
  light, a curve item's curves, and a group's nothing. A [lattice](Scene.md#lattices) is written as
  a group, with a note, since no format holds one. Items that share a geometry name one mesh when
  their materials, their targets and the joints that move them are the same. A camera or a light is
  turned half a turn about its own y, and its children are turned back.
- **Meshes.** Faces run counter-clockwise. `normals` gives each corner the normal it is lit by.
  Each UV and colour layer is carried on the part that holds it, in the mesh's order, so the
  first UV set and the first colour are first. Creases are carried on their edges and points.
  Every other layer on points, faces or corners is carried on its part among the mesh's others,
  and one on edges is left out with a note.
- **Materials.** Every material of the scene, worn or not. A texture names its file by its whole
  path. A mesh has its geometry's slots, each with the material the item wears in it, and its
  `material` layer is the faces' slots.
- **Cameras and lights.** A lens is given for a picture of the render's size. Its angle runs
  from the bottom of the picture to the top, its aspect is the render's, and an orthographic
  extent is half the width and half the height. A spot light's cones are its cone, and its cone
  less its soft edge.
- **Keys.** A key goes at its frame over the timeline's rate, in seconds, and the timeline's rate,
  start and end are given. Each part of an item that curves drive is one channel. It keeps the
  curves' keys when it can hold them exactly: every curve of more than one key is keyed on the
  same frames, and the part follows from its curves by a sum. Every part does but a rotation, and
  but the angle of a picture taller than it is wide. Step keys then make a step channel, linear
  keys a linear one, and any mix of linear and Bezier keys a cubic spline, a linear key's tangents
  along its line. Otherwise the channel is the part's value on every frame from its first key to
  its last, as linear keys, and a rotation is always so, as a quaternion.
- **Skins and other deformers.** What a mesh's deformers do is written as [below](#deformed-meshes).
- **Figures.** A cut-out figure is written as [below](#figures-in-an-export).
- **Units.** Every length is scaled into metres from the document's unit.

Background: [ADR-0295](../adr/scene/0295-interchange-the-gltf-writer-is-the-reader-reversed.md),
[ADR-0296](../adr/scene/0296-interchange-the-usd-writer-is-the-reader-reversed.md)

### Figures in an export

glTF holds a [figure](Scene.md#figures) as a rig of `V3D_rig`, by the rules of
[api/Interchange.md](../api/Interchange.md#rigs-written-as-gltf). `cutout::Exported` in
`src/scene/exchange/` makes each figure of the scene an `interchange::figure::Figure`. USD holds no
rig, so a figure is written there [as meshes](#figures-as-meshes). RIB has [the parts a render
shows](#rib-export) at one frame.

- **The rig is the one the views draw**, which `figure::Translation` makes. It has the figure's
  joints, slots, attachments, skins, mesh targets and light switch. The order of each is the
  figure's, so a file read and written again gives the same rig.
- **A joint is a node at its rest**, beneath the node of the joint above it, with whatever else
  hangs from it. The nodes of the roots are beneath the figure's.
- **The joints' keys are one clip of the figure**, called `animation`, and no channels of the scene.
  - A value is measured in the parent's space, so the rest is in it. The keys are the curves' own
    where one channel can hold them, as for any item. A rotation is one angle, so its keys are kept
    too, however far it turns.
  - An engine that reads `V3D_rig` turns a joint as the curve does. Another tool turns its node by
    quaternions, so it can stand a few degrees off between two keys of a steep curve.
  - A translation, rotation, scale or shear that is posed away from the rest and has no curve gets
    one key at frame 0. The clip then shows the pose.
  - A file's time starts at 0. A part with keys before frame 0 is sampled on each frame from there.
  - A figure with nothing keyed or posed has no clip.
- **An image is named by its whole path**, which `store::fileOf()` finds from the project. A `.glb`
  holds it, and a `.gltf` has it in the folder beside the file.
- **A figure hidden in the views or in renders** is written with those flags on its node, as any
  item is.
- **What the file has no place for** is not written. That is the ids of records, the names of image
  parts and an image's pixels to a unit. It is also each image nothing shows, and the edges an
  artist set in a mesh.
- **With a note:** the skin the figure wears, when it is not the default one. A figure with no
  joints is written as a group.
- **An import reads one clip and the joints' keys alone**, as [above](#importing), so constraints,
  events and other clips of a file it came from are not in the export.

Background: [ADR-0341](../adr/scene/0341-interchange-an-imported-scene-holds-the-engines-rigs.md),
[ADR-0332](../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md)

### Figures as meshes

A USD stage has the picture and the motion of a figure, and not its rig. `drawn::Drawn` in
`src/scene/exchange/` gives the figure's node a node for each part the figure shows, named after its
slot, beside the nodes of its joints. An import of the stage makes mesh items of them, and no
figure.

- **A part is made as a render makes it**, from the skin the figure wears, by `figure::Surfaces`. It
  has one UV set and no normals, and the image it shows is copied beside the stage. An attachment
  that is not shown, and a slot that shows none, has no node.
- **How a part moves** is worked out over every frame of the timeline. `drawn::Form` takes the
  simplest form that puts each point where `rig::parts()` does:
  - A mesh that joints weight wears a skin of the joints' nodes.
  - A region, and a mesh that is not weighted, has keys of its node's placement at each frame, from
    the joint of its slot. The joints' own nodes are not above it.
  - Any other part has its points at each frame. That is one whose joint is sheared, or does not
    take the whole of its parent so that no turn and scale give its place. It is also a weighted
    mesh with such a joint. A part that no frame moves has its points once.
- **A clipped part has the shape its clip leaves**, and one with nothing left has no node. A mesh
  has the same faces at every frame, so `drawn::Clips` looks for a cut that stays on the part as
  both move. When the clip moves over the part, the mesh keeps the cut of the first frame that
  leaves something of it, which goes with the part. The note names the slot and the frame.
- **moya draws the parts in their order.** Each node says its figure's number, its slot's place in
  the draw order and whether it is seen and lights nothing, as
  [Interchange.md](../api/Interchange.md#writing-usd) describes. The figures are numbered from 1 in
  the scene's order.
- **Another program goes by a gap.** Each part stands in front of the one before it, along the
  figure's z axis. The gap is 16 of the smallest steps that a number of the scene's size can take,
  about two millionths of it. The scene's size is the diagonal of a box round its origin, its items
  and its figures' parts, over every frame. Seen from behind, the parts are in the reverse order.
- **A part has two materials.** The network is `figure::Look::material`, which holds every blend
  mode. The preview, `figure::Look::preview`, has the image, the colour and the alpha with no
  pattern, for a tool that does not read MaterialX. It shows a part of any blend mode as a normal
  one. Its tint multiplies light, so a tinted part is a little lighter or darker than in the views.
- **A part is hidden** by the flags of the joints from its slot's up to the figure. The figure's own
  node hides all of it.
- **One note for each figure** says that it is written as meshes. It gives the gap when there is
  more than one part. It names the slots whose blend mode a preview does not show, those that keep
  one cut while their clip moves, and those that are white because their image cannot be read. A
  joint whose shear or inheritance a node cannot hold is noted only when an item that is not a 2D
  joint hangs from it. A figure that cannot be made a rig is written as its joints alone, and its
  note says why.

Background: [ADR-0333](../adr/editor/0333-editor-exports-bake-only-the-deformation-a-format-lacks.md)

### Deformed meshes

No format holds the editor's deformers. An export keeps what the format can hold of what they do,
and bakes the rest. `Deformation` in `src/scene/exchange/` works it out for each mesh item with a
deformer on. `Bending` runs the deformers there, at each frame something moves what they make, with
what they read of other items at that frame.

- **A [blend shape](Scene.md#blend-shapes) is a target**, under its target's name, and its weight is
  the node's. The weight keeps its curve's keys as a channel does, and is sampled on each frame
  where keys cannot hold it. Blender's importers give each a range from 0 to 1, so it shows a weight
  outside that at the nearer end until the range is widened. A target that two blend shapes of one
  item add is written for each, and the second name gains a number.
- **What nothing blends with is not written**, and has no note. That is a target no blend shape of
  the item adds, and a held shape. It is also a blend shape that is off, or whose target the
  geometry does not have.
- **A [skin](Scene.md#skins) that runs last is a skin**, and so is one with only blend shapes after
  it. The rules are [below](#skins-in-an-export).
- **Any other deformer is baked.** One that does not move is part of the mesh's points and normals.
  What moves is, in USD, the points and normals at each frame, from the first key to the last of the
  curves that move the deformers or the items they read. A curve on a lattice's points is one of
  them. One that moves a mesh and its lattice together is not, nor is one that moves a mesh and the
  one it wraps. In glTF it is fitted targets, named
  `baked`, whose weights are keyed on each of those frames. The mesh at rest is the shape at the
  first frame.
- **A [wrap](Scene.md#wraps) that does not fit** its meshes moves nothing, so it is left out with a
  note that says why.
- **A blend shape with another deformer after it** is kept when no such deformer moves and every
  point then stays within reach of its place at every frame. Its target is the offset as those
  deformers bend it. Otherwise it is baked with them. In USD a mesh with points at each frame keeps
  no blend shape, since a reader need not play both.
- **An item with a baked deformer has a mesh of its own.** Items that show one geometry with the
  same targets and materials share a mesh, each with its own weights.

**Reach** is how far a point may be from where the editor shows it: `Deformation::POINT`, a 2,000th
of the size of the box round the geometry the item holds, from corner to corner. A mesh that fills a
picture of 2,000 pixels is then off by a pixel at most. A normal may be off by five degrees, which
is `Deformation::NORMAL`. The points alone would leave the normals of a strong sway off by eleven.
Holding them to two degrees takes nearly half as many targets again.

**The fit** is `fit()` in `Fit.h`, a principal component analysis of the motion. It keeps the
directions that hold the most, and as few as both distances allow. A direction the motion follows
both ways is two targets, because Blender holds an imported weight between 0 and 1.

`Baking` tells the exporter which of the two a format takes. `Kind::blends()` says which kinds of
deformer are blend shapes.

#### Skins in an export

Both formats play a mesh's targets first and then one skin. `Skinned` in `src/scene/exchange/` finds
the last skin that only blend shapes run after. What is beneath it is baked as above into the mesh
the skin bends:

| Beneath the skin | glTF | USD |
|---|---|---|
| Nothing, or blend shapes alone | The skin, with the blend shapes as targets | The same |
| A deformer that does not move | The skin, on the mesh as that deformer bends it | The same |
| A deformer that moves, or another skin | The skin, on a mesh with fitted targets | All baked into points at each frame |

- **USD has no skin beside points at each frame**, because OpenUSD's own baking of a skin does not
  read such points.
- **A blend shape after the skin is written beneath it**, in both formats, as a target with its name
  and its weight. The skin is kept, so a game can pose the character.
  - `shape::beneath()` turns the target's offsets back through the skin, so that the skin turns them
    into those the artist made. A dual quaternion skin is linear in glTF, so there they are turned
    back through the linear one.
  - The skin's pose is the one at the frame where that blend shape's own weight is furthest from
    zero, and the first of several. Alone, the shape is exact at that frame. At another pose it
    follows the joints, so it differs from the editor's.
  - **A direction the skin flattens at a point is left out** of the point's offset. It is one that
    the skin makes shorter than a quarter, `shape::FLAT`, as a far twist does halfway between two
    joints. Turned back, an offset along it would be over four times as long, and further from its
    place at most other poses than no offset is.
  - One note for each item names its blend shapes. It gives the furthest a point is from where the
    editor shows it, over the frames, with every blend shape and the change of the skin's method in
    it. There is no limit to that distance.
- **A skin with any other deformer after it is baked** with that deformer, in both formats.
- **The joints are always written**, with their keys, so what is beneath them still moves. The note
  of a baked skin says that the file's joints do not move the mesh.
- **The skin** names the nodes of its joints, with the matrices of its binds. It is named after the
  joint at the top of the chain. Items whose skins are the same share one, and share a mesh when the
  rest of it is the same too. A group whose joint the scene does not have is left out, so its share
  goes to the point's other joints. A skin that follows no joint moves nothing, and is not written.
- **The normals are those of the mesh before its joints move it.** What plays the file turns them
  with the joints, as a game and `moya.exe` do. The editor and its renders find them from the bent
  points, so a mesh that bends far is shaded a little differently there. Its shape is the same.
- **A joint bound at two poses** by one skin has a second node, beneath the joint and where it
  stands, because a skin names each node once.
- **Reach is measured after the skin.** What is fitted beneath one is held closer by the most that
  any joint makes the mesh larger.
- **A dual quaternion skin** keeps its method in USD. glTF has only the linear one, so it gets a
  linear skin, and a note gives the furthest any point then is from where the editor shows it, over
  the frames. In USD a note says when a joint is scaled from where it was bound, because
  OpenUSD splits the scale about the skeleton's origin and the editor about the mesh's.

Background: [ADR-0333](../adr/editor/0333-editor-exports-bake-only-the-deformation-a-format-lacks.md),
[ADR-0336](../adr/editor/0336-editor-a-skin-blends-linearly-or-by-dual-quaternions.md),
[ADR-0352](../adr/editor/0352-editor-a-shape-after-the-skin-is-exported-beneath-it.md)

## Exporting

File > Export > glTF (`project::export::gltf`) chooses a `.glb` or `.gltf` file to write, File >
Export > USD (`project::export::usd`) a `.usda`, `.usdc`, `.usd` or `.usdz` stage, and File >
Export > RIB (`project::export::rib`) a `.rib` file. The dialog starts in the project's
directory, as [Choosing a file](#open-save-and-save-as) says. An export makes the file's directory
when it is missing. An export changes nothing in the document, so it is not in the history and
leaves the project as clean or as changed as it was.

A script exports through `project::export_scene`, whose `file` chooses the format by its
extension, as [Scripting.md](Scripting.md#commands-a-script-can-run) describes. The menu's three
entries are not commands a script can run.

`Document::exportScene()` writes glTF and USD. `editor::exportScene()` in
`src/scene/exchange/Export.h` makes an interchange scene, and
`interchange::gltf::write()` or `interchange::usd::write()`,
described in [api/Interchange.md](../api/Interchange.md), writes it. It gives the writer
MaterialX's libraries, and the colour conversion and the images of `api/material/textures`. The
images of a `.gltf` or a stage go in a folder beside it, named after it with `_textures`. A glTF
file is written in metres, and a stage in the scene's unit of length. What the scene holds that the
file cannot, such as a curve in glTF, is logged as a warning, one line each, and the notice counts
it. Each deformer that was baked is logged and counted the same way.

## RIB export

The RIB export writes the scene as RenderMan RIB, and names the picture rendering it writes
beside it, with the extension `.png`. The export is one-way: nothing reads it back into the
editor. The scene document stays the editor's own format, and the offline renderer reads RIB.

`RIBExportVisitor` sends these requests to a RIB handler, and the export's handler is a
`rib::Writer`:

- RIB's structure comments, which `writeShot()` writes, then the picture: a `Format` of the
  render settings' size, their `PixelSamples` along each axis, and their device as
  `Option "moya" "string device"`, `cpu` or `gpu`, with no `Hider`. A `Display`
  names the file the picture is written to, which for the export is the `.png` beside it. A
  `Display` of type `framebuffer` names no file, for a render whose picture stays in the editor
  ([Rendering.md](Rendering.md))
- the camera as a `Projection` (orthographic or perspective), `ScreenWindow`, `Clipping` and
  `Transform`. When exactly one camera item is selected the export renders from it, through
  `profile_of()`, from where the scene's evaluation puts it. Otherwise it renders from the
  active view's shot. With no active view, as in a headless run, it renders from the first
  camera item, and a scene with none is refused. Either way the camera takes the picture's size
  and frame aspect
- after `WorldBegin`, a block for each material that a rendered mesh or a figure's part wears. Its
  `Bxdf "materialx"` names the MaterialX document the export writes and the material in it, and
  its `Attribute "moya" "string materialName"` gives the scene's name for it. A blended one has
  `"int blend" [1]` in that attribute too. Then
  `Attribute "moya" "string[1] materials"` lists one slot with no material, for whatever lists no
  other
- inside `WorldBegin` and `WorldEnd`, every light first, as a `LightSource` of RI's standard
  shader for its type: `pointlight`, `distantlight` or `spotlight`. Each has its `intensity`,
  its `lightcolor`, and a `from` in world space where the scene's evaluation puts the light. A
  distant or spot light has a `to` one unit along its +z axis in the world, and a spot light its
  `coneangle` and `conedeltaangle`. A scene with no light gets a `distantlight` from the camera's
  eye, shining the way the camera looks, so that what it sees is lit
- then the hierarchy, as nested `AttributeBegin` blocks. Each item's block has an identifier
  name, the item's own, and a `ConcatTransform` of its local matrix. A mesh's block then has one
  `PointsPolygons` of its triangles, and the blocks of the items beneath it follow inside it.
  The mesh's normals, UVs and colours are its `N`, `st` and `Cs`, as
  [Rendering.md](Rendering.md) gives them. A mesh that wears materials lists them by slot in
  `Attribute "moya" "string[n] materials"`, and its `uniform int slot` gives each triangle its
  slot. The list is written only where it differs from the one in force. A curve
  item that renders writes its curves as RI `Curves` in its block. A block is written only when a
  mesh, a curve that renders or a figure's part is inside it, so a camera, a light, or a group with
  none beneath it writes none
- a [figure](Rendering.md#figures-in-a-render)'s block has a block for each part it shows, from the
  back to the front, before the blocks of its joints. A part's identifier is the names of the figure
  and the slot, with a space between.
  - `CoordSysTransform "world"` leaves the transformations around the part, since its points are in
    the world.
  - `Attribute "moya"` lists the part's one material in `materials`. Its `int figure`, `int order`
    and `int lightless` are the marks a render gives the part.
  - One `PointsPolygons` has the part's triangles, with an `st` and no `N` or `Cs`
- every face is cut into triangles as `brep::triangulateFace()` cuts it, because RI draws a
  polygon only when it is convex and flat, and a face of more than three corners need be
  neither. Each triangle winds counter-clockwise seen from outside, the reverse of its face's loop.
  RI turns the front of a polygon with the hand of the space it is in, and the world is
  right-handed
- geometry that two or more rendered items show is written once, as an object that each of
  their blocks places with `ObjectInstance`, as
  [Rendering.md](Rendering.md#what-is-rendered) describes

RI lights only what is declared after a light, so the lights come before every mesh whatever
the scene's order. RI also turns a light off when the block it was declared in ends, so a light
is written at world level from its world matrix rather than inside its parent's block. A camera
item is never written as an item. [offline/](../offline/README.md) covers what
moya does with the file.

**The materials are a MaterialX document**, a file beside the RIB file with the picture's name and
the extension `.mtlx`. A scene in which no rendered mesh wears a material, and no figure shows a
part, writes none. RIB's own
`Pattern` and `Bxdf` parameters have no colour space, and a document keeps each colour's. The RIB
file names the document by its path, so one that moves has to be named again.
[Rendering.md](Rendering.md#materials) says what the document holds.

**The outcome counts what is left out**, which the log names. That is each figure with no rig, and
the image of each file that cannot be read, whose parts are plain.

A request the handler refuses ends the export. A material that cannot be written ends
it too, and so does a document that cannot. The handler is sent nothing after it, and
`shoot()` and `writeShot()` return the refusal. A file that cannot be written is such a
refusal, and the export's notice gives the file and the reason. `Batch::start()` returns it and
starts no render, and the batch's notice gives it.

Background: [ADR-0023](../adr/offline/0023-offline-rib-is-the-scene-format.md)
