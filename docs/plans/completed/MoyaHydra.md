# Moya Hydra — A USD Pipeline Renders Through moya

Drafted 2026-12-04 against `8051f999`. This plan takes up section 12 of
[the moya rebuild roadmap](../../roadmap/MoyaRebuild.md). When it closes, OpenUSD's port builds
Hydra without OpenGL, and moya is a Hydra render delegate. The delegate translates a Hydra scene
into moya's retained scene through the builders the RIB client and the editor use. It renders a
stage's meshes, curves, points, instances, materials, lights, volumes and cameras, with motion
over the shutter. Its render settings, products and vars become moya's options, outputs and
channels. A host that edits the stage edits a running render, which takes each edit between two
passes as the editor's render does. A USD file renders from the command line with no OpenGL and
no Houdini. A stage and the RIB file that describes the same scene make the same moya scene, and
their pictures agree within a statistical tolerance.

The rebuild's decisions are ADR-0186 to ADR-0194, and the decisions of its plans are ADR-0195 to
ADR-0279, all accepted. This plan follows seven of them:

* [ADR-0188](../../adr/offline/0188-offline-a-retained-scene-interface-moya-owns.md): moya's public
  interface is a retained scene of its own, and a Hydra render delegate is one of its clients. The
  record names the cost this plan pays: the USD port built with Hydra and without OpenGL.
* [ADR-0264](../../adr/offline/0264-offline-each-client-walks-its-source-into-shared-builders.md):
  each client walks its own source, and writes every idea the clients share through moya's
  builders.
* [ADR-0200](../../adr/offline/0200-offline-scene-objects-are-nodes-of-declared-parameters.md),
  [ADR-0201](../../adr/offline/0201-offline-each-scene-object-keeps-its-own-sample-times.md) and
  [ADR-0203](../../adr/offline/0203-offline-scene-changes-are-versioned-and-committed.md): objects of
  declared kinds, each with its own sample times, changed in committed batches.
* [ADR-0230](../../adr/offline/0230-offline-channels-follow-usds-render-vars.md): a channel is what
  UsdRender's `RenderVar` names.
* [ADR-0253](../../adr/offline/0253-offline-a-render-is-a-session-that-takes-edits-between-passes.md):
  a render is a session that takes edits between passes.

The plan keeps the roadmap's item, with five changes:

