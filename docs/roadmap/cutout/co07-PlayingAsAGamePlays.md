# CO7. Playing as a Game Plays

Milestone 7 of the [cut-out authoring roadmap](../CutOutAuthoring.md). A preview plays a rig's
clips on layers through the engine's mixer, so the rig is judged as a game will play it.

- **Gated by**: nothing.
- **Needs**: [CO5](co05-KeysARigNeeds.md), and the clips of
  [M8](../production/m08-ConstraintsIkAndClips.md).
- **Leads to**: nothing.

## What exists

- **The engine mixes a rig's clips** on layers, with weights, fades for each pair of clips, masks,
  additive layers, queued clips and events, as
  [Animation.md](../../api/Animation.md#a-rig-through-a-mixer) describes.
- **The editor has one timeline for each document**, and no clips. An import puts one clip on it.
  M8 gives the editor clips.
- **`api/audio` plays sound.** The editor does not link it.
- **A view shows a figure at the current frame**, and plays the timeline.

## What it needs

- **A preview area** that plays a figure's clips through the engine's mixer and draws them as a
  view does. It changes nothing in the document while it plays.
- **Layers in the preview**: a clip for each, with its weight, mask, additive setting and loop.
- **Fade times for pairs of clips**, set by the artist and kept with the figure.
- **Events shown as they fire**, and their sounds played.
- **The mixer's thresholds**, for the attachments, draw order and events of a clip that fades out.

## Decisions

None. A choice that turns out to be hard to reverse, such as whether an exported file carries the
fade times, gets an ADR in the milestone's plan.

## Done when

A figure walks on one layer and waves on another, masked to its arm. The walk fades into a run at
the time set for the pair, and each footstep is heard. A demo given the same clips, layers and
times draws the same parts at each step.
