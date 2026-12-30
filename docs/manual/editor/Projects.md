# Projects and files

How to create, open and save a project, get back work an autosave kept, bring in a glTF or USD
file or a texture set, and export the scene as glTF, USD or RIB.
[Concepts.md](Concepts.md#projects-and-scenes) defines a project.

## The file dialog

Opening, saving under a new name, importing and exporting each show your system's own file dialog,
as other programs do. It lists only the kinds of file the command can read or write.

The dialog starts in the directory that holds the open project, or in the project's own directory
for an export. Cancel it to do nothing. If a dialog cannot be shown, a notice says why.

## Create a project

The editor starts with an empty scene in a project named `project`, in a `Vertical3D` folder in
your documents. To start a project of your own:

1. Choose **File > Save As**.
2. Go to the directory the project should be made in.
3. Type a name for the project as the file name.
4. Click **Save**.

The editor makes a directory of that name and saves the scene into it. The name must not be a
directory that is there already. The new project is the open one, and the caption names it.

## Save

Press Ctrl+S, or choose **File > Save**. The scene is written to the open project, without
asking. The ` *` after the project's name, in the caption and in the bar at the top of the
window, goes away.

To save under a new name, choose **File > Save As**, as above. The project you were in keeps
what it held at its last save.

If a save fails, a notice says why, and the ` *` stays.

A project directory holds:

| Path | What it holds |
|---|---|
| `project.json` | The project's description. You open a project by choosing this file |
| `scenes/` | The scene |
| `renders/` | The pictures a batch render writes |
| `autosave/` | The autosave, while there are changes you have not saved |
| `assets/` | Your own files, if you keep any there. The editor writes only into `assets/textures/`, where an import puts the images it finds packed inside a file |
| `presets/` | Your own presets for reading texture sets, if you add any. The editor does not make it |
| `cache/` | Nothing. A save makes it, and the editor writes nothing into it |

A project does not save what is selected, or how the areas are arranged.
[Workspace.md](Workspace.md#keep-an-arrangement) says where the arrangement is kept.

## Open a project

1. Press Ctrl+O, or choose **File > Open**.
2. Go into the project's directory.
3. Choose `project.json`, then click **Open**.

The scene replaces the one you had. The history is cleared, so the open cannot be undone. The
project shows the workspace it was last shown in.

If the project cannot be opened, a notice says why, and the scene you had stays open.

## Answer the prompt about unsaved changes

Opening a project, quitting, and closing the window each ask first when the open project has
unsaved changes. The prompt asks "Save the changes to" the project's name.

- **Save** saves the project, then goes on. If the save fails, nothing else happens.
- **Discard** goes on without saving, and throws away the autosave.
- **Cancel** does nothing.

## Recover unsaved work

While a project has unsaved changes, the editor saves them every 60 seconds into the project's
`autosave` directory. It never writes them into the scene itself. A save removes the autosave.

If the editor closes with changes still unsaved, or stops without closing, the autosave stays.
When you next open that project, a prompt asks "Recover the unsaved changes to" the project's
name. The editor also asks at startup, for the default project.

- **Recover** reads the autosave into the scene. The project is left with unsaved changes. Save
  it to keep them.
- **Discard** removes the autosave.

## Import a glTF or USD file

1. Choose **File > Import > glTF** or **File > Import > USD**.
2. Choose the file and click **Open**.

glTF files end in `.gltf` or `.glb`. USD files end in `.usd`, `.usda`, `.usdc` or `.usdz`.

The file's scene is added to yours as one step, which one undo removes. The items at the top of
the import are selected afterwards.

- Each node of the file becomes an item: a mesh, a camera, a light, a curve, or a group for a
  node with none of these. The file's parents are kept.
- A node that bends a mesh becomes a [joint](Characters.md). The mesh follows its joints as it does
  in the file, with a weight group named after each. Every weight of a point is read, however many
  joints it follows.
- A cut-out rig in a glTF file becomes a figure, with its 2D joints, slots, images and skins. Its
  first clip goes on the timeline. Its other clips, constraints and events are left out, and so
  are the keys of its slots, its mesh shapes and its draw order.
- A mesh keeps its blend shapes, with their weights and the weights' keys.
- Each item takes its node's name, with a number after it if the name is taken.
- A glTF file holds only triangles. The editor joins pairs of triangles back into four-sided
  faces where they make one.
- Animation keys come in on the frames their times give, at the scene's frame rate. The frame
  range does not change.
- The file's materials are added to the scene's, and each face wears the one it wore in the file. A
  material takes its name from the file, with a number after it if the name is taken.
- A texture or a figure's image stays in the file it is in, so keep that file where it is. An
  image packed inside a `.glb` or a `.usdz` file is written into the project's `assets/textures`
  folder.
- Lengths are scaled from the file's units into the scene's unit of length.

Anything the editor cannot hold, such as the motion of a mesh whose points are keyed one by one, is
left out. The notice says how many things were left out, and the log lists them. A file the editor
cannot read changes nothing, and the notice says why.

## Import a texture set

A texture set is the images a painting program writes for one surface, such as its base colour,
roughness and normal map.

1. Select the meshes that are to wear the material. This is optional.
2. Choose **File > Import > Texture Set**.
3. Choose any one image of the set and click **Open**.

The editor finds the set's other images beside the one you chose, by their names. It reads the
names of Substance 3D Painter's exports, glTF's packing and the common names of texture libraries.
A project can hold presets for other names, as [api/Materials.md](../../api/Materials.md#presets)
describes, in its `presets/textures` directory. The editor reads the images into a new material,
named for the set, and gives it to every face of the selected meshes. One undo takes all of it
back.

An image the material has no use for, such as an ambient occlusion or a height map, is left out. The
notice says how many notes there are, and the log lists them.

The material names the images where they are, so keep them there.
[Materials.md](Materials.md) says how to change what was read.

## Export

Choose **File > Export > glTF**, **USD** or **RIB**, then name the file in the project's folder
or another. You are asked before a file already there is replaced. A name you type without the
format's extension is given one: `.glb` for glTF, `.usda` for USD and `.rib` for RIB. An export
changes nothing in the project.

- **glTF and USD** hold the scene: its items and their parents, meshes with their normals,
  UVs and colours, materials and their textures, cameras, lights and animation keys. USD also holds
  creases and every setting of a material, and glTF holds the ones it has a place for. A game
  engine or another 3D program reads them.
- **A `.glb` and a `.usdz`** hold their textures. A `.gltf`, `.usda`, `.usdc` or `.usd` keeps them
  in a folder beside it, such as `robot_textures` for `robot.usda`, so move the two together.
- **What is left out.** Anything the format cannot hold, such as a curve or a crease in glTF, is
  left out. The notice says how many things were left out, and the log lists them. A USD file keeps
  the scene's unit of length, and a glTF file is in metres.
- **Cut-out figures** go into a glTF file as rigs a game can play, with their 2D joints, slots,
  images, meshes, skins and light switch. The keys of the joints are one clip, called `animation`.
  The file does not say which skin a figure wears, so it opens in its default skin.
- **A USD file holds the picture and motion of a cut-out figure**, and not its rig. It has a mesh
  for each part the figure shows, in the skin it wears. An import makes meshes of it, and no
  figure. A part whose clip moves over it keeps one cut. A program that reads no MaterialX shows
  every blend mode as normal. The log names those parts.
- **A RIB file holds the picture of a cut-out figure** at the current frame, in the skin it wears.
  moya draws its parts in their order. Another RenderMan renderer has no order for them, and can
  show the wrong part in front.
- **Skins** stay skins, with their joints and keys, so a game can pose the mesh. A glTF file holds
  four joints for each point, those with the most weight, and the log says when a point had more.
  The skin has to be the last of the mesh's deformers, or have only blend shapes after it. One with
  another deformer after it is baked, and in USD so is one with a keyed deformer before it. glTF has
  only the linear method, so a dual quaternion skin looks different there. The log says by how much.
- **Names** in a USD file hold letters, digits and underscores alone. Any other character is written
  as an underscore, so the joint `Arm.L` is `Arm_L` there. A glTF file keeps names as they are.
- **Blend shapes** stay blend shapes, with their weights and keys. One that runs after a skin is
  written before it, where both formats play it. The log says how far the mesh then is from the
  editor's. One with a moving lattice or wrap after it is baked with that deformer.
- **Other deformers** are baked, since neither format has them. A lattice itself is written as an
  empty group. The file holds the mesh as the editor shows it. If the bend changes over the
  animation, USD holds the mesh's points at each frame. glTF holds shapes to blend between, which
  can differ from the editor by about a pixel when the mesh fills the picture. The notice says how
  many deformers were baked, and the log lists them. A wrap that has to be bound again is left out,
  and the log says so.
- **RIB** is the scene format moya reads. A file of the same name ending in `.mtlx`, beside it,
  holds the materials when a mesh wears one or a figure is shown. The file renders the current
  frame, as a render would, with the same render settings, from the selected camera, else from the
  view. Rendering it with moya writes a `.png` of the same name beside it. The editor cannot read a
  RIB file back.
