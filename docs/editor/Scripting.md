# Scripting

How a script names the commands it runs and what they act on, how the editor lists what was
run, and what runs a script. Read
[CommandsAndUndo.md](CommandsAndUndo.md) first for how a command is registered and reached from
a menu or a key.

## Commands a script can run

A script runs the same commands a menu or a key does, by the same name. Its path is the
command's name with each `::` a dot, so `create::poly::cube` is `create.poly.cube()`.

**Each command declares what it takes.** A command a script can run is registered through
`CommandTable::script()`, with a `script::Parameter` for each argument it takes, by name and
type. A menu or a key runs it with nothing given. A script passes an object of arguments, and
may leave any of them out. The handler fills each one left out from the editor's state through
the `script::Arguments` it is given, so one handler serves both. A value filled is kept as if it
had been given.

| Type | A script writes | Filled from, typically |
|---|---|---|
| `Boolean` | `true` or `false` | the opposite of a toggle's state |
| `Number` | any finite number | |
| `Integer` | a whole number an `int` holds, without a point. A frame is one | the current frame |
| `Vector` | an array of three numbers, x, y and z | the active view's camera |
| `Vectors` | an array of arrays of three numbers, of any length, such as places in space | |
| `Pair` | an array of two numbers | |
| `Numbers` | an array of two, three or four numbers | |
| `Pairs` | an array of arrays of two numbers, of any length, such as points | |
| `Integers` | an array of whole numbers, of any length | |
| `Text` | a string | |
| `Texts` | an array of strings, of any length, such as file names | |
| `Item` | an item's name | |
| `Items` | an array of item names | the selected items |
| `Parts` | an array of parts, in the form below | the selected parts |
| `Keys` | an array of keys, in the form below | the keys chosen in the timeline |

`CommandTable::run()` runs a command as a script does. It refuses, and runs nothing, when no
command a script can run has the name, when an argument names no parameter, or when a value is
not of its parameter's type. A command that runs and then cannot do what it was asked says so
as a notice, as it does from a menu, and returns the refusal, which `run()` returns in turn. A
script is told what the command returned, whatever the journal lists.

The commands a script can run are those of `EditCommands`, `MaterialCommands`, `DeformerCommands`,
`SkinCommands`, `BlendCommands`, `LatticeCommands`, `WrapCommands`, `JointCommands`,
`WeightCommands`, `BrushCommands`, `FigureCommands`, `ImageCommands`, `PlaybackCommands` and
`RenderCommands`, the select masks, the transform modes, `project::save`,
`project::import_scene`, `project::export_scene` and `workspace::open`. A command that takes the
whole event, such as a held camera move or an area's command, is not one, nor is a dialog's button.

