# M17. Review

Milestone 17 of the [production suite roadmap](../ProductionSuite.md). Renders reach the open
review players as movies and OTIO, for dailies watched outside the editor. Inside it, the render
view keeps snapshots to compare while lighting. A denoised sequence plays without flicker.

- **Gated by**: what the suite writes for OTIO.
- **Needs**: [M9](m09-Layout.md), for sequences, shots and OTIO.
- **Leads to**: nothing.

## What exists

- **The render view shows four channels**: the beauty, the denoised beauty, albedo and normal.
  moya writes many more channels, and the view shows none of them. There are no snapshots and no
  wipe. [editor/Rendering.md](../../editor/Rendering.md) describes the view.
- **Colour goes through OpenColorIO.** moya's working space is the configuration's scene-linear
  space. The editor shows the beauty through the configuration's default display and view, at 8
  bits. [offline/Colour.md](../../offline/Colour.md) describes it.
- **Pictures are EXR, deep EXR or PNG.** Nothing in the tree writes a movie.
- **Denoising is one picture at a time.** moya's
  [denoise/Denoiser.h](../../../moya/libmoya/denoise/Denoiser.h) runs OIDN's `RT` filter on the
  CPU, HIP and CUDA devices. Nothing is temporal.

[ADR-0154](../../adr/editor/0154-editor-the-render-view-is-an-editor-in-an-area-or-a-window.md)
makes the render view an area editor.

## What it needs

- **Movies** of a shot's frames, encoded through FFmpeg, through a colour transform, with audio.
- **OTIO for dailies**: a sequence's shots and their latest versions, which OpenRV, xSTUDIO and
  mrv2 read.
- **Snapshots in the render view**: a render kept with its settings, listed, and compared with
  the live render by wipe or by difference.
- **Any channel in the render view**: every AOV and light group moya writes, through the colour
  transform.
- **Temporal stability**: a sequence denoised without flicker, with a measure of flicker between
  frames that a test holds.

## Decisions

- **What the suite writes for OTIO**, shared with [M9](m09-Layout.md).
- **How a sequence is denoised without flicker**: a temporal denoiser of moya's own, or OIDN's
  when it is released. It goes in [MoyaRebuild.md](../MoyaRebuild.md) if it becomes moya's work.

## Done when

A sequence's dailies play in OpenRV from its OTIO through the show's colour configuration. Two
snapshots of a shot compare by wipe in the render view. A denoised sequence passes a flicker test
that the milestone's plan states.
