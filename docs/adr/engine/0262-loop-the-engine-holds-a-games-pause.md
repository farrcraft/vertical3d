# ADR-0262: Loop: the engine holds a game's pause

**Status**: accepted
**Date**: 2026-11-24
**Tags**: loop, input, shell, apps
**Documented in**: [Loop.md](../../api/engine/Loop.md)

## Context

A game paused under its menu stops its simulation and the commands that play it. The menu's own
commands still run, and a key let go behind the menu must not stay held. Copies of this rule in
each game have drifted, so a camera turns behind one menu and one game alone lets a release
through. The engine already owns the loop that calls `simulate()` and the one registry every
command runs through. Godot and Unreal hold the pause in the engine with an opt-out per node or
binding, while Unity and Bevy stop the clock and leave input to the game.

## Decision

The engine holds whether the game is paused, and the shell's menu sets it as it opens and
closes. While the game is paused, the loop does not call `simulate()`, and the command registry
drops every command not registered to run while paused, except a key's release. A game keeps only
the parts of a pause that are its own, such as handing back the pointer or pausing its sound.

## Alternatives

### The game holds it, through one helper the shell gives
- **For**: each game keeps full control of what pauses, as a Unity game does, and the engine
  gains no state.
- **Against**: a game is right only if it uses the helper on every command and in its
  simulation. A command that bypasses it, or a game that forgets it, runs behind the menu.
- **Rejected because**: a rule each game has to remember is the rule that has already drifted.

### The engine stops the clock alone
- **For**: the smallest change. `simulate()` stops, as `FixedUpdate` does in Unity and Bevy when
  their clock is paused.
- **Against**: every command still runs behind the menu, so each game still gates its own input.
- **Rejected because**: ungated commands are most of what has drifted.

## Consequences

- **Gains**: a new game pauses correctly by doing nothing. What runs while paused is declared
  where its command is registered, and the engine's tests check the rule once for every game. No
  key is left held by a release the menu swallowed.
- **Costs**: the engine gains a state that every game shares. Input a game reads in `tick()`
  rather than through a command, such as the mouse wheel, has to check `paused()` itself. Sound is
  not paused by the engine, which does not depend on `audio`, so each game pauses its own buses.
- **Revisit when**: a game needs more than one kind of pause, such as a photo mode in which the
  camera moves and the world does not, which two states per command cannot express.
