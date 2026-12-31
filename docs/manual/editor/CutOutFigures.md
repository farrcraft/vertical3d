# Making a cut-out figure

How to build a character from flat images, bend it, pose and key it, give it other outfits, and
render it in a scene.

![A paper man in a teal coat lifts a lit lantern](images/lamplighter.png)

*Rendered by moya from the RIB file that the example script
[lamplighter.ts](../../../vertical3d/data/scripts/examples/lamplighter.ts) exports, at 800 by 600
with 16 samples along each side of a pixel.*

A cut-out figure is made of these:

- **2D joints** hold it together, as the bones of an arm do. All of them lie in one plane.
- **Slots** stand on the joints. A slot shows one part at a time, and moves with its joint.
- **Parts** are what a slot can show, such as an image or a mesh that wears one.
- **The draw order** says which slot is in front of which.
- **Skins** are outfits. Each gives some slots parts of its own.

The steps below make the arm, the coat and the head of the man in the picture. His images are in
`data/vertical3d/scripts/examples/lamplighter/`, beside the program. To use your own instead, paint
each part that moves on its own as an image with a clear background. A PNG file does well.

[Commands.md](Commands.md#build-a-cut-out-figure) lists the commands that do the same from a script.

## Set up the project

1. Choose **File > Save As**, and name a new project.
2. Copy the folder `lamplighter`, or the folder of your own images, into the project's directory. An
   image inside the project is found again wherever the project goes.

## Make the joints

1. Choose **Create > Figure**. The figure has one joint, named `root`, and the joint is selected.
2. Choose **View > Camera > Front**, which looks straight at a new figure.
3. Choose **Create > 2D Joint**. The new joint goes under the selected one, at the end of its bone,
   and is selected in turn.
4. In the properties editor, type its **Name** under Item, and its place under **Rest**.
5. For each joint after that, select the joint it hangs from, and do steps 3 and 4 again.

These are the joints of the upper body. Set **Length** under Rest too. It is how far the bone runs,
and the next joint starts at its end.

| Joint | Under | Rest Translation | Length |
|---|---|---|---|
| Spine | root | 0, 2.6 | 2 |
| Head | Spine | 0, 2.2 | 1 |
| Arm | Spine | 0, 1.8 | 1.2 |
| Forearm | Arm | 1.2, 0 | 1.2 |
| Hand | Forearm | 1.2, 0 | 0.8 |

**The rest is the pose the figure stands in when nothing moves it.** Its keys are measured from it.
The fields under Transform, and the manipulators, pose the joint away from its rest. If you placed
the joints with the Move manipulator, select them and choose
**Modify > Joints > Make Pose the Rest**.

## Add the images

1. Select the joint that is to carry the images, and only that joint.
2. Choose **Create > Figure Images**, and choose the files.

Each image gets a slot on the joint, named after its file. It is centred on the joint, at 100 pixels
to a unit. The images are added in the order of their names, each in front of the one before.

Put `coat.png` on Spine and `head.png` on Head. Put `glow.png`, `hand.png` and `lantern.png` on
Hand, and `sleeve.png` on Arm.

To lay an image where it belongs, click it in a view. The properties editor then shows its slot,
and under the slot a heading **Region**, which holds where the image lies on the joint.
Set its **Translation**:

| Part | Translation |
|---|---|
| coat | 0, 0.4 |
| head | 0.1, 0.9 |
| lantern | 0, -0.9 |
| glow | 0, -1.2 |
| sleeve | 1.1, 0 |

**View > Camera > Face Figure** looks straight at the figure and fills the view with it, wherever it
stands.

The views draw the parts as a game does. When you save an image again in another program, the views
show the new picture. If its size in pixels changed, click **Take Image Size** under Region. A part
whose image is missing is a plain rectangle, and the console names the file.

To make every part at once from one painting, see
[Make a figure from a painted file](#make-a-figure-from-a-painted-file).

## Make a figure from a painted file

Paint the whole figure in one PSD or PSB file, with a layer for each part that moves on its own.
Photoshop, Krita and GIMP save one. The file has to be RGB or grey.

1. Copy the file into the project's directory.
2. Choose **Create > Figure from PSD**, and choose the file.

The figure has one joint, `root`, in the middle of the painting. Each layer has a slot on it, at the
place it is painted and in the painting's order. The figure keeps the opacity, the masks and the
blend mode of each layer. A hidden layer has a slot that shows nothing. The console lists what the
figure cannot show, such as layer effects and adjustment layers.

Now add the other joints as in [Make the joints](#make-the-joints), and in the outliner
[drag each slot onto its joint](#work-with-slots-in-the-outliner). The parts stay where they are
painted.

### Tag the layers

A word in square brackets in the name of a layer says what to make of it. A tag on a group is for
every layer in it.

| Tag | What it does | Example |
|---|---|---|
| `[slot:name]` | Puts the layers in one slot, which shows one of them at a time | A group `[slot:eye]` that holds an open eye and a closed one |
| `[skin:name]` | Puts the layers in that [outfit](#give-the-figure-an-outfit) | A group `[skin:winter]` that holds another coat |
| `[mesh]` | Makes each layer a mesh, which can bend | A layer `sleeve [mesh]` |
| `[ignore]` | Leaves the layers out | A sketch, or the paper |

With `[slot]` or `[skin]` alone, the slot or the outfit has the name of the layer or the group. A
layer replaces another in an outfit when both have the same name.

### Paint over the file

You can paint on after the figure is posed and keyed. Save the file under the same name, and the
console says that it changed. Then choose
**Modify > Figure Image > Read Painted File Again**. One undo takes back all it did.

- **A layer you painted over** shows its new paint. Its slot, its place, the poses and the keys
  stay.
- **A layer you renamed** is found by its number in the file or by its paint.
- **A new layer** gets a slot in front of the layer it is painted over, on the same joint.
- **A layer you deleted** is marked missing. Its part keeps the picture it had, until you delete the
  slot.
- **A mesh keeps its points.** Paint outside its outline does not show.
- **The opacity, the blend mode, the tags and the order** of a layer the figure has are not read
  again. Change them in the editor.

Keep the painting's top left corner where it is. A canvas that is made larger to the left or at the
top moves every part.

### Correct a wrong match

The console names each layer that was found by its paint or its number alone. When one is wrong,
click the part. **Layer**, under **Images** in the properties editor, shows the layer it is, or
**Missing**.

- **To give the part another layer**, pick it from the list.
- **To make its layer a new part**, pick **Not This Part**. The part is then missing. If it should
  keep the picture from before the read, undo the read first.

**Read Again**, under it, reads the file again too.

## Change the draw order

The slot at the front of the draw order hides what is behind it. To change the order, show the draw
order view: on an area's header, choose **Editor > Draw Order**. It lists the slots of the selected
figure, the front one at the top.

- **Drag a row** up to bring its slot forward, or down to send it back. The views follow the drag.
- **To move several slots**, hold Left Shift and click each one, then drag one of them. They come
  together where you drop them.
- **Modify > Figure Slot** has **Bring Forward** (Ctrl+]), **Send Backward** (Ctrl+[),
  **Bring to Front** (Ctrl+Shift+]) and **Send to Back** (Ctrl+Shift+[). They move the chosen slots
  whatever editor is shown.
- **Click the eye** of a row to hide what the slot shows, or show it again.

For the lamplighter, send `lantern` backward once, so that the hand holds it, and bring `glow` to
the front.

Each row names how its slot blends. The slots a clip cuts are indented, between **clip starts** and
**clip ends**.

## Make a part glow, darken or tint

Click a part. Under **Slot**, the properties editor has how it blends with what is behind it:

| Blend | What the part does | Use it for |
|---|---|---|
| Normal | Covers what is behind it, as far as the image is not clear | Most parts |
| Additive | Adds its colour to what is behind | Glows and sparks |
| Multiply | Darkens what is behind, and white changes nothing | Painted shade |
| Screen | Lightens what is behind, and black changes nothing | Mist and highlights |

Choose Additive for `glow`.

**Colour** tints the part, and **Alpha** fades it. **Two-Colour Tint** adds a dark colour, which the
darkest pixels take.

## Bend an image

An image on one joint stays stiff. To have it bend, make it a mesh and bind the mesh to the joints:

1. Put the joints where the image is painted. The sleeve is painted straight, as the arm is at rest.
2. Click the part.
3. Choose **Modify > Figure Mesh > Make Mesh**.
4. Choose **Modify > Figure Mesh > Bind to Joints**. The mesh is bound to every joint of the figure,
   and each point follows the joint whose bone is nearest it.

**Make Mesh gives the image four points, one at each corner.** That is enough to lean or stretch an
image, and too few for an elbow. For a smooth bend, make a mesh with more points across the
elbow from the console. These lines do it for the sleeve, whose elbow is 1.2 units along the arm.
If you made the mesh from the menu, undo that first.

```
region.mesh({ slot: "sleeve", points: [[-0.4, -0.5], [-0.4, 0.5], [0.9, -0.5], [0.9, 0.5], [1.2, -0.5], [1.2, 0.5], [1.5, -0.5], [1.5, 0.5], [2.6, -0.5], [2.6, 0.5]], triangles: [0, 2, 3, 0, 3, 1, 2, 4, 5, 2, 5, 3, 4, 6, 7, 4, 7, 5, 6, 8, 9, 6, 9, 7] });
region.bind({ slot: "sleeve", joints: ["Arm", "Forearm"] });
region.weigh({ slot: "sleeve", points: [4, 5], joint: "Forearm", weight: 0.5 });
```

The points are five pairs along the arm, and `triangles` names three of them for each triangle,
counted from 0. The last line has the pair at the elbow follow both joints alike.

**Modify > Figure Mesh > Unbind** lets the mesh follow the joint of its slot alone again. It keeps
its weights for the next bind.

## Pose and key the figure

1. Click a part. That chooses its slot and selects the joint it is on, and outlines the parts of
   that joint. Where a part is clear, the click goes to what is behind it.
2. Choose **Modify > Rotate**, or press E, and drag the ring. Move and Scale work the same way.
   Everything under the joint follows.
3. Choose **Animate > Set Key** to key the selected joints at the current frame, or turn on
   **Auto Key** before you pose. [Animation.md](Animation.md) says how to edit the keys.

To select the whole figure, choose **Select > Whole Figure** with one of its joints selected, or
click the small box at its origin. Then you can move it, turn it and key it as any item.

Only the figure's place and its joints are keyed. What a slot shows, its colour, the draw order and
the skin have one value for the whole animation.

**Inherits**, under Rest, chooses what a joint takes from the one above it. A hand that takes no
rotation stays upright while the arm turns.

## Give the figure an outfit

Every figure has the skin `default`. A second skin holds only the parts that differ. Where it has no
part of a name, the figure shows the default one.

1. Click the figure, or any joint of it.
2. Choose **Modify > Figure Skin > Add**, and rename the new skin with a double click on its row in
   the outliner.
3. Give the skin its parts from the console. These lines give the skin `winter` another coat and
   another sleeve. The sleeve takes the shape and the bend of the first one, and shows another
   image:

   ```
   region.add({ slot: "coat", name: "coat", skin: "winter", files: ["lamplighter/coat_winter.png"] });
   region.place({ slot: "coat", region: "coat", skin: "winter", translation: [0, 0.4] });
   region.link({ slot: "sleeve", to_skin: "winter", name: "sleeve", files: ["lamplighter/sleeve_winter.png"] });
   ```

4. Click the eye of the skin in the outliner to put it on, and again to take it off. The **Skin**
   list does the same, in the properties editor with the whole figure selected.

**Modify > Figure Skin > Duplicate** copies the skin the figure wears. The copy holds the same
parts, so a change to one of them shows in both skins.

## Work with slots in the outliner

The outliner lists a joint's slots under it, the front one first, and under each slot what it can
show. The figure's skins are under its **Skins** row.

- **Click a slot** to choose it. Its joint is selected too. Hold Left Shift to choose several.
- **Drag a slot onto a joint** to put it on that joint. Its parts stay where they are.
- **Click the eye of a part** to show that part in its slot, in place of the one there. Click an
  open eye to show nothing.
- **Click the eye of a slot** to hide what it shows, or show it again.
- **Double-click** a slot, a part or a skin to rename it.
- **Modify > Figure Slot** adds a slot, and copies or removes the chosen one.
- **Edit > Duplicate** copies the chosen slots, and the copies are then chosen.
- **Edit > Delete** (Ctrl+Delete), or the **Delete** key, deletes the chosen slots. Their joints
  stay, and so do the other slots. Other items you selected with a slot are deleted with it.
- **To delete a joint**, click its own row or its bone, so that no slot is chosen, and choose
  **Edit > Delete**. Every slot on the joint goes with it. After you delete a slot, its joint is
  still selected, so a second **Edit > Delete** deletes the joint. The Delete key does not.

Copying or deleting a joint takes its parts along. A joint moved to another figure takes them there.

## Change a slot in the properties editor

Click a part in a view, or a slot in the outliner. The properties editor shows the slot at the top
of its **Item** tab, and what the slot shows under it.

- **Slot** holds its name, its joint, what it **Shows**, how it blends and its colour.
- **Region** holds where the image stands on the joint, its angle, its scale and its size.
- **Mesh**, **Linked mesh**, **Clip**, **Bounding box**, **Point** and **Path** take the place of
  Region for a part of that kind. A clip has the slot it **Ends At**, and **Keeps** what is inside
  it or outside.
- **Images** lists the images of the part. Click one to show it. **Choose Images** asks for others,
  and shows them in the order of their names. **Take Image Size** makes a region as large as its
  image at the **Pixels per Unit** under the list.
- **Layer** is there for a part of a [painted file](#make-a-figure-from-a-painted-file). It holds
  the layer the part is, and changes it.

To show another part of the slot here, click that part in the outliner.

Select the whole figure to choose its skin, and to set the pixels per unit of each of its images.

A clip hides the slots in front of it outside a shape. A bounding box, a point and a path draw
nothing, and are there for a game to read. All four are made from a script, as
[Commands.md](Commands.md#build-a-cut-out-figure) says. The views draw their outlines while
**View > Show > Figure Outline** is on.

## Render the figure

A figure is an item of the scene, so it stands among meshes, lights and cameras. Move the whole
figure to place it. A mesh in front of its plane covers it, and a mesh behind is covered.

- **Its colours.** A new figure shows its images' own colours, whatever the lights. To have the
  scene's lights shade it, select the whole figure and turn on **Lit by the Scene** in the
  properties editor.
- **Its light.** A figure in its own colours, and an additive or a screen part of any figure, lights
  nothing else in the scene. Put a light where a painted lamp glows, if the scene should be lit by
  it.
- **Its shadow.** A figure casts a shadow on the scene, in the shape of its images. Its parts cast
  none on each other. An additive part casts none, and a multiply part casts a tinted one.
- **Its blends.** A glow looks weaker in a render than in a shaded view, and a soft light edge a
  little wider. The render adds the light itself, and the view adds the values a screen shows.
- **Its brightness.** A render shows bright colours darker than the shaded views do.

[Rendering.md](Rendering.md) says how to render the frame, or every frame to files. A view with
**View > Shading > Rendered** shows the render as you work.

## Export the figure

**File > Export > glTF** writes the figure as a rig a game can play, with the joints' keys as one
clip. USD and RIB hold the picture of the figure and not the rig.
[Projects.md](Projects.md#export) says what each format keeps, and
[Projects.md](Projects.md#import-a-gltf-or-usd-file) how a rig in a glTF file is read.

## See the whole example

The script `lamplighter.ts` makes the figure in the picture with every part it has, two skins and a
lift of the lantern over two seconds. It then stands the figure in a scene and renders it. Copy the
folder `lamplighter` into the project's directory first, then run the script as
[Commands.md](Commands.md#run-a-script-file-when-the-editor-starts) says.

The script `robin.ts` makes a bird from a painted file, keys it, and reads the file again after it
was painted over. It needs the folder `robin` in the same way.
