# The Hydra render delegate

This page is for anyone changing hdMoya, moya's Hydra render delegate, in `moya/hydra/`, in the
namespace `v3d::moya::hydra`. A USD application renders through moya by loading it, as it loads
any of Hydra's renderers. [Interactive.md](Interactive.md) covers the session it renders through,
and [Scene.md](Scene.md) the scene it fills.

## The module

- **hdMoya is a module that Plug loads.** `plugInfo.json` beside it names the module and its
  renderer plugin's type, `v3d::moya::hydra::RendererPlugin`, which a host names the renderer by.
  Its display name is `moya`. The build writes `plugInfo.json` beside the module from
  `plugInfo.json.in`.
- **It is built with every build of moya**, against the tree's OpenUSD, which the manifest's
  `moya` feature builds with Hydra and no OpenGL. It links `v3dlib_moya`, and OpenUSD's `hd`,
  `cameraUtil` and `sdf`. It needs nothing of `hdx`: a host that has `hdx` brings its own tasks.
- **An executable that loads it is given it by `v3d_moya_hydra_plugin(<target>)`.** The function
  copies the module and its `plugInfo.json` into `hdMoya/` beside the executable, which registers
  that directory with Plug. It copies the libraries the module loads, and every library of
  OpenUSD's, beside the executable. Plug opens a module by its path, and Windows looks for the
  libraries a module loads beside the executable, not beside the module. usdImaging loads each of
  its scene index plugins when a stage's scene index is made, and those plugins name their
  libraries beside OpenUSD's own.
- **OpenUSD's Hydra headers need `V3D_MOYA_HYDRA_DEFINITIONS`.** Hydra's data sources hold a
  `std::shared_ptr` through the atomic overloads C++20 deprecates, which MSVC reports in its own
  `<memory>`. Every target that includes Hydra's headers compiles with the definition that
  silences it.

Background: [ADR-0280](../adr/offline/0280-offline-the-hydra-delegate-is-built-for-the-tree-and-blender.md)

## How the delegate reads Hydra

- **The delegate observes the terminal scene index.** The render index gives it the scene index
  through `SetTerminalSceneIndex()` when it is made. From then on the delegate's observer gathers
  every notice: a prim added with its type, a subtree removed, and a prim's data dirtied with the
  locators that changed. A rename arrives as the removal and the addition it amounts to.
  A notice may arrive on any thread, and the observer keeps them in the order they came.
- **It makes no Rprims and no Sprims.** It names no Rprim or Sprim type as supported, so the
  render index makes none of either. Its one Bprim is the render buffer.
- **`Update()` takes the notices gathered since the last.** The render index calls it at the start
  of each `SyncAll()`. It reads each prim a notice names from the scene index, edits the scene,
  and commits the edits as one batch. A notice that edits nothing commits nothing. Each notice is
  logged at the trace level.
- **An object's name is its prim's path**, and the delegate keeps each prim's object by the path,
  so that a notice finds it. A prim added again is read again. A prim dirtied is read whole,
  whatever its locators say. A subtree removed removes every object under it.
- **A parameter is set only when its value changed**, so a prim read again with nothing new edits
  nothing.
- **The scene holds one `options` object** from the delegate's making.
- **A host applies its stage's edits before it syncs.** A `UsdImagingSceneIndex` queues the edits
  made to its stage, and sends their notices only when the host calls `ApplyPendingUpdates()`.

Background: [ADR-0281](../adr/offline/0281-offline-the-hydra-delegate-observes-the-scene-index.md)

## Cameras and render settings

- **A `camera` prim is a `camera` object**, read through Hydra's camera and xform schemas. A term
  the prim does not give is `UsdGeomCamera`'s default. Hydra gives the apertures and the focal
  length in the stage's unit, a tenth of the unit USD authors them in.
- **The screen window is the aperture**, moved by its offsets and made the frame's aspect by the
  conform policy. A perspective camera's window is divided by the focal length, so that it spans
  the tangents of the camera's angles, and its `fov` is 90 degrees. An orthographic camera's
  window is in the stage's unit.
- **The frame's aspect** is the framing's display window, times its pixel aspect.
- **The conform policy** is the render pass state's override window policy, then the
  `aspectRatioConformPolicy` of the active settings prim's first product, then `expandAperture`,
  which fits the aperture inside the frame. A settings prim with no product gives Hydra no
  policy, so a host that renders one names the policy in the pass state.
- **The transform is the prim's flattened xform with its z turned round.** moya's camera looks
  down +z, as RI's does, and USD's looks down -z.
