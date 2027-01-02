# Running commands by name

How to find a menu command by typing its name, how to run commands as a script in the console,
and how to run a script with no window. A **command** is one action the editor can take, such
as making a cube or setting a key. Each menu item and each key runs one.

## Search for a command

1. Press F3, or click **Search** at the right end of the top bar. **Search Commands** on the
   Vertical|3D menu and the Help menu does the same.
2. Type words from the command's menu path, such as `cube` or `poly cone`.
3. Press the up and down arrows to choose a row, then press Enter. Or click the row.

The list holds every item of the menu bar, and of the active area's header, that runs a command.
Each row shows the item's menu path, such as `Create > Poly > Cube`, and its key if it has one.

Each word you type has to be in the path, in any case. Rows whose own name starts with the
first word come first. An empty search lists every command. Press Escape to close the search
without running anything.

A command run from the search acts on the active area, as its key would.

## Open the console

Move the cursor over an area and press Shift+F4. The Animation workspace also has a console
as a tab along its foot.

The console has a list of what has run, newest at the foot, and a line at the bottom for typing.
Turn the mouse wheel over the list to scroll back.

## Run a script line

1. Click the line that reads "Type a script, and press Return".
2. Type a line of TypeScript, such as `create.poly.cube()`.
3. Press Return.

The line runs, and the list shows it, followed by each command it ran and what each said. The
up and down arrows step back and forward through the lines you have run. Each line runs where
the lines before it left off, so a name you declare stays for the next line.

## Name a command in a script

A command's script name is its name with dots between the parts. Each one is a function:

| Menu item | Script |
|---|---|
| Create > Poly > Cube | `create.poly.cube()` |
| Create > Group | `create.group({ items: ["Cube", "Cone"] })` |
| Animate > Set Key | `timeline.set({ items: ["Cube"], frame: 24 })` |
| Animate > Auto Key | `timeline.auto_key({ on: true })` |
| Animate > Constrain > Parent | `constraint.parent({ items: ["Cup"], target: "Hand" })` |
| Modify > Extrude Face | `transform.poly.extrude_face({ parts: ["Cube.f[2]"] })` |
| Modify > Shade Smooth | `transform.poly.shade_smooth({ parts: ["Cube.f[0:5]"] })` |
| New, in the materials panel | `material.create({ name: "Paint" })` |
| Edit > Undo | `edit.undo()` |
| Edit > Hide | `edit.hide({ items: ["Cube"] })` |
| File > Save | `project.save()` |

A command that takes arguments takes one object, and each argument can be left out. One left
out is taken from the editor as it is: the selected items, the selected parts, or the current
frame. A toggle such as Auto Key flips when `on` is left out.

`transform.place()` sets where items stand, how they are turned and how large they are. Each of
`translation`, `rotation` and `scale` is three numbers, and one left out keeps what the item
has. The rotation is in degrees, in the item's rotation order. The values are measured from the
item's parent, as the properties editor shows them. Give `space: "scene"` to measure them in the
scene instead. A rotation or a scale in the scene is refused under a parent stretched more on
one axis than another.

`edit.set()` sets one number on items, named by its `path` as a key names it: `translation.y`,
`rotation.x`, `scale.z`, a camera's `lens.fov`, `lens.extent`, `lens.near` and `lens.far`, and a
light's `emission.intensity`, `emission.red`, `emission.green`, `emission.blue`, `emission.cone`
and `emission.delta`. With auto key on, the number is keyed at the current frame. A path the item
does not have, or a value its lens or light cannot take, is refused.

`edit.rename()` gives one item a new `name`. It renames the `item` you name, or the one item
selected when you leave `item` out, so a line straight after a create command names what it
made. A name another item has gets a number after it, as `Body.001`.

`timeline.range()` sets the timeline's first and last frames and its frame rate, as its `start`,
`end` and `rate`. One left out keeps what the timeline has.

`transform.poly.move()` moves the vertices, edges or faces you name by its `offset`, three
numbers measured in the item's own space, before the item is placed, turned or scaled. It is
not on a menu, since the manipulators move parts by hand. An extruded face has not moved until
it is moved:

```
transform.poly.extrude_face({ parts: ["Cube.f[2]"] });
transform.poly.move({ parts: ["Cube.f[2]"], offset: [0, 0.5, 0] });
```

`transform.poly.crease()` gives edges or vertices a crease, as its `sharpness` from 0 to 10,
where 10 is fully sharp. `transform.poly.color()` paints vertices or faces, as its `color` of
three numbers: linear red, green and blue, from 0 up. Neither is on a menu, and neither can leave
its value out. The parts you name say which kind it works on:

