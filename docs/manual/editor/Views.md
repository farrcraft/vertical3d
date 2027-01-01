# Working in the viewports

How to move a viewport's camera, show a fixed view, look through a scene camera, and change how a
viewport draws the scene. A viewport's camera belongs to the view. It is not an item in the
scene, and moving it changes nothing you save, unless the view is locked to a scene camera.

## Which view a command acts on

A key acts on the view under the cursor. A menu item acts on the view the cursor was last over
before you moved to the menu. A menu in a viewport's own header acts on that view.

## Move the camera

Put the cursor over the view, then:

| To | Do this | In an orthographic view |
|---|---|---|
| Orbit | Drag with the middle mouse button | Nothing happens |
| Dolly, moving nearer or further | Hold Left Alt and drag with the left button. A drag right moves in | Zooms instead |
| Truck, sliding sideways or up and down | Hold Left Ctrl and drag with the left button | The same |

An orthographic view is not turned, so a fixed view such as Front keeps showing the front.

To drive the camera with the left button and no key held, choose a move from
**View > Navigate**: **Truck**, **Dolly**, **Zoom**, **Orbit** or **Pitch**. The move stays on,
and the menu checks it, until you choose it again or choose a manipulator.

- **Zoom** narrows the angle of view of a perspective view as you drag right, and shows less of
  an orthographic one.
- **Pitch** turns a perspective view to look up as you drag up.

The status bar at the foot of the window says what each mouse button does in the active view.

## Look along an axis

A perspective view has a navigation gizmo in its upper right corner. It is a ball at each end
of each axis, filled at the positive end and hollow at the negative. Click a ball to look from
that end of the axis, at the point the view was looking at. The camera keeps its distance.

## Show a fixed view

Choose **View > Camera** and then **Front**, **Back**, **Left**, **Right**, **Top**, **Bottom**
or **Perspective**. A viewport's header has the same items in its first view menu, named for the
camera the view shows.

The world is right-handed with Y up, as glTF, USD and Maya are. Front looks from +Z with X to the
right, Right looks from +X, and Top looks down from +Y with X to the right and -Z up the view.

**View > Camera > Face Figure** looks straight at a [cut-out figure](CutOutFigures.md),
wherever it faces. It is the selected one, or the only one in the scene.

To switch a view between orthographic and perspective, press P, or choose
**View > Camera > Orthographic**. The item is checked while the view is orthographic. The
camera stays where it is.

## Look through a scene camera

Choose **View > Camera** and then a camera by its name, listed after the fixed views, or choose
it from a viewport's own camera menu. The view shows what the camera sees, framed as the render
frames it. What lies outside the render's frame is dimmed. A camera that is keyed moves in the
view as the animation plays.

Moving the view's camera, by dragging or with the navigation gizmo, leaves the scene camera where
it is: the view becomes a free perspective view from the same place. To aim the scene camera by
moving the view instead, check **Lock Camera to View** in the same menu. Each drag is then one
step of the history.

The Animation workspace has a view that follows the scene's camera: the selected camera, or else
the first camera in the scene. Until the scene has a camera, it is a perspective view.

## Maximise a view

Press Ctrl+Space with the cursor over a view, or click the maximise button at the right end of
its header. The view takes the room of every area. Press Ctrl+Space again to give every area its
room back.

## Change how a view shades the scene

Choose from **View > Shading**, or from the shading menu in a view's header. The header's menu is
named for how the view draws: Flat, Smooth, Rendered, Wireframe or Points.

| Item | What it does | Default |
|---|---|---|
| Smooth | Shades each mesh as it is shaded: smooth faces blend the light, and flat faces and sharp edges show | Chosen |
| Flat | Lights each face evenly, whatever the mesh's shading | |
| Rendered | Shows the scene as moya renders it, from the view's camera | |
| Front Facing > Points, Lines, Fill | Draws the outward side of each face as its corners, its edges, or filled | Fill |
| Back Facing > Points, Lines, Fill | The same, for the inward side | Fill |
| Cull > None, Front, Back, Both | Leaves out no side, the outward side, the inward side, or both | Back |