- **Depth of field is `fstop`, `focalLength` and `focalDistance`.** A camera whose f-stop is zero,
  or whose settings prim disables depth of field, has an infinite f-stop, a pinhole.
- **The shutter** is the camera's `shutter:open` and `shutter:close`, in frames from the frame. A
  settings prim that disables motion blur closes it when it opens.
- **The root prim's scene globals** name the active settings prim, the primary camera and the
  current frame. A host sets them, as moya.exe does through an `HdsiSceneGlobalsSceneIndex`.
- **The options look through the primary camera**, or else the camera the active settings prim
  names, or else none. Their `frame` is the current frame, rounded.
- **The active settings prim's `moya:` settings are options parameters** of the same name:
  `int moya:samples = 64` sets `samples`. A setting takes the parameter's type. An integer takes a
  bool or an integer, and a float a number. A string takes a string, a token or an asset's path.
  An array takes a vector or an array, and colours take colours of three floats. A setting the
  options do not declare, of a type they do not hold, or outside a parameter's choices, is logged
  once as a warning and changes nothing. The resolution, the pixel aspect, the frame aspect, the
  crop, the cameras and the frame come from the pass and the scene globals, and no setting sets
  them. A setting no
  longer given goes back to its fallback. The delegate names `moya` as its settings' namespace.
- **The stage's up axis and units change nothing.** The camera and every transform are in the
  stage's space, and moya's scene has no unit.

## A render pass and its session

- **One delegate is one scene and one session.** The session renders on a thread of the
  delegate's, which the first `Execute()` starts. The thread owns the scene while it lives: it
  applies the commits and is the only thread that reads the scene. The thread ends, and the
  session with it, when the delegate is destroyed, before the scene is released. It renders on the
  CPU.
- **`Execute()` returns at once.** It gives the options the pass's framing, binds the pass's
  buffers and starts the thread, and a host calls it again until the pass has converged. A batch
  committed while the thread renders drops the pass in progress, and the next pass applies it.
- **The framing is the options'.** The display window gives the resolution, and the data window
  the crop window, as a share of the display window from its left and its top, so that the film
  is the data window's size. The framing's pixel aspect is the options' `pixelAspect`. A data
  window beyond the display window is cut to it. A pass with no framing renders its viewport
  whole, with square pixels. A framing that changes commits the options and conforms every
  camera to it, and one that does not commits nothing.
- **The pass has converged once the render has ended** with every sample the scene takes, or every
  pixel stopped. A pause or a stop does not converge it. A render that fails converges, so that a
  host stops waiting for it, and logs its reason.
- **The thread runs one pass after another**, and waits once the film holds every sample, until
  an edit, a resume, a change of `moya:interactive` or a buffer bound. A buffer bound while it
  waits is written from the film at once.
- **It pauses, resumes, stops and restarts.** A pause stops the pass in progress before the
  device's next block of work, and a resume samples on from the passes the film holds. A stop
  does the same until a restart, and `Stop(true)` waits for the pass in progress. A restart
  commits the options again, and the new version starts the film again, keeping every structure
  the session built.
- **`percentDone`** is the share of the version's passes the film holds, as a double from 0 to
  100, in the delegate's render stats.

Background: [ADR-0282](../adr/offline/0282-offline-a-hydra-render-pass-runs-a-session-on-its-own-thread.md)

## Render buffers

- **The beauty is written to each buffer bound to `color`**, after every pass, from the film. A
  buffer bound to any other AOV is left as it was allocated, and is converged at once. The
  delegate's default descriptor for `color` is four floats, cleared to zero, and it gives none for
  another AOV.
- **A float buffer holds the film's values with no view applied**: the beauty's red, green and
  blue in ACEScg, and its alpha, as many of them as the format has components. Float16 and
  Float32 are written.
- **An 8-bit buffer holds the beauty through the colour configuration's default display and
  view**, as a PNG output does, with its alpha scaled to 0 to 255. A buffer of any other format is
  left as it was allocated.
- **A buffer's first row is the picture's bottom row**, as Hydra's hosts read a buffer. The film's
  top left pixel is the buffer's top left.