```
transform.poly.crease({ parts: ["Cube.e[0:3]"], sharpness: 2 });
transform.poly.color({ parts: ["Cube.f[2]"], color: [1, 0.2, 0] });
```

`timeline.interpolation()` sets how a curve leaves a key: `"step"`, `"linear"` or `"bezier"`.
Name the key by `items`, `path` and `frame`, or leave all three out for the key chosen in the
graph editor. A frame where the item has no key is refused.
`timeline.new_key_interpolation()` sets the interpolation of the keys you make from then on, in
every project. `render.batch_processes()` sets how many frames Batch Render renders at once, as
its `count`, in every project.

`project.import_scene()` adds the scene of the glTF or USD file its `file` names, as File >
Import does with a file you choose. A relative path is read from the project's
directory, such as `project.import_scene({ file: "pillars.glb" })`. `clip` names the clip that keys
the file's cut-out figures, such as `project.import_scene({ file: "dog.glb", clip: "walk" })`.
Without it, each figure's first clip is used. A clip that no figure has is refused.

`project.export_scene()` writes the scene to the file its `file` names, as File > Export does
with a file you choose. The extension chooses the format: `.glb` or `.gltf` for glTF, `.usda`,
`.usdc`, `.usd` or `.usdz` for USD, and `.rib` for RIB. A relative path is written in the
project's directory, such as `project.export_scene({ file: "robot.glb" })`.

`workspace.open()` shows the workspace its `name` gives, such as
`workspace.open({ name: "Shading" })`.

The console lists each command you run from a menu or a key as the script line that does the
same thing. Copy a line from the list to learn a command's script name and arguments.

The file `data/vertical3d/scripts/editor.d.ts`, beside the program, declares every command a
script can run.

## Lay out UVs

`transform.poly.project_uvs()` lays the faces you name flat in the texture, seen from straight in
front of them. `min` and `max` are the corners of the rectangle they fill, each two numbers from
`[0, 0]` at the bottom left of the texture to `[1, 1]` at the top right. Left out, the faces fill
the whole texture:

```
transform.poly.project_uvs({ parts: ["Cube.f[2]"], min: [0, 0], max: [0.5, 0.5] });
```

Faces that hide one another overlap in the texture, so name the sides of a box in a line of their
own each. The command is not on a menu.

## Build a cut-out figure

[CutOutFigures.md](CutOutFigures.md) says how to make a figure from the menus, and when to use these
commands.

A figure's images stand in **slots**. A slot is on one joint, and shows one of its **regions**, a
rectangle with an image. The slots are drawn from the back to the front. These lines make a figure
of two joints and three images:

```
create.figure({ name: "Puppet" });
create.joint_2d({ parent: "root" });
figure.add_images({ joint: "root", files: ["images/body.png", "images/head.png"] });
figure.add_images({ joint: "Joint", files: ["images/arm.png"] });
region.place({ slot: "arm", translation: [0.5, 0], rotation: 30 });
```

A relative file is read from the project's directory. Add `figure` when neither the figure nor a
joint of it is selected. The `slot` can be left out when it is chosen in the outliner or a view, or
is the only one on the selected joint.

