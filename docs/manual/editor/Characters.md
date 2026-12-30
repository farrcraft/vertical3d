# Rigging a character

How to give a mesh joints, bind it to them, paint how it bends, pose and key it, and send it to a
game or another program.

![A striped cat sits and lifts a front paw](images/cat.png)

*Rendered by moya, at 800 by 600 with 16 samples along each side of a pixel. The cat is the one the
example script [cat.ts](../../../vertical3d/data/scripts/examples/cat.ts) makes, at frame 73, with a
floor, a wall and a second light added.*

A character is made of these:

- **Joints** are its bones. A joint under another moves with it, and a joint at the top with all
  that is under it is a **skeleton**.
- **A mesh** is its surface. One mesh can be the whole character.
- **A skin** is the [deformer](Deformers.md) that bends the mesh by the joints it is **bound** to. A
  cut-out figure's skin is something else, an outfit.
- **Weight groups** say how much each point of the mesh follows each joint. There is one for each
  joint, with the joint's name. A point's **weight** in a group runs from 0 to 1.

For a character made of flat images, see [CutOutFigures.md](CutOutFigures.md).

The steps below rig a simple arm, which bends once. A whole character is rigged in the same way.

## Make a mesh that can bend

A mesh bends only where it has points, so an elbow needs several rows of them.

1. Choose **Create > Poly > Cube**, and name it `Arm`.
2. Press 8 for the Face mask, and click the top face.
3. Choose **Modify > Extrude Face**, press W, and drag the green arrow up by about half a unit.
4. Do step 3 four more times. The arm is then about three and a half units high.
5. Press 5 for the Object mask.

Model a character with its arms and legs apart and nearly straight. Parts that touch are hard to
tell apart when the mesh is weighed.

## Draw the joints

1. Click empty space, so that nothing is selected, and choose **View > Camera > Front**.
2. Choose **Create > Draw Joints**, or press D.
3. Click near the bottom of the arm, then at its middle, then near its top. Each click adds a joint
   under the last one. Over a mesh, the joint goes in the middle of it, and elsewhere on the plane
   of the grid.
4. Press Q to put the tool away.
5. Double-click each joint in the outliner, and name them `Upper`, `Lower` and `Hand`.

While you draw:

- **Hold the button and drag** to place a joint with care. It is made when you let go.
- **Click a joint** to go on from it. That is how a second leg starts from the hips.
- **Press Escape** to end the chain. The next click then starts another skeleton. Press Escape once
  more to turn the tool off. With the tool off, Escape quits the editor.

**Create > Joint** adds a joint at the end of the selected joint's bone, without drawing.

### Change the joints

These are on **Modify > Joints**. Each keeps a bound mesh as it shows, whatever it does to the
joints.

| To | Do this |
|---|---|
| Move a joint, and not those under it | Check **Move Joints Alone**, and drag the joint with a manipulator. Clear the check when you are done |
| Add a joint in the middle of a bone | Select the joint at the bone's far end, and choose **Insert Joint** |
| Take a joint out | Select it, and choose **Remove Joints**. The joints under it stay |
| Put a loose joint under another | Select both, and choose **Connect Joints**. The lower one in the outliner goes under the other |
| Have each joint turn as its bone lies | Select the joints, and choose **Turn Along Bones** |
| Make the other side | Select the top joint of an arm or a leg, and choose **Mirror** |

**Draw one side of a character and mirror it.** The mirror is across x, so stand the character with
its middle at x = 0, facing along z. Name the joints of one side first, with `L`, `R`, `Left` or
`Right` as a word of the name, such as `Arm.L`, `arm_l` or `LeftArm`. The joints of the other side
then get the other word. A letter with a number after it, as in `L4`, is not read as a side.