- **No buffer is composited over the options' `background`.** The background is an output's, as
  [Output.md](Output.md#a-background) says, and a host composites a buffer itself.
- **`Map()` holds the buffer's lock until `Unmap()`.** The thread writes each buffer under the same
  lock, so a host never reads half a picture, and `Resolve()` does nothing.
- **A buffer the delegate destroys is no longer written.** `DestroyBprim()` waits for a write in
  progress, then removes the buffer from those the thread writes.

## Commands

- **`moya:write` writes the scene's outputs** once the version holds every sample, on the render's
  thread, through the writer a RIB render uses. Its argument `file` names the file the first
  output is written to in place of the scene's own, and `fallback` the file a scene with no output
  writes its beauty to. The pass has not converged until they are written. A render that already
  holds every sample writes them at once, so a host can write a frame whose scene did not change.
  A paused or stopped render writes them once it goes on.
- **`moya:describe` describes the scene** as `scene::describe()` writes it, into the render stats'
  `moya:scene`. The next `Execute()` frames the options, and then describes the scene in place of
  starting the render, so that the description holds the pass's framing. It fails once a pass has
  started the render, since the render's thread alone reads the scene from then on.
- **The render stats' `moya:failure`** says why the render failed, or else why an output
  `moya:write` asked for could not be written. A render that failed takes no edit and writes
  nothing, and its pass stays converged, so that a host stops waiting for it.

## Settings

- **Settings are compared by value**, as `HdRenderDelegate` compares them, so a setting given its
  value again changes nothing. The settings that changed take effect in the next `Update()`.
- **`moya:interactive`**, true unless a host turns it off, makes coarse pictures first after each
  edit, as [Interactive.md](Interactive.md#pictures-as-a-session-samples) says. Each coarse
  picture fills the colour of the 8-bit buffers, and leaves their alpha and the float buffers as
  they were. A host that renders a batch, where no one sees the first pictures, turns it off. The
  film's bytes are the same either way.

## moya.exe as a host

- **moya.exe renders a USD file as a Hydra host of the delegate.** It registers `hdMoya/` beside
  itself with Plug, and makes the delegate through `HdRendererPluginRegistry` with
  `moya:interactive` off. Its render index holds the stage's `UsdImagingSceneIndex` under an
  `HdsiSceneGlobalsSceneIndex`, and its one render pass binds no buffer.
- **It chooses the settings prim and the camera** and gives them to the delegate through the scene
  globals, as `activeRenderSettingsPrim` and `primaryCameraPrim`. The settings prim is the one
  `--settings` names, then the one the stage's `renderSettingsPrimPath` names, then the first
  under `/Render`. The camera is the one `--camera` names, then the settings prim's, then the
  stage's only camera. A stage with several cameras and none named fails with their paths.
- **It frames the settings prim's picture.** The display window is the resolution: `--width` and
  `--height`, then the settings prim's at the frame, then the options'. The data window holds the
  pixels whose centres the settings prim's `dataWindowNDC` holds, as UsdRender says, with NDC's y
  turned to fall from the top, and is cut to the display window. A data window that holds no
  pixel fails the render. The pixel aspect is the settings prim's `pixelAspectRatio`. The pass
  state's override window policy is the settings prim's `aspectRatioConformPolicy`, through
  `HdUtils::ToConformWindowPolicy()`. Under `adjustPixelAspectRatio`, the pixel aspect is the one
  that makes the frame the camera's aperture.
- **One delegate renders every frame.** For each, moya.exe moves the stage's time and the scene
  globals' `currentFrame` to the frame, syncs, asks for `moya:write`, and executes the pass until
  it converges. moya writes no file itself and reads no buffer back.

Background: [ADR-0283](../adr/offline/0283-offline-moyaexe-renders-a-usd-stage-through-the-delegate.md)

## Testing

- **The delegate's suite, `v3dtest_moya_hydra`, is a Hydra host.** It registers `hdMoya/` beside
  itself with Plug, and makes the delegate through `HdRendererPluginRegistry`. It drives a render
  index over an in-memory stage's scene index with a render pass, as an application with no
  `hdx` tasks does. It calls `ApplyPendingUpdates()` on the stage's scene index, `Sync()` on the
  pass, then `SyncAll()`, then `Execute()`, until the pass converges.
- **A described case renders nothing.** It syncs, asks for `moya:describe`, and executes the pass
  once. It compares the objects of the description with the ones it expects. The cases describe
  a perspective and an orthographic camera, depth of field and motion blur turned off, a settings
  prim, and a camera removed.
- **moya's command line cases render stages through moya.exe**, in `v3dtest_moya`. They render an
  empty stage, a stage that cannot be opened, and each choice of the settings prim and the camera.
  They render a range of frames, and the settings prim's framing. One case describes a USD camera
  and a RIB file of the same camera, and holds their `camera` objects' parameters to each other.
- **A case fills a buffer with a value no render writes** before it renders, so that what it reads
  back is what the render wrote.
