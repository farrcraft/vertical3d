# ADR-0330: Animation: a rig's solved pose holds everything a clip poses

**Status**: accepted
**Date**: 2026-12-22
**Tags**: animation, assets
**Amends**: [ADR-0318](0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md)
**Documented in**: [api/Animation.md](../../api/Animation.md)

## Context

A slider poses a figure with one frame of a clip, chosen by a joint's turn or a number. A painted
face turns by swapping its parts, bending their meshes, fading their colours and reordering them as
much as by moving its joints. A rig's solved pose held joints alone, so a slider could apply only
the joints its clip keys. Constraints may not change the clips' pose. A frame's attachment, its draw
order and a constraint's switch cannot be mixed by a weight.

## Decision

A rig's solved pose holds what each slot shows, the draw order and the constraints' values as well
as the joints, and what draws the figure reads all of them there. A slider on a rig applies every
key of its clip that poses something, and leaves out events and resets, which belong to a clip that
plays. What can be mixed is mixed or added by the slider's weight, and what cannot is the frame's at
any weight above 0, whether the slider adds or not.

## Alternatives

### A slider that poses joints alone
- **For**: A solved pose stays a list of transforms, and every kind of constraint writes one kind of
  thing.
- **Against**: A painted face cannot turn by a slider. A file made for Spine, whose slider applies
  its whole animation, reads with parts of it missing.
- **Rejected because**: Turning a painted figure is the main use of a slider on a rig.

### Slots written back to the clips' pose
- **For**: Drawing goes on reading slots where it did, and nothing is copied.
- **Against**: A figure is solved in a step and again when drawn, so an added colour would be added
  twice.
- **Rejected because**: Solving has to give the same result however often it runs.

### What cannot be mixed changes at half the weight
- **For**: It matches a blend of two poses, which takes such a value from the heavier one.
- **Against**: A slider at a low weight would bend a mesh its slot does not show yet. A layer of a
  mixer changes these at any weight, so one clip would look different on a layer and in a slider.
  Spine's slider changes them at any weight.
- **Rejected because**: A slider lies over a pose as a layer does, so it follows a layer's rule.

## Consequences

- **Gains**:
  - One slider turns a painted figure, with its parts, meshes, colours and draw order.
  - A path constraint follows the path a slider listed before it shows.
  - A slider can turn on or steer the constraints listed after it.
  - A solved pose is all that drawing needs, so a figure cannot be drawn from two poses that differ.
- **Costs**:
  - Solving a rig copies its slots and deform weights each time, even with no slider.
  - An attachment jumps as a slider's weight leaves 0, and an author who fades a slider sees it.
  - A slider that keys a constraint listed before it, or itself, does nothing to it. The order check
    reads joints alone, so it does not report this.
  - A skeleton's slider still poses joints alone, so the two sliders differ in what they apply.
- **Revisit when**: a skeleton's clips key something besides joints that a slider should pose, or
  authors need a weight at which a slider's attachments change.
