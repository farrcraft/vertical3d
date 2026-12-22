# ADR-0328: Animation: a kind of constraint is a class

**Status**: accepted
**Date**: 2026-12-21
**Tags**: animation, assets, editor, interchange, skinning
**Documented in**: [api/Animation.md](../../api/Animation.md)

## Context

A skeleton or a rig lists constraints of several kinds, such as IK, a path and a spring, and solves
them in order
([ADR-0318](0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md)). Solving treats
every kind alike, while a file's reader, a writer and the editor each need one kind's settings.
Games pose joints in ways the engine does not foresee, such as a turret with limits of its own.
A rig's attachments, which are also of several kinds, are a closed variant of plain records.

## Decision

A kind of constraint is a class derived from `constraint::Solver` for a skeleton, or from
`rig::constraint::Solver` for a rig, which holds its settings and solves itself. A game adds a kind
by deriving its own class and listing it among the engine's.

## Alternatives

### A closed variant of plain settings
- **For**: The compiler checks that the solver, the reader, the writer and the editor each handle
  every kind. Settings are plain values, to copy, compare and edit in place. A rig's attachments
  are held this way. Spine's JSON reader likewise switches over a fixed list of five types.
- **Against**: Only a change to the engine adds a kind. A game with a rule of its own has to pose
  joints before or after the whole list, never between two of its constraints.
- **Rejected because**: A game's own rule often has to solve between two of the engine's, such as
  before the IK that follows it. Godot, Unity and Unreal each give a base to derive from for this.

### A variant with one alternative that holds a game's class
- **For**: The compiler checks the engine's kinds, and a game can still add one.
- **Against**: There are two ways to write a kind, and every reader of the list handles both. The
  game's alternative is as opaque to a writer or an editor as a class is.
- **Rejected because**: It keeps the cost of the class for a game's kinds, and adds a second form.

## Consequences

- **Gains**:
  - A game's kind solves anywhere in the list, and is weighted, keyed, masked, mixed and checked for
    its order as the engine's are.
  - A kind's settings and its solving are in one place, and a new kind changes no code that solves.
  - The editor can bake any kind to keys, since that needs only the solved pose.
- **Costs**:
  - The compiler does not list the kinds. A kind left out of the reader, the writer or the editor
    still builds, so a test has to find it.
  - A writer or an editor holds only the base class, and has to test for each kind at run time to
    reach its settings. It has to report a kind it does not recognise, or the constraint is lost
    without a word.
  - A game's kind is not in a file or in the editor's panels unless the game supplies code for both.
    Unreal pairs each such node with a second class for its editor.
  - The base gives a number or a switch only by its index. Its name and range have to come from the
    kind.
  - Figures share a constraint that cannot be changed, so an editor makes a new one for each edit of
    its settings.
  - A kind that works on both a skeleton and a rig is two classes.
- **Revisit when**: kinds left out of a reader or an editor cause faults while no game adds its own,
  or the engine gains one description of settings that they all read.
