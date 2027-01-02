# Rendering

The editor renders its scene with moya, the offline renderer, in two ways:

- Render, into a render view in an area or in a window of its own, while the user works.
- Batch Render, as files, for every frame of the timeline.

This page covers both, the render settings, and what the editor hands moya.
[Files.md](Files.md#rib-export) covers the RIB it writes, and [offline/](../offline/README.md)
covers moya.

## The two ways in

**An interactive render goes through a renderer interface.** `Delegate` in `src/render/` is
what the editor drives:

- `render(scene, camera, settings)` starts a render from its first sample, and starts one already
  running again.
- `update(scene, camera, settings)` hands the render whatever its picture shows that has changed,
  and does nothing otherwise. The delegate keeps what it last handed the render: the scene's
  revision, the camera's placement and lens, and the settings. It hands them again when one
  differs. A change of frame or a pending edit moves the scene's revision, so it is handed over
  too. The render compares what it is handed with what it holds, and takes only what differs.
- `cancel()` stops a running render. Its latest picture stays, and holds what was sampled before
  the stop.
- `resume()` lets a stopped render sample on from the samples its picture holds, and it ends on
  the picture of a render never stopped.
- `status()` gives the render's state, how much of it is done, the samples each pixel of the
  latest picture holds and those it holds when done, and a count that moves with each new
  picture. It names the device the render runs on, and says why the device the settings asked
  for could not be used, when it could not.
- `show(showing)` says how often pictures come, as the least seconds between two, and whether
  they are denoised and show the albedo and the normal too. A running render takes it from its
  next picture, and a render that has finished or stopped makes its latest picture again.
- `picture(channel)` gives the latest picture in a channel: the beauty, the denoised beauty, the
  albedo or the normal. A picture that does not show the channel gives its beauty, so a coarse
  picture and one not yet denoised are the beauty in every channel.

**An edit reaches a running render.** The render takes it between two passes without being
cancelled, and samples the edited scene from its first sample. A render that had finished or
stopped starts again.

**moya is the first renderer behind it.** `MoyaDelegate` links `v3dlib_moya` into the editor and
renders with moya's path tracer through one render session, kept for as long as the editor
renders, on a thread of its own. No RIB text is written or parsed, and no
file stands between the render and its picture.

- **An edit is committed to the retained scene, and the session applies it.** Each `update()`
  brings moya's retained scene in step with the editor's through a `SceneTranslator`, on the
  caller's thread, changing only what moved, and commits the change as one batch. The
  translator makes its options, camera, output, lights, meshes and curves through moya's
  [builders](../offline/Scene.md#builders), which the RIB client calls too, so a scene
  rendered from RIB and one rendered from the editor are made alike. The session
  drops the pass in progress, applies the batch, and rebuilds only what it touched. The render's
  thread owns the retained scene: it applies every batch, and is the only thread that reads the
  scene while a render runs. [The scene](../offline/Scene.md) describes what it holds.
- **`render()` starts a new session.** The one before ends, and the new one builds every
  structure from nothing.
- **The settings name the device.** The delegate holds moya's `device::Devices`, and its session
  renders on the CPU or the GPU, as the render settings' `device` asks. The delegate takes a
  `device::Choosing` from the machine, so `MOYA_GPU` chooses the GPU as it does for moya.exe. A
  render asked of the GPU where none opens renders on the CPU, logs why, and its status says so.
  Settings that name another device end the session, and one starts from nothing on that device,
  as [Devices.md](../offline/Devices.md#choosing-a-device) says. The translator sets the options'
  `device`, as the RIB export does.
- **A picture follows each pass**, at most one every interval `show()` names, and
  `Delegate::kInterval` seconds until it names one, but for the first of each edit and the last.
  The first pictures after an edit are coarse, each block a sample. A cancel drops the pass in
  progress before its next tile, and the latest picture then holds every sample before it.
- **Progress is counted in samples**: the samples the latest picture holds over those the render
  takes. A coarse picture leaves it where it was. A render whose pixels all stop early ends at 1.
- **The picture is the beauty as a display shows it**, through the colour configuration's
  default display and view at 8 bits a channel, as moya writes a PNG output. The picture a render
  ends on and moya.exe's render of the scene's RIB export give the same bytes, after any edits.
  The denoised beauty and the albedo are shown the same way, and the normal is each component
  from -1 to 1 as 0 to 255.
- **The film holds the denoiser's guides.** The translator sets the options' `denoise`, which
  the RIB export does not, so that a picture can be denoised from the albedo and the normal and
  can show them. The beauty's bytes do not depend on it.
- **The editor carries moya's CPU libraries and MaterialX's standard libraries beside it**, as
  moya.exe does, since the device and the materials load them from there. A build with the CUDA
  or the HIP back end carries that back end's library and what it loads there too.

- **The translator makes what the RIB export makes through moya's RIB client**, so the two
  describe alike. The options, the camera and the output come first. Each mesh is a prototype
  and an instance, each run of a curve's curves is a prototype and an instance, and each light
  is one of UsdLux's. A scene with no light gets the camera's distant light. Every instance is
  two-sided, as RI's default `Sides` is, since the export names none.
- **Each material an item wears is a network** of `shader` nodes and connections, and a `material`
  named as the scene names it. [Materials](#materials) says how they are made.
- **A mesh is sent as its deformers leave it**, and again only when the evaluation gives its
  [shape](Scene.md#deformers) another revision, or when its materials read other attributes. A frame
  that moves none of its points sends nothing. Two items that deform one geometry are two meshes.
- **Geometry several items show is one prototype**, as the export's object is through moya's RIB
  client. It is a `group`, which holds a mesh of the geometry and an instance of that mesh, and
  each item that shows the geometry places the group with an instance of its own. Items that wear
  a material and items that wear none are sent different values, so one geometry both kinds show
  is a prototype for each kind. The group's
  instance of the mesh takes no material, since each instance that places the group gives one.
- **Each object is named after its item**, and kept by its kind and name from one render to the
  next. A name its kind already holds gets a number after it, from `2`, in the order the walk
  meets them, as moya's RIB client numbers it. A curve's second run is then its name and `2`,
  and a mesh named that way after it gets its own instance. The camera's light is `camera light`.
  A shared geometry's group, mesh and instance of the mesh are named after the first item the
  walk meets that shows it, so that item's own instance is its name and `2`.
- **An update sets only what changed.** An edit to a material's input sets that value on its
  node, and the render goes on. A node that loses a value is made again. A parameter
  is set when its value differs from the one set before, so moving one item sets its instance's
  transformation alone. An object no item makes any more is removed. An update that changes
  nothing commits nothing.

### Figures in a render

Every render shows each figure as [its surfaces](Scene.md#a-figure-as-surfaces).
`figure::Rendered` in `src/scene/figure/` makes them for a scene and an evaluation of it. The
translator hands them to moya for an interactive render and a rendered view, and
`RIBExportVisitor` writes them for a RIB export and a batch.

- **A figure is rendered in the skin it wears**, as the views show it. A figure renders do not show
  is left out, and so are the parts on a joint they do not show. A slot has no flag of its own, so
  its joint's counts. A clip on such a joint still cuts.
- **A part is a mesh and an instance of it**, both named after the figure and the slot, with a space
  between. The mesh's points are in the world, and the instance leaves them there.
- **An instance is marked for moya** with its `figure`, its `order` and whether it is `lightless`.
  `figure` is the figure's place among the scene's figures from 1, hidden ones counted. `order` is
  the slot's place in the draw order. A material that is blended has `blend` set.
- **The looks are materials like any other**, written after the items' in one MaterialX document.
  `Looks` holds both, and says which are blended.
- **An update sends what an edit changed.** A joint that turns sends the points of the parts that
  move, and of those a moving clip cuts. A slot that shows another attachment sends that part. A
  change of the light switch makes the figure's materials again and sends no mesh.
- **An image is the file the views show**, by its whole path. A part whose file cannot be read is
  rendered plain, in the colour of its slot and region.
  - An interactive render and a rendered view ask the views' `figure::Images::picture()` for the
    path and for whether the colours are premultiplied. The console names a file that cannot be
    read once, for the views and those renders together.
  - A RIB export and a batch read each file themselves as they start, through `figure::Pictures`, as
    a USD export does. Each logs a file that cannot be read once.
- **An image repainted while a session runs** keeps its first picture there, as any texture does.
  The next `render()` reads the file again, as does a rendered view that is left and entered again.
- **A figure with no rig** is left out, and the console says why.
- **RIB describes a figure as the translator makes it**, so moya.exe's picture of an export has the
  same bytes. [Files.md](Files.md#rib-export) gives the requests. The parts lie in one plane, and
  moya goes by their order. Another renderer has no order to go by, and can show any of them in
  front.

A renderer failure during Render View takes the editor down with it, because moya runs in the
editor's process. One during a batch fails only that frame.

Background: [ADR-0106](../adr/editor/0106-editor-a-renderer-interface-for-interactive-a-process-for-batch.md),
[ADR-0253](../adr/offline/0253-offline-a-render-is-a-session-that-takes-edits-between-passes.md)

## What is rendered

The camera is the one selected scene camera. When there is not exactly one, it is the scene
camera the active view looks through, else the active view's own camera. `view::shot()` in
`src/view/Through.h` picks it, for a render and the RIB export. A batch renders from every scene
camera, and from the view its parameters describe in a scene with none, as
[Scripting.md](Scripting.md#commands-a-script-can-run) says. A scene camera is taken
with its own lens, never the wider lens a view gives it to frame the picture.

`shoot()` in `src/render/Shot.h` sends the scene from the camera to a RIB handler as the settings
say. The caller gives it the `figure::Rendered` that makes the figures' surfaces, and reads from
that which figures were left out. `writeShot()` is `shoot()` into a `rib::Writer`, which makes a
RIB file of it for a batch and for the export. The camera takes the picture's size and frame
aspect from the settings, so the picture is not stretched to the shape of the view. `shotCamera()`
gives the camera both a shot and the translator look through.

- **Each item's block is named after the item**, by `Attribute "identifier"`. A light is
  written at world level, so its name is set there before it, and the camera's light is named
  `camera light`.
- **A mesh is one `PointsPolygons`**, as its deformers leave it at the frame written. It holds
  every vertex, and the triangles each face is cut into, since RI draws a polygon only when it is
  flat and convex.
- **A mesh carries its normals, UVs and colours.** Its normals are a `normal N`, each corner's
  as `brep::cornerNormals()` gives it. Its first UV attribute is a `float[2] st`, and its first
  colour on corners or points a `color Cs` without its alpha. A mesh with no colour, and every
  curve, has a white `Cs`. A mesh that wears a material has no `Cs`, and carries the attributes
  its materials read, as [Materials](#materials) describes.
  Each is `vertex` where every corner at a point holds the same value, and `facevarying`
  otherwise, one value for each corner of each triangle. A mesh whose faces are all flat, with
  no custom normal, has no `N`, and RI lights each triangle by its own normal. Creases are not
  sent, since RI and moya read them only on a subdivision mesh. The translator declares the same
  values as primvars of moya's mesh, as moya's RIB client declares the export's parameters. A
  scene takes no primvar back, so a mesh that loses one is made again in the retained scene.
- **Geometry two or more rendered items show is written once**, as an object. The block of the
  first item the walk meets that shows it holds `ObjectBegin`, the geometry's `PointsPolygons`
  and `ObjectEnd`, then `ObjectInstance`, and the block of each later item holds `ObjectInstance`
  alone. Objects are numbered from `1` in the order they are written. A geometry only one
  rendered item shows, because the others are left out of renders or because no other item
  shares it, is written in that item's block as any mesh is. As in the translator, items that
  wear a material and items that wear none share no object. `Looks::of()` finds what each item
  wears and what is shared, and both the export and the translator use it.

### Materials

A render sends the materials that a face of a rendered mesh or a part of a rendered figure wears,
and no other.

- **Both paths send one network.** `Networks::of()` in `src/render/Networks.h` has
  `material::materialx::write()` write the materials as one MaterialX document. The translator
  makes the document's nodes in moya's scene, and an export writes the document to a `.mtlx` file
  that its RIB file names. A colour keeps its colour space, and a material its surface,
  displacement and volume.
- **An item lists the material of each slot**, in the order of the geometry's slots, and its mesh
  says which slot each triangle is in. A slot with no material, a slot no face is in and a face in
  no slot have none.
- **What has no material** takes moya's surface for none, a matte in the colour `Cs` gives. A mesh
  in which no face has a material shows its colour layer, or white.
- **A mesh in which only some faces have a material has no `Cs`.** `Cs` would replace the base
  colour of its materials. Its other faces are then moya's mid grey, and do not show its colour
  layer.
- **An attribute a material reads is sent by its name**: a UV layer a texture names, an attribute
  an input names, and one a `geompropvalue` node names. An attribute on edges is not sent. A flag
  or a whole number is sent as a float. A name a renderer gives a meaning, such as `st`, `N` or
  `Cs`, and a name RIB cannot hold, is sent as `layer_` and the name. Each byte RIB cannot hold is
  then `_` and two hexadecimal digits. The material is sent reading that name.
- **An image's file** that is not absolute is taken from the working directory.
- **A material that cannot be written**, because MaterialX has no definition of a node of it or
  because it has neither a surface nor a volume, has no network. The render view logs a warning that
  names it and renders its faces with none. An export is refused.

**Render settings** belong to the document and are saved with it:

| Setting | Default | Range |
|---|---|---|
| Width and height | 640 by 480 | 1 to `RenderSettings::LARGEST_SIDE`, 16384, each |
| Samples along each side of a pixel | 4, the 16 samples a pixel needs to be denoised | 1 to `RenderSettings::MOST_SAMPLES`, 16 |

## A rendered view

A 3D view in rendered shading shows moya's picture of the scene in place of its own shading.
`view::RenderedViews` keeps one render session for each such view, through a `MoyaDelegate` of its
own, and the controller ticks it with every view each window shows.

- **A view's session renders from the view's camera**, and each tick hands it the scene and that
  camera, so an orbit, a pan or a zoom is an edit of that session alone. The render settings are
  the scene's, but for the size.
- **The picture is the view's size divided by its pixel size**, rounded up. A view through a scene
  camera renders the camera's frame in place of the whole view. Each side is at least 1 and at
  most `RenderSettings::LARGEST_SIDE`. The pixel size is `Display::pixelSize`, which the view's
  state holds as `pixelSize`.
- **A view that is not shown pauses its session.** The render stops, keeps its picture, and
  samples on once the view is shown again, through `Delegate::resume()`. A view that leaves
  rendered shading, or is gone, ends its session.
- **Each new picture is uploaded as the view's texture**, in the Renderer's slot of the view's name.
  Every session runs on oneTBB's one pool of threads, beside the render view's.
- **The overlays are tested against the scene's depth.** The view draws its meshes filled, for
  their depth alone, then the picture over them, then its grid and wireframe. The picture
  replaces the meshes' colour and leaves their depth, so a line behind a surface is hidden as it
  is in a shaded view. The figures' parts are drawn under the picture too. Then `figure::DepthPass`
  writes their depth, where a part hides at least half of what is behind it by its image's alpha
  and its colour's. A line shows through a clear corner of an image. It shows through an additive,
  a multiply or a screen part as well. The handles are drawn over all of it, as in any view. Where
  moya renders what the view does not rasterise, such as displacement or a volume, the lines meet
  the rasterised surface. Until its first picture, a rendered view is shaded smooth.

Background: [ADR-0256](../adr/editor/0256-editor-a-rendered-view-has-its-own-session-and-raster-depth.md)

## The Render menu

| Item | Command | Effect |
|---|---|---|
| Render | `render::view` | Render the shot, and show the render view |
| Batch Render | `render::batch` | Render every frame of the timeline's range from each scene camera into the project's `renders/` directory |
| Stop | `render::stop` | Stop the render and the batch |
| Settings | `render::settings` | Show the render settings |

`render::batch_processes` sets how many frames a batch renders at once, from a script or the
console. It is on no menu.

To show an editor, Render and Settings choose the first area's tab that holds one. When no area
holds one, Render opens a window of its own showing a render view, and Settings adds one as a tab
of the active area. Render adds a tab too when no window can be opened, and logs why.

**The render's window** is a second window of the platform's, 800 by 600 at first, holding one
area that shows the render view. It is a window of areas as [Scene.md](Scene.md#other-windows)
describes, so it can be split and hold tabs. Render brings the render up to date in it while it
is open, as in an area. Its close button closes it and leaves the render running.

## The render view

The render view (`render-view`) is an editor an area holds. Its first row has a Render button, a
Stop button, the channel it shows, and what the render is doing with the samples its picture
holds. The row names the device the render runs on, and adds ", as no GPU opened" when the
settings asked for a GPU and the CPU renders in its place. Below them is the latest picture,
fitted to the rest of the area without changing its shape. While any area shows one, the editor
brings the render up to date each tick, so an edit renders again, and each picture is shown as it
comes. `RenderView` in `src/control/` draws it, and owns the renderer. Its Stop button runs
Render Stop, which stops the batch as well.

- **Every render view shows the same render, each in a channel of its own**: Beauty, Denoised,
  Albedo or Normal. The channel is kept in the editor's state as `channel`, with the value
  `beauty`, `denoised`, `albedo` or `normal`, so a saved workspace keeps it. A state that names
  none of them is the denoised beauty. The channel is not a render setting, and choosing one does
  not render again.
- **Pictures are denoised, and show the albedo and the normal, only while a view shows that
  channel.** A channel first shown once the render has finished is made from its latest picture,
  without sampling again.
- **The render view sets how often pictures come**, from the average time between its ticks, and
  never more often than one every `RenderView::LEAST_INTERVAL` seconds, a tenth. The interval is
  asked for again only once the average moves by half of it.

**The render settings** (`render-settings`) are an editor too. The width, the height and the
samples are numbers that are dragged or typed. A change is taken when its drag or its typing
ends, and a number that is not a whole one within its range is refused. The device, CPU or GPU,
is chosen from a list, and taken when it is chosen. Each change goes through the history, so one
undo puts it back.
`RenderSettingsEditor` in `src/control/` draws it.

Background: [ADR-0154](../adr/editor/0154-editor-the-render-view-is-an-editor-in-an-area-or-a-window.md)

## Batch Render

**The batch is held beside the document**, in the controller, and is made with it, so a batch
runs with no window. `RenderCommands` starts and stops it, and the caption reads its status.
A batch renders from each scene camera, so a scene with a camera needs no view. A scene with no
camera is rendered from the view the batch's parameters describe, which the active view fills.
With no camera and no active view, a batch is refused unless a script gives every parameter, as
[Scripting.md](Scripting.md#commands-a-script-can-run) says.

**A batch writes its materials once**, as `materials.mtlx` in its directory, which every RIB file
names. It holds every material that any frame needs, and a RIB file names those of its own frame. A
clip that moves can take a figure's part out of a frame, and its material with it, so a batch of a
scene with figures evaluates every frame before it writes the first file. A material that cannot be
written refuses the batch.

**A batch writes files and runs moya.exe.** `Batch` writes one RIB file for each frame of the
timeline's range from each camera, then runs `moya.exe --file <job>.rib --silent --threads <n>`
on them, several at once. The RIB files are all written when the batch starts, each from an
evaluation of its frame. Writing them changes nothing in the scene, and a pending edit is not in
them. A file that cannot be written stops the batch before anything runs, and `start()` returns
which. moya.exe renders each by path tracing and writes the PNG the file's `Display` names. A
frame is rendered when moya.exe ends with 0 and its PNG exists. The files stay, so a farm or
another RenderMan renderer can render them instead. `runProgram()` in `src/render/Process.h`
starts the program, waits for it, and ends it when a stop is asked for.

**Where the files go.** A batch names each camera by its document id, as `camera3`, and the view
of a scene with no camera as `view`. Each has a directory under the project's `renders/`,
holding `camera3.0001.rib` and the `camera3.0001.png` moya.exe writes from it, for every frame.

**A batch renders several frames at once**, each in its own moya.exe on an equal share of the
machine's threads:

- **The count of processes is the user's setting**, `batch_processes` in their settings, which
  `render::batch_processes` sets from `count`. It is a whole number from 1 to the machine's
  threads, and a count left out is filled with the batch's own. The command is on no menu. When
  the editor starts, `RenderCommands::restore()` gives the batch the kept count. Without one a
  batch runs a quarter of the machine's threads at once, and at least one. A headless run's
  `--processes <n>` gives the count for that run, and leaves the setting as it is. A document
  never holds the count.
- **`Batch::share()` sizes a batch** when it starts. It runs the processes asked for, but no
  more than it has frames and no more than the machine has threads. A batch whose render settings
  name the GPU runs one process, which holds the device. Each process takes the machine's threads
  divided by the processes, and at least one, through `--threads`.
- **A thread of the batch's runs each process**, and takes the next frame not yet taken when its
  process ends. Render Stop ends every process that is running, and no thread takes another
  frame.
- **The status counts frames from every process.** `rendering` is the frames moya.exe is
  rendering now. `done` counts each frame once when it ends, and `failed` the frames among them
  that were not rendered. A frame that fails fails alone, and the frames beside it go on. The
  caption shows `Batch::described()`, such as `rendering 4 frames, 2 of 8 done`.

**moya.exe is found beside the editor.** The build copies it there, with the libraries it loads,
through `v3d_copy_program`.

Background: [ADR-0221](../adr/editor/0221-editor-a-batch-runs-frames-at-once-each-on-a-share-of-threads.md)
