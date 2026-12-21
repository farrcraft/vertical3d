# ADR-0316: Animation: a mixer plays clips on a stack of layers

**Status**: accepted
**Date**: 2026-12-20
**Tags**: animation, ecs, skinning
**Amends**: [ADR-0070](0070-animation-cpu-sampling-playback-on-the-fixed-step.md)
**Documented in**: [api/Animation.md](../../api/Animation.md), [api/ECS.md](../../api/ECS.md)

## Context

A game plays several clips on one skeleton or rig at once, such as a wave over a walk and a breath
over both, each fading in and out on its own. One clip plays at a time today, fading from one
other, and a clip started during a fade drops the clip being faded from. Simulation runs on a
fixed step, the playback state is drawn between steps rather than the pose, and which clip plays
is the game's choice. A rig's attachments and draw order cannot be blended, so a fade has to say
whose keys hold. Spine, ozz-animation and DragonBones mix clips on a stack of layers, while
Godot's `AnimationTree`, Unreal's animation graph and Unity's Playables mix them in a graph of
blend nodes.

## Decision

A mixer in `api/animation` holds layers applied from lowest to highest, each playing one entry at
a time with its own weight, weight for each joint, timing, additive flag and fade. The fade's
length is set by the entry, by a table of clip pairs, or by a default, and is eased by a curve. A
clip started during a fade joins a chain of fading entries, where an outgoing entry's attachments
and draw order hold below its thresholds. The mixer reports each step as a list of notices the
game reads afterwards, and its component replaces `Playback`.

## Alternatives

### A graph of blend nodes
- **For**: Blend spaces, transitions and conditions are held as data, and the editor could draw
  them.
- **Against**: A graph's nodes decide which clip plays, so it is a state machine in the api. Its
  state is spread through its nodes, which makes it hard to draw between steps, and a wave over a
  walk needs a filtered blend node built before either clip plays.
- **Rejected because**: A graph can be built on a stack later, as Godot's `AnimationTree` and
  Unity's Playables share a mixer underneath, and the stack alone leaves choosing a clip to the
  game.

### Layers that each hold a state machine
- **For**: Unity's Animator and Rive work this way, and artists know it.
- **Against**: It decides transitions in the api, before any game here has written its own.
- **Rejected because**: The stack leaves room for a state machine on each layer when two games
  need the same one.

### Fading from the pose an interrupted fade had reached
- **For**: Unity does this. Only one fade runs at a time, so the cost is bounded.
- **Against**: The outgoing motion stops dead, and a stored pose has to be kept and drawn between
  steps.
- **Rejected because**: A chain keeps every outgoing clip moving, and stays as state that can be
  drawn between steps.

### Inertialization
- **For**: Unreal does this. The change is smooth, and the outgoing clip is no longer sampled.
- **Against**: It works on the final pose and its velocity. It cannot see a layer, a mask or a
  rig's attachments.
- **Rejected because**: It cannot hold a rig's discrete keys. It can be added later as a pass
  over the mixer's pose.

### Listeners called during the step
- **For**: Spine's runtimes and Godot's signals do this. A game reacts where the change happens.
- **Against**: The game's code runs inside the mixer's step. A listener that changes the mixer
  re-enters it, which Spine warns can recurse without end.
- **Rejected because**: A list read after the step keeps the step deterministic, and a game can
  build listeners on it.

### The entry with more weight gives the discrete keys
- **For**: The rig's blend does this already, with nothing to set.
- **Against**: The keys always change at the middle of a fade, and an entry cannot change that.
- **Rejected because**: A threshold of one half gives the same result, and thresholds hold
  Spine's model, which the rigs follow.

### `Playback` kept beside the mixer
- **For**: A game that plays one clip keeps its code as it is.
- **Against**: Two components play clips, with two ways to fade and two ways to draw between
  steps.
- **Rejected because**: A mixer with one layer is `Playback`.

## Consequences

- **Gains**:
  - A wave over a walk is two calls, and a breath over both is a third, with no graph built
    first.
  - The same mixer plays a model's skeleton and a cut-out rig.
  - A clip started at any moment changes the pose continuously.
  - What the mixer did reaches the game inside `simulate()`, in order, on the fixed step.
- **Costs**:
  - Each interrupted fade adds an entry to a chain, and each entry is sampled every frame until
    the fade ends.
  - A joint mask is a weight for every joint, held by each entry that uses one.
  - A blend driven by a value, such as walk to run by speed, is written by the game as two
    weighted layers.
  - Every caller of `Playback` moves to the mixer's component.
  - A game that misses a step's notices does not get them again.
- **Revisit when**: Two games write the same clip selection over the mixer, or a chain of fading
  entries shows in a profile.