| Command | What it does |
|---|---|
| `create.figure()` | Makes a figure of a `name` with one joint |
| `create.figure_from_psd()` | Makes a figure of a `name` with a slot for each layer of the painted `file`, at `pixels` to a unit |
| `figure.add_images()` | Gives each of the `files` a slot and a region on the `joint`, in front of the others |
| `figure.lit()` | Lights the figure by the scene's lights in a render, or shows its images' own colours. Without `lit` it changes to the other state |
| `figure.pixels_per_unit()` | Sets the `pixels` to a unit of an `image`, or of every image of the figure. New regions take their size from it |
| `create.joint_2d()` | Makes a 2D joint beneath `parent`, resting at a `translation` whose z is 0 |
| `joint.length()` | Sets the `length` of the bones of the `items` |
| `joint.rest()` | Makes the pose shown the rest of the `items` |
| `joint.inherit()` | Sets what the `items` `inherit` from the joint above: `"normal"` for all of it, `"only_translation"`, `"no_rotation_or_reflection"`, `"no_scale"` or `"no_scale_or_reflection"`. With `keep_place: true` they stay where they are |
| `joint.rig_name()` | Gives the 2D joint `item` the `name` a game finds it by. Without one, it has the item's |
| `select.figure()` | Selects the figures that the `items` are in |
| `slot.add()` | Adds an empty slot of a `name` to a `joint` |
| `slot.duplicate()`, `slot.remove()` | Copies the `slot` with its regions, or deletes it |
| `slot.rename()` | Gives the `slot` a new `name` |
| `slot.move()` | Puts the `slot` on another `joint`. With `keep_place: true` its image stays where it is |
| `slot.reorder()` | Moves the `slot` to a `place` in the draw order, 0 for the back |
| `slot.forward()`, `slot.backward()` | Moves the chosen slots, or the `slots` named as `"Puppet/arm"`, one place toward the front or the back |
| `slot.to_front()`, `slot.to_back()` | Moves them all the way to the front or the back |
| `slot.color()`, `slot.dark_color()` | Tints the `slot` with a `color`, or sets what its darkest pixels become |
| `slot.blend()` | Sets how the `slot` blends: `"normal"`, `"additive"`, `"multiply"` or `"screen"` |
| `slot.show()` | Shows another `region` in the `slot`, or nothing |
| `region.add()` | Adds a region that shows the `files` in turn to the `slot` |
| `region.rename()`, `region.remove()` | Renames or deletes the `region` |
| `region.place()` | Sets the `translation`, `rotation`, `scale` and `size` of the `region` on its joint |
| `region.color()` | Tints the `region` with a `color` |
| `region.images()` | Shows other `files`, sets which is `shown`, or with `resize: true` takes the image's size |
| `region.mesh()` | Makes the `region` a mesh, from `points`, `uvs` and `triangles`, or as its own rectangle |
| `region.bind()`, `region.unbind()` | Binds the mesh to `joints` where they stand now and weighs its points by how near each joint is, or lets it follow the joint of its slot alone |
| `region.weigh()` | Sets the `weight` of `points` of the mesh for a `joint`. Their other joints share the rest, so a point that follows one joint alone stays with it. Give the weight to another joint to change that |
| `region.trace()` | Makes the `region` a mesh that follows its paint, or traces a mesh again. `threshold`, `tolerance`, `padding`, `speck` and `spacing` are the [settings of a trace](CutOutFigures.md#choose-how-closely-a-trace-follows-the-paint) |
| `region.add_points()` | Adds a point to the mesh at each of `points`, which lie inside it |
| `region.add_point_on_edge()` | Adds a point on the `edge` between two points, a `share` of the way along it, or in its middle |
| `region.draw_edge()` | Adds a point with a fixed edge to it from the point `from`. The new point is at the place `to`, or on an `edge` as above |
| `region.move_points()` | Moves each of the `points` to its place in `to`. With `image_stays: true` the image stays where it is |
| `region.remove_points()` | Removes `points` |
| `region.fix_edges()`, `region.release_edges()` | Fixes `edges`, so that no triangle crosses them, or releases them. `edges` has two points for each edge |
| `region.link()` | Adds a mesh that shares the shape of the `region` to the slot `to`, with other `files` |
| `region.source()` | Links a linked mesh to another mesh, `source`, in `source_slot` |
| `region.weld()` | Gives the points of the mesh that are within a `distance` of another mesh, `source`, in `source_slot`, the weights it has there, so that the two bend as one. They keep up with it until `region.unweld()`, which leaves the weights |
| `slot.add_clip()` | Adds a clip through `points` to the `slot`. It hides what is outside it in the slots up to `end`, or what is inside it with `outside: true` |
| `slot.add_box()` | Adds a bounding box through `points`, which a game tests for a hit |
| `slot.add_point()` | Adds a point at a `translation` with a `rotation`, where a game puts something |
| `slot.add_path()` | Adds a curve through `points`, with `handles` or smooth, open or `closed: true` |
| `region.draw()` | Gives a clip, a bounding box or a path other `points`, and a path other `handles` |
| `region.clip()` | Sets the `end` slot of a clip and whether it shows what is `outside` it |
| `region.path()` | Sets whether a path is `closed`, and its `constant_speed` |
| `skin.add()` | Adds an empty skin of a `name` |
| `skin.wear()` | Puts a `skin` on the figure, or the default one |
| `skin.duplicate()`, `skin.rename()`, `skin.remove()` | Copies the `skin`, gives it a new `name`, or deletes it with the regions only it has |
| `skin.reorder()` | Moves the `skin` to a `place` in the list, from 1 |
| `skin.put()`, `skin.take()` | Puts the `region` in the skin `into` as well, or takes it out of the `skin` |
| `skin.own()`, `skin.disown()` | Shows `joints` only while the figure wears the `skin`, or always again |

A mesh has no place or size of its own, so `region.place()` and `resize` do not work on one.

These lines trace the sleeve of an arm, add a point in the middle of its lower side and draw a fixed
edge from there to the upper one:

```
region.trace({ slot: "sleeve", tolerance: 4, padding: 2 });
region.add_point_on_edge({ slot: "sleeve", edge: [1, 2] });
region.draw_edge({ slot: "sleeve", from: 12, edge: [9, 10] });
```

A point is named by its number, counted from 0, and a new one is numbered after the others. The
console says how many points a trace made, which is 12 here. The script `sleeve.ts` below draws
edges round an elbow this way, and binds and bends the sleeve.

A **skin** is a set of regions that the figure wears together, such as an outfit. Every figure has
the skin `default`, and shows its region wherever the skin it wears has none of that name. These
lines make a skin with another image for the arm, and put it on:

```
skin.add({ name: "armor" });
region.add({ slot: "arm", name: "arm", skin: "armor", files: ["images/steel_arm.png"] });
skin.wear({ skin: "armor" });
```

The commands of a region act on the one the figure shows. Add `skin` to name another skin's.

These lines make a figure from a painted file, and read the file again after it was painted over:

```
create.figure_from_psd({ file: "images/bird.psd", name: "Bird", pixels: 50 });
image.read_again({ image: "bird" });
```

[CutOutFigures.md](CutOutFigures.md#make-a-figure-from-a-painted-file) says what a read keeps. The
scene has a record of each image file, which these commands change:

| Command | What it does |
|---|---|
| `image.read_again()` | Reads the painted file of the `image` again |
| `image.match_layer()` | Gives the `part` the layer that the part `from` has |
| `image.split_layer()` | Makes the layer of the `part` a new part, and marks the `part` missing |
| `image.rename()` | Gives the `image` a new `name` |
| `image.path()` | Has the `image` read another `file` |
| `image.pixels_per_unit()` | Sets the `pixels` to a unit of the `image` |
| `image.remove()` | Takes the `image` out of the scene, when no figure shows it |
| `image.add_part()` | Adds a part of a `name`, which is an `area` of the image: the left, the top, the width and the height in pixels |
| `image.place_part()` | Gives the `part` another `area`, or the whole image |
| `image.rename_part()`, `image.remove_part()` | Gives the `part` a new `name`, or takes it out when no figure shows it |

The `image` can be left out when the scene has only one, and the `part` when the image has only one.
`image.match_layer()` and `image.split_layer()` read the file again too.

These lines show the part in the slot `face` only inside a square. The clip has a slot of its own,
which is first in the draw order:

```
slot.add({ joint: "Joint", name: "mask" });
slot.reorder({ slot: "mask", place: 0 });
slot.add_clip({ slot: "mask", points: [[-1, -1], [1, -1], [1, 1], [-1, 1]], end: "face" });
```

To move the points of a clip, a bounding box, a point or a path by hand, select the joint of its
slot, choose Select > Vertex and drag its points as a mesh's. Select > Handle does the same for the
handles of a path. `region.bind()`, `region.unbind()` and `region.weigh()` work on a clip, a
bounding box and a path as on a mesh.

## Blend a mesh between shapes

These lines keep the shape of the mesh `Face`, move a point, make a target of the change and show
half of it:

```
blend.hold({ item: "Face" });
transform.poly.move({ parts: ["Face.v[0]"], offset: [0, 0.1, 0] });
blend.add({ item: "Face", name: "Smile" });
deform.set({ item: "Face", deformer: "Smile", setting: "weight", value: 0.5 });
```

| Command | What it does |
|---|---|
| `blend.hold()` | Keeps the shape of the mesh `item` before an edit |
| `blend.release()` | Lets go of the kept shape. The points stay where they are |
| `blend.add()` | Makes a target called `name` from the edit, or from the mesh `source` |
| `blend.use()` | Has the blend shape `deformer` add a `target`, or adds a new blend shape for it |
| `blend.rename()` | Gives a `target` another `name` |
| `blend.remove()` | Removes a `target` and the blend shapes that add it |

## Make items follow others

[Animation.md](Animation.md#make-an-item-follow-another) says what a constraint does. These commands
make one. Each has the `items` follow the `target`, and `snap` puts them on it:

| Command | What it does |
|---|---|
| `constraint.ik()` | Bends the joints `items`, which are a chain, so that the chain's end follows the target |
| `constraint.aim()` | Turns each item to face the target |
| `constraint.parent()` | Has each item move, turn and scale with the target |
| `constraint.point()` | Has each item move with the target |

These change the `constraint` named, or the only one that poses a selected item:

| Command | What it does |
|---|---|
| `constraint.set()` | Gives a `setting` a `value`, such as `"weight"`, or gives it other `items`, another `target` or another `pole` |
| `constraint.enable()` | Switches it on or off, as `on` says |
| `constraint.move()` | Moves it to a `place` in the order, 0 for the first to be solved |
| `constraint.rename()` | Gives it another `name` |
| `constraint.remove()` | Takes it out |

`constraint.order()` puts every constraint after those it depends on.

## Add and change deformers

[Deformers.md](Deformers.md) says what a deformer does. These commands change the deformers of the
mesh `item`, or of the selected mesh:

| Command | What it does |
|---|---|
| `deform.add()` | Adds a deformer of a `kind`: `"blendshape"`, `"lattice"`, `"skin"` or `"wrap"`. `name` is what it is called |
| `deform.set()` | Gives a `setting` of the `deformer` a `value`, such as a blend shape's `"weight"` |
| `deform.enable()` | Switches the `deformer` on or off, as `on` says |
| `deform.reorder()` | Moves the `deformer` to a `place` in the order, 0 for the first to run |
| `deform.rename()` | Gives the `deformer` another `name` |
| `deform.remove()` | Takes the `deformer` out |

These add one to several meshes at once:

| Command | What it does |
|---|---|
| `deform.add_blend_shape()` | Adds a blend shape to each of the meshes `items`, or to the selected ones |
| `deform.add_skin()` | Adds a skin with no joints to each |
| `deform.add_wrap()` | Adds a wrap to each |

Each is one step of the history. A new deformer does nothing until it has a target, a lattice,
joints or a surface.

## Bend a mesh with a lattice

These lines put a lattice of eight points round the mesh `Cube`, move one of its corners, and set
another point's height by number:

```
lattice.fit({ items: ["Cube"], counts: [2, 2, 2] });
transform.poly.move({ parts: ["Lattice.v[7]"], offset: [0.5, 0, 0] });
edit.set({ items: ["Lattice"], path: "point.0.y", value: -0.25 });
```

| Command | What it does |
|---|---|
| `create.lattice()` | Makes a lattice with `counts` points along x, y and z, from 2 to 16 each. `interpolation` is `"bspline"` or `"trilinear"` |
| `lattice.fit()` | Puts a lattice round the meshes `items`, and has each bend by it. It takes `counts` and `interpolation` too |
| `lattice.use()` | Has the mesh `item` bend by a `lattice`, through a new deformer or the `deformer` named |
| `lattice.resize()` | Gives the lattice `item` other `counts`. Its points must have no keys |
| `lattice.interpolate()` | Sets how the lattice `item` bends between its points |

## Have a mesh follow another

This line has the mesh `Coat` follow the surface of the mesh `Body`, however `Body` bends:

```
wrap.bind({ item: "Coat", surface: "Body" });
```

| Command | What it does |
|---|---|
| `wrap.bind()` | Binds the mesh `item` to the surface of the mesh `surface`, as both show. With no `surface`, it binds the item's wrap again. `deformer` names one of several wraps |

[Deformers.md](Deformers.md#have-a-mesh-follow-another) says when a wrap has to be bound again.

## Bind a mesh to a skeleton

[Characters.md](Characters.md) says how to rig a character from the menus.

These lines make two joints, bind the mesh `Body` to them and turn one, which bends the mesh:

```
create.joint({ parent: "", translation: [0, 0, 0] });
create.joint({ parent: "Joint", translation: [1, 0, 0] });
deform.bind({ item: "Body", joints: ["Joint", "Joint.001"] });
edit.set({ items: ["Joint.001"], path: "rotation.z", value: 45 });
```

| Command | What it does |
|---|---|
| `deform.bind()` | Binds the mesh `item` to `joints` where they stand now, with a weight group for each |
| `weight.automatic()` | Weighs the points of the mesh `item` again by its joints. `parts` or `groups` weighs only some, and `locked` names the groups to leave alone |
| `weight.paint()` | Paints the weights of a `group` with a stroke of a brush, on a mesh or on a [mesh of a figure](CutOutFigures.md#paint-the-bend) |
| `brush.set()` | Sets the brush that [a drag paints with](Characters.md#paint-weights) |
| `view.weights()` | Chooses the `group` whose weights View > Show > Weights shows, and the brush paints |
| `deform.unbind()` | Lets the mesh go from its joints. It keeps its weights |
| `deform.map_group()` | Has a weight `group` of the mesh follow another `joint`, or none with `joint: ""` |
| `deform.skin_method()` | Sets how the joints blend: `"linear"`, as a game does it, or `"dual_quaternion"`, which keeps the volume of a twist |

Binding weighs the points by the joints near them. Only the points in no group of the skin are
weighed. `weight.automatic()` weighs the others again. `deform.bind()` and `weight.automatic()` take
a `resolution`, which is 128. Raise it, up to 256, when fingers that are close together share
weights. A `falloff` below 4 blends the joints over a wider part of the mesh.

A mesh with several skins needs the `deformer` too, which is the name of one.

A stroke is a list of places on the mesh as it is posed. These lines add to the weight of `Joint`
along a line, and to the other side of the mesh at once:

```
view.weights({ group: "Joint" });
weight.paint({ item: "Body", stroke: [[0, 0, 1], [1, 0, 1]], radius: 0.25, mirror: "x" });
```

`brush` is `"add"`, `"remove"`, `"replace"` or `"smooth"`, and `strength` is from 0 to 1. `locked`
names the groups to leave alone, and `limit` is how many groups a point may be in. Undo takes a
whole stroke back. The brush follows the surface. Give `through: true` to reach every point in its
radius.

`brush.set()` takes the same settings for the brush you drag in a view, and keeps those you leave
out. This one paints both sides, and leaves the group `Joint` alone:

```
brush.set({ brush: "smooth", strength: 0.3, mirror: "x", locked: ["Joint"] });
```

The mirror `""` turns the mirror off, and the limit 0 the limit.

These change weights by number. Each acts on the points in `parts`, or on the selected ones, or on
all of them when none is selected. The first line gives half the weight of two points to the group
`Joint`, and the second leaves every point the four groups it has most weight in, which is all a
game reads:

```
weight.set({ parts: ["Body.v[0:1]"], group: "Joint", weight: 0.5 });
weight.limit({ item: "Body", count: 4 });
```

They take a mesh of a cut-out figure too. Name its `figure`, `slot` and `region` in place of the
`item`, and give `points` by number in place of `parts`. With nothing named, a command takes the
mesh of the slot you chose:

```
weight.smooth({ figure: "Doll", slot: "sleeve", strength: 0.5 });
```

`weight.automatic()` and `weight.paint()` take one in the same way. A stroke over the seam of two
welded meshes paints both, whichever is named.

| Command | What it does |
|---|---|
| `weight.set()` | Gives the points a `weight` in the `group`, from 0 to 1 |
| `weight.add()`, `weight.scale()` | Adds an `amount` to the weights of the `group`, or multiplies them by a `factor` |
| `weight.normalize()` | Scales the weights of each point to sum to one |
| `weight.limit()` | Leaves each point the `count` groups it has most weight in, or 4 with no `count` |
| `weight.prune()` | Takes each point out of the groups its weight is `below` a number in, or below 0.01 with none given |
| `weight.smooth()` | Moves the weights toward those of the points around, by a `strength` from 0 to 1 |
| `weight.mirror()` | Gives the points the weights of the group `from` across the mesh, in the group `to` or the one of the opposite name |
| `weight.copy()` | Gives the points the weights of the mesh `from`, at the nearest place on it |
| `weight.add_group()`, `weight.rename_group()`, `weight.remove_group()` | Adds a group of a `name`, gives the `group` another, or takes it out |
| `weight.reorder_group()` | Moves the `group` to a `place` in the list, 0 for the first |
| `select.weight_group()`, `select.unweighted()` | Selects the points in the `group`, or those in none |

Except in `weight.normalize()`, the other groups of each point give or take the difference, unless
they are `locked`.

## Change a chain of joints

These lines put a joint in the middle of an arm, then make the other arm:

```
joint.insert({ item: "wrist.L" });
joint.mirror({ items: ["shoulder.L"] });
```

| Command | What it does |
|---|---|
| `joint.draw()` | Turns the tool that draws joints on or off |
| `joint.insert()` | Puts a joint between `item` and the joint above it, `at` a share of the way down, or half way |
| `joint.remove()` | Removes `items`, and keeps what is beneath them where it is |
| `joint.connect()` | Puts `item` beneath the joint `to`, where it stands. With `to_tip` it moves to the end of that joint's bone |
| `joint.orient()` | Turns each of `items` so that its `axis` runs along its bone |
| `joint.mirror()` | Makes the other side of `items` and all beneath them, `across` x, y or z |
| `joint.move()` | Moves `items` by a `translation` and a `rotation`. What is beneath them stays, unless `beneath` is true |
| `joint.to_rest()` | Returns `items` to their rest pose |
| `joint.to_bind()` | Returns `items` to where they were when a mesh was bound to them. It asks for the `mesh` when two of them differ |
| `select.skeleton()` | Selects every joint of the skeletons that `items` are in |

Items left out are the selected joints. `joint.orient()`, `joint.to_rest()` and `joint.to_bind()`
take `whole: true` to act on each joint's whole skeleton. A bound mesh stays as it shows when its
joints are changed, and only the last two pose it. Mirrored joints have no keys, and no mesh
follows them until you bind one.

## Build a material

The `material` commands do what the Shading workspace does. [Materials.md](Materials.md) describes
it. Each is one step of the history, and names its material by the name in the list:

```
material.create({ name: "Paint" });
material.set({ material: "Paint", input: "base_color", color: [0.6, 0.05, 0.03] });
material.set({ material: "Paint", input: "specular_roughness", value: 0.2 });
material.assign({ items: ["Cube"], material: "Paint" });
```

| Command | What it does |
|---|---|
| `material.create()` | Makes a material of a `name` |
| `material.duplicate()`, `material.remove()` | Copies the `material`, or deletes it |
| `material.rename()` | Gives the `material` a new `name` |
| `material.set()` | Sets one `input` to a value |
| `material.set_texture()` | Gives one `input` the image that `file` names |
| `material.clear()` | Puts one `input` back to the value a new material has |
| `material.assign()` | Gives the `material` to every face of the `items` |
| `material.assign_faces()` | Gives the `material` to the faces in `parts` |
| `material.rename_slot()`, `material.remove_slot()` | Renames or removes the `slot` of an `item` |
| `material.read_textures()` | Reads the texture set that `file` names, a folder or one image of the set, and gives it to the `items` |
| `material.add_node()` | Adds a pattern node of a MaterialX `definition`, with a `name` |
| `material.link()` | Links the node `from` to an `input` |
| `material.rename_node()`, `material.move_node()`, `material.remove_node()` | Renames a `node`, moves it to a `position` in the graph, or deletes it |

- **An input** is named by its OpenPBR name, such as `base_color`, `base_metalness` or
  `specular_roughness`. Add `node` to set an input of a pattern node instead.
- **What `material.set()` takes** depends on the input. A number is its `value` and a colour its
  `color`, three linear numbers of red, green and blue. A vector is a `vector`, a check box is `on`,
  a text is `text` and a file is a `file`. An `attribute` names the mesh's own values to read, such
  as `color` for painted colours.
- **`items` or `parts` left out** are the selected ones. An empty `material` takes the material off.
- **A relative `file`** is read from the project's directory.

This pattern gives a material squares of two colours:

```
material.create({ name: "Tiles" });
material.add_node({ material: "Tiles", definition: "ND_checkerboard_color3", name: "Squares" });
material.set({ material: "Tiles", node: "Squares", input: "uvtiling", vector: [16, 12] });
material.link({ material: "Tiles", from: "Squares", input: "base_color" });
```

[editor/Scripting.md](../../editor/Scripting.md#materials) gives every argument, such as a texture's
colour space, wrap and placement.

## Name items and parts

- **An item** is named by its name, as the outliner shows it: `"Cube"`.
- **Parts** are named by the item's name, a dot, a letter and an index in brackets, as in
  `"Cube.f[2]"`. The letter is `v` for a vertex or a control point, `e` for an edge, `f` for a
  face and `h` for a Bezier handle. A run of parts gives the first and the last index, as in
  `"Cube.v[0:3]"`.
- **A frame** is a whole number.

A modelling command given parts selects those parts first, whatever the select mask, and runs
on them. The items that hold them are selected, and nothing else.

## When a command refuses

A command that cannot do what it was asked stops the script with an error. The error's message
is the text the notice would show. Catch the error to go on:

```ts
try {
    timeline.set({ items: ["Sphere"], frame: 1 });
} catch (error) {
    console.log("not keyed:", (error as Error).message);
}
```

`console.log` writes what it is given into the console's list.

## Example scripts

The directory `data/vertical3d/scripts/examples/` beside the program holds these scripts to read
and copy from:

| File | What it does |
|---|---|
| `keyframes.ts` | Keys the item named Cube at every twelfth frame from 1 to 49 |
| `primitives.ts` | Makes a plane, a cylinder and a cone, then undoes the cone |
| `refusals.ts` | Keys a list of items, and catches the refusal for each item the scene lacks |
| `pillars.ts` | Imports `pillars.glb`, one mesh that two pillars share, places them, turns one on linear keys in an order of its own, adds a camera and a light, saves, and renders the timeline |
| `robot.ts` | Models a hovering robot from cubes and a cylinder, with extrudes, insets and a split, gives its body hard, creased edges and its antenna a coloured tip, lays out its UVs, dresses it in a texture set and four materials of its own, keys it rising and falling, its head turning, its antenna bending by a lattice, its visor narrowing by a blend shape and its camera closing in, then saves and exports `robot.glb` and `robot.usda` |
| `cat.ts` | Models a striped cat as one mesh, gives it joints and automatic weights, keys it stretching, sitting and lifting a paw, then saves and exports `cat.glb` and `cat.usda` |
| `lamplighter.ts` | Makes a cut-out figure from the images beside it, with joints, slots that blend, a sleeve that bends, a second skin and keys, stands it in a 3D scene, saves, exports it as glTF, USD and RIB, and renders a frame |
| `arm.ts` | Makes an arm of two meshes that meet at the elbow, welds them, weighs them as one, paints the elbow, bends the arm, then saves and exports `arm.glb` |
| `sleeve.ts` | Traces a painted sleeve into a mesh, fixes edges round its elbow, bends it, links a second sleeve to it in another skin, then saves and exports `sleeve.glb` |
| `robin.ts` | Makes a cut-out figure from the layers of a painted file, gives it joints and keys, reads the file again after it was painted over, then saves and exports `robin.glb` |

The console runs one line at a time. To run an example there, type its statements into the
console's line. A statement such as a loop has to fit on one line.

`pillars.ts` reads `pillars.glb` from the project's directory, so copy the file from beside the
script into the project first. It renders every frame of the timeline, so a short timeline and a
small picture size render it quickly.

`robot.ts` reads its texture set from a folder named `robot` in the project's directory. Copy the
`robot` folder from beside the script into the project first. Without it the script stops where it
reads the set. `lamplighter.ts` needs its folder of images, `lamplighter`, copied in the same way,
and so do `sleeve.ts` and `arm.ts`. `robin.ts` needs its folder of painted files, `robin`.

## Run a script file when the editor starts

Start the editor with `--script` and the path of a TypeScript file:

```
vertical3d.exe --script C:\scenes\primitives.ts
```

The editor starts, then runs the whole file once, in the scope the console's lines share. The
console lists the commands it ran. A file that cannot be read, or a script that stops on a
problem, is written to the log with the line it stopped at, and the editor closes. A file may run
for 10 minutes, and is stopped after that.

## Run a script with no window

`vertical3d-headless.exe`, beside `vertical3d.exe`, runs a script against a project and opens no
window. Use it from a shell, a build or a render farm:

```
vertical3d-headless.exe --script C:\scenes\pillars.ts --project C:\scenes\pillars --processes 4
```

- `--script` names the TypeScript file to run, and is required.
- `--project` names the project's directory. A directory that holds a project is opened. Any
  other directory becomes a new project, which `project.save()` writes there. Without it, the
  run works on the project the editor starts with.
- `--processes` says how many frames a batch renders at once, a whole number above 0. It holds
  for this run only, and leaves the number the editor keeps as it is.

The run runs the whole script. When the script starts a batch, the run waits until every frame
is rendered. Then it ends. It prints each command it ran as a script line, and what each said
as a comment after `//`, so what it prints is a script that runs the same commands again. The
log is written where the editor's is.

The run ends with the exit status 0 when everything it was asked to do was done. It ends with a
failure when there is no `--script`, when the project cannot be opened, or when `--processes`
is not a whole number above 0. It ends with a failure too when the script stops on a problem,
a refusal the script does not catch among them, or when any frame of its batch fails. A run that
fails prints why as its last line, and stops a batch still rendering.

## Take a picture of the editor

`--capture` writes one frame of the editor's window to a png file, and then closes the editor:

```
vertical3d.exe --script C:\scenes\primitives.ts --capture C:\pictures\editor.png --capture-after 30
```

`--capture-after` says which frame to write, counted from the first. It is 60 when not given.
The editor closes without asking about unsaved work.
