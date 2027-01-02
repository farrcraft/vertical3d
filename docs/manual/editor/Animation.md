# Animating

How to key an item's properties, edit the keys in the timeline and the graph editor, and play the
animation. [Concepts.md](Concepts.md#frames-keys-and-curves) defines frames, keys and curves.

The Animation workspace has a perspective view and a view through the scene's camera side by
side, with the outliner and the properties editor. A strip along the foot holds the timeline, the
graph editor and the console as tabs. Click its tab at the top of the window to use it.

## What can be keyed

| Item | Properties |
|---|---|
| Every item but a 2D joint | Translation, Rotation and Scale, each X, Y and Z. A joint's are measured from its rest |
| 2D Joint | Translation, Scale and Shear, each X and Y, and Rotation, which is one angle |
| Camera | Field of View, Extent, Near and Far |
| Light | Intensity, Red, Green, Blue, Cone and Soft Edge |
| Mesh | The Weight of each blend shape |
| Lattice | How far each point is moved, along X, Y and Z |

To pose a character, key its joints, as [Characters.md](Characters.md#pose-and-key-the-character)
describes. A mesh bound to them needs no keys, and its weights cannot be keyed.

For a [cut-out figure](CutOutFigures.md#pose-and-key-the-figure), only its own place and its joints
are keyed. The images its slots show and its draw order are not.

A rotation is keyed as three angles in degrees, turned about X, then Y, then Z, unless you
choose another order for the item.

## Change the order an item turns in

An item turns about its three axes in an order, `XYZ` unless you choose another. Two angles can
come to turn about the same line, which is called a lock: in `XYZ`, a quarter turn about Y makes
X and Z turn the same way. Choose an order whose middle axis the item turns least about.

- **In the properties editor**, select the item and choose an order from the **Order** list
  under Rotation. The item keeps its angles and keys, so it turns to a new pose.
- **From a script**, `edit.rotation_order({ items: ["Cube"], order: "ZXY" })` does the same.
  Add `keep_pose: true` to keep the item where it is instead. Every frame with a rotation key
  is then keyed again with angles in the new order, so each keyed pose stays, though the turn
  between two keys can change.

Either is one step, which one undo takes back.

## Set the frame

Any of these sets the current frame:

- Drag the **Frame** field in the timeline, or click it and type.
- Click or drag on the ruler at the top of the timeline or the graph editor.
- Choose an item from the **Animate** menu: **Next Frame**, **Previous Frame**, **First Frame**,
  **Last Frame**, **Next Key**, **Previous Key**, **First Key** or **Last Key**.
- Click the first frame, previous key, next key or last frame button in the timeline. Rest the
  cursor on a button to see what it does and its key.
- Press Shift+Left or Shift+Right for the first or last frame, and Up or Down for the next or
  previous key.

The key items go to the keys of the selected items, or of every item when nothing is selected.
The frame stays within the range. The window's caption and the status bar show the frame.

## Key an item by hand

1. Set the frame.
2. Move, turn or scale the item, or change its values in the properties editor.
3. Choose **Animate > Set Key**.

Set Key keys every property of each selected item at the current frame. One undo takes the keys
away.

**Key a change before you change the frame.** If you change a keyed property and then change the
frame, the property shows its curve again, and your change no longer shows. The change is not
in the animation and is not rendered.

## Key changes as you make them

Choose **Animate > Auto Key**, or check **Auto Key** in the timeline. The menu item is checked
while auto key is on.

While auto key is on, each move with a manipulator and each edit in the properties editor keys
the properties it changed, at the current frame. The change and its keys are one step, which one
undo takes back. A move of a lattice's points keys them too. A rename, or a move of a mesh's
vertices, sets no key.

Choose **Animate > Auto Key** again to turn it off. The project saves whether it is on.

## Set the frame range and rate

In the timeline, drag or type into the two **Range** fields for the first and last frames, and
choose a rate from the **Rate** list, in frames a second. Each change is one step of the
history.

A new scene runs at 24 frames a second, over frames 1 to 120. The range cannot run backwards,
and the rate must be above zero. Keys stay on their frames when the rate changes, so the
animation plays faster or slower.

## Play the animation

Choose **Animate > Play**, or click the play button in the timeline. Playback runs at the frame
rate and starts again from the first frame after the last. While it plays, the button shows a
square. Choose **Animate > Stop**, or click the button again, to stop. Space plays and stops
too.

The editor keeps the frames it has worked out, and plays them again without working them out. A
strip along the bottom of the timeline's ruler covers the frames that are kept. An edit that changes
those frames takes the strip away, and it comes back as they play. While the animation plays, the
editor works out the frames that come next, so the strip runs ahead of the playhead.

## Edit keys in the timeline

The timeline shows a row for each selected item. A diamond marks each frame the item has a key
on, for any of its properties.

- **Click a diamond** to choose that key. Chosen keys are drawn in amber.
- **Drag a chosen key** along the row to move every chosen key by whole frames. A key moved onto
  another replaces it.
- **Press Delete**, or choose **Animate > Delete Keys**, to delete the chosen keys.
- **Click the ruler**, or a row away from its keys, to choose no key and set the frame there.

Moving and deleting keys are each one step of the history.

To show a timeline in an area, move the cursor over it and press Shift+F12.

## Edit curves in the graph editor

The graph editor draws each curve of the selected items over frames across and values up. A
curve of an X, Y or Z property is red, green or blue. Each key is a diamond.

- **Click a key** to choose it. The chosen key is drawn in amber with its handles.
- **Drag the chosen key** to move it to another frame and value. A key moved onto another
  replaces it.
- **Drag a handle** to change the slope of the curve through the key. Both sides of the key take
  the new slope.
- **Leave a key's handles alone** and the editor gives the key a slope from the keys either side
  of it. The curve then stays between the values of each two such keys, and is flat at the first
  key, the last, and any key higher or lower than both its neighbours. A handle you drag can take
  the curve past a key.
- **Click Frame All** to fit the view to the selected items' curves.

Each move of a key or a handle is one step of the history.

## Choose how a curve leaves a key

A key's interpolation is how its curve runs to the next key. **Step** holds the value until the
next key, and **Linear** runs straight to it. **Bezier** runs along a smooth curve shaped by the
key's handles.

- **In the graph editor**, click a key and choose from the **Interpolation** list beside
  Frame All. The change is one step of the history.
- **From a script**, this line makes the Cube's `translation.x` key on frame 24 linear:

  ```
  timeline.interpolation({ interpolation: "linear", items: ["Cube"], path: "translation.x", frame: 24 })
  ```

  Leave out `path` to set every key the item has on that frame. Leave out `items`, `path` and
  `frame` to set the key chosen in the graph editor.

New keys are Bezier. To make Set Key and auto key make another kind, run
`timeline.new_key_interpolation({ interpolation: "linear" })` in the console. The editor keeps
your choice for every project and the next time it starts. It does not change keys you have
already made, and undo does not take it back.

To move around the graph:

| To | Do this |
|---|---|
| Slide the graph | Hold Left Ctrl and drag |
| Show more or fewer frames and values | Hold Left Alt and drag. Drag right for fewer frames, and up for fewer values |
| Zoom about the cursor | Turn the mouse wheel |

To show a graph editor in an area, move the cursor over it and press Shift+F6.

## Make an item follow another

A **constraint** has one item follow another, its **target**. There are four:

| Constraint | What the item does |
|---|---|
| IK | A chain of joints bends so that its end stays on the target, such as a leg whose foot stays on the floor |
| Aim | Turns to face the target, such as a camera that looks at a character |
| Parent | Moves, turns and scales with the target, such as a cup in a hand |
| Point | Moves with the target and does not turn |

To make one:

1. Select the item that is to follow.
2. In the properties editor, open the **Constraints** heading at the end of the **Item** tab.
3. Check **Snap to Target** if the item is to go to the target. Leave it clear for the item to stay
   where it is and follow from there.
4. Choose the target from **Parent to**, **Aim at** or **Point to**. For IK, select the last joint
   of the chain, and choose from **IK to**. The chain is that joint and the one above it. Choose
   another joint in **From** for a longer chain.

**Animate > Constrain** does the same for several items at once. The target is the
selected item that was made last, whatever order you click in.

When an IK chain is to stay where it is and does not end on the target, the editor adds a group at
the chain's end, beneath the target. The chain follows the group.

To change one, select an item it poses, or its target:

- **Drag Weight** to have the item follow less. At 0 it does not follow. Key the weight, as any
  other number, to pick a thing up or put it down.
- **Click the eye** at the end of the row to turn the constraint off or on.
- **Choose a Pole** for an IK chain or an aim. A knee bends towards it.
- **Click Remove** to take the constraint out.

You can still move an item that a constraint poses. What you change is the item's own place, which
shows as far as the weight lets it.

Constraints are solved in order. When one is solved before another that it depends on, its row says
so. Click **Put in Order** to mend it.

## See an item's keys

Select the item, and click the **Keys** tab in the properties editor. It lists each property
that has keys, with how many it has.