| Command | Takes | Described in |
|---|---|---|
| `timeline::set` | `items`, `frame` | [Animation.md](Animation.md#the-timeline) |
| `timeline::delete_keys` | `keys` | [Animation.md](Animation.md#the-timeline-editor) |
| `timeline::auto_key` | `on` | [Animation.md](Animation.md#auto-key) |
| `timeline::interpolation` | `interpolation`, `items`, `path`, `frame` | [Animation.md](Animation.md#a-keys-interpolation) |
| `timeline::new_key_interpolation` | `interpolation` | [Animation.md](Animation.md#a-keys-interpolation) |
| `timeline::range` | `start`, `end`, `rate` | [Setting values by name](#setting-values-by-name) |
| `timeline::playback::next_key`, `previous_key`, `first_key`, `last_key` | `items` | [Animation.md](Animation.md#the-timeline) |
| `timeline::playback::toggle` | `on` | [Animation.md](Animation.md#the-timeline) |
| `edit::hide`, `edit::isolate` | `items` | [Scene.md](Scene.md#the-scene) |
| `edit::duplicate`, `edit::remove` | `items`, `slots` | [Scene.md](Scene.md#copying-and-deleting) |
| `edit::make_unique` | `items` | [Scene.md](Scene.md#shared-geometry) |
| `edit::rotation_order` | `items`, `order`, `keep_pose` | [Scene.md](Scene.md#the-scene) |
| `edit::rename` | `item`, `name` | [Setting values by name](#setting-values-by-name) |
| `edit::set` | `items`, `path`, `value` | [Setting values by name](#setting-values-by-name) |
| `material::create` | `name` | [Materials](#materials) |
| `material::duplicate`, `material::remove` | `material` | [Materials](#materials) |
| `material::rename` | `material`, `name` | [Materials](#materials) |
| `material::set` | `material`, `input`, `value`, `color`, `vector`, `text`, `file`, `on`, `attribute`, `space`, `node`, `terminal` | [Materials](#materials) |
| `material::set_texture` | `material`, `input`, `file`, `space`, `uvs`, `wrap_u`, `wrap_v`, `filter`, `offset`, `rotation`, `uv_scale`, `channel`, `scale`, `bias`, `normal_scale`, `green`, `node`, `terminal` | [Materials](#materials) |
| `material::clear` | `material`, `input`, `node`, `terminal` | [Materials](#materials) |
| `material::add_node` | `material`, `definition`, `name` | [Materials](#materials) |
| `material::remove_node` | `material`, `node`, `terminal` | [Materials](#materials) |
| `material::rename_node` | `material`, `node`, `name` | [Materials](#materials) |
| `material::move_node` | `material`, `node`, `terminal`, `position` | [Materials](#materials) |
| `material::link` | `material`, `from`, `output`, `input`, `node`, `terminal` | [Materials](#materials) |
| `material::assign` | `items`, `material` | [Materials](#materials) |
| `material::assign_faces` | `parts`, `material` | [Materials](#materials) |
| `material::rename_slot` | `item`, `slot`, `name` | [Materials](#materials) |
| `material::remove_slot` | `item`, `slot` | [Materials](#materials) |
| `material::read_textures` | `file`, `preset`, `set`, `material`, `items` | [Materials](#materials) |
| `constraint::ik`, `constraint::aim`, `constraint::parent`, `constraint::point` | `items`, `target`, `snap`, `name` | [Constraints](#constraints) |
| `constraint::set` | `constraint`, `setting`, `value`, `items`, `target`, `pole` | [Constraints](#constraints) |
| `constraint::enable` | `constraint`, `on` | [Constraints](#constraints) |
| `constraint::move` | `constraint`, `place` | [Constraints](#constraints) |
| `constraint::rename` | `constraint`, `name` | [Constraints](#constraints) |
| `constraint::remove` | `constraint` | [Constraints](#constraints) |
| `constraint::order` | | [Constraints](#constraints) |
| `deform::add` | `item`, `kind`, `name` | [Deformers](#deformers) |
| `deform::add_blend_shape`, `deform::add_skin`, `deform::add_wrap` | `items` | [Deformers](#deformers) |
| `deform::remove` | `item`, `deformer` | [Deformers](#deformers) |
| `deform::rename` | `item`, `deformer`, `name` | [Deformers](#deformers) |
| `deform::enable` | `item`, `deformer`, `on` | [Deformers](#deformers) |
| `deform::reorder` | `item`, `deformer`, `place` | [Deformers](#deformers) |
| `deform::set` | `item`, `deformer`, `setting`, `value` | [Deformers](#deformers) |
| `deform::bind` | `item`, `deformer`, `joints`, `resolution`, `falloff` | [Skins](#skins) |
| `deform::unbind` | `item`, `deformer` | [Skins](#skins) |
| `deform::map_group` | `item`, `deformer`, `group`, `joint` | [Skins](#skins) |
| `deform::skin_method` | `item`, `deformer`, `method` | [Skins](#skins) |
| `blend::hold` | `item` | [Blend shapes](#blend-shapes) |
| `blend::release` | `item` | [Blend shapes](#blend-shapes) |
| `blend::add` | `item`, `source`, `name` | [Blend shapes](#blend-shapes) |
| `blend::use` | `item`, `deformer`, `target` | [Blend shapes](#blend-shapes) |
| `blend::rename` | `item`, `target`, `name` | [Blend shapes](#blend-shapes) |
| `blend::remove` | `item`, `target` | [Blend shapes](#blend-shapes) |
| `wrap::bind` | `item`, `deformer`, `surface` | [Wraps](#wraps) |
| `workspace::open` | `name` | below |
| `create::group` | `items` | [Scene.md](Scene.md#hierarchy) |
| `create::joint` | `parent`, `translation` | [Scene.md](Scene.md#joints) |
| `create::joint_2d` | `parent`, `translation` | [Scene.md](Scene.md#2d-joints) |
| `joint::draw` | | [Drawing joints](PickingAndManipulators.md#drawing-joints) |
| `mesh::draw` | | [Editing a mesh](PickingAndManipulators.md#editing-a-figures-mesh) |
| `mesh::erase` | | [Editing a mesh](PickingAndManipulators.md#editing-a-figures-mesh) |
| `joint::insert` | `item`, `at` | [Chains](Scene.md#chains-of-joints) |
| `joint::remove` | `items` | [Chains](Scene.md#chains-of-joints) |
| `joint::connect` | `item`, `to`, `to_tip` | [Chains](Scene.md#chains-of-joints) |
| `joint::orient` | `items`, `axis`, `whole` | [Chains](Scene.md#chains-of-joints) |
| `joint::mirror` | `items`, `across` | [Chains](Scene.md#chains-of-joints) |
| `joint::move` | `items`, `translation`, `rotation`, `beneath` | [Chains](Scene.md#chains-of-joints) |
| `joint::to_rest` | `items`, `whole` | [Chains](Scene.md#chains-of-joints) |
| `joint::to_bind` | `items`, `mesh`, `whole` | [Chains](Scene.md#chains-of-joints) |
| `joint::rest` | `items`, `keep_motion` | [Scene.md](Scene.md#joints) |
| `joint::inherit` | `items`, `inherit`, `keep_place` | [Scene.md](Scene.md#2d-joints) |
| `joint::length` | `items`, `length` | [Scene.md](Scene.md#2d-joints) |
| `joint::rig_name` | `item`, `name` | [Scene.md](Scene.md#2d-joints) |
| `weight::add_group` | `item`, `figure`, `slot`, `region`, `name`, `skin` | [Weights](#weights) |
| `weight::rename_group` | `item`, `figure`, `slot`, `region`, `group`, `name`, `skin` | [Weights](#weights) |
| `weight::reorder_group` | `item`, `figure`, `slot`, `region`, `group`, `place`, `skin` | [Weights](#weights) |
| `weight::remove_group` | `item`, `figure`, `slot`, `region`, `group`, `skin` | [Weights](#weights) |
| `weight::set` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `group`, `weight`, `normalize`, `locked`, `skin` | [Weights](#weights) |
| `weight::add` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `group`, `amount`, `normalize`, `locked`, `skin` | [Weights](#weights) |
| `weight::scale` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `group`, `factor`, `normalize`, `locked`, `skin` | [Weights](#weights) |
| `weight::normalize` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `locked`, `skin` | [Weights](#weights) |
| `weight::limit` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `count`, `normalize`, `locked`, `skin` | [Weights](#weights) |
| `weight::prune` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `below`, `normalize`, `locked`, `skin` | [Weights](#weights) |
| `weight::smooth` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `group`, `strength`, `normalize`, `locked`, `skin` | [Weights](#weights) |
| `weight::mirror` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `from`, `to`, `axis`, `offset`, `normalize`, `locked`, `skin` | [Weights](#weights) |
| `weight::copy` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `from`, `from_slot`, `from_region`, `from_skin`, `normalize`, `locked`, `skin` | [Weights](#weights) |
| `weight::paint` | `item`, `figure`, `slot`, `region`, `group`, `stroke`, `brush`, `radius`, `strength`, `falloff`, `weight`, `eye`, `toward`, `through`, `mirror`, `offset`, `locked`, `limit`, `normalize`, `skin` | [Weights](#weights) |
| `brush::set` | `brush`, `radius`, `strength`, `falloff`, `weight`, `through`, `mirror`, `offset`, `locked`, `limit`, `normalize` | [Weights](#weights) |
| `brush::on`, `brush::add`, `brush::remove`, `brush::replace`, `brush::smooth` | | [Weights](#weights) |
| `view::weights` | `group`, `limit` | [Weights](#weights) |
| `weight::automatic` | `item`, `figure`, `slot`, `region`, `parts`, `points`, `deformer`, `groups`, `resolution`, `falloff`, `locked`, `skin` | [Weights](#weights) |
| `select::weight_group` | `item`, `figure`, `slot`, `region`, `group`, `skin` | [Weights](#weights) |
| `select::unweighted` | `item`, `figure`, `slot`, `region`, `skin` | [Weights](#weights) |
| `create::figure` | `name` | [Figures](#figures) |
| `create::figure_from_psd` | `file`, `name`, `pixels` | [Figures](#figures) |
| `figure::add_images` | `files`, `joint` | [Figures](#figures) |
| `figure::pixels_per_unit` | `figure`, `image`, `pixels` | [Figures](#figures) |
| `figure::lit` | `figure`, `lit` | [Figures](#figures) |
| `select::figure` | `items` | [Figures](#figures) |
| `select::skeleton` | `items` | [Joints](Scene.md#joints) |
| `slot::add` | `joint`, `name` | [Figures](#figures) |
| `slot::remove` | `figure`, `slot` | [Figures](#figures) |
| `slot::duplicate`, `slot::rename` | `figure`, `slot`, `name` | [Figures](#figures) |
| `slot::move` | `figure`, `slot`, `joint`, `keep_place` | [Figures](#figures) |
| `slot::reorder` | `figure`, `slot`, `place` | [Figures](#figures) |
| `slot::forward`, `slot::backward`, `slot::to_front`, `slot::to_back` | `slots` | [Figures](#figures) |
| `slot::color`, `slot::dark_color` | `figure`, `slot`, `color` | [Figures](#figures) |
| `slot::blend` | `figure`, `slot`, `blend` | [Figures](#figures) |
| `slot::show` | `figure`, `slot`, `region` | [Figures](#figures) |
| `region::add` | `figure`, `slot`, `files`, `name`, `skin` | [Figures](#figures) |
| `region::remove` | `figure`, `slot`, `region`, `skin` | [Figures](#figures) |
| `region::rename` | `figure`, `slot`, `region`, `name`, `skin` | [Figures](#figures) |
| `region::place` | `figure`, `slot`, `region`, `translation`, `rotation`, `scale`, `size`, `skin` | [Figures](#figures) |
| `region::color` | `figure`, `slot`, `region`, `color`, `skin` | [Figures](#figures) |
| `region::images` | `figure`, `slot`, `region`, `files`, `shown`, `resize`, `skin` | [Figures](#figures) |
| `region::mesh` | `figure`, `slot`, `region`, `points`, `uvs`, `triangles`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::link` | `figure`, `slot`, `region`, `to`, `to_skin`, `name`, `files`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::source` | `figure`, `slot`, `region`, `source_slot`, `source`, `source_skin`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::bind` | `figure`, `slot`, `region`, `joints`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::unbind` | `figure`, `slot`, `region`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::weigh` | `figure`, `slot`, `region`, `points`, `joint`, `weight`, `normalize`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::trace` | `figure`, `slot`, `region`, `threshold`, `tolerance`, `padding`, `speck`, `spacing`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::add_points` | `figure`, `slot`, `region`, `points`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::draw_edge` | `figure`, `slot`, `region`, `from`, `to`, `edge`, `share`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::add_point_on_edge` | `figure`, `slot`, `region`, `edge`, `share`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::move_points` | `figure`, `slot`, `region`, `points`, `to`, `image_stays`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::remove_points` | `figure`, `slot`, `region`, `points`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::fix_edges` | `figure`, `slot`, `region`, `edges`, `skin` | [Meshes](#meshes-of-a-figure) |
| `region::release_edges` | `figure`, `slot`, `region`, `edges`, `skin` | [Meshes](#meshes-of-a-figure) |
| `image::rename` | `image`, `name` | [Image files](#image-files) |
| `image::path` | `image`, `file` | [Image files](#image-files) |
| `image::pixels_per_unit` | `image`, `pixels` | [Image files](#image-files) |
| `image::read_again` | `image` | [Image files](#image-files) |
| `image::match_layer` | `image`, `part`, `from` | [Image files](#image-files) |
| `image::split_layer` | `image`, `part` | [Image files](#image-files) |
| `image::remove` | `image` | [Image files](#image-files) |
| `image::add_part` | `image`, `name`, `area` | [Image files](#image-files) |
| `image::rename_part` | `image`, `part`, `name` | [Image files](#image-files) |
| `image::place_part` | `image`, `part`, `area` | [Image files](#image-files) |
| `image::remove_part` | `image`, `part` | [Image files](#image-files) |
| `skin::add` | `figure`, `name` | [Skins](#skins-of-a-figure) |
| `skin::remove`, `skin::wear` | `figure`, `skin` | [Skins](#skins-of-a-figure) |
| `skin::duplicate`, `skin::rename` | `figure`, `skin`, `name` | [Skins](#skins-of-a-figure) |
| `skin::reorder` | `figure`, `skin`, `place` | [Skins](#skins-of-a-figure) |
| `skin::put` | `figure`, `slot`, `region`, `skin`, `into` | [Skins](#skins-of-a-figure) |
| `skin::take` | `figure`, `slot`, `region`, `skin` | [Skins](#skins-of-a-figure) |
| `skin::own`, `skin::disown` | `figure`, `skin`, `joints` | [Skins](#skins-of-a-figure) |
| `create::light::point`, `distant`, `spot` | `translation`, `rotation` | below |
| `create::perspective::camera`, `create::ortho::camera` | `translation`, `rotation`, `fov`, `extent`, `near`, `far` | below |
| `render::batch` | `translation`, `rotation`, `fov`, `extent`, `near`, `far`, `orthographic` | [Rendering.md](Rendering.md#batch-render) |
| `render::batch_processes` | `count` | [Rendering.md](Rendering.md#batch-render) |
| `project::import_scene` | `file`, `clip` | below |
| `project::export_scene` | `file` | below |
| `transform::place` | `items`, `translation`, `rotation`, `scale`, `space` | [Placing an item by value](#placing-an-item-by-value) |
| `transform::poly::split_edge`, `split_face`, `extrude_face`, `inset_face`, `merge_vertices` | `parts` | [Scene.md](Scene.md#modelling-operations) |
| `transform::poly::move` | `parts`, `offset` | [Setting values by name](#setting-values-by-name) |
| `transform::poly::shade_smooth`, `shade_flat`, `mark_sharp`, `clear_sharp`, `clear_crease` | `parts` | [Scene.md](Scene.md#setting-attributes) |
| `transform::poly::crease` | `parts`, `sharpness` | [Scene.md](Scene.md#setting-attributes) |
| `transform::poly::color` | `parts`, `color` | [Scene.md](Scene.md#setting-attributes) |
| `transform::poly::project_uvs` | `parts`, `min`, `max` | [Scene.md](Scene.md#setting-attributes) |

Every other command a script can run takes nothing.

**A workspace** is named by its name. `workspace::open` shows it as its tab does, and refuses a name
no workspace has.

**What a command sees of a view.** A light is made where a view is, facing the way it looks. A
camera takes the view's lens as well, and a batch the view's projection too. Each takes the view
as the parameters above, which `app::viewpoint()` reads. Its `translation` is where the view is.
Its `rotation` is three angles in degrees, turned in `XYZ`, the order a new item takes, as the
properties editor shows an item's. `fov`
is in degrees, `extent` is half the height an orthographic view sees, and `near` and `far` are
the clipping distances. Each parameter left out is filled from the active view's camera, so the
line makes the same camera again without a view. With no active view, a parameter left out is
refused, and nothing is made.

A batch renders from each scene camera, and needs a view only when the scene has none. It fills
the parameters only then. Render View takes nothing. The render view renders the shot again
whenever the shot or the scene changes, so its line starts the same live render from whatever
view is active, as [Rendering.md](Rendering.md#what-is-rendered) says.

**With no views.** Every command a script can run acts or refuses with a notice when the editor
has no window. It then has no areas, views or pointer, and no render view, file dialog or
prompt. A command that needs one of them refuses:

- **Render View** needs an active view and the render view.
- **The render settings** need an area to show their editor in.
- **A batch of a scene with no camera** needs an active view for any parameter a script leaves
  out, since it has nothing else to render from.
- **A camera or a light** needs an active view for any parameter a script leaves out.
- **`workspace::open`** needs a window to show a workspace in.

A batch of a scene with a camera needs no view. The editor holds the batch beside the document,
so it runs with no window, and Render Stop stops it then. Every other command a script can run
acts on the document, the tools or the playback, and needs no view.
`app::CommandSet` holds every class of commands the editor registers. The editor's suite runs
each command a script can run through one made with no window, so a command added to any of
those classes is held to the rule.

**A modelling operation and its parts.** From a menu or a key, a modelling operation needs the
select mask that selects the parts it works on, as
[Scene.md](Scene.md#modelling-operations) says, and runs on the selected parts. From a script it
selects the parts it names first, whatever the mask was. The parts must all be of the kind the
operation works on. The operation's mask is chosen, and then the parts and the items that hold
them are selected, and nothing else of any item. A refused list changes neither the mask nor the
selection. Selection is not history, so undo leaves it as the script left it. The attribute
commands of [Scene.md](Scene.md#setting-attributes) take their parts the same way. A crease
works on edges or vertices, and a colour on vertices or faces: the first part a script names
chooses the kind, and with none named the mask in force does. Neither has a value to fill, so
a `sharpness` or a `color` left out is refused before anything is selected. A `color` is its
linear red, green and blue, and is painted opaque. UVs are projected into the whole texture, from
(0, 0) to (1, 1), but for the `min` or the `max` given.

**Importing by name.** `project::import_scene` imports the glTF file or USD stage its `file`
names, as File > Import does a file chosen, and as one change. A relative path is read from the
project's directory, wherever the editor was started, so a script and the files it imports move
with the project. With no file named it is refused, since there is nothing to fill it from. A
`clip` names the clip that keys the file's cut-out figures, which is each one's first when it is
left out. A file with no figure that has the clip is refused. The command is on no menu.
File > Import > glTF and USD choose a file instead, and are not commands a script can run.

**Exporting by name.** `project::export_scene` writes the scene to the file its `file` names,
as glTF, USD or RIB by its extension, as File > Export does a file chosen. A relative path is
written in the project's directory. With no file named, or an extension of none of the three,
it is refused and writes nothing. A RIB file with no active view is seen from a scene camera,
and a scene with none is refused, as [Files.md](Files.md#rib-export) describes. One command
takes every format because `export` is a reserved word, so `project.export.gltf()` could not
be declared. It is on no menu.

Background: [ADR-0152](../adr/editor/0152-editor-scripts-call-named-commands-with-typed-arguments.md)

## Placing an item by value

`transform::place` sets the placements of the items it is given, the selection by default, as
one change. `translation`, `rotation` and `scale` are each three numbers, and each is optional.
A value left out keeps what the current frame shows of each item, and is not filled. The
rotation is three angles in degrees, turned in each item's own order. With no value given, the
command is refused.

**The space.** `space` is `"parent"` by default, or `"scene"`.

- **In the parent's space** the values are the item's own placement. They are the numbers the
  properties editor shows and a key holds. A joint's own placement is measured from
  [its rest](Scene.md#joints), so for a joint the values are where it stands in its parent's space.
  The command sets the placement that puts it there, and leaves its rest alone. `edit::set` sets a
  joint's own numbers.
- **In the scene's space** the values say where the item stands, how it is turned and how large
  it is in the scene. The command sets the placement in the parent's space that puts it there. A
  value left out keeps the item's own. An item is placed after the items above it that are
  given too, so each ends where the values say.
- **What the scene's space cannot hold.** A rotation or a scale in the scene's space is refused
  under parents that do not scale the item evenly. A scale is even when it is the same positive
  amount on every axis, with no shear. Under parents that scale the item by nothing on some axis,
  any value in the scene's space is refused. A translation alone is set under any other parent.
- **[A 2D joint](Scene.md#2d-joints) stays in its figure's plane.** A translation or a rotation that
  takes it off the plane is refused, and a scale along z does nothing. In the parent's space the
  plane is z = 0, so only the rotation's angle about z may be other than 0, and it may be more than
  a turn. In the scene's space only the space of the figure has to scale evenly. The joint takes the
  shear that the joints above it call for.

**What it changes.** When one item cannot take the values, the command is refused, and no item
is placed. When every item already stands where the values put it, it changes nothing and says
so, which is not a refusal. Otherwise each item takes its new placement, and auto key keys what
was set, as [Animation.md](Animation.md#auto-key) describes. Undo puts back each item's
placement and the keys together.

Background: [ADR-0219](../adr/editor/0219-editor-a-placement-is-set-in-the-parents-space-or-the-scenes.md)

## Materials

A material is named by its name, which is unique in its scene. Each command below is one change, and
runs the same operation on the document as the materials panel, the material editor or the pattern
graph. [Scene.md](Scene.md#materials) says what each does to the scene. None is on a menu. A
`material` left out is refused, but where a command says otherwise.

- **`material::create`** makes one called `name`, or `Material` with none given. A name that is
  taken is given the lowest free number after a dot.
- **`material::duplicate`** copies one under the next free name after its own, so a copy of `Gold`
  is `Gold.001`.
- **`material::rename`** gives one a `name`, made unique the same way.
- **`material::remove`** deletes one, and takes it off every face. It is not called `delete`, which
  is a reserved word a function cannot be declared by.

**Which input.** `material::set`, `set_texture`, `clear` and `link` act on one `input`, by its
definition's name for it. It is the surface's, such as OpenPBR's `base_color`. `node` names a
pattern node to take it from instead, and `terminal` a shader: `surface`, `displacement` or
`volume`. An input the definition does not have is refused.

**Setting an input.** `material::set` takes one value, by the argument that suits the input's type:

| Argument | The input's type |
|---|---|
| `value` | A number, or a whole number |
| `color` | A colour of three or four numbers. It is linear with the primaries of an sRGB display, unless `space` names another space. An empty `space` is the working space |
| `vector` | A vector of two, three or four numbers |
| `text` | A string |
| `file` | A file, whose colour space `space` names |
| `on` | A flag |
| `attribute` | Any number, colour or vector that varies over the surface. It names the mesh's attribute the input reads |

An argument of another type is refused, as are two of them, a list of another length than the
type's, and a value outside the input's range. `material::clear` clears an input, so it takes its
default.

**A texture.** `material::set_texture` feeds an input from the image `file` names. Everything else
is optional, and is what a `material::Texture` holds, as
[Materials.md](../api/Materials.md#what-feeds-an-input) describes:

- `space` is the image's colour space, and `uvs` the mesh's UV layer.
- `wrap_u` and `wrap_v` are `repeat`, `clamp` or `mirror`. `filter` is `linear`, `closest` or
  `cubic`.
- `uv_scale` and `offset` are two numbers each, and `rotation` is in degrees, counter-clockwise.
- `channel` is `all`, `red`, `green`, `blue` or `alpha`. `scale` and `bias` are a number for each
  component. One left out of the list is 1 in `scale` and 0 in `bias`.
- `normal_scale` and `green`, which is `up` or `down`, are a normal map's alone. A normal map takes
  no `channel`, `scale` or `bias`.

An argument left out keeps what the input's texture has, so `file` is needed only for an input with
no texture. An input that is not a number, a colour or a vector, or that is one value over the
surface, is refused.

**Files.** A relative `file` in any of these commands is read from the project's directory. The
material holds its whole path. The file is not opened when an input is set to it.

**Patterns.** A pattern node is named by its name in its material.

- **`material::add_node`** adds a node of a MaterialX `definition`, such as `ND_noise3d_color3`. It
  is called `name`, or else after its category. A definition of a displacement gives the material
  its displacement instead.
- **`material::link`** feeds an input from the node `from`, whose `output` is named only when it has
  several. `material::clear` takes the link away.
- **`material::remove_node`** deletes the `node`, or the shader of the `terminal`, and clears each
  input that read it. The surface is not deleted.
- **`material::rename_node`** gives a `node` a `name`, and what reads it reads it by the new one.
- **`material::move_node`** sets the `position` the pattern graph shows a `node` or a `terminal` at:
  two numbers, in sizes of a node, with y down.

**Assigning.** `material::assign` gives the `material` to every face of the mesh items, the
selection by default. `material::assign_faces` gives it to the faces `parts` names, taken as a
modelling operation takes its parts. An empty `material` takes what they wear off them.

**Slots.** `material::rename_slot` gives a `slot` of a mesh a `name`, and `material::remove_slot`
takes one out, for every item that shares the geometry. The `item` left out is the one selected
mesh, which fills it.

**Texture sets.** `material::read_textures` reads the set that `file` names, a folder or one image
of the set, as [Files.md](Files.md#texture-sets) describes. `preset` names the preset to read by,
and `set` one set of a folder that holds several. The set goes into the `material` named, or into a
new one named for the set. The `items` then wear it, the selected meshes by default. An empty list
gives it to none.

## Constraints

Each `constraint::*` command changes the scene's constraints, which
[Scene.md](Scene.md#constraints) describes, as one change. The properties editor makes the same
changes from [an item's list of them](Scene.md#constraints-in-the-properties-editor).

**Four commands make one**, and Animate > Constrain has them. `constraint::ik` bends the chain of
joints `items` so that its end reaches the `target`. `constraint::aim` turns each of the `items` to
face it. `constraint::parent` has each follow it as if beneath it, and `constraint::point` has each
follow its position alone.

- **The selection fills what is left out.** With neither `items` nor a `target`, the last selected
  item in the scene's order is the target, and the others follow it. With a `target` alone, the
  other selected items follow it. The order of the clicks does not matter. A refusal names what is
  missing.
- **The items stay where they are**, as the current frame shows them. A parent or a point holds the
  item's place from the target as its offset, and an aim points the direction that faces the target
  already. An ik whose chain does not end on the target follows a new group at the chain's end,
  beneath the target. That group is then the selection.
- **With `snap` they go to the target.** A parent takes its place, turn and scale, and a point its
  position. An aim points a joint's bone at it, or the -z axis of any other item. An ik puts the
  chain's end on it.
- **An ik is one constraint** over all its joints, which can be given in any order. The others are
  one for each item, since each has an offset of its own.
- **`name`** is what it is called, or its kind's title when left out. A name another constraint has
  is made unique.
- Without `snap`, a target scaled to nothing is refused, and an aim refuses an item scaled to
  nothing. What breaks one of the scene's rules is refused either way.

**The others change one**, named by `constraint`. Left out, it is the only one that poses a selected
item.

- **`constraint::set`** gives a `setting` a `value`, as `edit::set` does with the number's path, so
  auto key keys it. Or it gives the constraint other `items`, another `target` or another `pole`. An
  empty name takes the target or the pole away. A number and what the constraint joins are set one
  at a time.
- **`constraint::enable`** switches one on or off, as `on` says, and flips it when `on` is left out.
- **`constraint::move`** moves one to a `place` in the order, 0 for the first to be solved.
- **`constraint::rename`** gives one a `name`, and **`constraint::remove`** takes one out with its
  curves.
- **`constraint::order`** acts on the whole list. It puts each constraint after those whose result
  it reads, and leaves the rest in the order they had.

These lines put an arm on IK and a cup in its hand:

```ts
constraint.ik({ items: ["UpperArm", "Forearm"], target: "Goal", snap: true });
constraint.parent({ items: ["Cup"], target: "Hand" });
```

## Deformers

Each `deform::*` command changes the deformers of one mesh item, which
[Scene.md](Scene.md#deformers) describes. The `item` left out is the one selected mesh, and the
`deformer` left out is the item's only one. Each then fills its parameter. A command with neither
one to take nor one named is refused. The editor has four kinds, `skin`, `blendshape`, `lattice` and
`wrap`. A skin that `deform::add` makes follows no joint until [it is bound](#skins). A blend
shape it makes adds no target until [it is given one](#blend-shapes), and a lattice deformer it
makes bends nothing until [it is given a lattice](#lattices). A wrap it makes moves nothing until
[it is bound](#wraps). A caller can add other kinds to
`Scene::kinds()`. The properties editor makes these changes from
[a mesh's list of deformers](Scene.md#deformers-in-the-properties-editor):

- **`deform::add`** adds a deformer of a `kind`, to run after the others. A blend shape runs before
  the first deformer of another kind. The deformer is called `name`, or its kind's name with a
  capital when none is given. A name another of the item's deformers has is made unique, as an
  item's is.
- **`deform::add_blend_shape`**, **`deform::add_skin`** and **`deform::add_wrap`** add a deformer of
  one kind to each of the meshes `items`, the selected ones by default, as one change. Modify > Add
  Deformer has them, with [`lattice::fit`](#lattices).
- **`deform::remove`** takes one out, with the curves of its numbers.
- **`deform::rename`** gives one a `name`, made unique the same way.
- **`deform::enable`** switches one on or off, as `on` says, and flips it when `on` is left out.
- **`deform::reorder`** moves one to a `place` in the order, 0 for the first to run. A place the
  stack does not have is refused.
- **`deform::set`** gives a `setting` of one a `value`. A setting the deformer does not have, and a
  value outside the setting's range, are refused. It does what `edit::set` does with the number's
  path, so auto key keys it.

### Skins

These commands change what a skin follows, as [Scene.md](Scene.md#binding-a-skin) describes. The
`item` left out is the one selected mesh, and the `deformer` left out is the item's only skin. Each
is one step of the history. Modify > Skin has the first two.

- **`deform::bind`** binds the skin to `joints` where they and the mesh stand at the current frame.
  Left out, they are the selected joints and every joint beneath them. With no joint selected they
  are those the skin follows already, which binds it again. An item with no skin is given one. When
  it has several, name one. The points in none of the skin's groups are weighed as
  [`weight::automatic`](#weights) weighs them, with the same `resolution` and `falloff`.
- **`deform::unbind`** takes every joint from the skin, which stays in the stack.
- **`deform::map_group`** gives a weight `group` of the mesh a `joint` to follow. The group left out
  is the mesh's only one, and the joint left out is the one selected. The joint `""` leaves the
  group with none.
- **`deform::skin_method`** chooses how the skin blends its joints, by the `method` `linear` or
  `dual_quaternion`. Left out, it is `linear`.

### Blend shapes

These commands change a mesh's blend shapes and the targets they add, as
[Scene.md](Scene.md#blend-shapes) describes. The `item` left out is the one selected mesh, and the
`target` left out is its geometry's only one. Each is one step of the history. Modify > Blend Shape
has the first three. `deform::set` sets a blend shape's `weight`, and `deform::remove` takes one out
and leaves its target.

- **`blend::hold`** holds the mesh's shape, before an edit that is to become a target.
- **`blend::release`** lets go of the held shape. The points stay where they are.
- **`blend::add`** adds a target called `name`, and a blend shape that adds it. With no `source`, it
  is what an edit did since the shape was held, the points go back, and the weight is 1. With a
  `source`, it is the shape that mesh item shows at the current frame, and the weight is 0. The name
  left out is the source's, or `Target`. A name another target has is made unique, as an item's is.
- **`blend::use`** has the blend shape `deformer` add a `target` the geometry has. With no
  `deformer`, the item is given a new blend shape with a weight of 0.
- **`blend::rename`** gives a target a `name`, made unique the same way.
- **`blend::remove`** takes a target out, with every blend shape that adds it.

This makes a blend shape of a moved point and sets its weight:

```
blend.hold({ item: "Face" });
transform.poly.move({ parts: ["Face.v[0]"], offset: [0, 0.1, 0] });
blend.add({ item: "Face", name: "Smile" });
deform.set({ item: "Face", deformer: "Smile", setting: "weight", value: 0.5 });
```

### Lattices

These commands make lattices, and have meshes bend by them, as [Scene.md](Scene.md#lattices)
describes. A lattice left out is the one selected. Each is one step of the history. Create has the
first, Modify > Add Deformer the second, and Modify > Lattice the next two.

- **`create::lattice`** makes a lattice of size 1 at the origin. `counts` is how many points it has
  along x, y and z, each from 2 to 16, and 3 when it is left out. `interpolation` is `bspline`, the
  default, or `trilinear`.
- **`lattice::fit`** makes one round the meshes `items`, the selected ones by default, and has each
  bend by it. It takes `counts` and `interpolation` as well.
- **`lattice::use`** has the mesh `item` bend by a `lattice`. With a `deformer` named, that one
  bends by it. With none, the item is given a new deformer, unless one of its deformers bends by the
  lattice already.
- **`lattice::resize`** gives the lattice `item` other `counts`. Left out, they are one more along
  each axis, up to 16. It is refused while a point has keys.
- **`lattice::interpolate`** gives the lattice `item` an `interpolation`.

`transform::poly::move` moves points of a lattice, which are named as a mesh's are.
`edit::set` sets one number of an offset by its path. This bends a cube by one corner:

```
lattice.fit({ items: ["Cube"], counts: [2, 2, 2] });
transform.poly.move({ parts: ["Lattice.v[7]"], offset: [0.5, 0, 0] });
edit.set({ items: ["Lattice"], path: "point.0.y", value: -0.25 });
```

### Wraps

**`wrap::bind`** binds the mesh `item` to the surface of the mesh `surface`, both as they show, as
[Scene.md](Scene.md#wraps) describes. It is one step of the history.

- **With a `deformer` named**, that wrap is bound. With none, the wrap that follows the surface
  already is, and an item without one is given a new wrap.
- **With no `surface`**, the wrap is bound again to the mesh it follows. The item's only wrap is the
  one taken when no `deformer` is named. Modify > Wrap > Bind Again does this to the selected mesh.

```
wrap.bind({ item: "Coat", surface: "Body" });
```

## Weights

Each `weight::*` command changes the weight groups of one mesh's geometry, or the weights of its
points, as one change. The mesh is a mesh item or [a mesh of a figure](#meshes-of-a-figure).
[Scene.md](Scene.md#weights) says what a group and a weight are. A group is named by its name. The
`group` left out is the mesh's only one, but where a command says otherwise.

**Which mesh.** The `item` names a mesh item. The `figure`, `slot`, `region` and `skin` name a mesh
of a figure, and those left out are filled as for a [region](#meshes-of-a-figure). A command given
some of both is refused. With neither named, it takes the mesh of the chosen slot, or the one
selected mesh item. With both of those selected, one has to be named. A linked mesh is refused, and
the message names its source, whose weights it has.

**Which points.** For a mesh item, `parts` are vertices, half edges or faces of it, of any kinds
together, and the command changes their points. They name the item too when `item` is left out. For
a figure's mesh, `points` are the numbers of its points, from 0. With neither given, the command
takes the points of the selected parts, or every point when none is selected. Each value found this
way fills its parameter. Naming parts or points does not select them.

**Points a weld holds.** A command on a mesh that is [welded](Scene.md#welds) to another leaves out
the points the weld holds, and the message names the mesh that weighs them. It is refused when no
other point is given. `region::weigh` does the same. `weight::automatic` weighs the other points as
one with the meshes the weld joins, and changes only the mesh that is named. `weight::paint` paints
every mesh of a weld that the stroke reaches.

**What stays.** `locked` lists groups whose weights the command leaves as they are. Each point's
weights are scaled to sum to one after the change, as
[Scene.md](Scene.md#changing-weights-in-the-editor) describes. With `normalize` false they stay as
the command leaves them. A script that sets every weight of a mesh, one group after another, gives
`normalize` as false, so that setting one group does not change the last.

- **`weight::add_group`** adds a group with no point in it. It is called `name`, or `Group` with
  none given. A name that is taken is given the lowest free number after a dot.
- **`weight::rename_group`** gives one a `name`, made unique the same way. The joints that follow it
  go on doing so.
- **`weight::reorder_group`** moves one to a `place` in the list, 0 for the first.
- **`weight::remove_group`** takes one out, and no joint follows it any more. It is not called
  `delete`, which is a reserved word.
- **`weight::set`** gives the points a `weight` in the group, from 0 to 1. 0 takes them out of it.
  **`weight::add`** adds an `amount`, which may be negative, and **`weight::scale`** multiplies by a
  `factor`.
- **`weight::normalize`** scales each point's weights to sum to one.
- **`weight::limit`** keeps the `count` influences of each point with the most weight. It is 4 when
  left out, which is all an exported file keeps.
- **`weight::prune`** takes each point out of the groups its weight is `below` a number in. It is
  0.01 when left out.
- **`weight::smooth`** moves each point's weights towards the average of its neighbours', by a
  `strength` from 0 to 1. It is 0.5 when left out. With no `group` it smooths every group that is
  not locked.
- **`weight::mirror`** gives the points, in the group `to`, the weight the group `from` has across a
  plane. `to` left out is the opposite of `from`, such as `arm.R` for `arm.L`, and it is added when
  the mesh does not have it. The plane is square to the mesh's own `axis`, `x`, `y` or `z`, at an
  `offset` along it. They are `x` and 0 when left out.
- **`weight::copy`** gives the points the weights that the surface of the mesh `from` has nearest to
  each, with both where the current frame shows them. No deformer is applied, and a figure's mesh is
  not bent by its joints. Groups are matched by name, and those the mesh does not have are added. No
  joint follows a group that was added. `from` names a mesh item, or a figure. The figure's mesh is
  in the slot `from_slot`, called `from_region`, in the skin `from_skin`. Each left out is found as
  for a region, but the chosen slot is not counted, since that is the one copied to.
- **`weight::automatic`** weighs the points by the joints the mesh's skin follows, as
  [Scene.md](Scene.md#automatic-weights) describes. The `deformer` left out is the item's only skin.
  `groups` names the groups to weigh, and left out it is each that the skin binds and that is not
  locked. The `resolution` is how many cells the grid has along the mesh's longest side, from 1 to
  256, and is 128 when left out. Twice as many take about ten times as long. The `falloff` is how
  fast a joint's weight falls with distance, above 0, and is 4 when left out. A smaller one blends
  joints over a wider part of the mesh. A figure's mesh is weighed by the joints it is bound to, and
  takes no `deformer`. A point that no joint reaches through the mesh goes to the nearest joint
  there, and the message counts such points. A mesh item's point that no joint reaches keeps the
  weights it had.

Modify > Weights has Add Group, Normalize, Smooth, Limit to 4 Groups, Prune and Automatic, each with
nothing named. This smooths, prunes and limits a sleeve's weights:

```
weight.smooth({ figure: "Doll", slot: "sleeve", strength: 0.5 });
weight.prune({ figure: "Doll", slot: "sleeve", below: 0.05 });
weight.limit({ figure: "Doll", slot: "sleeve", count: 4 });
```

**Painting.** `weight::paint` paints one stroke of a brush, as one change.
[Scene.md](Scene.md#weights) describes the brush.

- **Which mesh.** It takes a mesh item or a mesh of a figure, named as for the other commands. With
  neither named, it takes the mesh a drag of the brush would paint. That can be the only mesh on the
  selected joint. A stroke on a linked mesh paints its source. One on a mesh of a
  [weld](Scene.md#welds) paints the others it reaches too, in the groups of the same joints.
- **Where.** `stroke` is a list of places in the world, on or near the mesh as the current frame
  shows it. The `radius` is in the world's units too. Both have to be given.
- **What.** The `group` left out is the one the views show the mesh by. `brush` is `add`, `remove`,
  `replace` or `smooth`, and `falloff` is `smooth`, `linear` or `constant`. They are `add` and
  `smooth` when left out. `strength` is from 0 to 1, and is 0.5. `weight` is what a `replace` moves
  the points toward, and is 1.
- **From where.** With an `eye`, a place, the brush reaches only what faces it. `toward` is a
  direction to the viewer instead, as in an orthographic view. With neither, the stroke reaches
  triangles whichever way they face. With `through` true it reaches every point in its radius.
- **The other side.** `mirror` names an axis of the mesh, `x`, `y` or `z`, and paints across the
  plane square to it at `offset`, which is 0.
- **What stays.** `locked` and `normalize` are as for the other commands. `limit` is how many groups
  a point the stroke reaches may be in. With none given there is no limit.

**The brush a drag paints with.** `brush::on` turns on the brush, and `brush::add`, `remove`,
`replace` and `smooth` turn on one of that kind. `brush::set` sets it, and does not turn it on. Its
parameters are those of `weight::paint`, and what is left out stays as it was. The mirror `""` and
the limit 0 take the mirror and the limit away. None of these is a step of the history.
[PickingAndManipulators.md](PickingAndManipulators.md#the-weight-brush) describes the tool.

`view::weights` chooses the `group` whose weights the views show, and how many groups a point may be
in before a view marks it, the `limit`. The group `""` chooses none, and the limit 0 marks no point
for it. What is left out stays as it was. It is not a step of the history. The group is one that a
mesh item has, or a mesh of a figure. [Scene.md](Scene.md#shaded-views) describes the colours.

**Selecting by group.** `select::weight_group` selects the points in a `group`, and
`select::unweighted` those in none. In a figure's mesh, a point is also unweighted when no joint
follows any of its groups. Each chooses the vertex mask, and selects the mesh and those points and
nothing else. For a figure's mesh it chooses the slot. Neither is a step of the history.

## Figures

These commands build a cut-out figure, which [Scene.md](Scene.md#figures) describes. Each but
`select::figure` is one step of the history.

**What they act on.** The `joint` left out is the one selected 2D joint. A figure with one joint at
its top can be named, or selected, for that joint. The `figure` left out is the one the selection is
in, and a joint of a figure can be named for it. The `slot` left out is the [chosen
one](Scene.md#chosen-slots), or the figure's only one, or the only one on the selected joint. The
`region` left out is the one chosen with the slot, or the one the slot shows, or its only one. Each
then fills its parameter.

**Which skin.** Several [skins](#skins-of-a-figure) can each give a slot a region of one name. The
commands of a region take a `skin` to find it in. Left out, it is the region the figure shows, and
then that of the earliest skin. For a command that adds to a slot, `skin` is the one that takes what
is added. Left out, that is the default skin.

**Files.** Each of `files` is an image, from the project's directory or by its whole path. When one
cannot be read, the command is refused and nothing changes. The scene keeps one image file for each
file, however many regions show it.

- **`create::figure`** makes a figure called `name`, or `Figure`, with one joint. The joint is
  `root` in the figure's rig, and becomes the selection.
- **`create::figure_from_psd`** makes a figure from the layers of a layered PSD or PSB, as
  [Scene.md](Scene.md#a-figure-from-a-painted-file) describes. The `file` is read from the project's
  directory or by its whole path. The `name` is the figure's, and left out it is the file's. The
  `pixels` are those to a unit. Left out, they are what the scene's image file has, or 100.
- **`figure::add_images`** gives each file a slot and a region on the `joint`, named after the file.
  They go in front of the figure's other slots in the order given, so the last is the front one.
  Each region is centred on the joint, and is as large as its image at 100 pixels to a unit.
- **`figure::pixels_per_unit`** sets the `pixels` to a unit of the `image` file of that name, or of
  every one the figure shows when it is left out. The number belongs to the file, for every figure
  that shows it. It sizes a region that is added, and one that takes its image's size. The regions
  there are keep their size.
- **`figure::lit`** sets whether the scene's lights light the `figure` in a render. With `lit` left
  out it changes to the other state.
- **`select::figure`** selects the figures the `items` are in, and nothing else. An item is a figure
  or a joint of one, and one in no figure is passed over. Left out, they are the selected items.
- **`slot::add`** adds a slot that shows nothing, in front of the others.
- **`slot::remove`** takes a slot out with its regions. The image files stay in the scene.
- **`slot::duplicate`** copies a slot and its regions, directly in front of it on the same joint.
- **`slot::move`** puts a slot on another `joint` of its figure. With `keep_place` its regions stay
  where they are at the current frame. A region holds no shear, so where one would be needed the
  region keeps its x axis and its area, and the message says so.
- **`slot::reorder`** moves a slot to a `place` in the setup draw order, 0 for the back.
- **`slot::forward`** and **`slot::backward`** move `slots` one place in the setup draw order, and
  **`slot::to_front`** and **`slot::to_back`** all the way. Each slot is named by its figure's name,
  a slash and its own, such as `"Puppet/arm"`, so they can be of several figures. Left out, they are
  every chosen slot, or else the one a `slot` left out is. They keep their order among themselves.
- **`slot::color`** takes red, green and blue, or those and an alpha. **`slot::dark_color`** takes
  three, and left out takes the dark color away.
- **`slot::blend`** takes `normal`, `additive`, `multiply` or `screen`. Left out, it is `normal`.
- **`slot::show`** sets the region a slot shows at rest. Left out, the slot shows nothing.
- **`region::add`** adds a region that shows the `files` as a sequence, the first at rest. A slot
  that showed nothing shows it.
- **`region::remove`** and **`region::rename`** take one out or give it a `name`. A slot that shows
  a region goes on showing it under its new name.
- **`region::place`** sets its `translation`, its `rotation` in degrees, its `scale` and its `size`,
  in its joint's space. One left out stays as it is.
- **`region::color`** takes what `slot::color` takes.
- **`region::images`** gives a region other `files`, sets which of them is `shown` at rest, 0 for
  the first, or with `resize` gives it the size of the one it shows. With `resize` and no `files`,
  its images are read again, so one painted at another size since is taken as it is now.

A name that is taken is made unique as an item's is. Create > Figure Images is
`create::figure_images`, which no script can run. It asks for the files with the platform's dialog,
then runs `figure::add_images` with them in the order of their paths, so the journal lists that
line. Create > Figure from PSD is `create::painted_figure`, which asks for one file and runs
`create::figure_from_psd` with it. The Choose Images button of the properties editor is
`region::choose_images`, which no script can run either. It runs `region::images` in the same way,
for the region that is chosen or that the chosen slot shows.

### Image files

These commands change the record the scene keeps of an [image file](Scene.md#figures), for every
figure that shows it. None changes a file, and a region keeps its size through each. Each is one
step of the history. The `image` is the record's name. Left out, it is the scene's only one, which
then fills it. The `part` is a part's name, and the first where several have it. Left out, it is
the image's only one.

The commands that read a painted file again look further for an `image` left out. It is the painted
file that the chosen region shows, then the only one the selected figure shows, then the scene's
only one. Modify > Figure Image > Read Painted File Again runs `image::read_again` this way.

- **`image::rename`** gives the record a `name`, made unique as an item's is.
- **`image::path`** has the record name another `file`, from the project's directory or by its whole
  path. The file is read for its size. It is refused when it cannot be read, when another image
  names it, or when a part's rectangle is not within it. The file of an image with
  [layers](Files.md#layers-of-painted-files) only has to be there.
- **`image::pixels_per_unit`** sets the `pixels` to a unit, whether or not a figure shows the image.
- **`image::read_again`** reads the painted file of an image with layers again, as
  [Reading a painted file again](Scene.md#reading-a-painted-file-again) says. It is refused for an
  image with no layers, whose file the views read when it changes.
- **`image::match_layer`** reads the painted file again, and gives a `part` the layer that the part
  `from` has. The part `from` takes the layer that `part` had. With none to take, it is marked
  missing or [taken out](Scene.md#reading-a-painted-file-again).
- **`image::split_layer`** reads the painted file again, and takes the layer of a `part` for a new
  one. The part is marked missing.
- **`image::remove`** takes the record out of the scene. It is refused while a figure shows a part
  of the image.
- **`image::add_part`** adds a part called `name`, or after the image. Its `area` is a rectangle in
  whole pixels: the left, the top, the width and the height. Left out, the part is the whole image.
- **`image::rename_part`** gives a part a `name` that no other part of the image has. A layer's name
  in its painted file stays.
- **`image::place_part`** gives a part another `area`, or left out makes it the whole image. It is
  refused for a layer.
- **`image::remove_part`** takes out a part that no figure shows.

### Skins of a figure

These commands change the skins a figure can wear, as [Scene.md](Scene.md#skins-of-a-figure)
describes. The `skin` left out is the one the figure shows, but for `skin::wear`. Each is one step
of the history. The skin that moves a mesh with its joints is a deformer, which [other
commands](#skins) change.

- **`skin::add`** adds an empty skin called `name`, or `skin`.
- **`skin::wear`** has the figure wear a skin. Left out, it is the default one.
- **`skin::duplicate`** adds a skin after another that holds the same regions and owns the same
  joints.
- **`skin::rename`** gives a skin a `name`.
- **`skin::reorder`** moves a skin to a `place`, from 1. The default skin stays at place 0.
- **`skin::remove`** takes a skin out with the regions no other skin holds. The default skin is not
  removed.
- **`skin::put`** puts a region in the skin `into` as well. The `skin` is one that holds it.
- **`skin::take`** takes a region out of a skin, when another holds it too.
- **`skin::own`** makes `joints` be there only while a skin that owns them is worn, and
  **`skin::disown`** takes them from the skin. Left out, they are the selected joints.

To give a skin a region of its own under a name the default skin has, name both in `region::add`. To
give it another image on the same mesh, name the skin as the `to_skin` of `region::link`.

### Meshes of a figure

These commands make a region a mesh that bends with the figure's joints, as
[Scene.md](Scene.md#meshes-of-a-figure) describes. The `region` names a mesh as it does a region,
and the figure, slot and region left out are filled as above. Each is one step of the history.

- **`region::mesh`** makes a region a mesh. Each of `points` is x and y in the space of the slot's
  joint. Each of `uvs` is the place on the image of the point in the same position, from 0, 0 at the
  bottom left to 1, 1 at the top right. `triangles` names three points for each triangle, counted
  from 0. Without `triangles` the points are the outline of one face, in order. Without `uvs` each
  point shows what the region shows there, and without `points` each lies where the region shows its
  UV. With none of the three, the mesh is the region's rectangle.
- **`region::link`** adds a mesh linked to the region, to the slot `to` or the same one, in the skin
  `to_skin` or the default one. It shows the `files`, or what its source shows, and is called `name`
  or what its source is.
- **`region::source`** links a linked mesh to another mesh, `source`, in `source_slot` or its own
  slot. `source_skin` names the skin that holds it.
- **`region::weld`** [welds](Scene.md#welds) the mesh to another, `source`, in `source_slot` or its
  own slot. `source_skin` names the skin that holds it. The points within the `distance` of the
  source then have its weights, and keep up with them. `distance` left out is a hundredth of the
  mesh's longest side, or the one the weld has. With no mesh named and two slots chosen, the first
  chosen is welded to the second.
- **`region::unweld`** takes away the weld to the `source`, or every weld of the mesh when none is
  named. The weights stay. Of two chosen slots, it takes the one that is welded to the other.
- **`region::bind`** binds a mesh to `joints` at the current frame, and weighs each point by how far
  the joints are from it inside the mesh. A point that no joint reaches goes to the nearest one, and
  the message counts them. Left out, `joints` are those the mesh is bound to, or all of the
  figure's. A mesh that is bound already takes the new pose and keeps its weights. The meshes that
  [welds](Scene.md#welds) join to it are bound at the same pose, and the message names them.
- **`region::unbind`** lets the mesh follow its slot's joint again. It keeps its weights for the
  next bind.
- **`region::weigh`** sets the `weight` of `points` for a `joint` the mesh is bound to. Each point's
  other joints share the rest, unless `normalize` is false. A point with no other joint stays wholly
  the joint's, so give it to the other joint instead.

The rest trace a mesh from its image and edit it. A point is named by its number in the mesh, from
0, and a place is x and y in the space of the slot's joint. Each names a mesh and not one linked to
it, which follows its source.

- **`region::trace`** gives a region or a mesh the outlines of what is painted on its image. A pixel
  is painted when its alpha is above `threshold`. `tolerance` is how far an outline may stand off
  from the paint, and `padding` how far the paint is grown first. An island of fewer pixels than
  `speck` is left out. These four are in pixels of the image, but for `threshold`, which is from 0
  to 1. `spacing` adds points inside, that far apart. Each one left out is as the properties editor
  has it, which starts with the values [outlines](../api/Images.md#outlines) have and no points
  inside. A mesh traced again takes its weights and blend shapes from the
  nearest places on the old one, and loses its fixed edges.
- **`region::add_points`** adds a point inside the mesh at each of `points`, and selects them.
- **`region::add_point_on_edge`** adds a point on the `edge` between two points, and selects it.
  `share` is how far along the edge it is, from the first point, and is 0.5 when left out.
- **`region::draw_edge`** adds a point, selects it, and fixes an edge to it from the point `from`.
  The new point is at the place `to` inside the mesh, or `share` of the way along the `edge`.
- **`region::move_points`** moves each of `points` to the place in the same position in `to`. The
  image follows the points. With `image_stays` true it stays where it is, and the points move over
  it.
- **`region::remove_points`** removes `points`, and the fixed edges that end at them.
- **`region::fix_edges`** fixes edges, so that no triangle crosses them. `edges` has two points for
  each edge, one edge after another.
- **`region::release_edges`** releases fixed edges, given the same way. The triangles stay.

`region::remove_points`, `region::fix_edges`, `region::release_edges` and
`region::add_point_on_edge` take the selected points or edges when `points`, `edges` or `edge` is
left out, and the mesh they are of. With no edge selected, two selected points stand for the edge
between them. They are refused when the parts of several meshes are selected.

A point that stays keeps its weights and its blend shapes. The points change their numbers when
others are removed, and new ones are numbered after them.

`region::color`, `region::images`, `region::rename` and `region::remove` work on a mesh too.
`region::place` and the `resize` of `region::images` do not, since a mesh has points and no place or
size.

### Clips, boxes, points and paths of a figure

These commands add and change the attachments that show no image, as
[Scene.md](Scene.md#clips-boxes-points-and-paths) describes. Each of `points` is x and y in the
space of the slot's joint. A slot that showed nothing shows what is added to it. Without a `name`,
that is called `clip`, `bounding box`, `point` or `path`.

- **`slot::add_clip`** adds a clip through at least three `points`. It ends at the slot `end`, and
  left out it runs to the front. With `outside` true it shows what is outside it.
- **`slot::add_box`** adds a bounding box through at least three `points`.
- **`slot::add_point`** adds a point at its `translation`, turned by its `rotation` in degrees. Each
  left out is zero.
- **`slot::add_path`** adds a path through at least two `points`. `handles` gives the left and the
  right handle of each point in turn, and without them the path is smooth. `closed` is false when
  left out, and `constant_speed` is true.
- **`region::draw`** gives a clip, a bounding box or a path other `points`, and a path its
  `handles`. A bound one stays bound when it has as many points as before.
- **`region::clip`** sets the `end` of a clip, empty for the front, and whether it shows the
  `outside`. One left out stays as it is.
- **`region::path`** sets whether a path is `closed`, and its `constant_speed`.

`region::bind`, `region::unbind` and `region::weigh` take a clip, a bounding box and a path as they
take a mesh, but the bind gives each of their points to the nearest joint alone. `region::place`
sets the `translation` and the `rotation` of a point, and nothing of the other three.
`region::rename` and `region::remove` take every kind. `region::color` and `region::images` take
none of these, since they show no image.

## Setting values by name

A script sets by value what a person sets with the properties editor, the timeline editor or a
manipulator. None of the four commands below is on a menu, and none has a value to fill, so a value
left out is refused before anything changes.

- **`edit::rename`** gives one item its `name`, as one change named `rename`. The item is the
  one `item` names, or the one selected item, which then fills the parameter, so a line straight
  after a create command names what it made. With no item named and not exactly one selected, it
  is refused. A name another item has is made unique by `Scene::available()`, as the properties
  editor makes one, so `Body` becomes `Body.001`. An empty name is refused, and the name the
  item has already changes nothing.
- **`edit::set`** sets one number a curve can drive on the items it is given, the selection by
  default, named by its `path` as [Animation.md](Animation.md#what-is-keyed) lists them. Each
  item starts from what the current frame shows, as `transform::place` does, and takes the value.
  An angle is one of the three the item turns through in its own order, and the other two keep
  theirs. A path an item does not declare, and a value that its lens, emission or deformer cannot
  hold, are refused, and no item changes. It is one `command::Edit` over every item, named
  `set <path>`, and auto key keys it with the edit, as an edit in the properties editor is keyed.
  Items that hold the value already change nothing.
- **`timeline::range`** gives the timeline its `start`, `end` and `rate` through
  `Document::timing()`, as the timeline editor's fields do. A value left out is the timeline's,
  which fills it, and with none given it is refused.
- **`transform::poly::move`** moves the parts it is given by its `offset`, three numbers in each
  item's own space, the space its geometry is in, before its placement. Its parts are vertices,
  edges, faces or a curve's handles, taken as the attribute commands take theirs: the first part
  named chooses the kind. An edge brings its two vertices and a face its loop's, each once, as
  `manipulator::Target` gathers them for a drag, and the faces around a moved vertex take their
  new normals. It is one `command::Vertex` named `move`, as a drag is one, and undo puts back
  the points and normals it stored. An offset of nothing changes nothing. A modelling operation
  leaves parts where they were, as an extrude does, and this is how a script moves them.

## Text forms

`script/Text.h` reads and writes what a script names.

- **An item** is named by its name, which is unique in its scene, as
  [Scene.md](Scene.md#the-scene) says. A name no item has is refused, saying which.
- **Parts** of one item, in a run of indices, are written as the item's name, a dot and a
  letter for the kind of part. The index, or the first and last of the run, follows in
  brackets: `Cube.f[2]`, `Cube.v[0:3]`. The letters are `v` for a vertex or a curve's control
  point, `e` for a half edge, `f` for a face and `h` for a curve's handle. The form is read from
  the end, so a name may hold dots and brackets, as `Cube.001.v[0:3]` does. Selected parts are
  written in rising runs, each kind of each item apart.
- **A frame** is a whole number.
- **A key** is every key one item has on one frame, written as the item's name, an `@` and the
  frame: `Cube@12`, `Cube@2.5`. The form is read from the end, so a name may hold an `@`. A text
  not in the form is refused, as is an item the scene does not hold, or a frame it has no key on.
- **A vector** is three numbers. One filled from the editor's state is listed as the shortest
  decimal that reads back as the same value, so a line shows `0.1` rather than the digits of the
  float nearest it.

Parts that cannot be selected are refused, and the selection is left as it was. A text not in
the form is refused, and so is a part of another kind than the one asked for. An item that does
not exist is refused, as is a kind of part the item lacks or an index past its parts.

## The journal

`script::Journal` lists what the editor ran and what it said, in the order it happened. The
console shows it. `CommandTable::journal()` holds the editor's one journal, and the
`app::Reporter` points at it.

- **A command** a script can run is listed as the line that runs it again, whichever of a menu,
  a key or a script ran it, as `timeline.set({ items: ["Cube"], frame: 24 })`. The arguments
  are written in the order of the parameters, filled ones included, so running the line again
  acts on the same items at the same frame. A toggle is listed with the state it set, as
  `timeline.auto_key({ on: true })`, so the line sets it rather than flipping it.
- **A notice** follows the command that posted it, as done or refused. `Reporter::report()` and
  `Reporter::refuse()` list it. The notes of an outcome, `document::Done::notes`, follow the notice
  as said, one entry each. They name what the command could not do as asked.
- **A console line** is listed as typed before what it ran. What a script printed or a line
  came to is listed as said, and the problem a script stopped on as failed.
- The line goes in before the command runs, and is written again with its filled arguments
  once it has, so what the command said follows it.
- A command that cannot be run as a script is not listed.
- The journal keeps the last 1000 entries, and `revision()` moves with every change to it.

## The console

An area can hold a console, the `console` editor, which `control::ConsoleEditor` draws in the
immediate layer. Shift+F4 shows one in the area under the cursor.

- **The list** is the journal, newest at the foot, above the line. A typed line is set after a
  `>` in the active text, a command in the secondary text, a refusal and a problem in red, and
  the rest in the ordinary text. An entry over lines takes a row for each. The wheel scrolls
  back through it, and an entry added brings it to the foot again.
- **The line** takes TypeScript. Return runs it through `app::Scripting`, empties it, and keeps
  the keyboard for the next line. A line of nothing but spaces runs nothing.
- **The arrows.** While a console's line holds the keyboard, the controller gives it the up and
  down arrows before the ui and the bindings. Up steps back through the lines run before, and
  down steps forward, past the newest to the line being written. Every console shares the lines
  run, and each keeps its own line being written and its own scroll.

## Running a script

A script is TypeScript, run by `v3dlib_script` as [api/Scripting.md](../api/Scripting.md)
describes: its types are stripped, and the JavaScript left runs on QuickJS-ng.

`app::Scripting` holds the editor's runtime. The controller builds it over the command table,
and binds it once every command is registered.

- **Each command is a function by its path.** `timeline.set({ items: ["Cube"], frame: 24 })`
  runs `timeline::set` as `CommandTable::run()` does. A command takes one object of arguments,
  or none. Anything else, or a refusal from `run()`, is an `Error` in the script with the
  refusal's text, so a script stops where a menu would show a notice, unless it catches it. A
  command's call comes to `undefined`.
- **`console.log`** lists what it is given in the journal, a string as it is and anything else
  as JSON, joined by spaces.
- **A console line** is listed in the journal as typed. Then come the commands it ran and what
  they said, then the value it came to, or the problem it stopped on as `line:column` and the
  message. Every line runs in the scope the lines before it left.
- **A startup script** is the file the command line names after `--script`.
  `Scripting::startup()` runs it once, in the scope the console's lines share. It runs at the
  end of the controller's `start()`, unless recovery is offered then. In that case it runs once
  the offer is answered or dismissed, on the scene the answer leaves, so a Recover cannot replace
  what the script did. `startup()` returns why the script did not run to its end: a missing
  file name, a file that cannot be read, or a script that stops on a problem. A script run from
  `start()` makes `start()` return that reason. One run after the answer has no caller, so the
  editor logs the reason and quits. Either way the editor does not stay open on a scene the
  script did not finish. The command line is read as
  [api/engine/Lifecycle.md](../api/engine/Lifecycle.md#the-command-line) describes, and the
  editor reads `--script` from what the engine leaves.
- **How long each may run.** A console line is stopped after a second, since the editor waits for
  it. A script file may run for 10 minutes, `Scripting::FILE_LIMIT`, because it may model and key a
  whole scene. The time its commands take counts.

**The declarations.** `data/scripts/editor.d.ts` declares every command a script can run, for `tsc`
or an author's editor to check a script against. `script::declarations()` writes it from the command
table: each command is a function in the namespace of its path, and takes an optional object of its
arguments, each optional. A boolean is `boolean`, a number or an integer is `number`, a vector is
`[number, number, number]`, vectors are an array of those, a pair is `[number, number]`, and numbers
are a list of two, three or four. Text and an item are `string`, and items, parts, keys and texts
are `string[]`. The editor suite checks the shipped file against the commands, so a command added or
changed means writing the file again.

**The examples.** `data/scripts/examples/` holds scripts that show how one is written: keying
items, making primitives and taking one back, and catching a refusal. `pillars.ts` finishes a
scene. It imports `pillars.glb`, the file beside it, which places one mesh on two nodes. It then
places the two items, gives one a rotation order and linear keys, makes a camera and a light,
saves, and starts a batch. `robot.ts` models a hovering robot from primitives, shaping each by
moving its faces and with extrudes, insets and a split. It gives the body hard, creased edges and
the antenna's tip a colour. It lays out the UVs of every part on one sheet with no overlap. It reads
the texture set in the folder `robot` beside it into a material for the body and the arms, and
gives the head, its visor, the antenna and the tip materials of their own. It gives the head a blend
shape that narrows the visor. It groups the head and the whole, and puts a lattice round the antenna
and its tip. It keys the groups and the camera's field of view over two seconds. Auto key then keys
the blend shape's weight and the lattice's points on the head's key frames. It then saves, and
exports `robot.glb` and `robot.usda`.

`cat.ts` makes a character. It models a striped cat as one mesh. The front of a cube is extruded
from the end of the tail to the nose. The legs, the ears and the eyes are then extruded from its
sides. The script keeps the number and the place of each vertex, and so lays each on an ellipse
where the shape needs it. Its colours are materials on faces, so every format holds them. It then
does the following:

- **It makes 24 joints.** They are the spine, the tail and the legs of the left side, which
  `joint.mirror` gives to the right. `joint.orient` turns each so that a turn about its x bends it
  forward or back.
- **It binds the mesh** to them with automatic weights. It takes most of the legs' weight off the
  trunk, smooths what is left, and keeps four joints to a point, so a game shows the cat as the
  editor does.
- **It keys seven poses** over four seconds at 24 frames a second. The cat stands, stretches,
  stands, sits, lifts a paw, sits, and stands as it began. The script works out how each leg bends
  to put its foot in its place. It keys the pose halfway between each two as well, which keeps the
  feet on the ground.
- **It saves**, and exports `cat.glb` and `cat.usda`.

`lamplighter.ts` makes a cut-out figure from the images in the folder `lamplighter` beside it. A man
lifts a lantern on a misty night. The script does the following:

- **It makes nine joints and eleven slots.** Three of the slots blend with what is behind them:
  the shade multiplies, the glow of the lantern adds and the mist screens. The others are
  normal.
- **It bends a sleeve.** The sleeve is a mesh of nine columns, and the points at the elbow follow
  both joints of the arm.
- **It adds the skin `winter`**, with another coat and head. Its sleeve is a linked mesh, which
  takes its shape and weights from the first.
- **It keys five poses** over two seconds, and stands the figure among 3D boxes, with a wall behind
  it and a crate in front.
- **It saves**, exports `lamplighter.glb`, `lamplighter.usda` and `lamplighter.rib`, and renders the
  frame where the lantern is highest.

`robin.ts` makes a cut-out figure from the painted file `robin.psd` in the folder `robin` beside it.
The script does the following:

- **It makes the figure from twelve layers.** The tags in their names leave out the paper, make the
  wing a mesh and put both eyes in one slot.
- **It adds four joints**, puts slots on them where they are painted, moves the breast, and keys
  four poses over a second. The first is the pose the robin is painted in.
- **It reads the painting again** from `robin_repainted.psd`, which stands for the same file after
  an artist worked on it. The wing is longer, the tail has another name, the leaf is gone and a
  berry is new. The script then traces the wing again and takes out the leaf's slot.
- **It saves**, and exports `robin.glb`.

`sleeve.ts` traces a painted sleeve and bends it, with the images of the lamplighter. The script
does the following:

- **It traces the sleeve** into a mesh of 12 points round its paint.
- **It draws three fixed edges** across it, one along the elbow and one to each side, and binds the
  mesh to both joints of the arm. The points of the edges go over from one joint to the other, and
  those of the outline follow one joint alone.
- **It adds a point** in the middle of the elbow, after the mesh is weighed.
- **It adds the skin `winter`**, whose sleeve is linked to the first and shows another image.
- **It keys the elbow** bending and straightening over a second, saves, and exports `sleeve.glb`.

`arm.ts` makes an arm of two meshes that are [welded](Scene.md#welds), with the images of the
lamplighter. The script does the following:

- **It makes three joints**, for the upper arm, the forearm and the hand.
- **It makes two halves of a sleeve**, each a mesh of six columns of three points that shows a part
  of its own image. They meet at the elbow, where each has three points in the same places.
- **It binds both to the three joints and welds the forearm's half to the other.** It weighs them
  again after that, as one.
- **It paints the elbow** with the brush that smooths. The stroke changes both halves.
- **It keys the elbow and the wrist** bending and straightening over a second, saves, and exports
  `arm.glb`.

The examples ship with the editor. CI checks each against `editor.d.ts`. The editor suite runs each
headless, in its own process. The project it runs on holds a cube, a timeline of three frames
and renders of 32 by 24 pixels at one sample, and every file and folder beside the examples is
copied into it. An example fails there when the run fails or runs no command, so an example that no
longer works does not ship. The suite also reads back the project `pillars.ts` saved, and checks
that its batch wrote every frame, and the project
`robot.ts` saved, with its parts, attributes, UVs, materials, keys, deformers and both exports. It
checks that the cat of `cat.ts` is one closed mesh on one skeleton, that no frame tears it or folds
it flat, and that its feet keep to the ground. The engine's model loader then has to load its glTF
export, and play it as the editor shows it. The suite holds the diorama's `cat.glb` to what `cat.ts`
exports.

It checks the slots, skins, weights and keys of the lamplighter, its exports and its one picture.
The engine's rig loader then has to load its glTF export. On each frame checked and in both skins, a
game has the same parts as the views, in the same order and at the same points.

It runs the robin's script with and without the second read. The poses, the keys, the ids and what
each unchanged slot shows have to be alike. A game has to load its glTF export. The editor's device
suite draws the figure before the read and after it, on the frame of the painted pose. Each view has
to be within 2 of 255 of the painting's merged picture at every pixel.

It runs the sleeve's script with and without the point it adds last, which has to leave the weights
of the others as they were. Both sleeves have to be the same shape on each frame, with no triangle
turned over. moya renders each one bent, and the device suite draws each in a view. Every place that
the paint along the outline is taken to has to show in the picture, and the arm has to be one piece
with no hole. A game has to load its glTF export.

It runs the arm's script with and without its stroke, which has to change the weights of both halves
and leave the seam closed. On every frame, the points the halves share have to be in one place, and
no triangle turned over. moya renders each frame and the device suite draws each in a view. Each
picture has to show the arm as one piece with no hole, and nothing of what is behind it along the
seam. A game that loads the glTF export has to put each point within 2e-5 units of where the editor
does, on every frame.

**The robin's painted files** are written by `tests/fixtures/make_robin_files.ts`, whose header says
how to run it.

**The lamplighter's images** are drawn by `tests/fixtures/make_lamplighter_images.ts`, whose header
says how to run it.

**The robot's texture set** is baked by Blender onto the robot's UVs, by
`tests/fixtures/make_robot_textures.py`, which reads the UVs from the diorama's `robot.glb`. Its
files are named as Substance 3D Painter names its OpenPBR export. To make it again after a change to
the robot's shape or its UVs:

1. Run the example, and copy its `robot.glb` over the diorama's.
2. Run the generator with the command in its header.
3. Run the example again. Copy its `robot.glb` over the diorama's, and its `robot.usda` and
   `robot_textures` over those in `tests/fixtures/`.
4. Run `tests/fixtures/make_blender_robot.py`.

Background: [ADR-0153](../adr/editor/0153-editor-scripts-are-typescript-run-on-quickjs.md)

## The headless run

`vertical3d-headless` is the editor as a console program. It runs a script against a project
with no window, and a shell, a build or a farm waits for it and reads its exit status. It is
built beside `vertical3d.exe` from `src/headless.cxx`, and reads the editor's config from its own
data directory. It runs as the same user as the editor, so it writes the same log and reads the
same settings.

```
vertical3d-headless --script <file> [--project <directory>] [--processes <count>]
```

**What it builds.** The controller is made with `Controller::Run::Headless`, and its
`features()` asks the engine for the config alone, with no window and no input. `start()` builds
the document, the playback, the batch, the camera profiles and the tools. It builds no views,
areas, pointer, ui, renderer, render view, file dialog or prompt. Every command a script can
run acts or refuses as [With no views](#commands-a-script-can-run) says.

**What it runs.** `start()` does the whole run through `editor::HeadlessRun`, in this order:

1. **The project.** `--project` names a directory. One that holds a project's manifest is
   opened. Any other is a new project, which a save writes there. With no `--project`, the run
   works on the editor's default project. No recovery is offered.
2. **The count of processes.** `--processes` gives how many frames the run's batch renders at
   once, a whole number above 0. It replaces the user's setting for this run, and leaves the
   setting as it is. [Rendering.md](Rendering.md) says how a batch shares the machine.
3. **The script.** `--script` is required, and runs as a startup script does, in the scope a
   console's lines share.
4. **The batch.** A batch the script started renders every frame before the run ends.

It then quits, and the loop runs no frame.

**The exit status** is 0 when every step does what it was asked. It is a failure when there is no
`--script`, or when the project cannot be opened. It is a failure too when `--processes` is not a
whole number above 0, when the script stops on a problem, or when any frame fails. A command that
refuses is an `Error` in the script, so a refusal the script does not catch fails the run. A run
that fails ends at once, and a batch still rendering is stopped.

**The output.** The log goes where the editor's goes. The journal is printed on the standard
output as it grows, after each command and at the end of the run, through `script::printed()`:

- A command and a typed line are printed as they are, as the line that runs it again.
- Anything else is a comment, `// `, for each line of its text. A refusal begins `refused: `, and
  the problem the run stopped on begins `failed: `. A notice that something was done and what a
  script printed begin with nothing more.

What a run prints is therefore a script that runs the same commands again, with what they said
as comments. A run that fails prints why as its last line.

Background: [ADR-0220](../adr/editor/0220-editor-a-headless-run-is-a-console-program-of-its-own.md)
