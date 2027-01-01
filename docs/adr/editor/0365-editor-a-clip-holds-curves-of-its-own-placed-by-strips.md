# ADR-0365: Editor: a clip holds curves of its own, placed by strips

**Status**: accepted
**Date**: 2027-01-01
**Tags**: editor, animation, files
**Documented in**: [editor/Animation.md](../../editor/Animation.md)

## Context

A clip is a walk or a turn that is placed on the timeline, moved, repeated and blended with another.
It is also what a game plays by name. The document has one set of curves, each on one property of
one item ([ADR-0105](0105-editor-animation-is-scalar-curves-on-item-properties.md)). The form of a
clip is saved in every document. Cut-out figures will key things that are not numbers, and play
clips through the engine's mixer.

## Decision

A clip is a named record of the document with curves of its own, each named by an item and a
property as the timeline's are. A strip places a clip on the timeline and holds no keys. A property
keyed on the timeline itself shows those keys, and no strip moves it.

## Alternatives

### A clip is a named range of the one timeline
- **For**: There is nothing new to edit and nothing is copied. It is enough for export alone.
- **Against**: The walk sits on the timeline and plays as part of the shot. Moving keys changes a
  clip by accident. A strip would read the timeline that it is placed on.
- **Rejected because**: A strip would play keys that the shot already plays.

### Each clip is a whole timeline, and one is current
- **For**: It is simple to think about, and close to how a game's clips are made. MotionBuilder's
  takes are containers of this kind.
- **Against**: One take replaces another, so blending needs something above them. MotionBuilder has
  a separate Story window that places clips on tracks.
- **Rejected because**: Clips have to blend, as a walk does into a turn.

### A clip holds the engine's form, a pose of each joint over time
- **For**: What plays is what a game plays, and the blend is the mixer's own.
- **Against**: Cameras, lights and weights have no place in it. Slopes, and angles past a turn, are
  lost.
- **Rejected because**: The graph editor would have nothing to edit.

## Consequences

- **Gains**:
  - One walk is placed many times and corrected once.
  - The editors and the key commands work on a clip as they do on the timeline.
  - Whatever the timeline learns to key, a clip can hold.
  - Each clip exports as one named animation.
  - The form is a known one. Blender's strips are instances of actions, and the action being edited
    lies over them. Maya's clips are instances of a source, and a change to the source changes each.
  - A property can be keyed over a strip. Maya's Time Editor refuses a key on what a clip drives
    until it is muted or given a layer.
- **Costs**:
  - The animator has to know whether a clip or the timeline is being edited, and the editor has to
    show which.
  - A key left on the timeline hides what a strip does to that property.
  - A clip belongs to its items. Using it on another character takes a command that matches joints
    by name.
- **Revisit when**: clips have to be shared between documents or characters, or animation layers are
  added.
