# Animation and the timeline

The editor keys the properties of scene items on frames and plays them back. This page covers
what can be keyed, how a curve behaves, a key's interpolation, how the scene is evaluated at a
frame, the Animate menu, the timeline and graph editors, and auto key.
[Files.md](Files.md#scene-documents) covers how curves are saved.

## What is keyed

A key drives one number. Every property a curve can drive has a path:

| Kind | Paths |
|---|---|
| Every kind | `translation.x`, `.y`, `.z`; `rotation.x`, `.y`, `.z`; `scale.x`, `.y`, `.z` |
| Camera, as well | `lens.fov`, `lens.extent`, `lens.near`, `lens.far` |
| Light, as well | `emission.intensity`, `emission.red`, `emission.green`, `emission.blue`, `emission.cone`, `emission.delta` |

A mesh has a path as well for each number of each of [its deformers](Scene.md#deformers). It is
`deformer.`, the deformer's id, a dot and the setting's name, such as `deformer.12.amount`. The id
never changes, so a curve stays on its number when the deformer is renamed or moved in its stack.

A [lattice](Scene.md#lattices) has a path for each number of each of its points' offsets. It is
`point.`, the point's number, a dot and the axis, such as `point.13.y`. Set Key on a lattice keys
every one of them with its placement. A change of its counts would number the points again, so it is
refused while one of these paths has a curve.

The first item a [constraint](Scene.md#constraints) poses has a path for each of the constraint's
numbers. It is `constraint.`, the constraint's id, a dot and the setting's name, such as
`constraint.12.weight`. Set Key on that item keys them with its placement.

`properties(item)` in `src/scene/Properties.h` lists an item's paths, and `declares(item, path)`
checks one. `properties(kind)` lists those every item of a kind has, which are the ones in the
table.

**What a kind adds to its placement is one table.** `added(kind)` gives a camera's lens, a light's
emission and [a 2D joint's numbers](Scene.md#2d-joints) as `Pose::Property` entries. Each holds its
path, the field and element a document stores the number at, and how to read it from a `Pose` and
write it into one. `properties()`, `values()`, `posed()` and the codecs of those kinds all read the
table, so a new number is one entry. A field of one number is stored as that number, and a field of
several, such as a lens's `clipping`, as an array.

**A joint's keys are measured from its rest.** A joint with a translation and angles of 0 and a
scale of 1 stands at [its rest](Scene.md#joints), so a change of the rest carries the animation with
it. The rest, the length and the axis are not keyed.

**A 2D joint has paths of its own.** They are `translation.x`, `translation.y`, `rotation`,
`scale.x`, `scale.y`, `shear.x` and `shear.y`, all of them entries of the table above, and it has
none of the nine others have. `rotation` is one angle, so a curve holds every turn it makes.

**A rotation is keyed as three Euler angles, in degrees,** one about each axis, turned in the
item's order. `rotation.x` is the angle about x in every order. In `XYZ` the item turns about x
first, then y, then z, and in `ZXY` about z first, then x, then y.
An item holds its rotation as a quaternion, which more than one set of angles gives. A key takes
the set closest to the curves' values at that frame, adding whole turns where they bring it
closer. A rotation keyed at 170 and then 20 degrees further is keyed at 190 rather than -170.
`eulerNear()` does this, and `fromEuler()` turns angles back into a quaternion, each in the order
it is given.

- **The order comes with the pose.** `Pose::order` is the item's order, and `values()` and
  `posed()` read and set the angles in it. Set Key, auto key, the properties editor and an
  evaluation all take poses, so each reads an item's angles in its own order. The importer reads
  a glTF rotation in the order of the item it makes.
- **A quarter turn about an order's middle axis locks it.** The first and last axes then turn
  about the same line, and the angle about the last is taken as 0. In `XYZ` a quarter turn about y
  locks, and z is taken as 0. A middle angle within about 0.0006 degrees of a quarter turn counts as
  one.
- **Rounding does not change which set is taken.** Two sets can be as close as each other, such as
  (180, 90, 0) and (0, 90, 180) to zero. Of sets within a hundredth of a degree of that, the one
  whose middle angle is within a quarter turn of 0 is taken. An angle half a turn from the one it is
  to be close to is taken as the lesser of the two, so half a turn read closest to zero is -180.
- **An item turns in one of six orders**, `XYZ` to `ZYX`, which `Item::ORDERS` lists. A new
  item and an imported one turn in `XYZ`. `edit::rotation_order` changes the order of items, and
  the properties editor's Order list runs it, as [Scene.md](Scene.md#the-scene) describes.
- **A change of order keeps the angles or the pose.** `command::Reorder` keeps the angles by
  default. The keys stay as they are, the item's own rotation takes its angles read closest to
  zero, and each frame turns through those angles in the new order, so the item moves. Keeping
  the pose leaves the item's rotation as it is. It keys every frame any of its rotation curves
  has a key on, on all three angles, with the same rotation read in the new order. Each frame's
  angles are read closest to the last frame's, an angle with no curve takes one, and a key keeps
  its interpolation and slopes. The keyed frames hold their poses, but the motion between them
  can change, since angles in another order turn along another path.
- **A change of order leaves a rotation as pending as it was.** A pending edit is found by
  comparing an item's angles with those it held when the frame was last set, and both are read in
  its order. `Scene::order()` reads the settled angles again in the new order, so a keyed
  rotation with no edit pending still shows its curves.

  Background: [ADR-0217](../adr/editor/0217-editor-a-change-of-rotation-order-keeps-the-angles-or-the-pose.md)

## Curves

A curve is a `v3d::animation::Curve`, which [Animation.md](../api/Animation.md#curve) describes.
Its keys sit on frames, each with its own interpolation (step, linear or Bezier) and its own
slopes. Before its first key a curve holds the first key's value, and after its last it holds
the last's. An automatic key's slopes are worked out again when a document is opened, whatever its
file holds.

The scene holds the curves. Each one is named by its item's document id and the path it drives,
as a parent is, so a key does not move its item's revision.

- `Scene::curve(id, path, curve)` sets a curve, and an empty curve removes it. It refuses a path
  the item's kind does not declare.
- `Scene::curves(id)` gives an item's curves by path.
- `Scene::keyedFrames(items)` gives every frame any of the items has a key on, rising.
- Removing an item removes its curves.

## A key's interpolation

A key's interpolation says how its curve leaves it for the next key: held until then (`step`),
in a straight line (`linear`), or along a cubic by the two keys' slopes (`bezier`).
`command::INTERPOLATIONS` lists them, `command::name()` gives the name a script uses, and
`command::interpolationNamed()` reads one.

**Setting it on keys.** `timeline::interpolation` gives keys an interpolation, as one change named
`interpolation`, which `Document::interpolate()` makes. A key keeps its value and slopes.

- **The keys** are those a script names by `items`, `path` and `frame`. Items left out are the
  selection, and a frame left out is the current frame. A frame is a number, so a key between
  whole frames, as an import makes, can be named. A path names one curve of each item. With no
  path, every curve the item keys on that frame is meant. A path left out is not filled, so the
  line names every curve again.
- **With none of the three given**, the key chosen in the graph editor is meant, and it fills all
  three. The chosen key is a `selection::ChosenCurveKey`, which every graph editor shares with the
  command. With no key chosen the command is refused.
- **Refusals.** No interpolation, a name that is not one of the three, an empty path, and a key
  the scene does not hold are each refused, and nothing changes. A key the scene does not hold is
  an item with no key on the frame, or none on the path there. Keys that all have the
  interpolation already change nothing, and say so, which is not a refusal.
- **The graph editor's Interpolation list** sets it on the chosen key, as
  [the graph editor](#the-graph-editor) describes.

**New keys.** A key set on a frame its curve has no key on takes the interpolation of new keys. A
key set again on a frame keeps its own interpolation and slopes. Set Key and auto key take the
setting. The importer's keys keep the file's interpolation.

- **The setting is the user's**, not the document's, so a document neither holds it nor changes
  with it. It is `bezier` until the user chooses another.
- **`timeline::new_key_interpolation`** sets it from `interpolation`, which has no value to fill.
  It is not a change to the document, so undo does not take it back. The user's settings keep it
  under `interpolation`, by its name, and the next run reads it back at startup through
  `EditCommands::restore()`. A name there that is not an interpolation leaves `bezier`. A setting
  that cannot be saved still holds until the editor closes, and the command says so.
- **The scene carries it** as `Scene::keying()`, which `command::Key` reads, so every caller of
  `Keyed::record()` takes it without being given it. Opening a document clears the scene and
  keeps the setting, and a change to it is not a change of the scene's revision.

## Evaluating a frame

**An item holds only the values the user gave it.** A curve never writes into an item. What a
frame shows is an `Evaluation` the scene makes, and making one changes nothing in the scene. The
evaluation gives each item its `Pose`, the placement, lens and emission a curve can drive, and
its `Placed` matrices. Every reader takes those from an evaluation: the views, the picker, the
manipulators, Set Key, the RIB export, the render view and the batch. A save writes the items'
own values, and playback moves no revision.

- `Scene::evaluate()` evaluates the current frame, as the views show it.
- `Scene::evaluate(frame)` evaluates any frame of the animation. The batch writes each frame
  from one, so it never changes the frame the user is on.
- A keyed property takes its curve's value at the frame. Every other property takes its item's
  value.
- A new frame computes the keyed items, everything beneath them, and the meshes whose deformers read
  any of these. Every other item keeps the result it had, as [Scene.md](Scene.md#hierarchy)
  describes. A frame evaluated before computes nothing while its results are [kept](#kept-frames).
- A frame is a finite number. `Scene::evaluate(frame)` throws `std::invalid_argument` for any
  other.
- A lens and an emission are then moved into their ranges, as `Lens::valid()` and
  `Emission::valid()` state them. Each key is valid, but curves keyed at different frames can
  cross between their keys, such as a far distance that passes inside the near one.

**An edit to a keyed property is pending until the frame is set.** A keyed property whose value
in its item has changed since the frame was last set, or since the item was added, shows that
value in an evaluation of the current frame, over its curve. Changing an unkeyed property of the
same item does not make its keyed ones pending.

- Set Key keys the values the current frame shows, so it takes a pending edit into the curves.
- Setting the frame drops every pending edit, the current frame included, and each keyed
  property shows its curve again. The item keeps the value it was given, which shows again if
  the curve is removed.
- A rotation is pending as a whole. Its angles are read from one quaternion, so a turn about one
  axis can change all three.
- A pending edit is not part of the animation. `Scene::evaluate(frame)` does not show it, so the
  batch does not render it.
- An edit is noticed by its value. Giving a property back the value it held when the frame was
  set is not an edit.
- A frame is not a command, so undo does not step back through frames. Undo puts back an item's
  own values. Before the frame changes, that puts each keyed property back on its curve. After
  it, the values put back are an edit, and are pending until the frame is set again.
- **A drag starts where the item is shown.** The manipulator's target takes each object's
  placement from the evaluation, and writes the whole placement into the object as it moves.

Background: [ADR-0120](../adr/editor/0120-editor-a-frame-is-evaluated-not-posed-into-items.md)

### Kept frames

The results of each frame evaluated are kept, so playing a range again computes nothing.

- **An edit drops what is made from it**, at every kept frame, and nothing else. A new key on a
  group drops the placements of the group and of everything beneath it, and keeps their shapes. A
  rename drops nothing.
- **A pending edit drops nothing.** The current frame shows it from results of its own, which are
  not part of the kept frames.
- **An item no curve reaches has one result**, which every frame shows.
- **What is kept has a bound** of a gigabyte. Past it, the frames shown longest ago go first. The
  frame shown last stays, however much it takes.
- **The frames after the current one are evaluated while the scene plays.** `Playback` calls
  `Scene::ahead()` for each step. The scene then evaluates the next frames on threads of its own,
  and goes round from the last frame of the range to the first. It goes as far ahead as a quarter of
  the bound has room for. A pending edit is left out of them.
- **An edit does not wait for a frame ahead.** A frame is evaluated from a copy of what it needs, so
  an edit neither stops for it nor changes it halfway. The results the edit reaches are dropped
  when the frame ends.
- **`Scene::keptFrames()` gives the frames that would compute nothing.** It takes in every edit made
  so far, evaluated or not. A frame that has lost any of its results is not one. There is none when
  no curve drives anything.

Background: [ADR-0331](../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md)

## The timeline

A document's `Timeline` holds its frame rate, the range of frames that plays, the current
frame, and whether auto key is on. The default is 24 frames a second over frames 1 to 120, with
auto key off. Keys sit on frames, so a change
of rate leaves every key where it is and changes how fast they play. The window's caption shows
the current frame.

The Animate menu:

| Item | Command | Effect |
|---|---|---|
| Set Key | `timeline::set` | Key every property of each selected item at the current frame, through the history, so one undo takes the keys away |
| Auto Key | `timeline::auto_key` | Turn auto key on or off. The item is checked while it is on |
| Delete Keys | `timeline::delete_keys`, Delete | Delete the keys chosen in the timeline editor, as one change, and choose none |
| Constrain | `constraint::ik`, `aim`, `parent`, `point`, `order` | Have the selected items follow the last of them in the scene's order, or put the constraints in order. [Scripting.md](Scripting.md#constraints) says what each does |
| Play, Stop | `timeline::playback::play`, `stop` | Start and stop playback. While playing, `simulate()` steps the frame at the frame rate and starts again from the first frame after the last. `timeline::playback::toggle`, Space, stops playback while it runs and starts it otherwise |
| Next Frame, Previous Frame | `timeline::playback::next`, `previous` | Step one frame, held within the range |
| First Frame, Last Frame | `timeline::playback::first`, `last`, Shift+Left and Shift+Right | Go to either end of the range |
| Next Key, Previous Key | `timeline::playback::next_key`, `previous_key`, Up and Down | Go to the nearest keyed frame after or before the current one |
| First Key, Last Key | `timeline::playback::first_key`, `last_key` | Go to the earliest or the latest keyed frame |

The keyed frames are those of the selection, or of every item when nothing is selected. Each
move to a frame sets the frame, which drops every pending edit.

## The timeline editor

An area can hold a timeline, the `timeline` editor, which `TimelineEditor` draws in the
immediate layer.

- **The controls** are one row. A control that would pass the area's right edge starts a new
  row, and the range's two ends stay on one.
- **The transport** is five icon buttons: first frame, previous key, play, next key and last
  frame, which do what the Animate menu's items do. Each key button carries a key's diamond.
  Play shows a stop icon while the scene plays, filled as a checked toggle is. Each button's
  tooltip names what it does, and the key bound to its command when there is one.
- **The fields** set the frame, and the first and last frames of the range, labelled Range and
  to. Each is as wide as its label and a frame number. The frame moves as its field is dragged,
  and is not a change. The range is one change, `frame range`, recorded when a field's drag or
  typing ends.
- **The rate** is chosen from a menu of 12, 15, 23.976, 24, 25, 29.97, 30, 48, 50 and 60 frames
  a second, each named as `24 fps`. A scene whose rate is none of them has its rate offered
  among them. A choice is the same `frame range` change. `Document::timing()` refuses a rate
  that is not a positive number and a range that runs backwards. A new range holds the frame
  within it.
- **A check** turns auto key on or off.
- **The ruler** counts frames in steps of 1, 2 or 5 times a power of ten, the smallest that
  leaves room for each number. The range's first frame sits half a frame in from the left of the
  tracks, and its last half a frame in from the right.
- **A strip along the foot of the ruler** covers the [kept frames](#kept-frames), in the colour the
  theme fills a bar with.
- **A row** for each selected item shows its keys as diamonds. A key here is every key the item
  has on one frame, across its curves, a `scene::FrameKey`. The chosen keys are drawn in the
  selection's amber, and the playhead runs down the ruler and every row in the theme's
  highlight.
- **A press on the ruler**, or on a row away from its keys, chooses no key and moves the frame
  to where it landed. A drag scrubs.
- **A press on a key** chooses it, unless it is chosen already. A drag moves every chosen key
  along by whole frames, drawn where it will land, and moves them when it is let go. The move is
  one change, `move keys`, which `Document::moveKeys()` makes. A moved key keeps its value,
  interpolation and slopes, and replaces a key it lands on.
- **Delete Keys** deletes the chosen keys, or those a script names, through
  `Document::deleteKeys()`, as one change, `delete keys`. A curve left with no keys is removed,
  and a deleted key stops being chosen.
- The chosen keys are a `selection::ChosenKeys`, which every timeline editor and Delete Keys
  share. A key stops being chosen when its item stops being selected or its frame is no longer
  keyed.

## The graph editor

An area can hold a graph, the `graph` editor, which `GraphEditor` draws in the immediate layer.

- **The graph** draws each curve of the selected items over a grid of frames and values. A
  curve whose path ends in `x`, `y` or `z` is drawn in that axis's colour, as the views draw the
  axes, and every other curve in the theme's text colour. Each key is a diamond. The grid's lines
  are 1, 2 or 5 times a power of ten apart, the smallest step that leaves room for each number,
  and each value line is numbered.
- **The ruler** above the graph numbers its frames. A press on it moves the frame to where it
  landed, and a drag scrubs. The playhead runs down the ruler and the graph in the theme's
  highlight.
- **A press on a key** chooses that one key of that one curve, a `scene::CurveKey`. A press
  away from every key chooses none. A drag moves the chosen key by whole frames and by any value,
  drawn where it will land, and records the move when it is let go. A moved key keeps its
  interpolation and slopes, and replaces a key it lands on.
- **The chosen key** is drawn in the selection's amber with its handles. A key has a handle
  toward each neighbour the curve is a cubic to, reaching a third of the way to that neighbour
  along its slope. A drag on a handle gives both of the key's slopes the slope from the key to
  the handle, and the key stops being automatic. A handle stays on its own side of the key.
- A move or a turn is one change, `edit curve`, which `Document::reshape()` makes. It refuses a
  path the item has no curve on, and a curve the same as the one there.
- **The Interpolation list** sits beside Frame All while a key is chosen, and shows the chosen
  key's interpolation as Step, Linear or Bezier. A choice gives the key that interpolation
  through `Document::interpolate()`, the change `timeline::interpolation` makes, and a choice of
  the one it has changes nothing.
- **The view moves as an orthographic viewport's does.** While the truck move is held (Left
  Ctrl) or latched, a drag moves the view. While the zoom or dolly move is (Left Alt), a drag
  right shows fewer frames and a drag up fewer values, about where the drag began. The wheel
  shows less about the cursor for a notch away from the reader, and more for a notch toward.
- **Frame All** fits the view to the selected items' curves, with a tenth of their span to spare
  each side and at least ten frames across. With no curves it shows the range, from -1 to 1. A
  new graph editor is fitted when it is first drawn. Each editor keeps its own view, and every
  graph editor shares the chosen key with the others and with `timeline::interpolation`.

## Auto key

**Auto key keys an edit as it is recorded.** While it is on, an edit to a number a curve can
drive keys that number at the current frame, and the edit and its keys are one change, which one
undo takes back.

- Only the properties the edit changed are keyed, on each item it changed. A rotation is keyed
  whole, as it is pending whole. An edit that changes nothing a curve drives, such as a rename,
  sets no key.
- A manipulator's gesture, an edit in the properties editor, a placement set by
  `transform::place` and a number set by `edit::set` are keyed. A gesture on a mesh's or a curve's
  components, and `transform::poly::move` on them, move geometry, which no curve drives, so they set
  no key. On a lattice's points either keys the numbers it changed.
- A manipulator's gesture changed a number if it left where the frame showed it, whatever the item
  holds. [PickingAndManipulators.md](PickingAndManipulators.md#manipulators) has the rule.
- `command::Keyed::record()` makes the key when an edit is recorded, and returns the edit alone
  when auto key is off. The key takes the value the edit left. A new key takes the interpolation
  of new keys, as Set Key's does.
- Turning auto key on or off is a change to the document, which undo takes back. The project
  saves it.

Background: [ADR-0105](../adr/editor/0105-editor-animation-is-scalar-curves-on-item-properties.md)
