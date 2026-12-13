# M9. Layout

Milestone 9 of the [production suite roadmap](../ProductionSuite.md). The editor gains a layout
workspace: a sequence of shots, each with a physical camera and a frame range, cut from an OTIO
edit and written back to one. Each shot shows its animatic's plates and audio, and records a
playblast.

- **Gated by**: what the suite writes for OTIO.
- **Needs**: [M5](m05-ShotsFromSharedAssets.md), because each shot references published assets.
- **Leads to**: [M17](m17-Review.md) and [M19](m19-Boards.md).

## What exists

- **The editor's camera has no physical lens.** `Camera::Lens` in
  [vertical3d/src/scene/item/Camera.h](../../../vertical3d/src/scene/item/Camera.h) holds a
  projection, a field of view, an extent and clipping planes. The `SceneTranslator` passes the
  projection and the field of view to moya. The RIB export writes no `DepthOfField`.
- **moya has depth of field.** Its `Lens::Focus` holds an f-stop, a focal length and a focal
  distance. Hydra reads a USD camera's aperture, focal length, f-stop and focus distance, and RIB
  reads `DepthOfField`.
- **A document has one timeline.** `scene::Timeline` in
  [vertical3d/src/scene/Timeline.h](../../../vertical3d/src/scene/Timeline.h) holds a rate, a
  start, an end, the current frame and auto key. There is no sequence and no shot.
- **There are no image plates.** `api/audio` plays sound, and the editor does not link it.
- **There is no playblast.** The engine captures one frame to PNG from the command line, through
  `requestCapture()` in [api/engine/Engine.h](../../../api/engine/Engine.h).
- **There is no OTIO** in the tree.

[editor/Scene.md](../../editor/Scene.md) describes cameras, and
[editor/Animation.md](../../editor/Animation.md) the timeline.

## What it needs

- **Physical cameras**: a filmback, a focal length, a focus distance and an aperture, keyable,
  with the field of view derived from them. moya's depth of field uses them, through the
  `SceneTranslator` and the RIB export.
- **Sequences and shots**: a sequence of shots, each with its camera, its frame range and its
  document, shown in a layout workspace.
- **OTIO** read and written through OTIO's C++ library: a sequence cut from an edit, and the
  edit written back with each shot's range and version.
- **Image plates** on a camera, from an image or a sequence, shown in its view.
- **Audio** from the animatic, played with the timeline and scrubbed.
- **Playblasts**: each shot recorded from its camera through the realtime view to a movie, with
  its audio.

## Decisions

- **What the suite writes for OTIO**: how a shot maps to a clip, how its version is named, and
  which media references it writes.

## Done when

The opening sequence is cut from an OTIO edit, and each shot plays with its camera and range. A
range changed in the editor reaches an OTIO file that Kdenlive and Resolve read with the change.
Each shot playblasts to a movie.