The properties editor has a joint's **Rest**, the **Length** of its bone and the **Axis** the bone
runs along, as [Scene.md](Scene.md#edit-an-items-values) describes. A bound mesh moves with a rest
that you change there.

At another frame a bound mesh can show elsewhere than before, when you change a joint that has keys.
Place the joints before you key them.

## Bind the mesh to the joints

1. Select the mesh and the top joint of the skeleton together. Click one in the outliner, then hold
   Left Shift and click the other.
2. Choose **Modify > Skin > Bind to Joints**.

The mesh is bound to that joint and every joint under it, where they stand now. Each point follows
the joints near it. How near is measured through the inside of the mesh, so a finger does not follow
the bones of the finger beside it.

Read the notice. It names each joint that is outside the mesh. Such a joint moves nothing. It also
says how many points no joint reaches, such as those of a button that floats off a coat.
**Select > Unweighted Points** selects the points in no weight group.

To see the mesh bend, click the joint `Lower`, press E, and drag a ring. Joints are drawn over the
meshes, so you can click one that is inside. Choose **Modify > Joints > Go to Bind Pose** to
straighten the arm again.

### Bind again

**Go to the bind pose first**, with the whole skeleton selected by **Select > Whole Skeleton**. A
bind takes the pose shown as the one the mesh was modelled in.

- **To add a joint to a bound mesh**, make the joint and choose Bind to Joints again with the mesh
  and the top joint selected. Then click **Make Weights** under the skin, in the properties editor.
  A bind weighs only the points that have no weight yet.
- **After you move joints with Move Joints Alone**, click **Make Weights** too if the mesh should
  follow their new places. It replaces what you painted, except in locked groups.
- **Modify > Skin > Unbind** lets the mesh go. It keeps its weights for the next bind.

[Deformers.md](Deformers.md#change-a-meshs-deformers) describes the skin's row in the properties
editor, which does the same and says which joint each group follows.

## Paint weights

Paint where the mesh bends in the wrong place, or pinches. Pose it first, so that you see what each
stroke does.

1. Select the mesh, and nothing else.
2. In the properties editor, click the **Mesh** tab, and click the group to paint under **Weight
   Groups**. A mesh with one group needs no choice.
3. Choose **Modify > Paint Weights > Brush**, press B, or click the brush on the tool shelf. The
   views show the weights, from blue at none to red at all.
4. Drag over the mesh. The weights change as you paint, and a posed mesh moves with them.

The two rings on the mesh are the brush. The outer one is as far as it reaches, and the inner one
grows with its strength. Press [ and ] to make the brush smaller or larger, and Shift+[ and Shift+]
to make it weaker or stronger. The status bar gives both.

| Modify > Paint Weights | What a stroke does |
|---|---|
| Add | Adds to the weight |
| Remove | Takes from the weight |
| Replace | Moves the weight toward one value, which is 1 at first |
| Smooth | Moves the weight toward that of the points around it |

A stroke counts once where it crosses itself. Paint a second stroke for more. The other groups of
each point give or take the difference. The brush paints the side of the mesh you see.

Undo takes a whole stroke back, and Escape drops the one you are drawing. Choose **Modify >
Select**, or a manipulator, to put the brush away.

**Weight Brush**, under the Mesh tab, has all the brush's settings. A script sets them with
[`brush.set()`](Commands.md#bind-a-mesh-to-a-skeleton).

### Paint both sides at once

Under **Weight Brush**, choose X from the **Mirror** list. A stroke then paints the other side of
the mesh too, in the group of the opposite name, such as `Arm.R` for `Arm.L`. A group whose name has
no side is painted on both sides. The two sides of the mesh have to match before it is posed. The
pose itself can differ.

### Keep some weights as they are

Under **Weight Groups**, click the lock at the end of a group's row. Its weights then stay as they
are, and a click on it again lets them change.

**Name** renames the chosen group. **Add Group** adds an empty one, and **Remove Group** takes the
chosen one out.

### Set weights as numbers

Select points, edges or faces of the mesh, and drag or type a group's number under **Point
Weights**. Every selected point gets that weight, and its other groups give or take the difference.
The number shows the mean where the points differ.

**Modify > Weights** has items that change the selected points, or all of them when none is
selected. **Smooth** evens out a rough bend, and **Automatic** weighs the points by the joints
again.

### Keep the shape of a twist

A forearm that twists far grows thin between its joints. In the properties editor, choose **Dual
Quaternion** from the **Method** list of the skin. The twist then keeps its volume, and a bend
bulges a little. A game plays the linear method, so check the character
[as a game shows it](#check-it-for-a-game).

To correct one pose by hand, add a blend shape and move it after the skin, as
[Deformers.md](Deformers.md#change-a-meshs-deformers) says.

## Pose and key the character

1. Click a joint, press E, and drag a ring. Everything under the joint follows.
2. Select the whole skeleton. Click the icon of its top joint in the outliner, or choose
   **Select > Whole Skeleton** with any joint of it selected.
3. Choose **Animate > Set Key**. It keys every selected joint, so the whole pose is held at this
   frame.
4. Go to another frame, and pose and key again.

[Animation.md](Animation.md) says how to edit the keys, and how auto key makes them.

**A joint is posed from its rest**, the place it stands in when nothing moves it. The fields under
Transform read 0 there.

- **Modify > Joints > Go to Rest Pose** returns the selected joints to their rest.
- **Go to Bind Pose** returns them to where they were when the mesh was bound.
- **Make Pose the Rest** makes the pose shown the rest. The joints' keys are measured from the rest,
  so their whole animation moves with it.

To move the whole character, move its top joint. A bound mesh follows its joints. Moving the mesh
alone does not move what it shows.

**Edit > Duplicate** with the mesh and the top joint selected makes a second character. A mesh
copied alone follows the joints of the first.

## Check it for a game

A game moves each point by four joints at most, and blends them by the linear method.

1. Choose **View > Show > Skins as in a Game**. The view shows the mesh as a game does, and says how
   far that is from the editor's shape. [Views.md](Views.md#choose-what-a-view-draws) says more.
2. If the two are too far apart, select the mesh and type this in the console. It leaves each point
   the four groups it has most weight in:

   ```
   weight.limit({ count: 4 });
   ```

To paint without going over four, check **Limit Groups** under **Weight Brush**. While the views
show weights, a magenta box marks a point in more than four groups.

## Render the character

A render shows the mesh as its joints bend it. The joints themselves are not drawn.
[Rendering.md](Rendering.md) says how to render a frame, or every frame to files.

## Bring in a character, or send one out

**File > Import** reads a character from a glTF or a USD file, with its joints, weights and keys.
You can paint it, pose it and export it again.

**File > Export > glTF** writes the mesh, its joints, its weights and its keys for a game to play,
and **USD** writes them for other 3D programs and for moya.

- **glTF holds four joints for a point.** A point in more groups keeps the four it has most weight
  in, and the log says how many points that changed.
- **USD holds no dot in a name.** `Arm.L` is written as `Arm_L`, by this editor and by others. Its
  side is still read, so a mirror works as before.
- **A hard bend can be shaded a little differently elsewhere.** The editor finds how the bent
  surface faces from its shape. The file holds how it faced before it was bent, and what reads the
  file turns that with the joints.

[Projects.md](Projects.md#export) says what each format keeps, and
[Projects.md](Projects.md#import-a-gltf-or-usd-file) what an import reads.

## See the whole example

The script `cat.ts` models the cat in the picture, and needs no other file. It makes 24 joints,
mirrors the legs from the left side to the right, binds the mesh with automatic weights and corrects
them. It then keys the cat stretching, sitting and lifting a paw over four seconds, and exports it.
Run it as [Commands.md](Commands.md#run-a-script-file-when-the-editor-starts) says, then paint it,
pose it, or look at its weights. [Commands.md](Commands.md#bind-a-mesh-to-a-skeleton) lists the
commands it uses.