The light comes from the eye. Each view keeps its own shading.

A rendered view renders the scene as you work in it. The picture appears within a moment of each
change, and improves as moya samples. Orbiting, panning or zooming renders again from the new
camera. The grid, the wireframe and the handles are drawn over the picture, and a line behind a
surface is hidden as it is in a shaded view. You can click the parts of a cut-out figure there
too. Each rendered view has a render of its own, and a view you cannot see stops rendering until
you can. Several rendered views share the computer, so
each renders more slowly than one would. The Shading workspace starts with a smooth view beside a
rendered one.

A shaded view draws a face that wears a material in the material's base colour, or in light grey
when an image or a pattern gives that colour. The rest of the material, such as its roughness and
its textures, shows in a rendered view. [Materials.md](Materials.md) describes materials.

Some graphics cards cannot draw points or lines. On such a card the side is drawn filled.

## Choose what a view draws

| To toggle | Key | Menu |
|---|---|---|
| The construction grid | G | View > Show > Grid |
| Meshes | M | View > Show > Mesh |
| Cameras | | View > Show > Camera |
| Lights | | View > Show > Light |
| Joints | | View > Show > Joint |
| Joints over the meshes they are inside | | View > Show > Joint in Front |
| The parts of cut-out figures | | View > Show > Figure |
| The clips, bounding boxes, points and paths of cut-out figures | | View > Show > Figure Outline |
| Meshes, and the meshes of cut-out figures, in the colours of their weights | | View > Show > Weights |
| Skinned meshes as a game shows them | | View > Show > Skins as in a Game |
| Manipulator handles and a curve's Bezier handles | H | View > Show > Handle |

A viewport's header has an **Overlays** menu with the same eleven items. Each view keeps its own
set, and each starts with all but the weights and the game skins on. A curve, a lattice or a group
is always drawn.

Weights are drawn in blue where a point is not in the chosen weight group, through green at a half,
to red where it is wholly in it. Choose the group under **Weight Groups**, in the properties
editor's **Mesh** tab, or with the [`view.weights()`](Commands.md#bind-a-mesh-to-a-skeleton)
command. A mesh with one group needs no choice. Every view that shows meshes shows weights while the
[weight brush](Characters.md#paint-weights) is on. A white box marks a point in no group, and a
magenta one a point in more than four. A rendered view does not show weights.

A mesh of a cut-out figure has the same colours, half transparent over its image, where its joints
bend it. Every mesh with the chosen group is coloured, so both sides of a seam show at once. The
others show their images alone. While no group is chosen, a mesh with one group is coloured by that
one. Parts in front of a mesh do not hide its colours. A white box there marks a point in no group
that a joint follows. A linked mesh shows the weights of the mesh it is linked to.

A game moves each point of a mesh by four joints at most, and blends them linearly. **Skins as in a
Game** shows a mesh bound to joints that way, so you can see what a game will do with it. The view
names the mesh that differs most, and how far one of its points is from where the editor shows it.
Put two views side by side, one with the item on, to compare them. When the difference is too large,
take points out of the groups that matter least, or set the skin to blend linearly. Renders and
exports do not read the item, and a rendered view leaves it out. A click still picks a mesh where
the editor shows it.

A joint is drawn as a ball, with a bone from it to each joint beneath it. A joint with no joint
beneath it has one bone, of its own length. Click the ball or its bone to select the joint. While
joints are drawn in front, you can click one through the mesh around it.

## Read the view

- **The grid** lies in the plane of the two axes an orthographic view looks across, and on the
  ground in a perspective view. Every tenth line is stronger. A line through the centre is the
  colour of its axis: red for X, green for Y and blue for Z.
- **The axis marker** in the lower left corner shows which way each axis points.
- **Selected items and parts** are drawn in amber.
- **The status bar** shows what is selected, the current frame, and the frames drawn each
  second. The rate is green when the editor keeps up with the screen, amber when it is slower,
  and red below half the screen's rate.
- **Statistics.** Press F12, or choose **Window > Statistics**, to show or hide the frame
  statistics over the window.
