# ADR-0282: Offline: a Hydra render pass runs a session on its own thread

**Status**: accepted
**Date**: 2026-12-05
**Tags**: offline, interchange
**Documented in**: [offline/Hydra.md](../../offline/Hydra.md)

## Context

A Hydra host calls a render pass's `Execute()` again and again until the pass says it has
converged, and checks between calls for a cancel or an edit. Blender calls it in a loop with no
sleep, and usdrecord sleeps a few milliseconds between calls. moya renders through a session
that runs passes on its caller's thread, takes edits from any thread, and drops the pass in
progress when an edit arrives. Hosts read the render buffers as linear values and apply their own
view, but a host with no colour management asks for 8 bits and shows them as they are. Some hosts
render a batch, where no one watches the first pictures, and others render interactively.

## Decision

hdMoya runs its session's passes on a thread of its own, and `Execute()` commits what the sync
gathered and returns at once. A float or integer render buffer holds the film's values with no
view applied, and an 8-bit buffer holds the beauty through the colour configuration's default
display and view, as a PNG output does. A batch and an interactive render take one path, and a
setting that is on unless a host turns it off chooses only whether coarse first pictures and
denoised previews are made.

## Alternatives

### One pass for each `Execute()`, on the caller's thread
- **For**: The host paces the render, and the delegate owns no thread.
- **Against**: A cancel or an edit waits for a whole pass, which can be long. A host that calls
  `Execute()` with no sleep spends its thread in moya, and no shipping delegate works this way.
- **Rejected because**: A host has to be able to cancel or edit at any moment.

### A batch rendered whole inside one `Execute()`
- **For**: hdPrman works this way in batch, with no thread and no progressive passes.
- **Against**: A host cannot cancel the render, since the call does not return until it ends.
  Batch and interactive renders take two paths, and the reference renders hold only one.
- **Rejected because**: The session already renders a batch, and moya keeps one path for both.

### 8-bit buffers of linear values clamped to one
- **For**: Cycles, Arnold and hdEmbree convert this way, and every format then holds the same
  values.
- **Against**: A host that asks for 8 bits has no view of its own, so it shows a picture too dark
  and clipped, unlike moya.exe's.
- **Rejected because**: An 8-bit buffer is a picture to show, and moya's picture is shown through
  its display and view.

### No distinction between a batch and an interactive render
- **For**: Cycles and hdEmbree make none, and the delegate has one fewer setting.
- **Against**: A batch pays for coarse passes and denoised previews that no one sees.
- **Rejected because**: The setting changes only what is shown while sampling, never the film, so
  it costs nothing in the oracle.

## Consequences

- **Gains**:
  - A host cancels, pauses and edits a render at any moment, and the pass in progress stops
    before the device's next block of work.
  - A render through Hydra, through moya.exe and through the editor runs the same session, so
    its film ends on the same bytes.
  - A host without colour management shows the picture moya.exe writes.
- **Costs**:
  - The delegate owns a thread, and writes the buffers from it while a host may read them, so
    each buffer needs a lock that `Map()` holds.
  - An 8-bit buffer and a float buffer of the same channel hold different values.
  - Blender does not say whether a render is a batch, so its final render makes previews too.
- **Revisit when**: OpenUSD gives Hydra 2.0 an interface for render passes and buffers, or a host
  starts to apply its own view to 8-bit buffers.
