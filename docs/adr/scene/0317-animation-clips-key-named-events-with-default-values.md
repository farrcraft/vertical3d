# ADR-0317: Animation: clips key named events with default values

**Status**: accepted
**Date**: 2026-12-20
**Tags**: animation, assets, audio
**Amends**: [ADR-0313](0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md)
**Documented in**: [api/Animation.md](../../api/Animation.md), [api/Models.md](../../api/Models.md)

## Context

A game times footsteps, sounds and hits to a clip, and today it names those times itself because
no clip holds an event. Spine defines an event once, with defaults that its keys override. Unity
gives each key a function name and one value of each kind, Unreal's events are typed objects, and
Godot's call a method with arguments. glTF has no convention for events, so a file has to carry
them in the engine's own extension. When clips mix, an event from a clip fading out can fire as
well as the incoming clip's, or a weight threshold can drop the incoming clip's first keys.

## Decision

A model or rig defines each event once by a unique name, with integer, number and text defaults
and an optional sound, and a key may override each value. A step
reports every key it passed on every layer and every loop, by time and then by layer, and an entry
fading out reports only below its event threshold, zero by default. The mixer plays no sound
itself, and the engine's glTF extension carries the events.

## Alternatives

### Each key holds its own values
- **For**: Unity does this. There is no list of events to keep beside the clips.
- **Against**: There are no shared defaults. A name typed wrong makes a new event, and nothing
  lists a figure's events for an editor to offer.
- **Rejected because**: An event defined once is checked, listed and defaulted in one place.

### Typed event objects, and events with a duration
- **For**: Unreal does this. An event carries its own behaviour, and a window has a start and an
  end.
- **Against**: Behaviour is code, which a file cannot hold. A window is two events.
- **Rejected because**: An event in a file has to be data.

### A method name with arguments
- **For**: Godot does this. Any call with any arguments can be keyed.
- **Against**: A clip calls the game's code by name, with values of no fixed type.
- **Rejected because**: A name with typed values reaches the game as data it can check.

### Events reported above a weight
- **For**: Unreal and Godot do this. One rule covers fades and lightly weighted layers alike.
- **Against**: An incoming clip starts at a low weight, so its first keys, such as a footstep at
  its start, are lost.
- **Rejected because**: A fade's direction, not its weight, says which clip owns the moment.

### Every playing clip reports
- **For**: Unity does this. Nothing is ever lost.
- **Against**: Both clips of a fade report the same footstep, and every game filters events by
  weight by hand.
- **Rejected because**: Which clip is leaving is known only inside the mixer.

### The mixer plays a sound event
- **For**: A sound keyed in a clip plays with nothing written by the game.
- **Against**: Animation then depends on audio, and the game no longer places or mixes the
  sound.
- **Rejected because**: Spine's runtimes leave sounds to the game too, which hands the event to
  `api/audio`.

## Consequences

- **Gains**:
  - Events read from Spine-shaped figures and from Blender's timeline markers without loss.
  - A game reacts to events inside `simulate()`, from a list, in order.
  - A fade does not report a footstep twice.
- **Costs**:
  - An event carries three values of fixed kinds, and anything else is packed into the text.
  - A layer at a low weight still reports its events, so a game that cares filters them by
    layer.
  - A key in a clip that has just begun fading out is lost unless the entry raises its
    threshold.
- **Revisit when**: glTF gains a standard for timed events, or a game needs a value that the three
  kinds cannot carry.
