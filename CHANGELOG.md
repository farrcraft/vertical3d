# Changelog

The changes in each release of Vertical|3D that a user of the apps, or a project that uses the
api, would notice. The form is [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the
versions are [semantic versions](https://semver.org/spec/v2.0.0.html). While the major version is
0, a minor release may break the api, and a patch release never does.

A change adds its entry under Unreleased, in the same pull request as the code. A release renames
that section to its version, and the section becomes the release's notes.

## [Unreleased]

### Added

- `v3d::image::production::layer::read()` gives the layers of a PSD or PSB file: their pixels,
  names, ids, places, groups, masks, opacity and blend modes. It names what it cannot give, such as
  clipping groups, adjustment layers, layer effects and artboards. `v3dlib_image_production` now
  needs zlib.
- A scene can hold the layers of a painted file, each kept as a PNG in the project's
  `assets/layers/`. Save As takes them to the new project, and a save removes those nothing uses.
  An older build cannot open a scene with figures' images saved by this one.
- The editor's scripts can change the record of an image file that figures show: its name, its path,
  its pixels to a unit and its parts. They can also remove one that nothing shows. Each is one undo.
- The command `create::figure_from_psd` makes a cut-out figure from a layered PSD or PSB file. Each
  layer gets a slot and a region, at its place and in its order. The region has the layer's opacity,
  masks and blend mode. It is one undo, and the console names what the figure does not show.
- A figure made from a PSD follows tags in the names of its layers and groups: `[slot:name]`,
  `[skin:name]`, `[mesh]` and `[ignore]`.
- `image::read_again` reads a painted PSD or PSB file again as one undo. Poses, keys and moved
  regions are kept, a new layer gains a slot beside its neighbours, and a layer that is gone is
  marked missing. The console says when a painted file changes on disk.
- The editor's menus make a figure from a PSD, with Create > Figure from PSD, and read its file
  again, with Modify > Figure Image > Read Painted File Again.
- The properties editor shows which layer of a painted file a part is, and whether it is missing. A
  layer is matched by hand there, or with `image::match_layer` and `image::split_layer`.
- The example script `robin.ts` makes a cut-out figure from a layered PSD, gives it joints and keys,
  and reads the file again after it was painted over. The manual says how to make a figure from a
  painted file.
- The example script `sleeve.ts` traces a painted sleeve into a mesh, fixes edges round its elbow,
  bends it, and links a second sleeve to it in another skin. The manual says how to trace an image,
  draw points and edges on its mesh, and trace it again after it is painted larger.
- The points and edges of a cut-out figure's mesh can be selected and moved in the views, with a
  click, a rectangle or the handles, on a posed figure too. A linked mesh shows those of its source.
  The mesh is cut again when a triangle would turn over, and `transform::poly::move` takes these
  parts by number.
- The editor's scripts can trace a cut-out figure's region or mesh around what is painted on its
  image, with `region::trace`. They can add, move and remove a mesh's points, and fix and release
  its edges. The image follows the points or stays where it is. Each is one undo.
- The editor edits a cut-out figure's mesh in the views. Draw Mesh adds points and draws fixed
  edges, and Erase Mesh removes them. The Figure menu and the properties editor have the trace with
  its settings, Link Mesh, and whether the image stays under the points a drag moves.
- `region::draw_edge` draws an edge from a script. The commands that remove points, and those that
  fix, release or split edges, take the selected ones when none are given.
- `v3d::brep::flat::Chart` takes a place on a flat mesh to its UV and back. `flat::slidePoints()`
  moves points under an image that stays, and `flat::replaceOutlines()` gives a mesh other outlines.
- `image::outline::trace()` traces the painted parts of an image into simplified outlines, with a
  threshold, a tolerance, a padding and a smallest island. Holes are filled, no outline touches
  another, and with a padding of 0 or more no painted pixel is left outside.
- `v3d::brep::flat::cut()` cuts outlines, the points inside them and fixed edges into triangles, and
  can add evenly spaced points inside. It uses the CDT library, a new dependency.
- `v3d::brep::flat` adds, moves and removes the points and fixed edges of a flat mesh, and cuts it
  into triangles again when an edit needs it. Points that stay keep their weights, targets and UVs.
- `v3d::brep::Surface` finds the place on a mesh nearest to a point.
- `renderer::Grade` shows a scene in an `R16G16B16A16_SFLOAT` target through moya's display
  transform, with an exposure in stops. `renderer::FullScreen` takes push constants.
- A lit scene can keep light brighter than white. `LitScene::Spec::colour` takes
  `R16G16B16A16_SFLOAT`, and each `Shot` has an exposure in stops.
- World quads, particles and text are drawn into a floating-point scene as light, and colours above
  white are kept. Screen blending no longer takes light away there. On a GPU without
  `dualSrcBlend`, a screened colour stops at white. `vulkan::pipeline::holdsLight()` and
  `Device::dualSourceBlend()` are new.
- A lit scene in a floating-point target can have an exposure that follows its brightness.
  `LitScene::Shot::follow` gives the rates, the limits and the time that passed. `renderer::Meter`
  does the same for an app that composes its own passes. It is off by default.
- Diorama can draw its village into a floating-point scene, with L, and = and - move its exposure.
  The choice is kept in the player's settings, and an sRGB scene is the default.
- Binding a figure's mesh to joints weighs its points by the shape of the mesh, so it bends smoothly
  with no weight set by hand. A point no joint reaches goes to the nearest joint, and the message
  counts them.
- `v3d::brep::weight::automatic()` weighs several meshes as one, and `transferWithin()` takes the
  weights of points from another mesh within a distance.
- The weight commands, and the selections by weight group, take a mesh of a figure as well as a mesh
  item. With nothing named they take the chosen slot's mesh. Modify > Weights can also limit points
  to 4 groups and prune slight weights.
- A view that shows weights colours the meshes of a cut-out figure too, half transparent over their
  images and where the joints bend them, and marks the points that need work. `view::weights` takes
  a group that only a figure's mesh has.
- A mesh of a figure can be welded to another, so that the two bend as one where they meet, with
  `region::weld`, `region::unweld`, and Figure Mesh > Weld and Unweld. The weld holds through later
  changes to either mesh. Figure attachments are saved at version 2, and version 1 still reads.
- The weight brush and `weight::paint` paint a mesh of a cut-out figure where its joints bend it,
  from both sides. A stroke on a linked mesh paints its source. `weight::paint` takes `figure`,
  `slot`, `region` and `skin`.
- The properties editor shows the weights of a figure's mesh: its weight groups with the joint each
  follows, the weights of the selected points, and the weight brush. Make Weights weighs the points
  again by the joints.
- Meshes of a cut-out figure that are welded are treated as one. A bind of one binds them all at the
  same pose, and automatic weights measure through all of them. A stroke of the weight brush paints
  each one it reaches as one change. The seam stays closed while points are dragged, when joints are
  changed or removed, and after a painted file is read again. The properties editor lists a mesh's
  welds with their distances, and has Weld To and Unweld.
- The example script `arm.ts` makes an arm of two meshes that meet at the elbow, welds them, weighs
  them as one, paints the elbow and bends it. The manual says how to weigh, paint and weld the
  meshes of a cut-out figure.
- A scene read from glTF by `api/interchange` lists each of its animations as a named clip, so a
  file with a walk and a run of one skeleton keeps both. The glTF writer writes each clip as an
  animation of its name. The USD writer leaves clips out with a note. The editor's import is
  unchanged.
- IK bends a chain of three joints or more, on a skeleton and on a cut-out rig, with
  `constraint::ChainIk`. A single joint can aim with an up direction, by a `pole` and a `side`. A
  glTF file does not hold either yet.
- The macOS release installs with Homebrew: `brew install farrcraft/tap/vertical3d`. It gives the
  commands `vertical3d`, `vertical3d-headless`, `moya`, `imagetool`, `diorama`, `odyssey`, `pong`,
  `tetris` and `voxel`.
- The manual says how to install Vertical|3D on a Mac, with Homebrew or from the release's archive,
  and how to allow the archive's apps in System Settings. It needs Apple Silicon and macOS 26.
- A scene document can hold constraints of three kinds, IK, aim and parent, in one ordered list.
  The views, renders and the game preview show where they put the items, and the status bar names
  those of the selected item. Duplicate, Delete and the mirror commands carry them along. An older
  build cannot open a scene saved by this one.
- Constraints can be made and changed in the editor. Animate > Constrain and the `constraint::`
  commands put a chain on IK, or have items aim at, follow or stay on another, in place or snapped
  to it. The properties editor lists an item's constraints with their switch, weight, target, pole,
  offset and order, and marks one that is solved too early. The outliner says what poses an item.
- `v3d::interchange::Scene` holds the constraints of its nodes, and the glTF reader and writer keep
  them with each clip's keys. A target in no skin is added to the skin's joints. `V3D_rig` gains the
  constraint type `chainIk` and the `ik` field `side`, which both loaders read. The USD writer
  leaves constraints out with a note.
- `v3d::script::expression` parses and runs expressions: arithmetic in TypeScript's syntax over
  named inputs. A failure to parse gives its place in the text.

### Changed

- `moya --denoise` writes the denoised picture to a PNG file, in place of the noisy one. An EXR
  file still holds both.
- A moya checkpoint is refused when any float of its scene has changed, in any digit. A change past
  the sixth digit was accepted, and the picture mixed two scenes' samples. A checkpoint written by
  an earlier build no longer resumes: render again without `--resume`. Resume with the build that
  wrote the checkpoint.
- A new scene in the editor renders with 4 samples along each side of a pixel, where it took 2, and
  a render view shows the denoised picture unless another channel was chosen. A saved scene keeps
  its samples.
- Reading a MaterialX surface notes an input that differs from its default only in a late digit,
  where the translation onto OpenPBR has no use for it.
- `moya_bench` writes a low rate to two significant digits, so a slow rate is not printed as zero.
- `LitScene` throws for a colour format that is neither an `_SRGB` one nor `R16G16B16A16_SFLOAT`.
  It drew a wrong picture before.

### Fixed

- Moving or turning a mirrored item in the editor no longer flattens it, and scaling one keeps it
  mirrored.
- In the editor, turning an item beneath a mirrored parent turns it the way the cursor goes, and its
  local handles line up with it. Auto key no longer keys a number that a drag only rounded, and the
  angles it keys at a quarter or a half turn no longer depend on rounding.
- With auto key on, a drag keys only what it moved. It no longer keys another axis that a curve
  drives. Dragging an item or a lattice point to exactly the value it held before is keyed.
- With auto key on, setting one number of a turned item by a command no longer keys its rotation as
  well.
- A joint no longer turns the wrong way to a target almost exactly behind it. IK, path and physics
  constraints share the fix.
- A project's manifest and a painted layer's image are held to the project's directory alike on
  every platform. A path with a drive letter was accepted on macOS and Linux, and a manifest's path
  that starts with `/` on Windows.
- moya: a shader input keeps every digit its float holds. It kept six, so an edit in a later digit
  changed nothing in a render.
- moya: an image saved while a render makes its texture no longer leaves the new picture's texture
  under the old picture's name. The image is read again.
- A PSD or PSB file with a layer group reads as an image. `v3d::image::production::read()` and
  imagetool refused the files Krita, GIMP and PhotoCraft save with a group. A fault in a layer no
  longer stops the merged picture from being read.
- A `resource::MeshRegistry` may be destroyed while its meshes are still being uploaded or drawn. It
  destroyed their buffers at once, which could crash a program that closed soon after loading a
  model.

## [0.4.0] - 2026-12-29

### Added

Deformers in the editor:

- A mesh can hold an ordered stack of deformers, each with a name, a switch and keyable numbers. The
  properties editor lists the stack, to add to, reorder, switch, rename, key and remove from, and
  the outliner shows it beneath the mesh. Modify > Add Deformer adds one to each selected mesh, and
  the `deform::*` commands change the stack from a script, with undo.
- Blend shapes. Modify > Blend Shape holds a mesh's shape and makes a target of the edit that
  follows, and `blend::add` also makes one from another mesh. Each target has a weight that can be
  keyed, and the `blend::*` commands change them from a script. The editor imports them from glTF
  and USD with their keyed weights, and exports them to both. One that runs after a skin is written
  beneath it, so the skin is kept, and a note says how far the mesh then is from the editor's.
- Lattices. A lattice is a box of control points that bends the meshes that name it, by trilinear or
  B-spline interpolation. Its points are picked, moved and keyed. Create > Lattice, Modify > Add
  Deformer > Lattice, Modify > Lattice, the properties editor and the `lattice.*` commands make and
  change one, and an export bakes what it does.
- Wraps. A mesh can wrap another, and follows its surface as that mesh moves and deforms. The
  properties editor or `wrap.bind()` binds it, and Modify > Wrap > Bind Again binds it again. An
  edit that changes either mesh's vertices or faces names the wraps to bind again. An export bakes
  what a wrap does.
- The robot example bends its antenna by a keyed lattice and narrows its visor by a keyed blend
  shape.

Joints and skins in the editor:

- Joints, drawn in the views as a ball with a bone to each joint beneath it.
  **Create > Draw Joints**, or D, adds a joint with each click, in the middle of the mesh under the
  cursor or on the construction plane. Create > Joint adds one at the end of the selected joint's
  bone. A joint is posed and keyed from its rest. View > Show and the Overlays menu can hide joints,
  or let meshes hide them. The manual's page "Rigging a character" goes from the first joint to an
  export for a game.
- **Modify > Joints** inserts, removes, connects, turns and mirrors joints, and returns them to
  their rest or bind pose. With **Move Joints Alone**, a manipulator moves joints and leaves the
  meshes bound to them. `create::joint`, `joint::rest` and the other `joint` commands do the same
  from a script.
- Skins. A mesh can be bound to joints, which bend it by its weight groups. The skin blends them
  linearly, or by dual quaternions to keep the volume of a twist. Modify > Skin, the properties
  editor and the `deform::bind`, `deform::unbind`, `deform::map_group` and `deform::skin_method`
  commands make and change one.
- Automatic weights. Binding weighs a mesh's points by each joint's distance through the inside of
  the mesh, names the joints outside it and counts the points no joint reaches.
  Modify > Weights > Automatic and `weight::automatic` weigh the chosen points or groups again, and
  leave locked groups alone. `deform::bind` and `weight::automatic` take a `resolution` and a
  `falloff`.
- A brush that paints weights by a drag in a view, from Modify > Paint Weights or B. It adds,
  removes, replaces or smooths, with locked groups, a limit and a mirror. [ and ] change its radius,
  and Shift+[ and Shift+] its strength. `weight.paint()` runs a stroke from a script, and
  `brush.set()` changes the brush.
- Weight groups on the properties editor's Mesh tab, to choose, lock, name, add and remove, with the
  selected points' weights as numbers. Modify > Weights has Add Group, Normalize and Smooth.
  Select > Unweighted Points and `select::weight_group` select points by their groups, and the
  `weight::*` commands do the rest.
- View > Show > Weights draws meshes in the colours of a weight group, which `view.weights()`
  chooses, and marks points in no group or in too many. View > Show > Skins as in a Game shows
  skinned meshes with four joints to a point, blended linearly, and says how far that is from the
  editor's shape.
- A click on a joint's icon in the outliner, or Select > Whole Skeleton (`select::skeleton`),
  selects a whole skeleton.
- An import of a glTF or USD file keeps its skins. The nodes a skin names become joints with their
  keys, the mesh gets a weight group for each joint, and its item gets a skin with the file's bind.
- An export to glTF or USD writes skins, with their joints, keys and weights. What does not move
  beneath a skin is baked into its mesh. A skin with another deformer after it is baked, and in USD
  so is one with a moving deformer beneath it. glTF gets a dual quaternion skin as a linear one, and
  a note says how far the two differ.
- The example script `cat.ts` models a striped cat, gives it joints and automatic weights, keys it
  stretching, sitting and lifting a paw, and exports `cat.glb` and `cat.usda`.

Cut-out figures in the editor:

- The editor builds cut-out figures: slots on 2D joints, regions that show parts of image files, a
  draw order and skins. Create > Figure makes one with a root joint, and Create > Figure Images
  gives each chosen image a slot and a region on the selected joint. The `create.figure`, `figure`,
  `slot` and `region` commands do the same from a script. The manual's page "Making a cut-out
  figure" goes through it all.
- 2D joints. One lies in its figure's plane, and holds one angle, a scale and a shear, measured from
  a rest. It has a choice of what it inherits from its parent, and a name in its rig that is unique
  within the figure. The manipulators move, turn and scale it in the figure's plane, and auto key
  keys only the numbers a drag changed. Create > 2D Joint and `create::joint_2d` make one, and
  `joint::inherit`, `joint::rig_name` and `joint.length()` change it.
- The views draw figures as a game does, and a click on a part selects its joint and its slot.
  View > Camera > Face Figure looks straight at one, View > Show > Figure hides the parts, and
  Select > Whole Figure selects the figure. An image saved again is shown again.
- An image of a figure can become a mesh that bends with the figure's joints. Modify > Figure Mesh
  makes, binds and unbinds one. Scripts also set its points and weights and link meshes, with
  `region.mesh()`, `region.bind()`, `region.weigh()`, `region.link()` and `region.source()`.
- A slot can show a clip, a bounding box, a point or a path. A clip shows the parts from its slot to
  its end slot on one side of a polygon alone. The `slot.add_clip`, `slot.add_box`,
  `slot.add_point`, `slot.add_path`, `region.draw`, `region.clip` and `region.path` commands make
  and change them, and all but a point bind to joints as a mesh does. Their points are picked and
  moved in the views, and View > Show > Figure Outline hides them.
- A figure can have several skins and wears one. The `skin.*` commands add, copy, rename, order,
  remove and wear them, put regions in them, and give them joints that show only while the skin is
  worn. The commands of a region take a `skin`.
- The outliner shows a figure's slots, what each can show, and its skins. An eye shows or hides a
  slot or a part, or puts on a skin, and a slot is dragged onto another joint. Modify > Figure Slot
  and Modify > Figure Skin add, copy and remove them.
- The draw order view lists a figure's slots from the front to the back. A drag moves a slot or
  every chosen one, and the views follow it. Bring Forward, Send Backward, Bring to Front and Send
  to Back do the same from Modify > Figure Slot, from keys, and from a script with `slot.forward()`,
  `slot.backward()`, `slot.to_front()` and `slot.to_back()`.
- The properties editor shows and changes a figure: the skin it wears, a 2D joint's rest, length and
  inheritance, and the chosen slot with the image, place, size and colour of what it shows.
  `figure.pixels_per_unit()` sets a figure's scale from a script.
- The editor imports cut-out rigs from glTF. Each becomes a figure, with its joints, slots,
  attachments, skins and images, and one clip on the timeline. `project.import_scene()` takes a
  `clip` that names which.
- An export to glTF writes each figure as a rig a game can play, with its joints, slots, images,
  meshes, skins, light switch and one clip of its joints' keys. An export to USD writes a mesh for
  each part a figure shows, with its images, colours, clips and motion. moya reads the draw order
  from each part, and other programs see it by a small gap between the parts.
- The render view, the rendered views, **Batch Render** and the RIB export show figures, with their
  parts in the order the shaded views draw them. A figure shows its images' own colours, or is lit
  by the scene with **Lit by the Scene** or `figure.lit()`.
- The example script `lamplighter.ts` makes a figure from the images beside it. It has joints, slots
  that blend, a sleeve that bends, a second skin and keys. It stands the figure in a 3D scene,
  saves, exports it as glTF, USD and RIB, and renders a frame.

Elsewhere in the editor:

- Edit > Duplicate, on Ctrl+D, and Edit > Delete, on Ctrl+Delete, copy and delete the selected items
  with everything beneath them. While slots of a figure are chosen, they act on the slots.
  `edit.remove` and `edit.duplicate` take `slots`.
- A double click on an item's row in the outliner renames it.

moya:

- moya renders UsdSkel characters. A mesh bent by a skeleton, by blend shapes or by both renders
  deformed from a USD stage, with motion blur, in `moya.exe`, in Blender and in any Hydra host.
  `moya.exe` keeps the hard edges of such a mesh. Setting
  `USDSKELIMAGING_ENABLE_NORMAL_COMPUTATIONS` to 0 renders it smooth.
- moya renders blend modes. A thin-walled material marked `blend` adds its light and lets a share of
  each colour straight through, so a part can be additive, multiply or screen. RIB, MaterialX
  documents and USD can set the mark.
- An object can show the light it emits without lighting the scene, by
  `Attribute "moya" "int lightless" [1]` in RIB or `int primvars:moya:lightless = 1` in USD. It
  shows in mirrors, in shiny floors and through glass, and still casts its shadow.
- moya draws the parts of a cut-out figure in the order of their numbers, whatever their distances.
  `Attribute "moya" "int figure" [1] "int order" [3]` names them in RIB, and `primvars:moya:figure`
  and `primvars:moya:order` in USD.
- moya reads `ReadArchive`, so a RIB file can take in another where it stands. The file is looked
  for along `Option "searchpath" "archive"`, then beside the file that names it.
- A RIB `Curves` request can ask for round curves, with `"constant string profile" ["round"]`. A
  request that names no profile still makes flat ones.
- moya warns when two render products of a USD stage write one file, and names both products and the
  file. The file holds the one written last.

The demos:

- The diorama has a cat, which stretches, sits and lifts a paw in front of the well. It is the glTF
  export of the editor's example `cat.ts`, drawn as a skinned mesh with a shadow that follows its
  pose.

macOS:

- On macOS, the install builds an app bundle for the editor and for each demo, with the Vulkan
  driver inside. moya and imagetool are in the editor's bundle. This release has no file for macOS,
  so a bundle is built from the source.

The api:

- `api/interchange` reads and writes a mesh's morph targets and their keyed weights in glTF and USD,
  and a mesh's points at each time in USD.
- `api/interchange` reads and writes skins, from glTF and as UsdSkel. glTF is read with any number
  of influences for each point and written with the four largest. USD keeps every influence, and a
  mesh can have both blend shapes and joints. `interchange::skin::Skin` has a `method`, linear or
  dual quaternion, which USD holds as `skinningMethod`. `gltf::write()` notes a dual quaternion skin
  that it writes as linear.
- `v3d::interchange::gltf::read()` reads the cut-out figures of a glTF file into `Scene::figures`,
  with their clips and the node of each joint, and `rescale()` scales them. `gltf::write()` writes
  them as `V3D_rig`, with a node for each attachment, standard skins and an animation for each clip.
  A viewer without the extension shows the figure at rest. What a file cannot hold has a note.
- The new library `v3dlib_interchange_rig` reads `V3D_rig` for the interchange library and for a
  game's loader. `V3D_rig` takes two optional fields, `lit` on a rig and `rectangle` on a mesh, and
  a mesh keeps the names of its deform targets.
- A cut-out rig's mesh can be bound to its joints in another pose than its setup pose. The engine
  keeps the inverse bind matrices of a glTF skin, and those a `V3D_rig` attachment's vertices carry.
- `v3d::animation::rig::compose()` and `localise()` are public. They put a joint beneath its parent
  and take it apart again.
- `rib::Reader` asks the new `rib::Handler::archive()` where an archive is, and skips one that the
  handler does not find.
- `render::realtime::component::Mesh` has an `outline`, which multiplies the scene's outline for one
  entity. One over an entity's scale keeps its outline as wide as its neighbours'. Zero draws none.
- `MeshRegistry` keeps a skinned model's events beside its clips, in `Skin::events`. A game can look
  up the event a `Fired` notice names without reading the file again.
- `v3d::ui::shell::FileDialog::openSeveral()` lets a person choose several files to open.

### Changed

Breaks in the api:

- `v3d::render::realtime::canvas::PolygonClip` is now `v3d::animation::rig::PolygonClip`, in
  `api/animation/rig/PolygonClip.h`. Code that names it changes its include and its namespace.
- `animation::rig::Pose::Slot::deforms` holds the deform weights of each mesh a slot's clips bend,
  by the mesh's index in the rig's attachments. It replaces `deformed` and `deform`. A fade between
  clips that bend different meshes of a slot fades each one.

The apps:

- Scene documents are at schema version 10. An older document is read, and migrated on its first
  write. An older build does not open a document that this one saves.
- The editor computes an item again only when something it depends on changes, on several threads.
  It computes the frames after the current one while the timeline plays, and keeps the frames it
  has, so a range that is played again computes nothing. A strip along the bottom of the timeline's
  ruler shows which frames are kept.
- The editor's views, picking, renders and exports show a mesh as its deformers leave it. While a
  deformed mesh's parts are picked, they are drawn and moved where the mesh itself holds them. A
  keyed deformer that a file cannot hold becomes points at each frame in USD and fitted targets with
  keyed weights in glTF, and the notice counts the deformers that were baked.
- A USD object with shape keys from Blender imports as one object, where it came as a group, a mesh
  and a skeleton. A mesh whose points are keyed is imported at rest, with a note.
- A USD export writes half a turn as 180 degrees, never as -180, which is the same turn.
- moya's CPU libraries are optimised in a Debug build under GCC and Clang, so moya's test suites run
  several times faster there.
- The Windows installer, the release's title, the third-party notices and the demos' Flatpak entries
  give the name as Vertical|3D. The install directory and the Start menu entries keep Vertical3D.

### Fixed

- A smooth curve in the editor no longer passes the value of a key whose handles were never dragged.
  A difference in the last digit between two keys that hold one value made it overshoot. Scenes
  saved before can move a little differently between keys. The poses on the keys are the same.
- RI's `constant` surface emits the colour its geometry gives as `Cs`, or as `displayColor` in USD,
  in place of `Color`, as moya's other built-in surfaces take it. An edit to a colour that a glowing
  geometry gives now updates the light it casts.
- A script file given with `--script` may run for 10 minutes. It was stopped after one second, which
  cut off a script that models a whole scene. A line in the console is still stopped after a second.
- An app starts when Vulkan's validation layer is installed but its library cannot be loaded, as
  with Homebrew's on macOS. It logs a warning and runs without validation. It stopped with "layer
  not present".
- The deform keys of a cut-out mesh with more than one target are read from glTF. Such a file was
  refused.
- A USD export comes into Blender upright and in metres. The writer marked the stage's root as
  Blender's own, and Blender drops such a root along with its turn to z up and its scale. The root
  is now marked `vertical3d:generated`, and files with the old mark still read. Blender shows the
  root as an empty named `root`.
- moya no longer hangs, on rare occasions, as it exits on Windows after it has written the picture
  of a USD file.
- A glTF model whose skin has a node between two joints loads in the right pose, and a clip's keys
  on that node move the joint below it.
- A cut-out rig's clip can bend more than one mesh in a slot, such as one for each skin.
- A point with no weight in a weighted mesh of a cut-out rig follows its slot's joint, and no longer
  lands at the rig's origin.
- With auto key on in the editor, setting a number back to the value its item holds keys that value.
  It keyed the curve's value before.
- `moya.exe` writes each frame of a range to the file a render product's `productName` gives at that
  frame. It wrote every frame to the first frame's file. The `moya:` settings of a product and of a
  render var are read at each frame too.
- moya no longer logs a warning for each `velocities`, `accelerations` or `angularVelocities` that a
  USD point instancer never had.
- moya no longer logs a warning that the `sourceColorSpace` of a USD texture has no value. The
  colour space was read all along.
- moya renders that first read one image at the same time all read it, in one process or in several.
  On Windows, one of them could lose the image. `moya.exe --maketexture` succeeds on a texture that
  a render holds open, if the texture would not change.

## [0.3.0] - 2026-12-23

### Added

- `api/material` holds a material as plain data: OpenPBR Surface's inputs, each a constant, a
  texture, a mesh attribute or a pattern node's output. OpenPBR 1.1's table of inputs checks what
  is set. `api/material/materialx` writes and reads materials as MaterialX
  documents, checks them against MaterialX's definitions, and translates Standard Surface,
  UsdPreviewSurface and glTF PBR onto OpenPBR. moya translates through it, and its renders are
  unchanged.
- `api/animation` blends two poses under a mask, a weight for each joint, so a clip can move only
  some joints. `difference(pose, reference)` gives the change from a reference pose to a pose.
  `add(base, change, weight)`, with a masked form, adds a weighted change on top of a base, so a
  clip taken as a difference from its first frame plays on top of another.
- An `Image` in `api/image` holds 8 or 16-bit integer, half or float channels, and PNG reads and
  writes at 16 bits. `Factory(Reader::Depth::Stored)` keeps a file's 16 bits, and the default still
  reads 8.
- `api/colour` names colour spaces and converts between them through OpenColorIO: a configuration,
  its working space, and its displays and views. A space is named by the configuration's own name
  for it or by its Color Interop Forum ID. moya and the editor share it, and moya's renders are
  unchanged.
- `api/animation` gains `Mixer`, which plays several clips at once on layers, with weights, joint
  masks, additive layers, queued clips, chained fades and a list of notices for each step. `Fades`
  holds the default fade time, a time for each pair of clips and the easing.
- A clip in `api/animation` keys named events, such as a footstep or a hit. A model or a rig defines
  each `Event` once, with integer, number and text defaults and an optional sound with a volume and
  a balance, and a key may override each value. `Mixer::step(seconds, clips)` lists each event a
  step passed among its notices, by time and then by layer, on every loop. A clip fading out reports
  none unless its entry's `eventThreshold` is raised.
- `api/image/production` reads EXR, TIFF, HDR, PSD, DDS, PNG, JPEG, TGA and BMP through
  OpenImageIO, and writes all of them but PSD and DDS, at the file's depth and with the colour space
  it states. A game does not link it.
- moya makes textures from all of those formats, at the depth a file stores and in the space it
  states. A texture made earlier from a 16-bit PNG keeps its 8-bit values until the
  `moya-textures` directory is deleted.
- imagetool reads and writes those formats too, and `--info` prints the colour space a file states.
- The editor's scene holds materials, apart from its items, and a scene document saves them.
  Documents are at schema version 7. An older document reads with no materials and is brought up to
  date by its first save. The outliner lists the materials under a row of their own.
- A mesh in `api/brep` holds named material slots, and an integer face attribute named `material`
  says which slot each face is in. Every modelling operation keeps them. In the editor's document
  each mesh item gives each slot a material, so items that share a geometry can wear different ones.
- File > Import > Texture Set reads the images a painter wrote for a surface into a material, and
  gives it to the selected meshes, as one change. The new library `api/material/textures` finds a
  set by presets, with UDIM tiles, packed images and DirectX normals, and writes a set from a
  material. Presets ship for Painter's metallic and roughness export, OpenPBR's names, glTF's
  packing and common texture library names. A project adds its own in `presets/textures/`.
  `colour::Config::ruledSpace()` gives the space a configuration's file rules name.
- The editor's renders show its materials. The render view and the RIB export send each material a
  mesh wears, bound to the faces of its slot, with the mesh's layers that the material reads. An
  export writes the materials to a `.mtlx` document that the RIB file names. An item with no
  material renders as before.
- Exporting glTF and USD keeps the scene's materials and textures. glTF writes its core material and
  the ratified extensions. USD writes OpenPBR as MaterialX, with a UsdPreviewSurface for other
  tools, and no longer adds a white surface to an item with no material.
- Importing a glTF or USD file into the editor keeps its materials. Each becomes one of the scene's,
  and every face wears what it wore in the file. An image packed inside a `.glb`, a `.usdz` or a
  data URI is written into the project's `assets/textures` folder.
- `api/interchange` reads materials from glTF and USD, translated onto OpenPBR, with the slot each
  face of a mesh is in and the images a file embeds. The glTF reader and writer are a library of
  their own, `v3dlib_interchange_gltf`, which a project that uses them links. OpenUSD is built with
  MaterialX.
- The Shading workspace edits materials. A Materials panel makes, renames, duplicates, deletes and
  assigns them, and a Material Editor sets each of OpenPBR's inputs to a value or a texture. A
  rendered view sits beside the shaded one, and shaded views draw a face in its material's base
  colour.
- An editor script can open a workspace with `workspace::open`.
- A slider of `ui::Immediate` reports `itemFinished()` when it is let go.
- `asset::replaceFile()` renames a finished file over another.
- The editor chooses every file with the platform's own dialogs: opening, saving under a new name,
  importing and exporting, and the workspaces' export and import. The chooser it drew itself is
  gone, with the commands `project::chooser::pick`, `accept` and `cancel`.
- `api/ui` has a colour picker, a node graph and the platform's file dialogs. `Immediate::colour()`
  draws a swatch that opens a picker of hue, saturation and value, with a number for each channel,
  in the space the caller names. `ui::graph::Graph` shows nodes with named inputs and outputs, and
  returns the links made and removed and the nodes moved. `ui::shell::FileDialog` opens SDL's open
  and save dialogs and hands the path back on the app's thread.
- `api/animation` solves constraints after a figure's clips. A `Skeleton` or a `Rig` lists its
  constraints, and `solve()` poses its joints in that order into a separate `Solved` pose, which
  `palette()`, `parts()` and `outline()` can read. A clip keys any number or switch of a constraint,
  a mixer mixes them, and a skin can own constraints. `constraint::Order` suggests an order and
  lists each constraint that reads what a later one writes. A game can add a kind of its own by
  deriving from `constraint::Solver`.
- Inverse kinematics poses a skeleton or a cut-out rig while it plays. `constraint::Ik` and
  `rig::constraint::Ik` aim one joint at a target, or bend two to put the tip on it. A single joint
  can stretch or compress to reach. A chain of two has softness, a bend direction and, in 3D, a
  pole.
- Transform constraints make a skeleton's or a cut-out rig's joints follow a target's translation,
  rotation, scale and, on a rig, shear. Each has its own weight and offset, in world or local space,
  matched or added. `constraint::Mapping` and `rig::constraint::Mapping` drive one property of a
  joint from a property of another, within a range.
- Path constraints lay joints along a curve, by position and spacing, turned along its tangent or as
  a chain that keeps each joint's length. `constraint::Path` lays a skeleton's joints along a curve,
  and `rig::constraint::Path` a rig's along the path a slot shows. `curve::Measured` gives the point
  at a length along any curve. `api/animation` now links `api/curve`.
- Physics constraints spring a joint's translation, rotation, scale and, on a rig, shear, with
  inertia, strength, damping, mass, wind, gravity and a limit on speed. `constraint::Physics` serves
  a skeleton and `rig::constraint::Physics` a rig. Each figure keeps its own `Springs`, stepped by
  `animation::step()` or `rig::step()` and interpolated to draw. A game can reset or carry them, and
  a clip can key a reset.
- Slider constraints pose a skeleton's or a cut-out rig's joints with one frame of a clip. The frame
  is keyed, or read from a joint's property across a range, in world or local space. A slider can
  loop past the clip's end, and can add its frame's change to the pose.
- A slider on a cut-out rig applies everything its clip keys but events and resets: attachments,
  sequences, colours, deforms, the draw order and constraints' values as well as joints.
  `rig::parts()` and `rig::outline()` take a `rig::Solved` in place of the pose.
- An entity's constraints are stepped, solved and drawn. `ecs::component::Mixer` gains `skeleton`
  and `springs`, `advance()` steps the springs and takes an `ecs::Forces` for wind and gravity, and
  `solve()` gives the constrained pose. `realtime::entity::poses()` draws a model as its constraints
  pose it. `ecs::component::Figure` plays a cut-out rig on an entity, stepped by `animate()`.
- glTF files can hold constraints. The `V3D_rig` extension gives a model's skeleton or a cut-out rig
  IK, transform, mapping, path, physics and slider constraints, with keyed values and resets of
  springs. A file with a broken constraint is refused with the reason. `constraint::Path::through()`
  makes a path's curve from Bezier points.
- The glTF loaders read events. The `V3D_rig` extension defines a model's or a cut-out rig's events,
  with their default values and sounds, and an animation keys them. `model::Model` gains `events()`.
  A file with a broken event is refused with the reason.
- A cut-out rig plays through `animation::Mixer`: `rig::sample(rig, mixer, clips, &pose)` mixes its
  joints, colours and deform weights. An entry's `attachmentThreshold` and `drawOrderThreshold` say
  how far into a fade the outgoing clip keeps its attachments and its draw order.
- moya binds materials to a mesh's faces. A mesh or a subdivision surface declares `slot`, an
  integer for each face, and an instance's `material` is a list with an entry for each slot.
  Cut-outs, displacement, emission, enclosed media and Cryptomatte follow each face's material, on
  the CPU and on both GPUs. An edit of a slot or of the list reaches a render that is running.
- RIB and USD give the faces of one mesh different materials. RIB names materials with
  `Attribute "moya" "materialName"`, lists them with `"materials"`, and gives each face a
  `"uniform int slot"`. The Hydra delegate reads the materials bound to a mesh's `GeomSubset`s. The
  RIB reader takes a uniform parameter as one value for each face of a mesh or curve of a `Curves`.
- The editor's Shading workspace has a pattern graph. It shows a material's MaterialX nodes and the
  links between them, adds nodes from MaterialX's standard library, and edits them with undo.
  Scripts build patterns with `material::add_node` and `material::link`, and `material::set`
  reaches a node's inputs.
- `materialx::Definitions` lists MaterialX's node definitions as plain data. A `material::Node` and
  a `material::Shader` hold where a graph shows them, which MaterialX documents keep.
- A script can do everything the editor does to a material. It makes, duplicates, renames and
  deletes one, and sets an input of any type, a texture or a mesh attribute, or clears it. It
  edits pattern nodes, assigns a material to faces, renames and removes slots, and reads a texture
  set.
- The editor's robot example is in colour. `robot.ts` lays out its UVs, reads a baked texture set
  from the folder `robot` beside it, and gives the head, visor, antenna and tip materials of their
  own. The diorama's robot wears the same look.
- Scripts can lay out UVs with `transform.poly.project_uvs`, which projects faces flat into a
  rectangle of the texture.
- The editor's manual has a page on materials. It describes the Shading workspace, images, slots and
  the pattern graph, and the manual lists every material command.
- moya from a Windows release can render on AMD RDNA 2, 3 and 4 GPUs, in the editor and hdMoya too.
  It uses the HIP runtime the GPU's driver installs, and renders on the CPU where no GPU opens. With
  a driver that has HIP 6 alone, as RDNA 2's have, the denoiser runs on the CPU. An RX 6600 was
  tested, and no RDNA 3 or 4 GPU.
- The Flatpak's moya can render on AMD RDNA 2, 3 and 4 GPUs, in the editor and hdMoya too. It
  carries AMD's HIP runtime, so none has to be installed. It needs Flatpak 1.18 or newer, and
  renders on the CPU under an older one. Rendering on a GPU on Linux is untested.

### Changed

- moya refuses to make a texture from an EXR file whose channels are subsampled, as a luminance
  and chroma file's are.
- imagetool writes a JPEG at quality 98.
- The Windows release and the Flatpak carry the denoiser's trained weights once, in OIDN's own
  library, rather than in each of moya, the editor and hdMoya. The Windows zip is about 130 MB
  smaller.
- The Windows installer compresses its files together, which makes it smaller.
- An entity plays its clips through `ecs::component::Mixer`, which replaces
  `ecs::component::Playback`. It holds an `animation::Mixer` and the model's clips, `advance()`
  steps it, and it is drawn between steps without a jump at the start or end of a fade. `play()` is
  the mixer's own, and event keys and notices replace `crossed()`.

### Fixed

- The Flatpak shows the CIE's notice for the colorimetric tables in moya.
- `cmake --install` into a directory that holds an earlier install no longer fails.
- The editor's renders and RIB exports give moya triangles that face outwards. They faced inwards.
- A USD export's meshes are double sided, as the editor and moya draw them.
- On Windows, saving a file no longer fails when another program, such as a virus scanner, holds the
  old one open for a moment. Documents, captures, moya's checkpoints and textures, and the images of
  a USD export wait up to two seconds for it. A file that stays held is kept, and the failure says
  why.

## [0.2.1] - 2026-12-20

### Added

- moya's CPU device builds and renders on arm64, with one library for Advanced SIMD in place of
  the three for x86-64. It renders the same picture as on x86-64.
- `api/brep` meshes hold named, typed attributes on their points, edges, faces and corners, and
  number their edges so an attribute on an edge has one value for both its sides. `build()` keeps
  the values a file gives each corner. `triangulate()` gives texture coordinates and colours, and
  with `Normals::Stored` it derives normals from sharp edges and flat faces. The cube, plane,
  cylinder and cone are made with texture coordinates.
- The modelling operations give new parts attributes from their neighbours. A split edge's new
  point and corners are halfway along it. A split face's new face and corners copy the face's. An
  extrude's ring takes the face it grows from, and an inset moves the copy's values toward the
  face's average. A merge averages the merged points.
- The editor saves a mesh's attributes in the scene document, among them the primitives' texture
  coordinates. A document saved by an earlier build opens with every face flat, and its next save
  writes its meshes in the new form.
- The editor sets a mesh's shading, creases and colours. Modify > Shade Smooth and Shade Flat
  shade the selected faces, Mark Sharp and Clear Sharp the selected edges, and Clear Crease takes
  the crease off edges or vertices. The properties editor's Mesh tab shows the crease of the
  selected edges and vertices and the colour of the selected vertices and faces, and a drag sets
  them. `transform.poly.crease()` and `transform.poly.color()` set them from a script, and each
  menu item has a command of its name. Undo keeps the parts selected.
- The editor's views draw the shading and colours a mesh holds. Smooth shading, now the default,
  lights each mesh by its smooth faces and sharp edges, and Flat lights every face by its own
  normal. A painted mesh is drawn in its colours. Under the Edge mask a sharp edge is drawn cyan
  and a creased one magenta.
- `api/interchange`'s readers read a mesh's normals, UV sets and colours, and the USD reader its
  creases, into `interchange::Mesh`. glTF's v is turned to run up from the bottom. Each reader
  notes what it still leaves out: glTF's materials and tangents, and USD's subdivision scheme,
  holes and primvars of other types.
- The editor's import keeps a mesh's normals, UV sets, colours and creases. A file's normals
  become smooth and flat faces and sharp edges, and a custom normal on each corner those do not
  account for, which turns with the mesh as its points move. `brep::setNormals()` does the same
  for any mesh, and `brep::cornerNormals()` gives the normal each corner is lit by.
- The editor's render view and RIB export send moya a mesh's normals, UVs and colours, as `N`,
  `st` and `Cs`, so a smooth mesh renders smooth and a painted one in its colours. A mesh
  whose faces are all flat sends no normals and renders as before.
- `interchange::Scene` holds a node's rotation order, the timeline's rate and range, and keys on
  a camera's angle, extent and clipping and on a light's colour, intensity and cone. The editor's
  import gives an item its node's order and puts those keys on its lens or emission.
  `interchange::rescale()` scales a camera's extent and clipping keys.
- `interchange::writeGltf()` writes a scene as a `.glb` or a `.gltf` that reads back as the
  scene. It writes polygons cut into triangles, with their normals, UV sets, colours and other
  attributes. It writes cameras, lights, hidden nodes and every channel, a lens's and a light's
  keys through `KHR_animation_pointer`. It notes what glTF cannot hold, such as creases.
  `brep::triangulatePolygon()` cuts a polygon given by its points into triangles.
- The glTF reader reads an attribute whose name starts with an underscore, and the lens and
  emission keys of `KHR_animation_pointer`. The editor's import and export keep a mesh's other
  attributes, flags, whole numbers and floats, as layers on their parts.
- `interchange::usd::write()` writes a scene as a `.usda`, `.usdc`, `.usd` or `.usdz` stage in
  the unit given, which reads back as the scene. It writes each node's placement in its rotation
  order, a mesh's normals, UV sets, colours, other attributes and creases, cameras, lights,
  curves and hidden nodes, and samples every key on every frame. A shared mesh is written once
  and instanced. A distant light has no angle, so it lights as the editor's does, and every mesh
  is drawn with one white matte coloured by its `displayColor`. It notes what USD cannot hold.
  `interchange::sample()` gives a channel's value at a time.
- The USD reader reads the rotation order, the timeline, a camera's and a light's keys,
  `displayOpacity` and a mesh's other primvars, and shares an instanced mesh. It leaves out a
  root marked `Blender:generated`, and takes a mesh, camera, light or curves prim as part of its
  parent when it is the parent's only child or is marked as holding it.
- The editor exports glTF and USD. File > Export > glTF and USD write the scene to a file you
  name, with its meshes' attributes, cameras, lights and keys. `project.export_scene()` writes
  glTF, USD or RIB from a script, the format chosen by the file's extension, and so does a
  headless run. What a file cannot hold is counted in the notice and listed in the log.
- A script renames an item with `edit.rename()`, and sets any number a key can drive by its path
  with `edit.set()`, such as a camera's `lens.fov`. `timeline.range()` sets the timeline's range
  and rate. `transform.poly.move()` moves vertices, edges or faces by an offset in their item's
  own space, so a script can pull out a face it extruded.
- The example `robot.ts` models a hovering robot from primitives, gives it hard, creased edges
  and a coloured tip, keys it, its head and its camera over two seconds, and exports it as glTF
  and USD. It faces +z, as a glTF asset does. The diorama places its glTF export in the village,
  and moya renders its USD export as it renders the RIB export.
- `canvas::World::triangles()` draws a textured triangle list in the world, placed and tinted as a
  quad is, and in one batch with quads of the same texture.
- `canvas::DepthOrder` sorts triangle lists, and takes a group. Entries added between `group()`
  and `close()` sort as one item under one key and are drawn in the order they were added. A
  figure of parts from several textures stays whole and in its order.
- `canvas::World::clip()` cuts what is added after it to a polygon, concave or convex, keeping
  its inside or its outside, until `unclip()`. A `DepthOrder` group can hold a clip.
- `api/animation` holds cut-out rigs in `v3d::animation::rig`. A rig has 2D joints with a shear
  and a choice of what each inherits from its parent. It has slots with colours, dark colours and
  blend modes, and skins. Its attachments are regions, meshes that bend across joints, linked
  meshes, clipping polygons, bounding boxes, points and paths. A clip keys the joints, colours,
  attachments, mesh deforms, image sequences and draw order. `sample()` and `blend()` pose a
  figure, `parts()` gives what it draws in order, and `outline()` places its hit shapes and
  points.
- `asset::media` reads cut-out rigs from glTF with the `V3D_rig` extension.
  `load<asset::media::kind::Rig>()` gives each rig of a file with its clips and the decoded
  textures stored in it. A joint's turn keeps running past half a circle, and a file whose
  indices do not hold is refused with the reason.
- `canvas::Figure` draws a posed cut-out rig's parts in the world, placed by a matrix. A region
  is a quad and a mesh a triangle list, each painted as its slot, and a clipping attachment cuts
  the parts it covers. In a `DepthOrder` the figure is one group under its key.
- `canvas::World` paints a quad or a triangle list with a `World::Paint`: a colour, a blend
  mode of normal, additive, multiply or screen, and an optional dark colour that tints the
  texture's dark parts. Normal and additive pictures share a batch. `DepthOrder` keeps each
  entry's paint, and an emitter's particles take `component::Particles::blend`.
- `image::Image::alpha()` says whether an image is premultiplied, and `image::premultiply()`
  and `unpremultiply()` change one. `image::pack()` and `imagetool --pack` write a sheet with
  an alpha premultiplied, and `sprites.json` says so. `resource::Textures` records which
  textures are premultiplied, and `request()` takes the mark for an image file.

### Changed

- The 2D and world canvases blend premultiplied alpha, so a packed sheet's parts filter
  cleanly at their edges. A texture stored straight is premultiplied after it is sampled and
  draws as before. `renderer::World::submit()` no longer takes a blend: each picture's paint
  chooses its own. A picture's colour in `canvas::World::vertices()` is premultiplied.
- `imagetool --unpack` divides a premultiplied sheet's colour back out before it writes the
  sprites.
- The editor sees its world right-handed, with Y up, as glTF, USD and Maya do, so a scene looks
  the same in the editor, in Blender and in moya's render of its USD export. A view down +Z shows
  +X on its left, and a project saved before shows as the mirror of what it showed. The fixed
  views are placed as Maya's are: Front looks from +Z, and Top looks down with -Z up. The RIB
  export, the batch and the interactive render see the same way, and the Rotate manipulator
  turns an object the way the cursor sweeps.
- `asset::Manager::load<T>()` takes the loader of kind `T` where several loaders read a file's
  extension, so one extension can be read as several kinds. `load(name)` still takes the one
  registered last.
- A smooth corner's normal weights each face round it by its angle at the vertex, as Blender and
  Houdini do, in place of counting every face alike. A mesh whose faces meet at right angles or
  in an even fan, as every primitive does, is lit as before.
- The USD reader scales every length of a stage in another unit into metres, in place of
  scaling the top of the hierarchy, so a node keeps its own placement. Blender's stages import
  without their root, and each object's data as part of the object rather than a node beneath
  it.
- The editor turns a rotation into angles that give it back to the precision it was given, close
  to a quarter turn about the middle axis too.
- File > Export > RIB asks for the file to write, in place of writing `export.rib` in the
  project, and names the picture beside it. With no view, as in a headless run, the RIB is seen
  from a scene camera.

## [0.2.0] - 2026-12-15

### Added

- The editor shows which meshes share one shape: the outliner's row of a shared mesh and its
  Mesh tab in the properties editor say how many items share it. Edit > Make Unique, and the
  tab's button, give a mesh a copy of its own, and `edit.make_unique()` does the same from a
  script.
- An item's rotation order is chosen from the Order list under its rotation in the properties
  editor, which keeps its angles. `edit.rotation_order()` does the same from a script, and with
  `keep_pose: true` keeps the item where it is and keys its rotation again in the new order.
- `transform.place()` sets items' translation, rotation and scale from a script, as one change
  that auto key keys. The values are in each item's parent's space, or with `space: "scene"` in
  the scene's, and a rotation turns in each item's own order.
- A key's interpolation, step, linear or Bezier, is chosen from the graph editor's Interpolation
  list for the chosen key, and `timeline.interpolation()` sets it on keys from a script.
  `timeline.new_key_interpolation()` sets the interpolation Set Key and auto key give new keys,
  which the editor keeps in the user's settings. New keys are Bezier until it is set.
- moya's path tracer lights a scene by RI's standard and area lights, and by RenderMan's
  `PxrRectLight`, `PxrDiskLight`, `PxrSphereLight`, `PxrCylinderLight`, `PxrDistantLight`,
  `PxrDomeLight` and `PxrMeshLight` through the `Light` request, with cones and IES profiles.
  `Illuminate` links a light to the objects it lights.
- `PixelVariance` stops each pixel of a render once its noise falls below it.
- `project.import_scene({ file })` imports a glTF file or a USD stage from a script, as File >
  Import does, reading a relative file from the project's directory. A new example script,
  `pillars.ts`, imports a mesh two items share, places them, turns one on linear keys in an
  order of its own, saves, and renders the frames.
- Batch Render renders several frames at once, each moya.exe on its share of the machine's
  threads, and the caption shows how many are rendering. `render.batch_processes()` sets how
  many, which the editor keeps in the user's settings, and `vertical3d-headless --processes`
  sets it for one run. A batch on the GPU renders one frame at a time.
- `moya --threads <count>` renders on at most that many threads, and gives the same picture on
  any count. Without it moya takes every thread oneTBB gives it.
- The Windows release's moya and the Flatpak's are built with OSL. moya renders OSL shaders on
  the CPU, compiling a `.osl` file itself, and ships `oslc` and `oslinfo` beside it with OSL's
  standard headers.
- `moya --checkpoint <file>` writes a checkpoint after each pass, or at most once in the
  seconds `--checkpoint-interval` gives. `--resume` continues a stopped render from it, and gives
  the same picture as a render that never stopped.
- A render shades each surface by its material. RenderMan's `Pattern` and `Bxdf`
  name MaterialX nodes in RIB, and a `Bxdf` of type `materialx` reads a material from a
  MaterialX document. When moya is built with OSL, they name OSL shaders on the shader search
  path too. OpenPBR Surface, Standard Surface, UsdPreviewSurface and glTF PBR render,
  with MaterialX's pattern, image, normal map and bump nodes, and a material's displacement and
  opacity. A MaterialX `surface` node over BSDF nodes renders with its emission, opacity and thin
  wall, and its glass encloses the medium a `layer` over a VDF gives it. An emission that varies
  over a surface, such as one a texture gives, lights the scene from where it is bright. A medium
  that varies is the one the surface gives where a path enters it.
- RIB's `Sides` is read. A material that emits, such as RI's `constant`,
  emits from both faces of a two-sided surface, which RI's default is.
- `moya --maketexture` and RIB's `MakeTexture` make a tiled, mipmapped EXR texture from an
  image. A render makes any other image a material reads into one, and finds it along
  RIB's texture search path.
- A render writes outputs for compositing. `DisplayChannel` names a channel of a light
  path expression after `lpe:`, or of a value at the first hit such as `z`, `P` or `Nn`. A
  light's `lightGroup` gives an expression a group of lights to name, and an OSL closure's
  `label` the light that closure scatters. `PxrCryptomatte` writes
  Cryptomatte layers of objects and materials, and a `Display` of the type `deepexr` writes a deep
  EXR file. The beauty carries alpha.
- `moya --denoise`, and `Option "moya" "int denoise" [1]`, denoise the beauty through
  OIDN and write it beside the noisy one. A `DisplayChannel` whose `denoise` is 1 is denoised too.
- An RI `Displacement` reads `<name>.mtlx` on the shader search path, as a `Surface` does, and
  displaces a subdivision surface by the graph it defines.
- moya is a Hydra render delegate, `hdMoya`, which a USD application built against the same
  OpenUSD loads through Plug. It renders the beauty into the buffers a render pass binds to
  `color`, and the channel each other AOV names into its buffer, `depth` in clip space, and
  pauses, resumes, stops and restarts. It reads a stage's cameras, its render settings prim
  and its meshes, subdivided by their scheme with their creases, corners and holes, with their
  primvars. It reads basis curves of each basis and wrap, pinned ones included, as tubes or as
  ribbons when they have normals, and points as spheres. Spheres, cones and cylinders are moya's
  quadrics, a cone and a cylinder closed by disks, and cubes, capsules and planes are meshes.
  Point instancers and native instances place their prototypes, and instancers nest. Geometry is
  placed by its visibility and purpose, and shaded by its bound material: a MaterialX network,
  or UsdPreviewSurface's with its textures, and its displacement. Each UsdLux light, a dome turned
  by its pole axis and a mesh light light it, linked and shadow-linked by their collections. A
  light's `moya:` inputs, such as `inputs:moya:camera`, set what UsdLux has no term for, and a
  geometry prim's `moya:` primvars, such as `primvars:moya:priority`, what UsdGeom has none
  for. A shader names an RI surface by its definition, a document's on `moya:shaderSearchPath`
  included. When moya is built with OSL, a shader whose `info:osl:sourceAsset` names an OSL file
  is that OSL shader, a pattern or the material's surface. Only the CPU runs OSL: on a GPU each
  OSL shader gives its outputs' defaults, and the log and the render stat `moya:withoutOsl`
  name each material that lost its OSL.
  A volume reads the OpenVDB fields its bindings name, with its material's medium.
  Transforms, points, widths and instances move over the shutter, by their samples and their
  velocities. Render products are outputs, and their vars channels of raw values, primvars and
  light path expressions, Cryptomatte layers among them. An interactive render shows its beauty
  denoised, and `moya --denoise` takes a USD file. It renders on the device the settings prim's
  `moya:device` or the host's settings name, the CPU where no GPU opens, and an edit to the stage
  rebuilds only what it touched.
- A MaterialX connection from a vector to a colour of as many floats, or from a colour to such a
  vector, is converted, as USD connects them, where it was left out and reported.
- A MaterialX document's `filename` input keeps its colour space, its own or its document's, so
  a texture of `raw` data is read as data.
- `moya --file shot.usda` renders a USD file through `hdMoya`. `--settings` and `--camera` name the
  render settings prim and the camera, and `--frame`, `--frame-count` and `--frame-inc` a range
  of frames, each written to a file with its frame number. The settings prim's data window crops
  the picture, its pixel aspect and conform policy fit the camera to it, and its `moya:` settings,
  such as `moya:samples`, set moya's options. `--device`, `--gpu`, `--checkpoint`,
  `--checkpoint-interval`, `--resume` and `--hits` take a USD file as they take a RIB file.
- The Windows installer, the install tree and the Flatpak ship `hdMoya` in `hdMoya/` beside moya,
  with every library of OpenUSD's, so an installed moya renders a USD file. moya's demo scene
  `raytrace-scene.usda` is the stage of `raytrace-scene.rib`.
- moya renders in Blender 5.3 on Windows, through an add-on, `moya_blender.zip`, that adds it as
  a render engine. The final render and the viewport render through `hdMoya`, built against
  Blender's own OpenUSD, and Blender's Z, Normal, Position, UV and Vector passes are moya's
  channels. `hdMoya` looks through the camera a host's render pass names. `moya:samples` sets the
  samples, and `moya:bufferSpace` the space a float buffer's beauty is written in.
  `moya:materialSpace` sets the space of a material's colour that names none.

### Changed

- A saved project keeps which meshes share one shape, and each item's rotation order. A project
  an earlier build saved opens as before, and the first save brings it up to date, after which an
  earlier build refuses to open it.
- `moya` renders a RIB file by path tracing, in place of the reyes and ray-trace hiders, and
  writes every file the scene's `Display` requests name, a `.png` or an EXR file. `--output`
  has to end in `.exr` or `.png`. A scene that names no `Display` writes its beauty to an EXR
  file named after the scene. `Hider`, `ShadingRate` and `Option "limits"` change nothing.
- `moya --width` without `--height`, or a side outside 1 to 65536, is refused, where the scene's
  `Format` was used.
- Importing a USD stage logs each material it leaves out, and the import's message counts them
  with the other things left out.
- RIB is the api library `rib`, in `api/rib` and the namespace `v3d::rib`, where it was part of
  `render_offline` in `v3d::render::offline::rib`. A project links `v3d::rib`. A pixel filter's
  name and limits are `rib::Filter` and its neighbours, and its weight is moya's.

### Removed

- moya's reyes hider, its ray-trace hider and the RenderMan Shading Language, with no mode that
  keeps them. A scene's `.sl` shaders stop working: a surface no MaterialX document defines
  shades as `matte`, and moya reports it. RI's built-in surfaces and lights still render, as
  MaterialX materials and UsdLux lights. The editor's render settings hold no hider, and a
  project that names one still opens.
- `moya --grid` and `--bucket`, which sized the reyes hider's grids and buckets.
- RI's C interface in libmoya, `RiBegin` and the other `Ri` entry points with their header
  `RenderMan.h`. A program builds moya's scene through the retained scene in C++, or writes RIB.
- The api library `render_offline`, with the shading language, the ray tracer, the old film, the
  textures and the old camera it held. RIB stays, as the library `rib`.

### Fixed

- Processes that write one `v3d.log` at once, such as the moya renders of the editor's batch, no
  longer overwrite each other's lines. A `debug` line is written as it is logged too, so a process
  that is ended keeps it.
- The API reference describes each namespace, where it showed the copyright notice.
- diorama no longer ends when its window is restored from minimised, or when vsync is toggled.
- A lit scene's object added in a frame that wrote no scene is refused, rather than added to an
  earlier frame's scene.
- A frame recorded without a window no longer adds a camera slot each time it is drawn.
- The editor refuses a save that fails, with a notice naming where the project was to go. A
  script that saves stops there.
- The editor's startup script runs after the offer to recover an autosave is answered, so
  Recover no longer replaces what the script did.
- moya's adaptive sampling stops pixels in a profiled render, as it does in one that is not.
- moya's noise on a translucent surface no longer changes with the other objects a scene makes,
  such as its outputs and channels, so a USD stage and a RIB file of one scene render alike.
- A glossy, specular or transmitted bounce in moya past the diffuse depth limit is lit by light
  samples, where it came out too dark.
- The far side of a cut-out sphere, quadric or curve in moya is seen, and casts its shadow,
  with fog in the scene or without.
- An OpenPBR coat and specular layer in moya reflect by their index relative to the medium
  outside, so a surface under water reflects as much as it should.
- A dome light in moya scaled differently along each axis, or sheared, lights the scene alike
  by every sampling strategy.
- A MaterialX node in moya given a value outside its function's domain gives what MaterialX's
  OSL gives, where it gave an infinity or a NaN that spoiled the pixel. A division by zero gives
  zero, the square root of a negative gives zero, and arc sine and arc cosine hold their value
  to [-1, 1].
- An OSL shader's `blackbody()`, `luminance()` and `transformc()` in moya give and read colours
  in ACEScg, the space moya renders in, where they took them as Rec. 709.
- A click in the editor picks the nearer of a mesh and a light, camera or group glyph under it,
  where a glyph in front of a mesh could lose to it.
- A view of the editor picks nothing it does not draw: a kind it hides, a curve's handles or the
  manipulator's when it hides handles, or the camera it looks through.
- A render from a view through a scene camera takes the camera's lens, where it took the wider
  lens the view framed it with.
- A vertex selected in two meshes that share a geometry, as an import makes of two nodes on one
  mesh, moves once.

## [0.1.0] - 2026-11-06

### Added

- The editor, the offline renderer moya, imagetool and five demos (pong, tetris, voxel, odyssey
  and diorama), released together under one version.
- Every app answers `--version`, and the editor shows its version under Help > About.
- A Windows installer, with a Start menu entry for each windowed app and an uninstaller, and the
  same install tree as a zip. Both hold the notices of every library and font the apps ship.
- Each app's file properties on Windows show its name and version.
- A Flatpak for Linux holding every app, with a desktop entry for the editor and each demo.

### Changed

- Every app finds its data from the directory it is installed in, whatever the working directory.
  An app's own data is read from `data/<app>/`, before the shared `data/`.
- Every app writes `v3d.log` in its user directory, not beside the executable.
- The editor's default project is in a `Vertical3D` folder in the user's documents, and RIB export
  writes into the project's folder.
- `engine::appPath()` takes no argument.
