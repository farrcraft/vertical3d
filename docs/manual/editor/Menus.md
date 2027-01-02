# Menus

Every menu in the editor, and what each item does. A key in the Key column runs the item too.
[Bindings.md](Bindings.md) lists every key.

While a menu is open, the arrow keys move through it. A check mark beside an item says that its
setting is on, or that it is the choice made.

A menu item that acts on a view acts on the view the cursor was last over. An item that acts on
an area acts on the area the cursor was last over.

## The menu bar

The menu bar runs along the top of the window. It holds the Vertical|3D menu, then File, Edit,
Create, Select, Modify, View, Animate, Render, Window and Help. After the menus come a tab for
each workspace, the open project's name, and the search. An amber dot follows the name while
the project has unsaved changes. The search shows a magnifier, **Search commands** and its key,
or only the magnifier and the key when the window is narrow.

### Vertical|3D

This is the cube icon at the left end of the menu bar. The bar shows the icon and not the name.

| Item | Key | What it does |
|---|---|---|
| Search Commands | F3 | Opens the command search. [Commands.md](Commands.md#search-for-a-command) |
| About Vertical\|3D | | Shows the editor's version, which a bug report should name |
| Quit | Escape | Closes the editor. Asks first if the project has unsaved changes |

### File

| Item | Key | What it does |
|---|---|---|
| Open | Ctrl+O | Opens a project by its `project.json`. Asks first if the project has unsaved changes |
| Save | Ctrl+S | Saves the open project |
| Save As | | Saves the scene as a new project, in a new directory, and makes it the open project |
| Import > glTF | | Adds the scene of a `.gltf` or `.glb` file, cut-out figures included |
| Import > USD | | Adds the scene of a `.usd`, `.usda`, `.usdc` or `.usdz` file |
| Import > Texture Set | | Reads a set of texture images into a new material, and gives it to the selected meshes |
| Export > glTF | | Writes the scene as a `.glb` or `.gltf` file you name |
| Export > USD | | Writes the scene as a `.usda`, `.usdc`, `.usd` or `.usdz` file you name |
| Export > RIB | | Writes the scene as a `.rib` file you name, for moya to render |
| Quit | Escape | Closes the editor, as on the Vertical\|3D menu |

[Projects.md](Projects.md) describes each of these.

### Edit

| Item | Key | What it does |
|---|---|---|
| Undo | Ctrl+Z | Takes back the last change |
| Redo | Ctrl+Y, Ctrl+Shift+Z | Makes the change undo took back |
| Hide | Ctrl+H | Hides the selected items from the views |
| Show All | Ctrl+Shift+H | Shows every hidden item in the views |
| Isolate | Alt+H | Shows only the selected items, the items above them and what is under them |
| Duplicate | Ctrl+D | Copies the selected items and everything under them, and selects the copies. Copies the chosen slots of a figure, and not their joints |
| Delete | Ctrl+Delete | Deletes the selected items and everything under them. Deletes the chosen slots of a figure, and not their joints |
| Make Unique | | Gives each selected mesh that shares its shape with other items a copy of its own |

### Create

Each item but Figure Images makes a new item, selects it, and selects nothing else. A new figure's
joint is selected instead of the figure. One undo removes what was made.

| Item | Key | What it does |
|---|---|---|
| Poly > Cube | 1 | Adds a cube at the centre of the scene |
| Poly > Plane | 2 | Adds a plane at the centre of the scene |
| Poly > Cylinder | 3 | Adds a cylinder with no caps at the centre of the scene |
| Poly > Cone | 4 | Adds a cone with no cap at the centre of the scene |
| Curve > Bezier, NURBS, Catmull-Rom, Poly | | Adds a curve of that type at the centre of the scene |
| Camera > Perspective, Orthographic | | Adds a camera at the view's eye, looking the way the view looks |
| Light > Point, Distant, Spot | | Adds a light at the view's eye, shining the way the view looks |
| Lattice | | Adds a box of control points at the centre of the scene, for meshes to bend by |
| Joint | | Adds a joint at the end of the selected joint, or at the origin when no one joint is selected |
| Draw Joints | D | Turns on the tool that draws a chain of joints, one with each click |
| 2D Joint | | Adds a joint of a cut-out figure, which stays in a plane, at the end of the selected joint, or at the origin when no one joint is selected |
| Figure | | Adds a cut-out figure with one joint, at the origin |
| Figure from PSD | | Asks for a PSD or PSB file, and makes a cut-out figure with a part for each of its layers |
| Figure Images | | Asks for image files, and shows each on the selected joint of a figure |
| Group | | Puts the selected items under a new group |

[Modelling.md](Modelling.md#add-a-primitive), [Scene.md](Scene.md),
[Characters.md](Characters.md#draw-the-joints) and [CutOutFigures.md](CutOutFigures.md) describe
them.

### Select

Each item but the last is a select mask. The one in use is checked. [Modelling.md](Modelling.md)
describes selecting.

| Item | Key | A click selects |
|---|---|---|
| Object | 5 | Any item |
| Mesh | | A mesh |
| Curve | | A curve |
| Camera | | A camera |
| Light | | A light |
| Vertex | 6 | A vertex of a selected mesh, or a control point of a selected curve or lattice |
| Edge | 7 | An edge of a selected mesh |
| Face | 8 | A face of a selected mesh |
| Handle | | A handle of a Bezier point on a selected curve |

**Whole Figure** selects the cut-out figure that the selected joint is in. **Whole Skeleton**
selects every joint of the skeletons that the selected joints are in. **Unweighted Points** changes
to the Vertex mask, and selects the points of the selected mesh that are in no weight group.

### Modify

| Item | Key | What it does |
|---|---|---|
| Select | Q | Shows no manipulator. A click only selects |
| Move | W | Shows the Move manipulator |
| Rotate | E | Shows the Rotate manipulator |
| Scale | R | Shows the Scale manipulator |
| Extrude Face | | Extrudes the selected faces. Needs the Face mask |
| Inset Face | I | Insets each selected face. Needs the Face mask |
| Split Face | | Joins two selected vertices of one face with an edge. Needs the Vertex mask |
| Split Edge | | Splits each selected edge at its middle. Needs the Edge mask |
| Merge Vertices | J | Merges the selected vertices into one. Needs the Vertex mask |
| Shade Smooth | | Shades the selected faces smooth. Needs the Face mask |
| Shade Flat | | Shades the selected faces flat. Needs the Face mask |
| Mark Sharp | | Makes the selected edges sharp. Needs the Edge mask |
| Clear Sharp | | Makes the selected edges smooth again. Needs the Edge mask |
| Clear Crease | | Takes the crease off the selected edges or vertices. Needs the Edge or Vertex mask |
| Weights > Add Group | | Adds an empty weight group to the selected mesh |
| Weights > Normalize | | Scales the weights of each point to sum to one |
| Weights > Smooth | | Moves the weights of each point toward those of its neighbours |
| Weights > Limit to 4 Groups | | Leaves each point the four groups it has most weight in |
| Weights > Prune | | Takes each point out of the groups its weight is below 0.01 in |
| Weights > Automatic | | Weighs each point again by the joints near it, for a mesh that is bound to joints |
| Paint Weights > Brush | B | Turns on the brush that [paints weights](Characters.md#paint-weights) |
| Paint Weights > Add, Remove, Replace, Smooth | | Turns on the brush, and chooses what it does |
| Paint Weights > Larger, Smaller | ], [ | Makes the brush larger or smaller |
| Paint Weights > Stronger, Weaker | Shift+], Shift+[ | Makes the brush stronger or weaker |
| Add Deformer > Blend Shape | | Adds a blend shape to each selected mesh. Choose its target in the properties editor |
| Add Deformer > Lattice | | Puts a lattice round the selected meshes, and has each bend by it |
| Add Deformer > Skin | | Adds a skin with no joints to each selected mesh |
| Add Deformer > Wrap | | Adds a wrap to each selected mesh. Choose its surface in the properties editor |
| Joints > Insert Joint | | Puts a joint half way between the selected joint and the one above it |
| Joints > Remove Joints | | Removes the selected joints, and keeps what is beneath them where it is |
| Joints > Connect Joints | | Puts the second of two selected joints, in the outliner's order, beneath the first |
| Joints > Turn Along Bones | | Turns each selected joint so that its axis runs along its bone |
| Joints > Mirror | | Makes the other side of the selected joints and all beneath them, across x, with left and right turned in the names |
| Joints > Move Joints Alone | | While checked, a manipulator moves joints and leaves their meshes and the joints beneath them |
| Joints > Make Pose the Rest | | Makes the pose shown the rest pose of the selected joints |
| Joints > Go to Rest Pose | | Returns the selected joints to their rest pose |
| Joints > Go to Bind Pose | | Returns the selected joints to where they were when a mesh was bound to them |
| Skin > Bind to Joints | | Binds the selected mesh to the selected joints, and every joint beneath them, where they stand now |
| Skin > Unbind | | Lets the mesh go from its joints. It keeps its weights for the next bind |
| Blend Shape > Hold Shape | | Keeps the selected mesh's shape, before an edit that is to become a target |
| Blend Shape > Release Shape | | Lets go of the kept shape. The points stay where they are |
| Blend Shape > Add Target | | Makes a blend shape of what changed since the shape was held |
| Lattice > Bend by Lattice | | Has the selected mesh bend by the selected lattice |
| Lattice > Add Points | | Gives the selected lattice one more point along each axis |
| Wrap > Bind Again | | Binds the selected mesh again to the mesh it wraps, as both show now |
| Figure Slot > Add | | Adds an empty slot to the selected 2D joint, in front of the figure's others |
| Figure Slot > Duplicate | | Copies the chosen slot and its parts, directly in front of it |
| Figure Slot > Remove | | Removes the chosen slot and its parts |
| Figure Slot > Bring to Front | Ctrl+Shift+] | Draws the chosen slots in front of the figure's others |
| Figure Slot > Bring Forward | Ctrl+] | Moves the chosen slots one place toward the front |
| Figure Slot > Send Backward | Ctrl+[ | Moves the chosen slots one place toward the back |
| Figure Slot > Send to Back | Ctrl+Shift+[ | Draws the chosen slots behind the figure's others |
| Figure Skin > Add | | Adds an empty skin to the selected figure |
| Figure Skin > Duplicate | | Copies the skin the figure wears |
| Figure Skin > Remove | | Removes the skin the figure wears, and the parts no other skin has |
| Figure Image > Read Painted File Again | | Reads the PSD or PSB file of the selected figure again, after it was painted over |
| Figure Mesh > Make Mesh | | Makes the image of the selected 2D joint a mesh of the same rectangle, which can bend |
| Figure Mesh > Bind to Joints | | Binds that mesh to the joints of its figure where they stand now, and weighs its points by how near each joint is. It works on a clip, a bounding box and a path too |
| Figure Mesh > Unbind | | Lets the mesh follow the joint of its slot alone again |
| Figure Mesh > Trace | | Makes the image a mesh whose outline follows its paint, or traces a mesh again |
| Figure Mesh > Link Mesh | | Adds to the slot a mesh that has the shape of the one it shows |
| Figure Mesh > Weld | | Joins the mesh of the first of two chosen slots to the mesh of the second, so that they bend as one where they meet |
| Figure Mesh > Unweld | | Takes the weld of the chosen slot's mesh away. The mesh keeps its weights |
| Figure Mesh > Draw | | Turns on the tool that adds points and fixed edges to the mesh. While it is on, the item is checked |
| Figure Mesh > Erase | | Turns on the tool that removes points and releases fixed edges. While it is on, the item is checked |
| Figure Mesh > Image Stays | | While checked, moving a mesh's points leaves the image where it is |
| Figure Mesh > Remove Points | | Removes the selected points |
| Figure Mesh > Add Point on Edge | | Adds a point in the middle of the selected edge |
| Figure Mesh > Fix Edges | | Fixes the selected edges, or the one between two selected points, so that no triangle crosses them |
| Figure Mesh > Release Edges | | Lets triangles cross the selected edges again |

[Characters.md](Characters.md) describes the Weights, Paint Weights, Joints and Skin items. The
Joints items keep a bound mesh as it shows, but for Go to Rest Pose and Go to Bind Pose, which pose
it. With no joint selected, Bind to Joints binds the mesh again to the joints it has, in the pose
they are in.

The Figure Slot and Figure Mesh items act on the chosen slot, or on the only one on the selected
joint. Click a part in a view, or a slot in the outliner, to choose it. With several slots chosen,
the items that change the draw order move all of them. The Figure Skin items act on the figure the
selection is in. The items for points and edges act on those you select in a view.
[CutOutFigures.md](CutOutFigures.md) describes all of these.

[Deformers.md](Deformers.md) describes the Add Deformer, Blend Shape, Lattice and Wrap items.

The Weights items change one mesh, which is the selected one or the mesh of the chosen slot. All but
Add Group change its selected points, or all of them when none is selected.

[Modelling.md](Modelling.md#change-a-meshs-shape) describes the operations, and
[Modelling.md](Modelling.md#shade-smooth-or-flat) the items that follow them.

### View

Every item acts on one view, and each view keeps its own settings.
[Views.md](Views.md) describes them.

| Item | Key | What it does |
|---|---|---|
| Camera > Front, Back, Left, Right, Top, Bottom, Perspective | | Shows that fixed view |
| Camera > Face Figure | | Looks straight at the selected cut-out figure, or the only one |
| Camera > Orthographic | P | Switches the view between orthographic and perspective |
| Camera > Lock Camera to View | | Has a view that looks through a scene camera move that camera |
| Shading > Flat, Smooth, Rendered | | Lights each face evenly, shades each mesh as it is shaded, or shows moya's render |
| Shading > Front Facing > Points, Lines, Fill | | Draws the outward side of faces as corners, edges, or filled |
| Shading > Back Facing > Points, Lines, Fill | | Draws the inward side of faces as corners, edges, or filled |
| Shading > Cull > None, Front, Back, Both | | Leaves out no side of the faces, the outward side, the inward side, or both |
| Show > Mesh | M | Shows or hides meshes |
| Show > Camera | | Shows or hides cameras |
| Show > Light | | Shows or hides lights |
| Show > Joint | | Shows or hides joints |
| Show > Joint in Front | | Draws joints over the meshes, or lets the meshes hide them |
| Show > Figure | | Shows or hides the parts of cut-out figures |
| Show > Figure Outline | | Shows or hides the clips, bounding boxes, points and paths of cut-out figures |
| Show > Weights | | Draws meshes in the colours of their weights, or in their own colours |
| Show > Skins as in a Game | | Shows skinned meshes as a game does, with how far that is from the editor's shape, or as the editor does |
| Show > Handle | H | Shows or hides the manipulator and a curve's Bezier handles |
| Show > Grid | G | Shows or hides the construction grid |
| Navigate > Truck, Dolly, Zoom, Orbit, Pitch | | Makes a left drag with no key held move the camera that way, until the item is chosen again or a manipulator is chosen |

### Animate

[Animation.md](Animation.md) describes animating.

| Item | Key | What it does |
|---|---|---|
| Set Key | | Keys every property of each selected item at the current frame |
| Auto Key | | Turns auto key on or off. Checked while it is on |
| Delete Keys | Delete | Deletes the keys chosen in the timeline |
| Constrain > IK | | Bends the selected chain of joints so that its end follows the last selected item |
| Constrain > Aim | | Turns the selected items to face the last of them |
| Constrain > Parent | | Has the selected items follow the last of them, as if they were beneath it |
| Constrain > Point | | Has the selected items follow the position of the last of them |
| Constrain > Put in Order | | Solves each constraint after those it depends on |
| Play | Space | Plays the frame range at the frame rate, starting again after the last frame |
| Stop | Space | Stops playback |
| Next Frame, Previous Frame | | Steps one frame, staying within the range |
| First Frame, Last Frame | Shift+Left, Shift+Right | Goes to the start or the end of the range |
| Next Key, Previous Key | Up, Down | Goes to the nearest keyed frame after or before the current one |
| First Key, Last Key | | Goes to the earliest or the latest keyed frame |

The key items use the keys of the selected items, or of every item when nothing is selected.

For the Constrain items, the last of the selected items is the one that was made last, whatever
order you click in. [Animation.md](Animation.md#make-an-item-follow-another) describes them.

### Render

[Rendering.md](Rendering.md) describes rendering.

| Item | Key | What it does |
|---|---|---|
| Render | | Renders the current frame with moya, and shows the render view |
| Batch Render | | Renders every frame of the range from each scene camera into the project's `renders` directory |
| Stop | | Stops the render and the batch |
| Settings | | Shows the render settings |

### Window

| Item | Key | What it does |
|---|---|---|
| Next Workspace | Ctrl+Page Down | Shows the next workspace, wrapping after the last |
| Previous Workspace | Ctrl+Page Up | Shows the workspace before, wrapping before the first |
| Save Workspace | | Keeps the arrangement shown as the workspace's own |
| Reset Workspace | | Puts the workspace back as the editor comes with it |
| Export Workspace | | Writes the workspace shown to a `.json` file |
| Import Workspace | | Reads the workspaces in a `.json` file, and shows the first |
| Maximise Area | Ctrl+Space | Gives the active area the room of every area, or gives every area its room back |
| Statistics | F12 | Shows or hides the frame statistics |

[Workspace.md](Workspace.md) describes workspaces.

### Help

| Item | Key | What it does |
|---|---|---|
| Search Commands | F3 | Opens the command search |

## The tool shelf

The tool shelf runs down the left of the window. Each button shows a tooltip when the cursor
rests on it. A rule sets the manipulators apart from the modelling operations under them.

| Button | Same as |
|---|---|
| Select, Move, Rotate, Scale | The Modify menu's items of those names. The one in use is checked |
| Draw Joints | Create > Draw Joints. It is checked while the tool is on |
| Paint Weights | Modify > Paint Weights > Brush. It is checked while the brush is on |
| Draw Mesh, Erase Mesh | Modify > Figure Mesh > Draw and Erase. The one in use is checked |
| Extrude Face, Inset Face, Split Face, Split Edge, Merge Vertices | The Modify menu's items of those names |

## An area's header

Each area has a header of menus along its top. The first menu is named for the editor the area
shows. [Workspace.md](Workspace.md#use-an-areas-header) lists its items.

A viewport's header has four more menus. Each acts on that view, whatever view is active.

| Menu | Named for | Items |
|---|---|---|
| Camera | The camera the view shows, such as Front | The View menu's Camera items |
| Shading | How the view draws: Flat, Smooth, Rendered, Wireframe or Points | The View menu's Shading items |
| Mask | The select mask in use, such as Object | The Select menu's masks |
| Overlays | Shown as an icon | Grid, Meshes, Cameras, Lights, Joints, Joints in Front, Figures, Figure Outlines, Weights, Skins as in a Game and Handles, as on the View menu's Show submenu |

The name of the camera menu is set on a pill while its area is active.
