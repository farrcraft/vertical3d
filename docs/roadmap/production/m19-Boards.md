# M19. Boards

Milestone 19 of the [production suite roadmap](../ProductionSuite.md). Storyboards drawn in outside
tools come in as an animatic's OTIO and cut the layout's sequence, with each panel shown as a
plate. Rough boards and notes can be drawn over the scene in a view. A storyboard application of
the suite's own is not needed.

- **Gated by**: what the suite writes for OTIO.
- **Needs**: [M9](m09-Layout.md), for sequences, plates and OTIO.
- **Leads to**: nothing.

## What exists

- **There are no image plates**, no drawing over the views and no OTIO in the tree.
- **The views draw overlays.** `ViewOverlay` in
  [vertical3d/src/view/ViewOverlay.h](../../../vertical3d/src/view/ViewOverlay.h) draws the
  manipulators and the view's notices. [editor/PickingAndManipulators.md](../../editor/PickingAndManipulators.md)
  describes them.
- **thorvg rasterises vector drawings** in the tree, for the editor's SVG icons.

## What it needs

- **An animatic read in**: its OTIO cuts the layout workspace's sequence, making a shot for each
  panel or group of panels with its timing.
- **Panels as plates**: each shot shows its board on its camera, from [M9](m09-Layout.md)'s
  plates.
- **Drawing over the scene**: strokes in a view, held on a frame and a camera, kept in the shot's
  document, as Grease Pencil does.
- **Strokes in playblasts**, so notes reach review.

## Decisions

- **What the suite writes for OTIO**, shared with [M9](m09-Layout.md).
- **How a stroke is stored**: in the view's space or in the scene's. A choice for the milestone's
  plan, with an ADR if it is hard to reverse.

## Done when

An animatic of the opening, drawn in Krita and cut in Kdenlive, makes the sequence's shots with
their timing and panels. A note drawn over a view stays on its frame and its camera.
