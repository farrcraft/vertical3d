# ADR-0343: Editor: a figure shows its own colours unless lit

**Status**: accepted
**Date**: 2026-12-24
**Tags**: editor, offline, materials, lighting
**Documented in**: [editor/Rendering.md](../../editor/Rendering.md#what-is-rendered)

## Context

A cut-out figure is painted with its light and shade already in it, and the editor's views show it
as painted. A render lights every surface. One figure belongs to a flat 2D film, and another stands
among 3D items that darken at night. moya can show a colour that no light changes only as a surface
that glows, and what glows lights the scene, from its clear corners and from parts hidden behind
others too. An additive part adds its light and hides nothing, so one that is lit returns more
light than it receives.

## Decision

Each figure has a switch for whether the scene lights it, off for a new figure. Unlit, it shows its
own colours: the camera sees them directly, in reflections and through glass, but they do not light
the scene, and the figure still casts a shadow. Lit, it is a matte surface on both sides, except
that an additive part always shows its own colour.

## Alternatives

### Always its own colours
- **For**: Right for a 2D film, the same under any light, and without noise.
- **Against**: The figure stays bright in a dark scene, and no shadow falls on it.
- **Rejected because**: A figure among 3D items could never look as if it stood there.

### Always lit
- **For**: The figure takes the light, colour and shadows of the scene it is in.
- **Against**: Its colours are the painted ones under one strength of light alone. Being flat, it
  brightens or darkens as a whole when a light turns, and with no light it is black.
- **Rejected because**: A 2D film would need lights arranged only to get its paint back.

### The switch, on for a new figure
- **For**: Blender's Grease Pencil and Unity's 2D sprites start lit. A figure placed in a 3D scene
  fits at once.
- **Against**: A new scene that holds only a figure renders black.
- **Rejected because**: The first render of a figure should show what the view shows.

### An amount of light from 0 to 1
- **For**: It holds all the switch does, and a figure could dim at night without going black.
- **Against**: Between the ends a figure is neither its painted colours nor lit as its surroundings
  are, and the amount has to be judged again in each scene.
- **Rejected because**: No tool that was read offers it, and a switch can become an amount later.

### An unlit figure that lights the scene
- **For**: Nothing is added to moya, and any renderer does the same. In a bright scene the glow is
  about what a lit white card gives back.
- **Against**: In a dark scene the figure is a lamp. Its clear corners and hidden parts light the
  floor as if they were seen.
- **Rejected because**: Its colours are a picture and not a source of light.

## Consequences

- **Gains**:
  - A figure renders in its painted colours with no lights in the scene and no setting changed.
  - The same figure can be lit when it stands among 3D items.
  - Unlit colours have no noise from the lights, and nothing hidden or clear affects the scene.
  - A glow is as bright on a lit figure at night as by day.
- **Costs**:
  - Every device of moya gains a surface that is seen and lights nothing, and OptiX cannot be run
    here to verify it.
  - An unlit figure shows no shadow that falls on it, and lights no floor beside it.
  - A glow lights nothing. An artist adds a light where it should.
  - A shine painted as an additive part stays bright in the dark. Painted as screen or normal, it
    follows the figure.
  - Another renderer that reads the RIB or the stage sees a glowing surface, which lights its scene.
  - The engine's glTF extension gains an optional field for the switch, so that a figure read back
    keeps it. A game may ignore it, and other tools do.
  - A display view that maps tones changes paint like any other colour. The default one shows white
    paint as a light grey, so a render matches the views only through one that does not.
  - **Not verified**: the surface that lights nothing has not been built, and textured parts,
    mirrors and the GPUs have not been rendered.
- **Revisit when**: artists ask for a figure lit in part, or for one that lights the scene.