* **Hydra without OpenGL loses more than Storm.** Without OpenGL, OpenUSD builds `hd`, `hdsi`,
  `hf`, `hio`, `hgi`, `cameraUtil`, `pxOsd` and `usdImaging`. It does not build `hdx`,
  `usdImagingGL`, `usdAppUtils`, `usdrecord` or `usdview`. No tool of OpenUSD's renders a file
  through a delegate in such a build, and `hdx`'s colour correction is not there. What builds is
  measured first. [Step 1](#step-1--openusds-imaging-without-opengl).
* **A command line that renders USD is part of the plan.** A pipeline renders a USD file on a farm
  with husk, which is Houdini's, or with usdrecord, which needs OpenGL. moya needs a way of its
  own, and the suites need one to test the delegate with. [Step 5](#step-5--the-record-a-usd-file-from-the-command-line).
* **Hydra is between two front ends.** OpenUSD 26.08 feeds every delegate through scene indices,
  and runs a Hydra 1.0 delegate through emulation. No production renderer ships a pure Hydra 2.0
  renderer, since OpenUSD has none to write. Which one moya's walk reads is a record of its own.
  [Step 3](#step-3--the-record-how-the-delegate-reads-hydra).
* **A delegate loads only in a host of the same OpenUSD.** The delegate is built against the
  tree's OpenUSD 26.08. Which other hosts it is built for is chosen in a record.
  [Step 2](#step-2--the-record-the-build-and-the-hosts).
* **A stage and a RIB file are held to each other.** The reference scenes are written in USD too,
  and each USD scene makes the scene its RIB file makes. The comparison keeps the third client in
  step with the first two. [Step 19](#step-19--usd-against-rib).

## What the survey found

The tree was read at `8051f999`. The facts about OpenUSD and other renderers were read from their
own sources on 2026-12-04, against OpenUSD's release branch at 26.08.

**The tree:**

* **OpenUSD 26.08 comes from an overlay port**, `ports/usd`, vcpkg's own with one patch added.
  The manifest's `usd` feature asks for it with no default features, so it is built without
  imaging. Only `v3dlib_interchange_usd` links it, as `usd`, `usdGeom` and `usdLux`.
* **The port's `imaging` feature asks for OpenGL**, and for OpenSubdiv with its OpenGL feature.
  It sets `PXR_BUILD_IMAGING`, `PXR_BUILD_USD_IMAGING` and `PXR_ENABLE_GL_SUPPORT` together.
  Its `vulkan` feature asks for OpenGL too. No feature builds Hydra alone.
* **The port builds without Python, OpenVDB, Ptex or OpenImageIO**, and with
  `PXR_PREFER_SAFETY_OVER_SPEED`. It installs the libraries as DLLs and the plugins as modules.
  A host finds them through `plugInfo.json` files beside the libraries, or through
  `PXR_PLUGINPATH_NAME`.
* **The Flatpak builds OpenUSD as a module** with `PXR_BUILD_IMAGING` and `PXR_BUILD_USD_IMAGING`
  off, and applies the port's patch by path.
* **The CI cache is full.** [CiWorkflows](../CiWorkflows.md) measured 9.86 GB of its 10 GB, and its
  step 4 is bringing it within its size. OpenUSD with imaging makes a larger archive in each job
  that builds it.
* **The scene is ready for a third client.** Its kinds already follow USD where USD names one.
  The lights are UsdLux's, with their parameters and defaults. A channel is a `RenderVar`, and a
  volume and its `openVDBAsset` fields are UsdVol's. A material is a network of `shader` and
  `connection` nodes, with MaterialX as a language. Primvars take USD's five interpolations.
* **The builders cover lights from terms, a lens, a picture, an output, a mesh and curves.** The
  RIB client and the editor's translator call them. The RIB client is about 1,600 lines, the
  editor's translator one source beside it.
* **The session takes edits from any thread** and applies them between passes, on the thread that
  runs the passes. It shows pictures through a display and its view, at 8 bits, and keeps the film
  in floats. It stops before a device's next block of work.
* **moya's materials read MaterialX documents**, with MaterialX's standard libraries copied
  beside moya. Those libraries include `UsdPreviewSurface`'s node definitions.
* **The editor imports USD through `v3dlib_interchange_usd`**, at the stage's start time, into
  its own document. That reader stays: the editor edits its own scene, and renders it through its
  own translator.
* **Blender 5.3 is installed here.** It has a Python API for a Hydra render engine, and ships an
  OpenUSD of its own.

**OpenUSD's Hydra, as of 2026-12-04:**

* **Scene indices are the front end.** UsdImaging's scene delegate is deprecated since 26.03. In
  26.08 the switch to the older path is gone, and `HdxTaskController` and other Hydra 1.0 classes
  are deprecated.
* **A Hydra 1.0 delegate runs through emulation.** A renderer plugin that does not make an
  `HdRenderer` of its own gets `HdRenderDelegateAdapterRenderer`, which feeds the delegate's
  render index from the terminal scene index through `HdSceneIndexAdapterSceneDelegate`.
* **A pure Hydra 2.0 renderer cannot be written yet.** `HdRenderer` has only
  `GetLegacyRenderControl()`. OpenUSD's guide says AOVs, tasks and render settings still need
  their API.
* **A 1.0 delegate can read the scene index too.** `HdRenderDelegate::SetTerminalSceneIndex()`
  gives it the terminal scene index to observe, and `Update()` is called before the prims sync.
  `HdsiPrimManagingSceneIndexObserver` turns a scene index's added, dirtied and removed prims into
  objects a factory makes. `HdsiPrimTypeNoticeBatchingSceneIndex` holds notices back and replays
  them in an order by prim type.
* **A delegate's own filters are scene index plugins** listed in its `plugInfo.json` with
  `loadWithRenderer`, in an order by insertion phase. `hdsi` has filters for light linking, for
  implicit surfaces as meshes, for material render contexts and for material bindings.
* **The render settings prim is a Bprim**, `HdRenderSettings`, synced before the other prims. It
  gives its products and their vars, the camera, the sampling interval over the shutter, the
  frame, the purposes included, and the rendering colour space. Since 26.08 its settings may vary
  over time.
* **A render pass is given AOV bindings**, each a name, a render buffer, a clear value and
  settings, and a framing of a display window and a data window. A buffer is the size of the data
  window, not of the resolution.
* **A delegate may pause, resume, stop and restart.** `IsConverged()` on a render pass says
  whether its buffers hold the finished picture.
* **The prims sync in parallel.** Rprims sync under `WorkParallelForN`. Sprims sync in parallel
  only for the types a delegate allows. `SyncAll` is not re-entrant.
* **Transforms are doubles.** Units and up axis reach a delegate through the stage, not through
  Hydra's prims.
* **Picking needs `hdx`.** The ids `primId`, `instanceId` and `elementId` are AOVs a delegate
  may fill. Hydra's picking task, which reads them, is `hdx`'s.

**How other renderers do it:**

* **Cycles** is a Hydra 1.0 delegate: meshes, curves, points and volumes as Rprims, the camera,
  materials and lights as Sprims, render buffers and OpenVDB fields as Bprims. Its render pass
  sizes buffers to the data window, restarts its session when the scene or its settings changed,
  and is converged when every buffer is. It pauses and resumes, and takes its scene lock in
  `CommitResources()`. Its standalone reader renders a USD file with no OpenGL: a
  `UsdImagingStageSceneIndex` through OpenUSD's filters into an `HdMergingSceneIndex`, inserted
  into a render index whose `SyncAll` it runs.
* **Arnold** is a Hydra 1.0 delegate with thirteen scene index plugins of its own, among them
  light linking, mesh lights and implicit surfaces. Its render settings are a Bprim. It pauses,
  resumes, stops and restarts. Its test suite runs a group of its cases through the delegate,
  each case a `test.usda` and a reference image.
* **hdPrman** is both. A conversion scene index turns some prim types into Riley's. Its delegate
  observes those through the observer and the batching scene index. It syncs every other prim,
  meshes among them, as a 1.0 delegate. Its observer for every prim
  type is off by default, as an unfinished Hydra 2.0 delegate. Riley is RenderMan's retained
  scene interface, as moya's scene is moya's.
* **hdEmbree**, OpenUSD's example delegate, is a 1.0 delegate tested through
  `HdUnitTestDelegate` and an image written by Hio.
* **husk**, Houdini's command line, drives any delegate through render settings and render pass
  prims. It sends every setting when the delegate is made, if its plugin takes them, and one at a
  time otherwise, unchanged values included.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| 0280 | How Hydra is built, where the delegate lives, and which hosts it is built for | [2](#step-2--the-record-the-build-and-the-hosts) |
| 0281 | How the delegate reads Hydra: Rprims, the scene index, or both | [3](#step-3--the-record-how-the-delegate-reads-hydra) |
| 0282 | How Hydra's render pass drives a session, and what its buffers hold | [4](#step-4--the-record-a-render-pass-and-a-session) |
| 0283 | How a USD file renders from the command line | [5](#step-5--the-record-a-usd-file-from-the-command-line) |

Each record step researches how production renderers make the choice, and the owner chooses
among the options before the record is drafted. A record that a later step shows is not needed is
listed as a number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--openusds-imaging-without-opengl) | OpenUSD's imaging without OpenGL | this plan | — | done |
| [2](#step-2--the-record-the-build-and-the-hosts) | The record: the build and the hosts | `docs/adr` | **0280** | done |
| [3](#step-3--the-record-how-the-delegate-reads-hydra) | The record: how the delegate reads Hydra | `docs/adr` | **0281** | done |
| [4](#step-4--the-record-a-render-pass-and-a-session) | The record: a render pass and a session | `docs/adr` | **0282** | done |
| [5](#step-5--the-record-a-usd-file-from-the-command-line) | The record: a USD file from the command line | `docs/adr` | **0283** | done |
| [6](#step-6--the-port-builds-hydra-without-opengl) | The port builds Hydra without OpenGL | `ports/usd`, `vcpkg.json` | 0280 | done |
| [7](#step-7--the-delegate-renders-an-empty-stage) | The delegate renders an empty stage | `moya/hydra` | 0280, 0281, 0282 | done |
| [8](#step-8--a-usd-file-from-the-command-line) | A USD file from the command line | `moya/` | 0283 | done |
| [9](#step-9--cameras-framing-and-render-settings) | Cameras, framing and render settings | `moya/hydra` | 0230 | done |
| [10](#step-10--meshes-subdivision-and-primvars) | Meshes, subdivision and primvars | `moya/hydra` | 0264 | done |
| [11](#step-11--curves-points-and-implicit-surfaces) | Curves, points and implicit surfaces | `moya/hydra` | 0264 | done |
| [12](#step-12--instancing) | Instancing | `moya/hydra` | 0188 | done |
| [13](#step-13--materials) | Materials | `moya/hydra` | 0202 | done |
| [14](#step-14--lights-and-linking) | Lights and linking | `moya/hydra` | 0264 | done |
| [15](#step-15--volumes) | Volumes | `moya/hydra` | 0242 | done |
| [16](#step-16--motion-over-the-shutter) | Motion over the shutter | `moya/hydra` | 0201 | done |
| [17](#step-17--products-vars-and-channels) | Products, vars and channels | `moya/hydra` | 0230 | done |
| [18](#step-18--edits-while-rendering-and-the-device) | Edits while rendering, and the device | `moya/hydra` | 0253, 0282 | done |
| [19](#step-19--usd-against-rib) | USD against RIB | `moya/tests` | 0194 | done |
| [20](#step-20--ci-the-flatpak-and-the-install) | CI, the Flatpak and the install | `.github/workflows`, `flatpak/`, `cmake/` | 0280 | done |
| [21](#step-21--blender) | Blender | `moya/hydra`, `cmake/` | 0280 | done |
| [22](#step-22--speed) | Speed | `moya/bench` | — | done |
| [23](#step-23--the-documents) | The documents | `docs` | — | done |

## What blocks what

```
1 Imaging without GL ──> 2 ADR build ──> 6 Port ──> 7 Empty stage ──> 8 Command line
                         3 ADR reading ───────────────┤                      │
                         4 ADR pass ──────────────────┘                      │
                         5 ADR command line ─────────────────────────────────┘
8 ──> 9 Cameras, settings ──> 10 Meshes ──> 11 Curves, points ──> 12 Instancing
                                    │
                                    ├──> 13 Materials ──> 14 Lights ──> 15 Volumes
                                    └──> 16 Motion (after 12)
9 ──> 17 Products, vars, channels
(9 to 17) ──> 18 Edits, device ──> 19 USD against RIB ──> 22 Speed ──> 23 Documents
6 ──> 20 CI, Flatpak, install
18 ──> 21 Blender (after 20)
```

Step 1 comes first, because what OpenUSD builds without OpenGL bounds every record. Steps 3 to 5
need only the survey and step 1, and can run beside step 2. Step 6 needs the build record. Step 7
needs every record but the command line's, and step 8 gives the later steps a way to render a
file. Step 9 gives every later picture its camera and its size. Steps 10 to 17 each add what the
delegate reads, and each can land once step 9 has. The diagram shows the exceptions: materials
and lights need a mesh to light, and motion needs instancing. Step 18 checks every kind against
edits, and step 19 holds the whole delegate to the RIB client. Step 21 builds the delegate for
Blender once it reads every kind and CI builds it, step 22 measures, and step 23 checks that the
documents read as a whole. Step 20 can start once the port builds. Each step updates its own
section of the reference documents as it lands.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. The verify preset builds on each step.
* **A build without the delegate is unchanged.** A consumer of the api that does not build moya
  installs OpenUSD as it does now, with no imaging. The tree configures, builds and tests on
  Windows and on Linux.
* **No picture changes.** Every committed reference render in `moya/tests/data/` gives the same
  bytes after every step, and the editor's render of a scene gives the bytes it gave.
* **The suites.** The offline suite, moya's suite, the delegate's suite, the interchange suite
  and the editor's suite pass. Each step with code adds cases, and `failsfirst.ts` is run on the
  change to show that each new case fails without it.
* **A stage is held to its scene.** A case renders nothing to check what the delegate read: it
  compares the scene the delegate made with a committed description, as `scene::describe()` writes
  it, so a case names the parameters it expects.
* **A USD scene and its RIB file agree.** Where a step reads an idea RIB names too, a case reads
  both files and compares the two scenes' descriptions. A difference is either fixed or written
  into the case with the reason.
* **The delegate runs where OpenUSD runs it.** Its cases load it through Plug, as a host does,
  not by linking its classes into the suite.

---

### Step 1 — OpenUSD's imaging without OpenGL

The facts the records rest on, measured and written into this step.

* **What builds.** Build OpenUSD 26.08 from the port with `PXR_BUILD_IMAGING` and
  `PXR_BUILD_USD_IMAGING` on, and `PXR_ENABLE_GL_SUPPORT`, Vulkan and Metal off. List the
  libraries and plugins it installs, and those it skips. Say whether OpenSubdiv needs a feature
  beyond the one moya builds it with, and whether `pxOsd` and `hdsi` build against it.
* **What it costs.** The time of a cold install, Debug and Release, beside today's. The size of
  the installed tree and of vcpkg's archive, beside today's.
* **A delegate loads.** A small renderer plugin, built against that install under MSVC at `/W4
  /WX`, is found by `HdRendererPluginRegistry` through its `plugInfo.json`, and made.
* **A stage reaches it with no OpenGL.** A `UsdImagingStageSceneIndex` of a small stage, through
  OpenUSD's filters, into a render index made with that delegate, runs `SyncAll` and a render
  pass, as Cycles' reader does. Record the prims the delegate is given, and in what order.
* **The scene index path.** The same delegate observes the terminal scene index through
  `SetTerminalSceneIndex()`, and records the notices `Update()` sees for the same stage, and for
  an edit to one attribute of it.
* **Other hosts.** Read the OpenUSD version of Blender 5.3 and of a current Houdini, and say
  whether a delegate built here could load in either. Say what a host of another version would
  need: a build of the delegate against that host's OpenUSD, as Houdini's HDK builds one.
* **Linux.** The same build under Clang 20 in the portable image, as the Linux jobs build.

**Recorded** here, as findings the records of steps 2 to 5 cite. If Hydra does not build without
OpenGL, this step says what it needs, and the plan stops for the owner.

**Found, on 2026-12-04**, with Visual Studio 18, MSVC 14.52 (cl 19.52.37029), vcpkg's CMake 4.4.4
and 16 cores. The probe port, the test delegate, its driver and its stage are not kept in the
tree.

**What builds:**

* **Hydra builds without OpenGL from a change to the port alone.** The `imaging` feature asks for
  OpenSubdiv with no features, and no longer for `opengl`. The portfile sets
  `PXR_ENABLE_GL_SUPPORT` and `PXR_ENABLE_METAL_SUPPORT` off. No patch to OpenUSD's source is
  needed.
* **OpenUSD switches its whole GPU half off as one.** It sets `PXR_BUILD_GPU_SUPPORT` on only when
  OpenGL, Metal or Vulkan is on. With all three off it skips `hdSt`, `hdStorm`, `hdx`,
  `hgiInterop`, `hgiVulkan`, `hgiMetal`, `usdAppUtils`, `usdImagingGL` and usdrecord. With OpenGL
  off it skips `garch`, `glf` and `hgiGL`. `usdviewq` needs Python.
* **It adds 16 libraries** to the 47 the port installs now: `cameraUtil`, `geomUtil`, `hd`,
  `hdGp`, `hdar`, `hdsi`, `hf`, `hgi`, `hio`, `pxOsd`, `usdImaging`, and the imaging libraries of
  `usdExec`, `usdIr`, `usdProc`, `usdSkel` and `usdVol`. `hgi` builds as an interface with no
  back end.
* **It adds three plugins** beside `usdShaders`: `hioOpenEXR`, `hioAvif` and `sdrGlslfx`.
  `hioOpenEXR` compiles OpenEXRCore 3.2.0 into itself with every symbol static, so it does not
  clash with the OpenEXR that moya links.
* **`pxOsd` and `hdsi` build against OpenSubdiv as moya builds it**, with no features.

**What it costs:**

* **A cold build of the usd port takes 33 minutes with Hydra and 15 without**, Debug and Release
  together, with its dependencies already built.
* **vcpkg's archive is 495 MB with Hydra and 335 MB without.** The installed files of the port
  are 3.16 GB and 2.17 GB, Debug and Release with their PDBs.
* **The build trees are large.** The tree of a Debug and Release build with Hydra, and part of a
  second without it, filled the 36 GB the disk had free. A local build that measures both passes
  vcpkg `--clean-after-build`.

**A delegate loads, and a stage reaches it with no OpenGL:**

* **A small renderer plugin builds at `/W4 /WX`**, with OpenUSD's headers as external headers at
  `/external:W0`. `PlugRegistry::RegisterPlugins()` given its `plugInfo.json` registers it, and
  `HdRendererPluginRegistry` lists it, makes its delegate, and gives the delegate the
  `displayName` from `plugInfo.json`.
* **The stage reaches it as Cycles' reader feeds Cycles.** A `UsdImagingSceneIndex`, given the
  stage and a time, is inserted into the render index that `HdRenderIndex::New()` makes for the
  delegate. `UsdImagingCreateSceneIndices()` is deprecated in 26.08, and `UsdImagingSceneIndex`
  replaces it. `SyncAll` runs, and a render pass made by the delegate executes with one AOV
  binding, a framing and the stage's camera.
* **The prims are made when the scene index is inserted**, on the caller's thread, in the scene
  index's order of addition. The instancers come first, then the rest by path. The delegate is
  given `mesh`, `basisCurves`, `points` and `volume`, and `sphere` and `cube` as Rprims, since it
  claims those types. It is given `camera`, `material`, `sphereLight` and `domeLight` as Sprims,
  and `renderSettings` and `openvdbAsset` as Bprims.
* **Some prims never become Hydra 1.0 prims.** A mesh with `MeshLightAPI` arrives as a mesh
  alone, with no `meshLight` Sprim, since no filter of OpenUSD's turns it into one for a delegate
  other than Storm. Render products and render vars are prims of the scene index only. A 1.0
  delegate reads them through its `renderSettings` Bprim.
* **Instancing arrives as instancers.** A native instance's prototype is copied under
  `/UsdNiPropagatedPrototypes/`, with an instancer of its own, and the copy's path holds a hash of
  the instance's inherited primvars and up axis. A point instancer's prototype is a prim under the
  prototype's path named `ForInstancer<hash>`.
* **`SyncAll` calls `Update()` first.** It then syncs the Bprims, the render settings first, and
  the Sprims on the caller's thread, and then the Rprims in parallel on TBB's workers. Each
  Rprim syncs its instancer and the instancer's parents.
* **Rprims sync only for a collection that a render pass has enqueued** through
  `HdRenderPass::Sync()` since the last `SyncAll`. A `SyncAll` with no tasks and no pass synced no
  Rprims. A host that has no hdx tasks calls `Sync()` on its pass before each `SyncAll`.
* **A camera's apertures and focal length arrive in tenths of the stage's unit**: a focal length
  of 35 and a horizontal aperture of 36 arrive as 3.5 and 3.6, as the interchange reader reads
  them.
* **Primvars arrive with their interpolation.** A mesh's `st` and `points` arrive as vertex
  primvars. The scene index also holds empty `velocities`, `accelerations` and `normals`, which
  the adapter leaves out.
* **The up axis reaches every prim.** usdImaging puts a `usdUpAxis` data source on the root prim
  and flattens it onto every prim below. Nothing in usdImaging carries `metersPerUnit`, so a
  delegate reads the stage's units from the stage or not at all.

**The scene index path:**

* **`SetTerminalSceneIndex()` is called inside `HdRenderIndex::New()`**, before any scene index is
  inserted. The scene index it is given is the render index's post-merging notice batching scene
  index, which a delegate's own scene index plugins follow.
* **The observer sees every prim added when the stage is inserted**, before `Update()`. That
  includes the prims with no type, the render products and the render vars.
* **An edit to one point gives one notice, and one dirty prim.** `PrimsDirtied` names the mesh
  with the locator `primvars/points`. The next `SyncAll` syncs that mesh alone, with
  `DirtyPoints` and `Varying` (`0x22`).
* **A change of time dirties only what varies.** `SetTime()` gives `PrimsDirtied` with
  `primvars/points/primvarValue` for the mesh whose points have time samples, and nothing for the
  rest.
* **Removing the scene index gives one `PrimsRemoved`, of `/`**, and the render index destroys
  every Rprim.

**Other hosts:**

* **Blender 5.3.0 ships OpenUSD 26.08, and still cannot load a delegate built here.** Its OpenUSD
  is one library, `usd_ms.dll`, in the namespace `pxrBlender_v26_08`. The tree's is a library for
  each module, in `pxrInternal_v0_26_8`. A delegate for Blender is built against Blender's
  OpenUSD: its headers, its namespace and its one library.
* **Houdini 22.0 ships OpenUSD 26.05**, by one secondary source that SideFX's notes have not
  confirmed. A delegate for it is built with the HDK against that version.
* **OpenUSD 26.11 is released**, with 26.11.1 its latest patch, so 26.08 is no longer OpenUSD's
  current release.

**Linux:**

* **The same port builds under Clang 20** in the portable image, with the `x64-linux` triplet,
  and installs the same 63 libraries. The usd port took 1.1 hours, Debug and Release, in Docker
  on this machine with its build tree on a Windows directory. That figure has no baseline beside
  it, and is not a measure of a CI runner.

### Step 2 — The record: the build and the hosts

**The question.** How OpenUSD's imaging is built, where the delegate's code lives and how it is
built, and which hosts it is built for.

**The options for the port:**

* **The `imaging` feature changed** to build Hydra without OpenGL, with a feature of its own for
  OpenGL that nothing here asks for.
* **A new feature, `hydra`,** beside an unchanged `imaging`.
* **Imaging always on** in the `usd` feature, so every build that has OpenUSD has Hydra, the
  editor's reader included.

**The options for the hosts:**

* **The tree's OpenUSD alone.** The delegate loads in moya's own command line, the suites, and
  any host built against the same OpenUSD.
* **The tree's OpenUSD, and a host's SDK** for each host named: Houdini's HDK, or Blender's
  OpenUSD through its Hydra render engine API. Each is a build of the delegate against that host's
  headers and libraries, with its own version of OpenUSD.

**The record also settles:**

* Where the delegate's source lives: a directory of moya's, such as `moya/hydra`, beside
  `libmoya`, since every client of moya is built in this tree.
* What the plugin is named, `hdMoya` as OpenUSD's own are, and that it is a module loaded by Plug,
  linking `v3dlib_moya`.
* Which manifest feature asks for it, and whether a build of moya without it is supported.
* Whether the delegate needs anything of `hdx` at all, given that OpenGL is off.

**Decided, on 2026-12-05**, in
[ADR-0280](../../adr/offline/0280-offline-the-hydra-delegate-is-built-for-the-tree-and-blender.md):

* **The port builds no OpenGL.** `imaging` builds Hydra without OpenGL, as step 1 measured, and
  no feature is added for OpenGL, since nothing in the tree needs it. The port's `vulkan`
  feature builds Storm's Vulkan back end, which needs OpenGL too, and it is deleted from the
  overlay with its hunk of `003-fix-dep.patch` and its removal of `vk_mem_alloc`.
* **The delegate is built with every build of moya.** The manifest's `moya` feature asks for
  `usd[imaging]`, and no option turns the delegate off, since its suite holds USD to RIB. The HIP
  and CUDA jobs build OpenUSD with Hydra too.
* **It lives in `moya/hydra`, as the module `hdMoya`**, loaded by Plug and linking
  `v3dlib_moya`. It needs nothing of `hdx`: a host that has `hdx` brings its own.
* **It is built for the tree's OpenUSD and for Blender's.** Houdini was left out because a build
  needs a Houdini install, and can be added as another build of the same source.
* **Blender 5.3 loads a delegate through a Python add-on**, checked here. A subclass of
  `bpy.types.HydraRenderEngine` names the plugin in `bl_delegate_id`. Blender's own `pxr` module,
  OpenUSD 26.08, has `Plug.Registry().RegisterPlugins()`, through which the add-on registers the
  plugin's directory. The add-on is the second kind of Python the tree allows, beside the Blender
  fixture generators.
* **Blender's install has no OpenUSD headers or import library**, only `usd_ms.dll`. A build for
  Blender takes them from Blender's prebuilt libraries. [Step 21](#step-21--blender).

### Step 3 — The record: how the delegate reads Hydra

**The question.** Whether the delegate's walk is Hydra 1.0's prims, the terminal scene index
observed, or both by prim type, and which of OpenUSD's filters run before it.

**The options:**

* **A Hydra 1.0 delegate**: Rprims, Sprims and Bprims, synced through emulation from the scene
  index, as Cycles and Arnold are. The dirty bits say what changed, and the delegate sets only
  what moved.
* **A scene index observer for every prim type**, through `SetTerminalSceneIndex()` and
  `Update()`, with the delegate's prim maps empty. The notices say what changed, and a data source
  is read as the scene index gives it. moya's scene is a retained scene, as Riley is, and this is
  the path hdPrman is taking.
* **Both**: an observer for the prim types it handles, and 1.0 prims for the rest, as hdPrman is
  today.

**The record also settles:**

* Which filters run, from OpenUSD's and the delegate's own: light linking into categories,
  implicit surfaces as meshes or as moya's quadrics, material bindings, and the material render
  contexts the delegate takes.
* How the walk keeps a prim's objects by its path, so an edit finds them, and how a prim's name
  becomes an object's name, as the editor's translator keeps them by name.
* How a sync from several threads reaches the scene. The scene takes edits from any thread. The
  record names the prim types that sync in parallel.
* Which of the builders the walk calls, and whether an idea USD names needs a new builder, as a
  `UsdLux` light given by its own parameters needs none.

**Researched, on 2026-12-05**, from the sources of OpenUSD 26.08 and 26.11.1, Blender 5.3,
arnold-usd and hdPrman:

* **No shipping delegate observes every prim type.** hdPrman's observer is behind
  `HD_PRMAN_EXPERIMENTAL_RILEY_SCENE_INDEX_OBSERVER`, off by default, and converts only spheres;
  its globals scene index is always on. Arnold is a Hydra 1.0 delegate. Cycles moved in May 2026
  to Hydra 1.0 prims that read their data from the terminal scene index through schemas.
* **Both hosts give a delegate a scene index.** Blender 5.2 and later insert a scene index of
  Blender's scene, or one of a stage exported from it, and make `HdxRenderTask`s of their own
  with no task controller. Houdini 21 made Hydra 2 its standard for delegates. In 26.08 the render
  index always builds its emulation, so prims a scene delegate inserts reach the terminal scene
  index too.
* **Hydra 1.0 has no date to end.** 26.08 deprecated `HdxTaskController` and removed the switch
  for emulation. `HdRenderer` is still a stub in 26.11, and 26.11 begins to give a delegate its
  render settings in band.
* **OpenUSD's observer helper is single-threaded**, and its guide says its threading will take
  arguments later. 26.08 lets a Hydra 1.0 delegate sync chosen Sprim types in parallel.
* **The filters production delegates register.** hdPrman and Arnold register
  `HdsiLightLinkingSceneIndex`, `HdsiImplicitSurfaceSceneIndex` and
  `HdSiExtComputationPrimvarPruningSceneIndex`, a mesh light scene index of their own, and
  dependency forwarding. hdPrman keeps a sphere native and makes cones and cylinders by an axis,
  and Arnold tessellates every implicit surface. Neither registers OpenUSD's material binding or
  render context filters. Cycles registers none.
* **Threads.** Cycles syncs under one scene lock. Arnold writes its nodes in parallel and locks
  its shared maps. hdPrman stops the render, then calls Riley from many threads at once.

**Decided, on 2026-12-05**, in
[ADR-0281](../../adr/offline/0281-offline-the-hydra-delegate-observes-the-scene-index.md):

* **The delegate observes the terminal scene index for every scene prim type**, and makes no
  Rprims, Sprims or Bprims. Its notices are gathered as they come, and `Update()` turns them into
  moya's edits and one commit. Hydra 1.0 remains for the render pass, the render buffers and the
  renderer's settings.
* **The observer is the delegate's own**, not `HdsiPrimManagingSceneIndexObserver`, so that its
  threads are moya's choice. `Update()` makes its edits in tiers, each tier in parallel, since the
  scene takes edits from any thread. Shaders, materials and volume fields come first, then
  geometry and groups. Instances, lights and cameras follow, and the options, outputs and
  channels come last. A
  handle therefore names an object made in an earlier tier.
* **The filters.** OpenUSD's `HdsiLightLinkingSceneIndex` gives each light its categories, and
  the walk turns them into the light's `instances` and `shadowInstances`.
  `HdsiImplicitSurfaceSceneIndex` turns cubes, capsules and planes into meshes, and leaves
  spheres, cones, cylinders and disks as moya's quadrics.
  `HdSiExtComputationPrimvarPruningSceneIndex` gives computed primvars as values. The walk
  reads material bindings by the purposes the settings name, the render contexts it takes, and
  a mesh's light schema itself, so no filter resolves them.
* **An object's name is its prim's path.** Names are unique within a kind, so a prim's geometry
  and its instance share the path. An object a prim makes beside those, such as a node of a
  material's network, is named by the prim's path and its own below it. The walk keeps each
  prim's handles by its path, so a notice finds them.
* **The builders.** A camera is made through `Lens`, the settings through `Picture`, a product
  through `Output`, a mesh through `Mesh` and basis curves through `Curves`. A UsdLux light sets
  its own parameters, which are moya's. No new builder is needed: an indexed primvar is flattened
  in the walk, as RIB has none.

### Step 4 — The record: a render pass and a session

**The question.** How Hydra's render pass, render buffers and render controls drive one
`integrate::Session`, on which thread, and what a buffer holds.

**The options for the thread:**

* **The session's passes on a thread of the delegate's**, as the editor's delegate runs them. A
  render pass's `Execute()` commits the edits and returns, and the buffers fill as pictures come.
* **One pass for each `Execute()`**, on the caller's thread, so the host paces the render.

**The record also settles:**

* What a render buffer holds: the film's floats, a picture through a display, or either as its
  format asks. Hydra's colour correction is `hdx`'s, so a host shown a float buffer applies its
  own view.
* How a buffer the size of the data window maps to the options' resolution and crop.
* When the pass is converged: when the session gives false, every pixel stopped or every sample
  taken.
* Which of pause, resume, stop and restart the delegate supports, and how each maps to the
  session's stop, `resume()` and a new version.
* How settings that arrive one at a time, unchanged ones among them, become one edit, and when a
  setting starts a new session rather than a new version, as the device does.

**Researched, on 2026-12-05**, from the sources of OpenUSD 26.08 and 26.11.1, hdEmbree, Cycles,
arnold-usd, hdPrman and Blender's main branch, and SideFX's HDK pages for husk, whose source is
closed:

* **Every interactive delegate renders on threads of its own.** `Execute()` starts or continues
  the render and returns at once, and the host calls it again until `IsConverged()`. hdEmbree and
  hdPrman use `HdRenderThread`, Cycles its session's thread and Arnold its own. hdPrman's batch
  mode alone renders the whole image inside one `Execute()`, on the caller's thread.
* **The hosts poll.** usdrecord sleeps 10 to 100 ms between calls. Blender's final render calls
  `Execute()` in a loop with no sleep, and checks for a cancel between calls, so an `Execute()`
  that renders the whole image cannot be cancelled there. Its viewport calls it once a redraw.
* **Each delegate keeps its own scene version**, bumped by a sync, and restarts when it, the
  settings' version, the camera, the framing or the AOV bindings change. None reads the change
  tracker's version.
* **The buffers hold linear values.** Each delegate writes UNorm8, SNorm8, Float16, Float32 and
  Int32, converting from floats with no view. Blender takes only Float32 and Float16, and applies
  its own view. OpenUSD's hosts apply theirs in `hdx`'s colour correction. Arnold alone applies a
  colour manager of its own, through OCIO.
* **Where the copy happens differs.** Cycles and Arnold write tiles into the buffers from the
  render's threads under a lock, and Arnold's `Map()` holds that lock until `Unmap()`. hdPrman
  copies its framebuffer into the buffers at the end of each `Execute()`. hdEmbree accumulates
  sums and divides them in `Resolve()`, which hdx calls and Blender never does.
* **A buffer is the size of the data window.** husk makes the display window from its crop and
  the data window from its overscan, and passes the resolution unchanged. Arnold makes the display
  window its resolution and the data window its region. Blender gives no framing, only a
  viewport, so a delegate renders the viewport whole when it has none.
* **Converged means the render ended**: every sample taken, the time limit reached, or adaptive
  sampling done. Arnold reports not converged while Hydra has changes pending.
* **The controls.** hdEmbree and Cycles pause and resume, between samples. Arnold also stops,
  until `Restart()` renders again. hdPrman's pause stops the render, and its resume starts it
  again from nothing.
* **Settings.** `HdRenderDelegate::SetRenderSetting` bumps the settings' version only for a new
  key or a changed value. Cycles and Arnold override it and restart on every call. Blender makes
  the delegate with no settings and sends every setting again on each update. husk gives the
  first settings to `CreateRenderDelegate()` in one map, and the HDK tells a delegate to act only
  on values that changed. In 26.11 a render settings prim that opts in has its values sent through
  `SetRenderSetting`, unchanged ones among them, and `SetRenderSetting` is deprecated in favour of
  the prim.
* **Batch and interactive.** Arnold and hdPrman render a batch differently, when husk names
  itself or a setting asks: no progressive passes, and edits taken only between renders. Cycles
  and hdEmbree make no distinction. Blender does not tell a delegate which it is.
* **Stats.** husk and Blender read `percentDone`, and Blender reads it as a double. Cycles gives
  an int and Arnold a float, which Blender reads wrongly.

**Decided, on 2026-12-05**, in
[ADR-0282](../../adr/offline/0282-offline-a-hydra-render-pass-runs-a-session-on-its-own-thread.md):

* **The session's passes run on a thread of the delegate's.** `Execute()` commits what `Update()`
  gathered and returns at once. A host's cancel or edit drops the pass in progress, as an edit
  drops one in the editor.
* **A float or integer buffer holds the film's values with no view applied.** An 8-bit buffer
  holds the beauty through the colour configuration's default display and view, as a PNG output
  does. The render's thread writes each buffer under a lock that `Map()` holds until `Unmap()`, so
  `Resolve()` has nothing to do.
* **A batch and an interactive render take one path.** The setting `moya:interactive`, on by
  default, chooses whether coarse first pictures and denoised previews are made. husk, which names
  itself in the settings, and moya's command line turn it off. The film's bytes are the same
  either way.
* **A buffer is the size of the data window.** The display window gives the options' resolution,
  and the data window gives their crop. A host that gives no framing, as Blender does, renders the
  viewport whole.
* **The pass is converged when `advance()` gives false**: every sample taken, every pixel
  stopped, or the render stopped.
* **The delegate pauses, resumes, stops and restarts.** Pause is the checkpoints' stop, and resume
  is `resume()`. Stop ends the version until a restart, and a restart starts the film again,
  keeping every structure the session built.
* **Settings are compared by value**, as `HdRenderDelegate` compares them, so an unchanged
  setting commits nothing. The settings that changed become one edit in `Update()`. A change of
  device ends the session, and a new one starts from nothing on that device, as the editor's does.
* **`percentDone` is a double**, as Blender reads it.

### Step 5 — The record: a USD file from the command line

**The question.** How a USD file renders to files with no OpenGL and no Houdini, for a farm and
for the suites.

**The options:**

* **moya.exe reads a stage.** `moya --file shot.usd` makes the stage's scene index and renders it
  through the delegate, as Cycles' reader does, writing the render products the settings prim
  names. One executable renders RIB and USD.
* **A second executable** for USD, so moya.exe links nothing of OpenUSD's.
* **usdrecord**, which needs OpenGL and Python, neither of which the port builds.
* **A harness in the suites alone**, and husk for a pipeline that has Houdini.

**The record also settles:**

* How a frame, a frame range, a settings prim and a camera are named on the command line, beside
  RIB's.
* Whether the command line passes the stage through the delegate, or a shorter path of its own,
  and that the delegate is what both test.
* What a stage with no render settings renders: the camera the stage names, and a default
  output.

**Researched, on 2026-12-05**, from the sources of OpenUSD 26.08 and 26.11.1, Cycles and
arnold-usd, from OpenUSD's `testHdPrman`, and from SideFX's and Maxon's pages for husk and
Redshift's command line:

* **OpenUSD has no command line that renders without a GPU back end.** usdrecord and
  `usdAppUtils` skip themselves when `PXR_BUILD_GPU_SUPPORT` is off, and run through
  `UsdImagingGLEngine` and `hdx` even with `--disableGpu`. 26.11 adds none.
* **Every renderer that renders USD from the command line ships its own program.** Cycles'
  standalone program reads `.xml` and USD. For USD it feeds the stage's scene index into its own
  delegate and writes the beauty through OpenImageIO. kick reads `.ass` and USD through a scene
  format plugin, whose reader has driven Arnold's delegate through Hydra by default since
  arnold-usd 7.4.1, with the direct translator kept as a fallback. husk and Redshift's
  `redshiftUsdCmdLine` read USD alone through Hydra. RenderMan renders USD through husk, and
  `prman` reads RIB alone.
* **Flags.** husk and Redshift take `-f`, `-n` and `-i` for the first frame, the count and the
  step, `-s/--settings` for the settings prim, `-c/--camera`, `-r/--res` and `-o`. husk keeps
  one delegate across a range of frames and gives it only what changed.
* **The settings prim**, wherever a tool documents it, is the one named on the command line, then
  the stage's `renderSettingsPrimPath`, then one under `/Render`. With none, husk uses default
  settings and a raster product it does not save, and `testHdPrman` defines a settings prim, a
  camera and a product of its own.
* **The camera** is the one named, then the settings prim's, then the stage's only camera. husk
  fails when the stage has several, and Arnold and Cycles take the first. usdrecord makes a
  camera that frames the stage.
* **Who writes the files differs.** husk writes the raster products itself and lets a delegate
  write kinds of its own, such as deep images. Cycles' program writes the beauty. Arnold writes
  every product through its drivers, and hdPrman through Riley's displays.

**Decided, on 2026-12-05**, in
[ADR-0283](../../adr/offline/0283-offline-moyaexe-renders-a-usd-stage-through-the-delegate.md):

* **moya.exe renders a USD file through the delegate.** It loads hdMoya through Plug, inserts
  the stage's scene index into a render index made with it, and drives a render pass as a host
  does. RIB and USD share one executable, its device, checkpoint and denoising options, `--scene`
  and `--hits`.
* **moya writes the render products**, as the `output` objects the delegate makes of them, through
  the writer a RIB render uses. The command line reads no buffer back.
* **The settings prim** is the one `--settings` names, then the stage's
  `renderSettingsPrimPath`, then the first under `/Render`. With none, the options' defaults
  render to moya.exe's usual output file.
* **The camera** is the one `--camera` names, then the settings prim's, then the stage's only
  camera. A stage with several cameras and none named fails with their paths in the reason.
* **Frames** are named by a first frame, a count and a step, as husk names them, with the stage's
  start time the default. One delegate renders the whole range, and the stage's time moves
  between frames.

### Step 6 — The port builds Hydra without OpenGL

* **The port builds Hydra as the record says.** `imaging` asks for OpenSubdiv with no features
  and not for `opengl`, the portfile turns GL and Metal off, and the `vulkan` feature goes. The
  manifest's `moya` feature asks for `usd[imaging]`, and `cmake/v3dDependencies.cmake` finds
  `hd`, `hdsi` and `usdImaging` when moya is built.
* **Dependencies.md says so**: the `usd` row, and the overlay port's section, which states what
  the port changes from vcpkg's and what an update of the port removes again.
* **The interchange reader is unchanged**, and links what it links now.

**Tests:** the configure finds the targets; the interchange suite passes against the new install.

**Done, on 2026-12-05.**

* **The port builds as step 1 measured.** The x64-Debug tree's configure installed
  `usd[core,imaging]` at port version 3 in 42 minutes, the download of OpenUSD's source included.
  It installs 63 libraries, `hd`, `hdsi`, `hgi`, `pxOsd` and `usdImaging` among them, and no
  `hdSt`, `hdx`, `garch`, `glf` or `hgiGL`. Its plugins are `usdShaders`, `hioOpenEXR`,
  `hioAvif` and `sdrGlslfx`.
* **The configure checks the targets.** A build of moya finds the `pxr` package once, beside
  moya's other packages, and fails with the reason when `hd`, `hdsi` or `usdImaging` is missing.
* **The Flatpak's OpenUSD module builds imaging** with OpenGL and Vulkan off, so that its
  configure of moya passes the same check. Step 20 still ships the delegate there. The Flatpak is
  built only in CI, so this change is checked on the next pull request.
* **The interchange suites pass** against the new install, and `v3dlib_interchange_usd` links
  the same three targets.

### Step 7 — The delegate renders an empty stage

* **The renderer plugin, the render delegate, the render pass and the render buffer**, as the
  records say, in `moya/hydra`, built as a module with its `plugInfo.json`.
* **A stage with nothing in it renders the options' background** into each buffer a pass binds,
  at the data window's size, and the pass is converged once the session ends.
* **The delegate makes one scene and one session**, and ends the session when the delegate is
  destroyed, before anything it reads is released.
* **Its observer** gathers the terminal scene index's notices, and `Update()` makes them one
  batch, as ADR-0281 says.
* **`docs/offline/Hydra.md`** is written, stating how the delegate reads Hydra, and the offline
  README links it.

**Tests:** the plugin is found through Plug and made; an empty stage converges to the background;
destroying the delegate during a pass ends it.

**Done, on 2026-12-05.**

* **hdMoya is a module in `moya/hydra`**, with its renderer plugin, render delegate, observer,
  render pass, render buffer, and the renderer that runs the session on its own thread. A host
  names it by its type, `v3d::moya::hydra::RendererPlugin`: Plug takes a type's name with
  colons, so the class keeps the directory's namespace. Its display name is `moya`.
* **An empty stage converges to an empty film.** Every float of the buffer is zero, beauty and
  alpha, and `percentDone` is 100. No buffer is composited over the options' `background`,
  which is an output's, so "the background" of an empty stage is no light and no coverage.
* **`Update()` takes the notices and edits nothing**, since no prim type is read before step 9.
  Each notice is logged at the trace level.
* **`moya:interactive` makes coarse pictures alone.** A denoised preview is a channel's, and
  comes with step 17's denoised channels.
* **A host needs every library of OpenUSD's beside it**, not only those it links. usdImaging loads
  each scene index plugin when a stage's scene index is made. Plug opens a module with
  `LoadLibrary`, which looks for the module's libraries beside the executable.
  `v3d_moya_hydra_plugin()` copies the module into `hdMoya/`, and the libraries vcpkg deployed
  beside it and OpenUSD's beside the executable.
* **Hydra's headers need a definition under MSVC.** `hd/dataSource.h` uses the `std::atomic_*`
  overloads for `shared_ptr` that C++20 deprecates, reported in MSVC's own `<memory>`. The
  module and its suite define `_SILENCE_CXX20_OLD_SHARED_PTR_ATOMIC_SUPPORT_DEPRECATION_WARNING`.
* **`moya/hydra/.clang-tidy` turns off `clang-analyzer-cplusplus.NewDeleteLeaks`.** OpenUSD's
  token tables are `TfStaticData`, made on first use and never freed, and the analyzer reports
  that as a leak in every function that reads a token.
* **MSVC 14.52's optimiser crashed** (C1001) on the render loop as one function at `/O2`. Taking
  the wait and the pictures' setup out into functions of their own avoided it.
* **The suite, `moya_hydra`, passes in about a second** in Debug, and the module and suite are
  clean in the verify tree.

### Step 8 — A USD file from the command line

* **A USD file renders to files** as step 5 decided, through the delegate: `--settings`,
  `--camera` and the frames, with the fallbacks step 5 names.
* **A stage that cannot be opened** fails with OpenUSD's errors in the reason, as the
  interchange reader reports them.

**Tests:** an empty stage renders from the command line; a missing file and a broken one fail
with their reasons. Each fallback for the settings prim and the camera chooses as step 5 says,
and a stage with two cameras and none named fails. A range of frames renders through one
delegate.

**Done, on 2026-12-05.**

* **moya.exe is a Hydra host**, in `moya/Stage.cxx`. It loads hdMoya through Plug with
  `moya:interactive` off, and renders every frame through one delegate, one render index and one
  render pass that binds no buffer. A file is a stage by its extension: `.usd`, `.usda`, `.usdc`
  or `.usdz`.
* **The settings prim and the camera reach the delegate through the scene globals.** moya.exe
  chooses them as step 5 decided, and an `HdsiSceneGlobalsSceneIndex` over the stage's scene index
  gives them as `activeRenderSettingsPrim` and `primaryCameraPrim`, with `currentFrame`. Hydra
  makes no camera Sprim for a delegate that supports none, so a render pass state's camera cannot
  carry it. The delegate reads neither before step 9.
* **The delegate writes the outputs, asked through a Hydra command.** moya.exe cannot reach the
  module's classes. The delegate takes two commands through `InvokeCommand()` instead.
  `moya:write` writes the scene's outputs on the render's thread once the version holds every
  sample. `moya:describe` puts the scene's description in the render stats for `--scene`. The
  render stats' `moya:failure` says why a render or an output failed. A frame whose scene did not
  change converges again once its files are written.
* **The resolution** is `--width` and `--height`, then the settings prim's at the frame, then the
  options'. The pass frames the whole of it, and step 9 frames the settings prim's data window
  and pixel aspect.
* **Several frames write a file each**, with the frame's number before the extension, four digits
  for a whole frame, as husk's `$F4` names them. The flags are husk's: `--frame`, `--frame-count`
  and `--frame-inc`.
* **The options the delegate does not take yet are refused with a USD file**: `--denoise`, which
  step 17 brings, and `--device`, `--gpu`, `--checkpoint`, `--checkpoint-interval`, `--resume` and
  `--hits`, which step 18 brings. The USD options are refused with a RIB file.
* **A failed render stays converged.** Before this step an edit or a write asked of a render whose
  thread had failed left its pass unconverged for good.
* **moya.exe loads OpenUSD's libraries** for a RIB render too, as the record's costs say.

### Step 9 — Cameras, framing and render settings

* **A camera prim is a `camera`**, through the `Lens` builder: projection, apertures and focal
  length as a field of view and a screen window, clipping range, f-stop and focus distance, and
  the shutter. Apertures are in tenths of the stage's unit, as the interchange reader reads them.
* **The settings prim is the options**, through the `Picture` builder. It gives the camera, the
  resolution and pixel aspect, the data window as a crop, the sampling interval over the shutter
  and the frame. moya's own settings are in a namespace of their own, such as `moya:samples`.
* **The delegate reads the scene globals'** `activeRenderSettingsPrim` and `primaryCameraPrim`,
  which moya.exe and a host set. moya.exe frames the settings prim's data window as the display
  and data windows, and its pixel aspect.
* **Depth of field and motion blur turned off** by the settings are a pinhole and a shutter of no
  length.
* **The stage's up axis and units** are what step 1 found they reach the delegate as.

**Tests:** described scenes for a perspective and an orthographic camera, a camera with depth of
field, and a settings prim; a camera and its RIB file make the same `camera`.

**Done, on 2026-12-05.**

* **The walk is `moya/hydra/Walk`**, with a camera prim read in `Camera` and a settings prim in
  `Settings`. It keeps each camera's object by the prim's path, reads a prim whole on any notice,
  and sets a parameter only when its value changed.
* **A camera's screen is its aperture over its focal length, with a `fov` of 90 degrees**, so
  that the window is exact with no tangent taken and given back. An orthographic camera's screen
  is its aperture in the stage's unit. Hydra already gives apertures and the focal length in
  tenths, so the walk scales nothing. The transform is the flattened xform with z turned round,
  as hdPrman turns it for RenderMan's camera.
* **The aperture is conformed to the frame** by `CameraUtilConformedWindow()`. The policy is the
  pass state's override, then the active settings prim's first product's, then `expandAperture`.
  A settings prim with no product reaches Hydra with no resolution, pixel aspect, data window or
  policy: usdImaging carries those on products alone.
* **The framing stays the pass's, not the settings prim's.** The plan had the settings prim give
  the resolution, pixel aspect and data window. ADR-0282 makes a buffer the data window's size, so
  the delegate takes all three from the pass's framing, and moya.exe frames them from the settings
  prim. It also names the settings prim's policy as the pass state's override.
* **The sampling interval over the shutter** is the camera's own shutter for now, closed when the
  settings disable motion blur. How samples are given at those times is step 16's.
* **`moya:` settings set the options parameter of the same name**, converted to its declared type.
  The parameters the pass and the scene globals give are refused, and a setting removed goes back
  to its fallback.
* **The up axis and the units change nothing**: the camera is in the stage's space, as every
  transform is, and moya's scene has no unit.
* **`moya:describe` takes effect at the next pass**, which frames the options and describes the
  scene in place of rendering it. Before this step a description held no framing, since the
  framing reaches the delegate only in `Execute()`.
* **A host applies its stage's edits before it syncs.** `UsdImagingSceneIndex` sends no notice for
  a stage's edit until `ApplyPendingUpdates()`, which the suite's host now calls.
* **moya.exe gave "Used null prim" for a `--settings` or `--camera` path naming no prim.** It
  asked an invalid prim its type, which throws in this build. It checks the prim first now, and
  the step 8 cases name a missing prim too.
* **The RIB file of a camera** names `Projection "perspective" "fov" [90]` and the screen window,
  and its parameters match the USD camera's line for line.

### Step 10 — Meshes, subdivision and primvars

* **A mesh is a `mesh`**, or a `subdivision` with its scheme, creases, corners, holes and
  boundary, through the `Mesh` builder. A left-handed mesh has each face turned round.
* **Primvars** keep their interpolation, and an indexed primvar is flattened. `st` is of width
  two, and the names moya's materials read are kept.
* **A prim's visibility and purpose** decide whether it is rendered, as the settings prim's
  included purposes say.
* **Displacement** is a mesh's `displacementBound` and its material's displacement terminal,
  once step 13 reads materials.

**Tests:** described scenes for a polygon mesh, a subdivision surface with creases, corners and
holes, a left-handed mesh, and each interpolation of a primvar; a mesh and its RIB file make the
same `mesh`.

**Done, on 2026-12-06.**

* **A mesh prim is read in `moya/hydra/Mesh`**, its primvars in `Primvar`, and the walk keeps
  each mesh's geometry and its instance by the prim's path. The flattened transform a camera and
  a mesh read is `transformOf()`, in `Transform`.
* **The `Mesh` builder holds a subdivision surface's terms**: its scheme, creases, corners,
  holes and boundary, with `kind()` naming `mesh` or `subdivision`. The RIB client's
  `SubdivisionMesh` is made through it now, where it set the parameters itself.
* **A mesh is subdivided by its scheme**, as USD says: `catmullClark` is `UsdGeomMesh`'s
  default, so a mesh that does not say `none` is a `subdivision`, as hdPrman renders it.
* **A crease sharp by edge** is made a crease of each edge, since moya's crease holds one
  sharpness. A `faceVaryingLinearInterpolation` other than `cornersOnly` and a
  `triangleSubdivisionRule` of `smooth` are logged, since moya's subdivision fixes both.
* **The holes of a mesh of flat faces are left out**, with their uniform and face-varying
  primvars, since moya's `mesh` holds no holes.
* **Four primvars take moya's names**: `points` is `P`, `normals` `N`, `displayColor` `Cs`
  and `displayOpacity` `Os`, as RIB names them. A surface of no material is coloured by `Cs`,
  so a mesh shows its `displayColor` before step 13 reads materials. A subdivision surface takes
  no normals, as USD says.
* **Visibility and purpose place a mesh, not make it.** A mesh not rendered keeps its geometry,
  and loses its instance. A mesh an instancer places makes no instance, for step 12 to place.
* **The scene declares a primvar and cannot take one back**, so a mesh that loses a primvar, or
  changes kind, is made again with its instance.
* **Displacement is step 13's.** Hydra gives a mesh no `displacementBound`, and its
  displacement is its material's, so it comes with materials.
* **The tests' description readers matched a handle's line**, which names its object as the
  object's own line does. They match an object's line at the start of a line now.

### Step 11 — Curves, points and implicit surfaces

* **Basis curves are `curves`**, through the `Curves` builder: linear and cubic, each basis moya
  has, wrap, widths, and a round or flat profile from their type.
* **Points are `points`**, with their widths.
* **Spheres, cones, cylinders and disks** are moya's quadrics or meshes, and cubes and capsules
  meshes, as step 3 decided.

**Tests:** described scenes for each basis and wrap, for points, and for each implicit surface.

**Done, on 2026-12-06.**

* **The readers of each prim type moved to `moya/hydra/prim/`**, in `v3d::moya::hydra::prim`,
  since the directory passed fifteen headers. The delegate, its pass, buffers, observer and walk
  stay in `moya/hydra/`.
* **Each geometry prim is read into a `Shape`** of one part or several, in `prim/Shape`, with
  readers in `Curves`, `Points` and `Quadric` beside `Mesh`. The walk keeps every geometry
  prim alike, by its path, and a parameter a prim no longer gives goes back to its fallback.
  Every primvar is read through `Primvar::readAll()`.
* **The delegate observes the terminal scene index through `HdsiImplicitSurfaceSceneIndex`**,
  which it makes itself in `SetTerminalSceneIndex()` rather than registering a scene index
  plugin. It makes cubes, capsules and planes meshes, and gives cones and cylinders an
  `axisToTransform`. That mode also moves a cone by half its height, so that its base lies at
  z = 0 as RI's cone does. Its cube is a bilinear mesh and its capsule a catmull-clark one.
* **A cone and a cylinder are closed**, as USD defines them, and moya's quadrics are open, so each
  is a `group` of its side and a `disk` at each end. The parts are named by the prim's path and
  a suffix, `.side`, `.top` or `.bottom`, which no prim's path can hold. A `Cylinder_1` whose
  radii differ has a `hyperboloid`'s side.
* **UsdGeom has no disk prim**, so the plan's disks are a cone's and a cylinder's ends.
* **Curves without normals are tubes and with normals ribbons**, as USD images them. The
  `Curves` builder holds the profile now. moya's flat curves face the ray, so a ribbon is not
  turned by its normals. The RIB client makes no round curves, so the command line case holds
  USD ribbons to RIB's curves.
* **A pinned curve gains USD's phantom points**, its vertex primvars and widths extended alike.

### Step 12 — Instancing

* **A point instancer** places its prototypes by its positions, orientations and scales, with its
  own transformation, through `group` and `instance`.
* **Native instancing** places one prototype many times.
* **Instancers nest**, as moya's groups do.
* **An instance id** is what Cryptomatte and an `instanceId` channel read.

**Tests:** described scenes for a point instancer, a nested one, and native instances; an edit to
one instance's position sets that instance alone.

**Done, on 2026-12-06.**

* **OpenUSD's scene index of a stage does the instancing's work.** It copies each point
  instancer's prototypes under it, aggregates native instances into an instancer for each
  prototype with that prototype copied under it, and makes the originals typeless. The delegate
  reads `instancer` prims, and the copies, whose `instancedBy` names their instancer and
  prototype root.
* **An instancer is read in `prim/Instancer`**, and `Placing` holds the instancer and prototype
  root of a prim an instancer places, where it held only whether one did.
* **Each prototype is a `group`** named by its root and `.prototype`, made before any instance
  names it and removed once no instancer names it. A prim of the prototype is placed in the
  group by its transform from the root, which OpenUSD gives with the instancer's left out.
* **Each instance is an `instance` object** of its prototype's group, which moves the prototype
  by the instance's transform, scale, rotation and translation, then the instancer's transform.
  A native instance is named by its `instanceLocations` path, as `/one`, and a point
  instancer's by its path and index, as `/PI[3]`. A point instancer's `invisibleIds` arrive as
  the topology's mask.
* **Instancers nest**: an instancer in another's prototype places its instances in that group.
* **An instancer's instance-rate primvars are logged and left out**, since moya's instances hold
  no primvars.
* **The instance id is the instance object.** Each placement is an object of its own name, which
  an `instanceId` channel can read by its index. Cryptomatte's object ID names the innermost
  instance, which for a prototype's prim is the prim's instance in the group, the same for every
  placement. Step 17 decides whether an instanced prim's object ID is its placement's.
* **The command line suite holds a USD point instancer to a RIB file** of an `ObjectBegin` and two
  `ObjectInstance`s: the instances' transforms and the prototype's sphere agree.

### Step 13 — Materials

* **A material network is moya's `shader`, `connection` and `material` objects**, from the render
  contexts step 3 chose: MaterialX networks, and `UsdPreviewSurface` through MaterialX's
  definitions of it.
* **Material bindings** are resolved by the purposes the settings name.
* **A texture's asset path** is resolved by OpenUSD's resolver, so a relative path names the file
  the layer means, and the texture maker makes a tiled texture of it as RIB's does.
* **A shader moya cannot compile** leaves its material moya's fallback, and the reason is
  reported, as a RIB scene's is.
* **Displacement** is a mesh's `displacementBound` and its material's displacement terminal.
  Step 10 left it here.
* **A primvar reader that names `displayColor` or `displayOpacity`** reads `Cs` or `Os`,
  the names step 10 gave them.

**Tests:** described scenes for an OpenPBR material, a `UsdPreviewSurface` with textures, and a
displacement terminal; renders of the materials scene from USD held to the RIB render's.

**Done, on 2026-12-06.**

* **A material prim is read in `prim/Material`**, and the walk keeps each material's object, its
  nodes and its connections by their names. A node of the material's subtree is named by its
  path. A node outside it, as a shared node graph's, is named by the material's path, a colon and
  its own path, since the scene index gives each material its own copy. A connection is named by
  the node it feeds and its input, as `/Looks/wood/Surface.base_color`.
* **The network is MaterialX's render context, `mtlx`, or else the universal one.** No filter
  of OpenUSD's runs for it, as step 3 decided.
* **UsdPreviewSurface's nodes take MaterialX's definitions of them**, `ND_UsdUVTexture_23` and
  the others, and their `result` and `surface` outputs are `out`. moya's compile already
  translates the surface onto OpenPBR.
* **USD connects a vector of three to a colour**, as a `UsdPrimvarReader_float3` to
  `diffuseColor` or a texture's `rgb` to `normal`, which MaterialX refuses. The compile now
  puts MaterialX's `convert` node between a colour and a vector of as many floats.
* **A binding is OpenUSD's**, resolved by the scene index, an ancestor's included. The instance
  names the material of the first of the settings prim's `materialBindingPurposes`, `full` then
  every purpose by default. A geometry subset's binding is logged and left out, since an instance
  names one material.
* **A texture's file is the path USD resolves**, with slashes on every platform, as the RIB
  client's MaterialX documents give a file beside them. The texture maker makes a tiled texture
  of it as for RIB, with nothing new.
* **A texture's colour space needed the scene.** A `string` value can name a colour space now,
  as a colour can, and the compile gives it to the file input, which MaterialX's flattening
  carries into the image. The scene index gives `sourceColorSpace` as the file's colour space,
  which is `srgb_texture` for `sRGB` and `Raw` for `raw`.
* **The displacement bound is `primvars:moya:displacementBound`**, a constant float on a
  subdivision surface, since Hydra gives a mesh none, as hdPrman and Arnold read a bound of their
  own namespace. A UsdPreviewSurface's displacement terminal is a node of
  `ND_displacement_float` of its own, which takes the surface's `displacement`.
* **A shader moya cannot compile** is reported by the compile, as a RIB scene's is. The delegate
  gives it as it is.
* **The materials scene's render moved to step 19.** The scene is lit by a distant light and a
  dome, which step 14 reads, and step 19 holds every reference scene's render to the RIB one. The
  command line case holds a USD material to a RIB file's `Pattern` and `Bxdf` by description
  instead, as the earlier steps held their geometry. A delegate case renders a material that
  emits, which needs no light.

### Step 14 — Lights and linking

* **Each UsdLux light is moya's light of the same name**, with its parameters, shaping, IES
  profile and texture. A mesh light makes its geometry emit.
* **Light linking and shadow linking** from UsdLux's collections, through the categories or the
  collections as step 3 decided.
* **A light's light group** from its `lightGroup` or the name step 17 reads it by.
* **Light filters** are reported and left out, as moya has none.

**Tests:** described scenes for each light, a dome light's formats, a linked light and a shadow
link; a light and its RIB file make the same light.

**Done, on 2026-12-06.**

* **A light prim is read in `prim/Light`**, through Hydra's light schema, which gives each input
  by its name without `inputs:`. Hydra's light prim types are moya's kinds, so a light is the
  object of its type and its path. `color` is `colour`, the shaping inputs take the names the
  RIB client gives them, a texture is `texture` and a dome's format `format`. A dome's
  `normalize` is left out, as the RIB client leaves it out.
* **A `DomeLight_1` is a `domeLight` turned by its `domeOffset`**, which OpenUSD gives from its
  `poleAxis` and the stage's up axis.
* **The light linking scene index runs before the implicit surface one**, given Hydra's light
  types, `lightFilter`, and the geometry types and `instancer`. It works only while something
  observes it, as the delegate does. It gives a light a category for each link that holds less
  than everything, and each geometry prim and instancer the categories it is in, which
  `Placing` now holds. A light of a category names the instances of the prims in it, and every
  instance of an instancer in it. OpenUSD gives no category to a prim of a prototype, so a
  prototype is linked through its instancer.
* **`shadow:enable` off is a `shadowIncludeRoot` of 0 with no `shadowInstances`.**
* **A mesh with `MeshLightAPI` is a `meshLight` of its path and its mesh's object**, besides the
  mesh's own instance, as the RIB client makes an area light's geometry. The light linking scene
  index reads only light prims' links, and a mesh given as a light type is read as geometry, so a
  mesh light links everything and a link it holds is logged.
* **The light group is the `lightGroup` the light schema gives**, as a string. Step 17 reads it as
  a channel's group.
* **A light is made while visible**, and one in an instancer's prototype is logged and left out,
  as moya's instances place no light. A light filter, a portal, `shaping:focus` and a `diffuse`
  or `specular` other than 1 are logged.
* **A light's `instances` may name an instance removed in the same batch**: the scene reads a
  stale handle as none, and the walk sets the light again in the same `apply()`.
* **The command line suite holds a USD rect light linked to one mesh** to a RIB file's
  `PxrRectLight`, which `Illuminate` turns off for the other.

### Step 15 — Volumes

* **A volume is a `volume`**, and each OpenVDB field an `openVDBAsset`, with its file resolved as
  a texture's is. The field's name and its grid's name stay two names.
* **The volume's material** gives its medium.

**Tests:** described scenes for a volume of one field and of two; a volume renders from USD as its
RIB file does.

**Done, on 2026-12-06.**

* **A volume prim is read in `prim/Volume`**, as a `Shape` of one part whose bindings name each
  field prim and the name its material reads it by. A field prim is a `prim::Field`, an
  `openVDBAsset` of its path, with its `filePath` resolved as a light's texture is. The three
  readers of an asset share `fileOf()`, in `prim/Value.h`.
* **The walk names a volume's fields once it has read the whole batch**, in `bindAll()`. A field
  prim added after its volume is named in the same commit, and a field removed is no longer named
  when the batch commits. A field edited sets its own object alone. A binding to a prim that is
  no OpenVDB field is logged and left out.
* **A Field3D field is logged and left out**, and a `fieldIndex` above zero is logged, since moya
  reads the first grid of a name.
* **The volume's medium needed nothing new.** The instance names the bound material, whose
  `volume` terminal step 13 already read.
* **The render moved to step 19, as the materials scene's did.** The delegate suite has no VDB
  file, and moya's suite renders a USD file only through moya.exe, which no case reads back
  within a tolerance yet. The command line case holds a USD volume of two fields to a RIB file's
  `Volume` by description instead. The volume, its fields and its instance agree. Only the
  fields' names differ: RIB names a field by its grid, and USD by its prim's path.

### Step 16 — Motion over the shutter

* **Transformations, points and widths** are sampled over the settings' sampling interval, at the
  times the stage gives within it, so each object keeps its own sample times.
* **A point instancer's motion** comes from its velocities and its samples, as OpenUSD gives
  them.
* **A camera moves** over its shutter.

**Tests:** described scenes for a moving transformation, a deforming mesh, a moving instancer and
a moving camera; the motion scene renders from USD as its RIB file does.

**Done, on 2026-12-06.**

* **The interval is the active settings prim's `unionedSamplingInterval`**, which OpenUSD's
  `HdsiRenderSettingsFilteringSceneIndex` computes from the products' cameras or the prim's own,
  as hdPrman reads it. The delegate now observes the scene index through that filter first.
  Without it, the interval is the shutter of the camera the options look through. The walk finds
  it at the end of each batch, and reads every camera, geometry prim, light and instancer again
  when it changes.
* **Times are in frames from the frame**, as Hydra gives every sampled value and the camera's
  shutter, so moya's samples and its shutter agree. UsdImaging samples an interval at its ends
  and at the stage's samples between them, not at the samples that bracket it.
* **Transforms, `P` and `width` move, and nothing else**, as RIB's motion blocks move only what
  moya declares for motion. Every prim reader takes the time its primvars are read at, and a
  shape is read again at each time to take its points and widths. Points whose number changes are
  logged and hold the frame's. Samples that are all alike are one value.
* **An instancer is a pose at each time** its transform or any of its four instance arrays gives.
* **Velocities come from `HdsiVelocityMotionResolvingSceneIndex`**, last in the chain, as Storm's
  plugin inserts it. It reads `timeCodesPerSecond` from the scene globals, which moya.exe and the
  delegate suite set from the stage.
* **The render moved to step 19**, as the materials and volume scenes' did. The command line case
  holds the motion scene's sliding quad and a deforming quad to a RIB file's motion blocks by
  description. The scene's turning quad is left to the render: a quarter turn's cosine is
  `6e-17` from OpenUSD's doubles and `-4e-8` from RI's floats, so the descriptions differ in a
  digit no picture shows.

### Step 17 — Products, vars and channels

* **A render product is an `output`**, through the `Output` builder, with its file and format.
* **A render var is a `channel`**: raw, primvar and LPE sources, the Cryptomatte layers, and the
  denoised channels. The beauty's var is the film's beauty.
* **An AOV a pass binds** is the channel it names, and the ids Hydra names, `primId`,
  `instanceId` and `depth`, are the raw channels of the same values.
* **A denoised preview** of the beauty, while `moya:interactive` is on, as ADR-0282 says.
* **moya.exe's `--denoise` takes a USD file**, asking for the beauty denoised as a RIB render's
  does.
* **Cryptomatte's object ID for an instanced prim.** The object ID names the innermost instance,
  which for a prim of a prototype is its instance in the prototype's group, shared by every
  placement. Whether an instanced prim's ID is its placement's, such as `/PI[3]`, as a pipeline
  picks one instance of a scattered prototype, is decided here, against what Karma, Arnold and
  hdPrman write.

**Tests:** described scenes for a product of every source type; the compositing scene renders
from USD as its RIB file does, in every channel.

**Done, on 2026-12-06.**

* **Products and vars are outputs and channels**, in `moya/hydra/Products`, through the `Output`
  builder. A var is named by its `driver:parameters:aov:name` or its prim's name, as RenderMan's
  and Karma's drivers name one. A raw var of `color`, `Ci`, `C`, `rgb`, `rgba` or `a` is the
  beauty. Hydra's `primId`, `elementId` and `cameraDepth` take moya's names. A product's and a
  var's `moya:` settings are its object's parameters, so precision, compression, filters, ranks
  and the denoised channels come from the stage. An `intrinsic` var and a product of a type other
  than `raster` and `deepRaster` are logged and left out.
* **A bound AOV reads the channel of its name**, a var's or one the delegate makes, held by a
  `framebuffer` output, `hydra`. `depth` is clip-space depth, as Hydra defines it and hdEmbree
  and hdPrman write it, from the clipping distances of the camera the options look through. The
  owner chose it over the raw depth the plan named, which `cameraDepth` gives. `primId` and
  `elementId` are 32-bit integers. `instanceId` reads nothing: moya's raw instance is the
  innermost, and no raw value names a placement's index.
* **The denoised preview** fills the 8-bit beauty buffers once a picture of the version is
  denoised, while `moya:interactive` is on, with pictures a second apart. The float buffers keep
  the film's beauty, since a picture is denoised at 8 bits.
* **`moya:denoise`** is a setting of the delegate, which moya.exe's `--denoise` turns on.
* **Cryptomatte's object ID for an instanced prim stays shared by every placement**, the owner
  chose. hdPrman's object layer names the prototype's prim for every placement. Arnold appends
  each placement's index, which Cryptomatte's own documents say breaks a manifest. Karma does not
  document its choice, and Cycles' delegate names no instance.
* **The renders moved to step 19**, as the materials, volume and motion scenes' did. The command
  line case holds a USD product of the hits, LPE and Cryptomatte scenes' channels to a RIB file's
  by description.

### Step 18 — Edits while rendering, and the device

* **Each edit a host makes is one batch**, committed when the delegate is given it, and taken
  between two passes. An edit that changes nothing commits nothing.
* **A removed prim removes its objects**, and a prim made again under the same path is made again
  in moya.
* **The device** comes from the settings, as the options' `device` and the machine's choice
  decide it for moya.exe and the editor. A GPU that does not open renders on the CPU, and the
  delegate's render stats say so.
* **A session that took edits ends where a fresh render does**, on each device.
* **moya.exe's `--device`, `--gpu`, `--checkpoint`, `--checkpoint-interval`, `--resume` and
  `--hits` take a USD file**, as ADR-0283 says, through settings or commands of the delegate.

**Tests:** an edit to a transformation, a material input, a light and a camera each rebuilds only
what the session's `lastBuild()` names; the edited stage ends on the bytes of a fresh render.

**Done, on 2026-12-06.**

* **Edits were already one batch each**, from step 7's `Update()`, and a removed prim already
  removed its objects. The cases now hold both: an edit that moves nothing leaves the pass
  converged, and a mesh and a light removed and made again under their paths are made again.
* **The device is the options' `device`**, which the settings prim's `moya:device` sets, or the
  delegate's setting `moya:device` in its place, as `moya:denoise` overrides the options'
  `denoise`. The walk now takes every such override as one map. `moya:gpu` names the GPU in
  place of the machine's choice. The render stats' `moya:device` and `moya:unopened` name the
  device and say why a GPU did not open.
* **A session renders on one device for as long as it lives**, as the editor's does. The render's
  thread applies the commits before each pass, and a version that names another device, or a
  change to `moya:gpu` or the checkpoint settings, ends the session. The next renders from
  nothing on the device named.
* **What a build rebuilt is the render stats' `moya:built`**, `integrate::Built`'s counts and
  flags, so a host's case reads it as the session's suite reads `lastBuild()`. Any edit but a
  camera's makes the surfaces again, as the session's builder decides.
* **moya.exe's `--device`, `--gpu`, `--checkpoint`, `--checkpoint-interval` and `--resume`**
  are the delegate's settings of the same names. `--hits` is a command, `moya:hits`, that traces
  the hit view in place of starting the render, as `moya:describe` describes the scene. One
  session renders a range of frames, so only the first frame resumes, as a RIB file's does. A
  range of frames writes a hit view for each, numbered as an output is.
* **On each device** means the CPU here, where no GPU opens in this tree's build: a case asked of
  the GPU checks that the CPU renders and the stats say why. A build with a GPU back end runs the
  same cases on the GPU.

### Step 19 — USD against RIB

* **Every reference scene is written in USD too**, by a TypeScript generator or by hand, beside
  its RIB file under `moya/tests/data/`.
* **Each USD scene makes the scene its RIB file makes**, compared by description, with each
  difference written into the case with its reason.
* **Each USD scene's render is held to the RIB scene's render** within the tolerance
  `film/Compare.h` measures. The materials scene is the first, which step 13 left here for its
  lights. The volume scenes follow, from step 15, the motion scene, from step 16, and the
  compositing scenes in every channel, from step 17.
* **One picture on every run**, through the delegate as through RIB.

**Tests:** the cases above, for every reference scene.

**Done, on 2026-12-06.** The scenes are written by hand, one family to a commit.

* **The materials scenes are done**: `materials-furnace`, `-lobes`, `-surfaces`, `-displaced`
  and `-network`, in `moya_stages_the_materials_scenes_agree_with_their_rib_files_test`. The
  harness is `moya/tests/StagesTest.cxx`, and moya.exe's runner moved to `Runs.h` for it and the
  command line suite.
* **The paths scenes are done**: `paths-furnace`, `-ies`, `-linked`, `-mesh`, `-room`,
  `-shapes` and `-standard`, in `moya_stages_the_paths_scenes_agree_with_their_rib_files_test`.
  RI's point and spot lights are sphere lights of no radius, `Illuminate` is a `lightLink`
  collection, and a `PxrMeshLight` and an `AreaLightSource` are meshes with `MeshLightAPI`. A
  stage's name may name an object of a kind, as `meshLight "/glow"`, since a mesh light shares
  its mesh's path.
* **The raytrace scenes are done**: `raytrace-lit-quad`, `-spheres` and `-triangle`, in
  `moya_stages_the_raytrace_scenes_agree_with_their_rib_files_test`. Two scenes needed the
  delegate and the compiler to say more. RI's ambient light is a dome the camera does not see,
  which UsdLux has no term for, so a light's input in moya's namespace, as `inputs:moya:camera`,
  sets moya's parameter of its name. Hydra's light schema does not list such an input, so the
  names come from the light's node in its material network. A USD shader that names
  `ND_ri_checked_surfaceshader`, whose document lies on `moya:shaderSearchPath`, found no
  definition, since only an RI node read the document, so a MaterialX node that names an RI
  definition reads it too.
* **The reference scenes are done**, with `spec-cube` and `textured`: `reference-area`, `-bump`,
  `-displaced`, `-focus`, `-glass`, `-polygon`, `-shaded` and `-shadow`, in
  `moya_stages_the_reference_scenes_agree_with_their_rib_files_test`. The delegate needed
  nothing new. `reference-glass` rendered 5.4 errors away at one pixel of its translucent quad
  while its description agreed. Whether a ray keeps a hit on a translucent surface is hashed from
  the instance's index, and Hydra makes prims in the order of their paths, which put the quad
  before the plane. Naming the quad `/veil`, which sorts after `/plane`, makes the two renders
  agree. The compositing scenes showed that the index was the instance's place among every object
  its scene made, not among its instances. The hash now takes its place among the instances,
  which the rename orders as RIB does.
* **The volume scenes are done**: `volumes-chromatic`, `-fire`, `-fog`, `-glass`, `-hair`,
  `-marble`, `-skin` and `-smoke`, in
  `moya_stages_the_volume_scenes_agree_with_their_rib_files_test`. A `Bxdf` that names a VDF is
  a material's `volume` terminal of an `ND_volume` node, as the RIB client makes it. The fire's
  MaterialX document is written out as shader prims, since the port builds no `usdMtlx` file
  format. Two scenes needed the delegate to say more, and the owner chose a general rule over a
  primvar for each. USD has no term for the glass scene's `intersectpriority`, nor for RIB's
  curves, which are ribbons facing the ray where USD's without normals are tubes. A constant
  primvar in moya's namespace now sets moya's parameter of its name, the instance's when it has
  one and otherwise the geometry's, as hdPrman reads `primvars:ri:attributes:` and Arnold's
  delegate `primvars:arnold:`. The stages say `primvars:moya:priority` and
  `primvars:moya:profile`, and `moya:displacementBound` is read by the same rule. The delegate
  suite holds the rule in `hydra_a_primvar_in_moyas_namespace_sets_its_parameter_test`.
* **A stage's render is held to its RIB file's render on the CPU, not to the committed EXR.**
  moya.exe's EXR holds no errors, so against the committed render the bound took the committed
  errors alone, and `paths-ies` lay 10 errors away at one pixel. moya.exe's render of the RIB
  file lay there too. moya.exe and the in-process render agree within 1e-5 errors, and the stage
  within the same, so the RIB render draws the stage's samples.
* **The committed path renders no longer draw today's samples.** The in-process render lies 0.2
  to 0.8 errors (RMS) from `paths-ies`, `-linked`, `-mesh`, `-room` and `-standard`'s
  committed EXRs, and up to 0.2 from the materials scenes'. The references' comment says a pixel
  lies far less than an error away. The reference cases pass within their bound of 5. Making
  them again is a picture change, left to the owner.
* **A render goes through moya.exe**, as the owner chose over the delegate suite's buffers, which
  hold no deep samples or manifests. A path scene's stage writes its beauty in floats to the file
  `--output` names, and the case reads it back. A compositing scene's stage will write its
  products, read back channel by channel.
* **A built-in RI surface needs nothing new.** moya's RI surfaces are MaterialX definitions, so a
  shader prim names one by its `info:id`, as `ND_ri_matte_surfaceshader`. UsdLux says each RI
  light but the ambient light, a dome that casts no shadow and that the camera does not see
  through `inputs:moya:camera`.
* **What differed so far**: UsdLux gives a distant light an `angle` of 0.53, which the stages set
  to 0, and OpenUSD's scene index gives `doubleSided` to a mesh alone. A texture's or a field's
  file and the options' search path differ by how each finds the file. RIB's graphics state gives
  every RI surface a `Cs` and an `Os`, which the cases leave out of both where they are 1. RI's
  `defaultsurface` has no MaterialX definition, and a stage names `matte`'s. UsdLux gives a
  distant light an `intensity` of 50000, which a stage sets to RI's.
* **The motion scene is done**: `reference-motion`, in the reference scenes' case. The delegate
  needed nothing new. RIB's `Shutter` is the camera's `shutter:open` and `shutter:close`, and
  each `MotionBegin` block a transform op sampled at the block's times. The turning quad's
  cosine, `-4e-8` from RI's floats and `-2e-16` from OpenUSD's doubles, agrees within the
  description's rounding, which already took RIB's floats against OpenUSD's doubles.
* **The compositing scenes are done**: `compositing-hits`, `-lpe`, `-groups`, `-crypto`,
  `-deep` and `-denoise`, in `moya_stages_the_compositing_scenes_agree_with_their_rib_files_test`.
  The delegate needed nothing new. Each stage writes its products in floats, which the case reads
  back channel by channel against the RIB render on the CPU, through the comparison a
  compositing render is held to its committed one by. Each product's precision is listed as a
  difference, since RIB's displays write halves. What the scenes say differently:
  * **The raw `instance` is the instance's scene handle**, its index among every object the scene
    made, channels and outputs included. Hydra makes a stage's objects in an order of its own, so
    one instance is 13 in the stage and 19 in RIB. The case holds that the two map one to one,
    pixel by pixel.
  * **A Cryptomatte ID hashes its object's name**, a prim's path in a stage. The case names each ID
    and manifest as the RIB file names its object, and puts a pixel's ranks in moya's order
    again, since ranks of equal coverage are ordered by ID.
  * **Whether a ray keeps a hit on a translucent surface was hashed from the same handle**, so the
    deep scene's card drew other decisions in the stage, 10 errors away at one pixel. The owner
    chose to hash the instance's place among the world's instances, through `Surfaces::placeOf()`,
    so that the noise no longer moves with a scene's other objects. The handle stays the
    instance's ID, which edits and every device's traversal rely on. Of the committed renders,
    only `compositing-deep`'s moved, by one deep sample at one pixel, and is made again.
  * The denoised scene's film holds the denoiser's guides, which no product writes, so the case
    takes them from the RIB render.

### Step 20 — CI, the Flatpak and the install

* **The jobs that build moya build the delegate**, with the cache within its size as
  [CiWorkflows](../CiWorkflows.md) leaves it.
* **The Flatpak builds OpenUSD's imaging** without OpenGL, and ships the delegate.
* **The install carries the delegate and its `plugInfo.json`** where Plug finds them beside
  OpenUSD's libraries, and the Windows installer ships them. `notices.ts` is clean.

**Tests:** the jobs build on a pull request; an installed moya renders a USD file.

**Done, on 2026-12-06**, but for what only a pull request's run shows.

* **The jobs that build moya already built the delegate.** hdMoya is in `moya/all`, which
  build.sh's stages build, and in the whole tree, which the Windows, `whole`, hip, cuda and
  Flatpak jobs build. Each of them installs the `moya` feature, which asks for `usd[imaging]`. No
  workflow needed a new build step.
* **No Linux job had built the delegate yet**, since no pull request has run since step 6. The
  portable job's `moya` stage was run here in its image, with Clang 20 under both sanitizers,
  and every moya suite passes there with three changes:
  * The module links libmoya and the tree's other static libraries in. Linux needs those
    compiled position independent, and the tree's are not by default. The build was not tried
    without the change. `v3d_position_independent(hdMoya)` walks the module's libraries and
    turns `POSITION_INDEPENDENT_CODE` on for each static library of the tree's among them, as
    the CUDA and HIP libraries already did by hand for theirs.
  * `RenderDelegate`'s constructor named `registry_` before `walk_`, against their order of
    declaration, which Clang's `-Wreorder-ctor` stops. MSVC does not report it.
  * LeakSanitizer reported what OpenUSD allocates once and never frees, its registries,
    singletons and identity tables, at the end of every program that opened a stage. Each
    suite and each moya.exe a case starts then failed though every check passed.
    `scripts/portable/lsan.supp` suppresses each leak whose stack passes through one of
    OpenUSD's libraries, and build.sh sets `LSAN_OPTIONS` to read it.
* **The Linux build renders the stage.** moya, built that way, rendered `raytrace-scene.usda`
  from its build directory. All 13 of moya's ctest entries passed, the delegate's and the stages'
  among them.
* **The install holds the delegate as the build does**: `hdMoya.dll` and its `plugInfo.json` in
  `hdMoya/` beside moya, which moya registers with Plug. On Windows that is beside OpenUSD's
  libraries. The install now finds the DLLs that a module in a directory of its own loads. It
  installs every library of OpenUSD's with its plugins, 63 of them, since `usd/`'s
  `plugInfo.json` files name them all and Plug loads each by name. moya installs OpenUSD's
  plugins too, once with the editor's call. Another host of the same OpenUSD registers the
  directory, or names it in `PXR_PLUGINPATH_NAME`.
* **An installed moya renders a USD file.** `moya/data/raytrace-scene.usda` is the stage of
  `raytrace-scene.rib`, and is installed beside it. The x64-Debug tree was installed into a
  scratch prefix. moya.exe ran from there in another directory, with only the system's
  directories on the `PATH`. It rendered the stage in 9.8 s, and the RIB file to the same
  picture. `cpack -C Debug` built an installer whose project installs `hdMoya/` and the 63
  libraries, and uninstalls them. The installer was not run here, since it writes the Start
  menu and the registry. ctest.yml's Release job now renders the stage from the install, and
  checks the installer installed `hdMoya\hdMoya.dll` and `hdMoya\plugInfo.json`.
* **The Flatpak's manifest needed no change.** Its OpenUSD module has built imaging without
  OpenGL or Vulkan since step 6, with OpenSubdiv as a module, and the install rule puts hdMoya in
  `/app/lib/vertical3d/hdMoya/`. flatpak.yml now renders the stage through `flatpak build` in
  the build flatpak-builder leaves. Neither was built here.
* **`notices.ts` is clean**, against x64-Debug's packages, and the install wrote `NOTICES.txt`.
  OpenUSD's own plugins, `hioOpenEXR`, `hioAvif`, `sdrGlslfx` and `usdShaders`, are not
  installed, as before, so OpenEXRCore and libavif compiled into them ship nowhere.
* **The cache is not measured yet.** On 2026-12-05 it held 13.89 GB, main's set 7.6 GB of it and
  a Dependabot pull request's the rest; the Flatpak's module cache is 3.19 GB of each set. Step 1
  measured OpenUSD's archive at 495 MB with Hydra against 335 without. The Windows, `clang` and
  `gcc` entries each grow by about 160 MB, about 0.5 GB a set, and the Flatpak's by its
  imaging. The hip and cuda entries hold only what their base lacks, and the base holds
  OpenUSD. A set stays within the 10 GB, and two sets did not fit before this step. The first
  run of a pull request gives the sizes, to be recorded in CiWorkflows' step 4.
* **What only a pull request shows**: that each job builds and passes with OpenUSD's imaging, and
  the entries' sizes. The Release job's render from the install and its installer, and the
  Flatpak's build and its render, run there first.

### Step 21 — Blender

* **The delegate builds against Blender's OpenUSD**, from Blender's prebuilt libraries: its
  headers, its namespace and its one library, `usd_ms`. The same source builds against both
  OpenUSDs, through OpenUSD's namespace macros alone. The build takes only what it needs from the
  prebuilt libraries, which are served through Git LFS.
* **The libraries moya loads beside Blender's.** Blender's process already has its own TBB,
  OpenEXR, OpenVDB and MaterialX. Measure which of moya's DLLs share a name with Blender's, and
  build the delegate for Blender so that each loads the library it was built against.
* **A Python add-on in `moya/hydra`** subclasses `HydraRenderEngine`, names the plugin, registers
  its directory with Blender's Plug, gives moya's settings through `get_render_settings`, and
  registers moya's channels as Blender's passes.
* **The final render and the viewport** both render through the delegate, the viewport taking
  edits as step 18 made them.
* **A job builds it** against the prebuilt libraries of the Blender release it names.

**Tests:** Blender, run in the background with the add-on, renders a scene through the delegate
to a file. That picture and moya.exe's render of the same scene exported to USD agree within the
tolerance of step 19.

**Done, on 2026-12-07**, but for what only a pull request's run shows.

* **The release is Blender 5.3.0**, the one installed here, not 5.2. Its OpenUSD is 26.08 in one
  library, `usd_ms`, in the namespace `pxrBlender_v26_08__pxrReserved__`, built with Python.
  Its libraries are `lib-windows_x64` at the tag `v5.3.0`. A blobless sparse clone of `usd/`,
  `tbb/` and `python/313/`'s `include/` and `libs/` fetched about 614 MB, with no account.
* **The delegate's sources built against Blender's OpenUSD unchanged**, through
  `PXR_NS` alone. `Blender.cmake` builds `hdMoya_blender` from `V3D_MOYA_HYDRA_SOURCES`, with
  Blender's headers before vcpkg's. Two things needed the build's help. Blender's TBB 2022.3
  includes `windows.h`, whose `near` and `far` broke moya's kernel headers and whose `interface`
  broke OpenUSD's token lists, so the module force-includes `blender/Windows.h`. OpenUSD's
  headers name Python's library, which Blender's `python/313/libs` gives. The module is Release
  only, since Blender's libraries are.
* **Four of moya's DLLs collide with Blender's**: `tbb12`, `MaterialXCore`, `MaterialXFormat` and
  `openvdb`, of moya's Release closure of 26. Blender's are TBB 2022.3, MaterialX 1.39.4 and
  OpenVDB 13.0, and the tree's TBB 2023.2, MaterialX 1.39.5 and OpenVDB 12.0. OpenEXR, Imath,
  OpenColorIO and the rest share no name. Every TBB function moya.exe, openvdb and the `usd_*`
  libraries import is exported by Blender's `tbb12`, and every `msvcp140`, `vcruntime` and
  `python313` import of the module and its libraries by Blender's 14.44 CRT and its Python.
* **Each loads the library it was built against through a private assembly.** The module's
  manifest names `hdMoya.shared`, which holds every library it loads but `tbb12`, and each of
  those libraries is given the same manifest. Before that, Plug's load failed with 126 and then
  127: the assembly's libraries resolved their own imports by name, and MaterialXFormat bound to
  Blender's MaterialXCore. `tbb12` is Blender's, since OpenUSD's headers compile TBB into the
  module, which shares it with `usd_ms`.
* **moya's run-time files are placeable.** libmoya found its CPU libraries, MaterialX's
  libraries and the GPU's beside the running executable, which in Blender is Blender's.
  `placeRuntime()` moves that directory, and the renderer plugin places it where its
  `plugInfo.json`'s `moya`, `runtime` says. The CUDA and HIP devices read it too, and neither
  was built here.
* **Four of the delegate's gaps showed only in Blender.**
  * Blender's final render looks through `/freeCamera`, a camera Sprim of
    `HdxFreeCameraSceneDelegate` that the render pass state names. The delegate made no Sprims,
    so the camera was never made, and it read no pass camera. It now makes `HdCamera` Sprims, and
    the options look through the pass's camera first.
  * Every render failed with "bad allocation". Blender's process uses TBB's allocator proxy, which
    gives no memory for an aligned request of no bytes, and the CPU device asked for one for an
    empty array. `HostBuffer` now asks for at least one byte.
  * Blender read the float buffer's ACEScg as its own working space, and its Hydra export gives a
    material's colours in that space without naming it, as a `typeName:` parameter beside each.
    `moya:bufferSpace` and `moya:materialSpace` name the space, and the delegate reads a
    `typeName:` parameter as its parameter's type. The add-on gives Blender's working space as
    both.
  * A setting that remade the session left the pass converged until the thread started the next,
    so a host saw the old picture as done. `Renderer::make()` now unconverges it.
* **The add-on** is `moya/hydra/blender/__init__.py`. It names the plugin, registers `hdMoya/`
  with Blender's Plug, gives `moya:device`, `moya:interactive`, `moya:samples`,
  `moya:denoise`, the two spaces and an `aovToken:` for each pass, and registers Z, Normal,
  Position, UV and Vector as moya's channels. `moya_blender` makes it and `moya_blender.zip`.
* **The final render and the viewport render through the delegate.** The case renders the final
  render. The viewport was rendered here in Blender's window, in Rendered shading through the
  scene's camera, and showed moya's picture. No case holds the viewport, since Blender draws it
  only with a window.
* **Blender's render agrees with moya.exe's.** `make_blender_scene.py` makes
  `data/blender/scene.blend` and its USD export, which it gives a settings prim of the same
  resolution and samples. Blender's render, by its Hydra export and by its USD export, differs
  from moya.exe's by 3e-7 a channel on average, the same samples drawn. The case holds it within
  `kAllowed` of the errors of moya.exe's checkpoint. With `moya:bufferSpace` left out, it lies 17
  errors away. The stage is under `data/blender/`, since every stage in `data/` is held to a RIB
  file.
* **blender.yml builds the add-on** against `v5.3.0`'s libraries, with Blender 5.3.0 from
  download.blender.org, through the preset `ci-blender`, and runs the delegate's suite and the
  Blender case. It restores ctest's packages and caches nothing.
* **What only a pull request shows**: that the job fetches the libraries and Blender, builds, and
  passes on a hosted runner with no GPU, and how long it takes.

### Step 22 — Speed

* **`moya_bench` times a USD stage**: the delegate's sync of the bench scenes, and the time from
  an edit to a picture through the delegate beside the editor's.
* **The baseline** in `moya/bench/Baseline.md` holds the figures.

**Done, on 2026-12-07.**

* **`moya_bench` writes each scene as a USD stage in memory**, through `Stages.cxx`, from the
  scene the benchmark makes. A geometry placed once in the world is a prim where its instance
  lies. One placed more often, or in a group, is an abstract prototype that instanceable prims
  reference, and a group is one too. `moya --scene` on the painted room's stage, exported,
  describes the bench's scene object for object, but for the camera's field of view, focal length
  and screen, which say the same window. Hydra makes each instanced prototype a group of its own,
  so the instances and motion scenes' placed patches lie one group deeper.
* **The benchmark is a Hydra host of the delegate**, `Host.cxx`, loaded through Plug from
  `hdMoya/` beside it, as moya.exe is. One table gives the delegate's sync of each fixed scene's
  stage and the painted room's, from making the render index to the end of its sync. The other
  renders the painted room's stage interactively and makes the session's four edits through USD.
  It gives each edit's sync, what it rebuilt, and the time to the first picture the delegate
  writes to an 8-bit buffer of the beauty. Beside it is a render session's first picture over
  the room in the same run, as the editor renders one.
* **The figures**, in Release on the Ryzen 7 5800X: the delegate syncs the million-triangle room
  in 97 ms, and an edit in under a millisecond. Each edit rebuilds what the session rebuilds, and
  its first picture comes 248 to 277 ms after it, against the session's 225 to 274. From nothing
  the first picture comes in 2.43 s against 2.21. Most of the time is the session's build,
  which the delegate runs too, and the delegate adds 3 to 45 ms after an edit and 225 ms from
  nothing.
* **The short pass checks the tables**, in
  `moya_bench_a_short_pass_times_the_delegate_over_stages_test`: every stage syncs, and each edit
  through USD rebuilds what the same edit does in a session.

### Step 23 — The documents

* **The delegate's reference page**, `docs/offline/Hydra.md`, reads as a whole: what it reads,
  what it leaves out and why, and how it maps to the scene.
* **The moya manual** says how to render a USD file, from the command line and in a host.
* **Dependencies.md, Build.md, CI.md and Testing.md** say what changed. Testing.md names the
  Blender add-on as the one place Python is allowed beside the Blender fixture generators. The
  roadmap's section 12 says it is done.

**Done, on 2026-12-07.** Each step had written its own section of the documents, so this step read
them as a whole and against the tree.

* **Hydra.md opens with what the delegate reads**: a table from each Hydra prim to moya's objects
  and the section that describes it. A section after it lists what the delegate leaves out, each
  with its reason. The page defines the walk before it uses the word. The testing section sums up
  the described cases by what they cover, and gives the rendered cases a bullet of their own. The
  section on moya.exe names its files, `Stage.cxx` and `StageHost.cxx`. The module's section says
  that a host whose executable is not beside moya names `..` as moya's run-time directory.
* **The moya manual has `Usd.md`**, a how-to for a USD file from the command line, in Blender and
  in another application. Its stage renders through moya.exe. The README's terms define USD, a
  stage, a prim and Hydra, and its table and the docs site's summary list the page.
* **The manual's CommandLine.md said a range of frames numbers every file.** It numbers the
  `--output` file and the file a stage with no product writes, and a product's file takes no
  number. The page says so now, and no longer says a point instancer's primvars are read "yet".
* **Testing.md lists the delegate's suite**, and says Python is allowed only in the generators
  Blender runs and in the add-on. **Build.md** says what to build while changing the delegate.
  **Dependencies.md** says moya takes OpenUSD through its own feature. **CI.md**'s row of the
  blender job held a stray byte where its time is, which is a dash again.
* **The offline README** names the delegate among the scene's clients, and a USD stage among what
  moya reads. The docs index's row of the moya manual names USD and Blender.
* **The roadmap's section 12 says it is done.**
* **Two defects are in TODO.md**: a product's file is read at the first frame alone, so a
  `productName` sampled over time writes every frame to the first frame's file, and a mesh warns
  of the `normals`, `velocities` and `accelerations` it never authored.

## Outcome

Closed on 2026-12-07. moya is a Hydra render delegate, hdMoya, built against the tree's OpenUSD
with Hydra and no OpenGL, and against Blender 5.3's OpenUSD as an add-on. It reads a stage's
cameras, render settings, products and vars, meshes, subdivision surfaces, curves, points,
quadrics, instancers, materials, lights, volumes and motion over the shutter into moya's scene,
through the builders the RIB client and the editor use. A host that edits the stage edits a
running render. moya.exe renders a USD file through it, and each reference scene's stage makes
the scene its RIB file makes.

* **What turned out differently.** The delegate makes camera Sprims after all, since Blender's
  task finds the camera a pass looks through as one. Blender's process already holds four
  libraries of the names moya loads, so the add-on's module loads its own from a private
  assembly, `hdMoya.shared`, through a manifest.
* **What was left open.** The two defects step 23 found are in TODO.md. What the delegate leaves
  out by design is in Hydra.md, each with its reason.
