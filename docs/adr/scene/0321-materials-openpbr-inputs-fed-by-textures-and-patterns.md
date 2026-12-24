# ADR-0321: Materials: OpenPBR inputs fed by textures and patterns

**Status**: accepted
**Date**: 2026-12-20
**Tags**: materials, editor, offline, interchange, rendering
**Documented in**: `docs/api/Materials.md`, written with the library

## Context

The editor, moya and the realtime renderer need one description of a surface's look. Texture
sets from painters, glTF's materials and Blender's Principled BSDF all arrive as one shading
model's inputs, most now OpenPBR Surface's, each fed by a constant or a texture. Procedural looks
need patterns, which MaterialX describes as graphs of nodes, and moya already compiles MaterialX.
The editor edits through named, undoable commands that scripts call, and a later shot will
override one value of a material it references. Every game links the api libraries, and a game
reads materials without compiling MaterialX.

## Decision

A material has a surface, a displacement and a volume, with OpenPBR Surface as its surface by
default, and each input is a constant, a texture, a mesh attribute or a pattern's output. Only
the inputs an artist sets are stored, by OpenPBR's names, and the rest take the specification's
defaults. The material, its inputs and its patterns are plain data in an api library with no
MaterialX, and a library beside it reads and writes them as MaterialX documents and checks them
against MaterialX's definitions.

## Alternatives

### Every material a MaterialX graph
- **For**: The most general form. It is what Houdini's material builders and Maya's LookdevX
  hold, what moya compiles, and what USD and MaterialX files hold without translation.
- **Against**: The common case, a texture set, becomes a graph to edit. Every command, script
  call and override addresses a node path, and the properties panel is built from each graph.
  glTF's export and a realtime shader that reads parameters must find the parameters in the graph.
- **Rejected because**: A material of inputs writes as a graph with one surface node without
  loss, while a graph reads back as inputs only by matching its shape.

### A template graph with instances
- **For**: Unreal's material instances, Unity's material variants and Omniverse's OpenPBR
  template give many looks from one graph, each overriding a promoted value.
- **Against**: It puts a second inheritance inside the material, beside the references and
  overrides a shot will use for assets.
- **Rejected because**: A referenced material with its inputs overridden is already an instance.

### Fixed parameters with textures only
- **For**: The smallest model, as glTF's core, Godot's standard material and Unity's Lit hold it.
- **Against**: It cannot hold a procedural pattern.
- **Rejected because**: The editor's Shading workspace and the roadmap's later looks need
  patterns.

### MaterialX in the core library
- **For**: One library, with graphs checked against MaterialX wherever a material is read.
- **Against**: Every game that reads a material links MaterialX.
- **Rejected because**: A game needs the data, not the graph's definitions.

## Consequences

- **Gains**:
  - An input is a command, a script path, a row of the properties panel and a point of override,
    all under OpenPBR's name.
  - Texture sets and glTF's materials map onto inputs one to one, and a realtime shader can read
    the inputs without generating code.
  - A surface other than OpenPBR, such as hair, is a different surface on the same terminals.
  - Storing only what is set keeps "unset" apart from "set to the default".
- **Costs**:
  - Patterns are a second structure that feeds the first, with node names that must stay
    unique in the material.
  - A graph read from a file whose surface is not OpenPBR is converted onto OpenPBR.
  - The core's table of OpenPBR's inputs is a copy of MaterialX's definition, held to it by a
    test.
- **Revisit when**: Most imported looks arrive as graphs whose surfaces cannot be converted onto
  OpenPBR, or OpenPBR is replaced as the shared surface.
