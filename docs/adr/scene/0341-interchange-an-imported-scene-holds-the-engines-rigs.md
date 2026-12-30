# ADR-0341: Interchange: an imported scene holds the engine's rigs

**Status**: accepted
**Date**: 2026-12-24
**Tags**: interchange, animation, assets, editor
**Amends**: [ADR-0123](0123-interchange-file-readers-fill-a-neutral-scene.md), [ADR-0313](0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md)
**Documented in**: [api/Interchange.md](../../api/Interchange.md#the-scene)

## Context

A cut-out rig is stored in glTF, with the engine's extension `V3D_rig` for what glTF lacks. Games
load it as the engine's rig and its clips. The editor has to read the same files and write them, and
[ADR-0332](../editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md) has its export
start from the engine's rig. Its imports go through a neutral scene that
belongs to no format, which has no form for a rig. Rigs come from Blender today, and later from the
editor and any other tool, and a file can hold several beside 3D meshes.

## Decision

The neutral scene lists each cut-out figure as the engine's own rig, with its clips by name and the
scene node of each joint. One library reads and writes `V3D_rig`, and both the games' loader and the
editor's glTF import and export use it. The engine's rig gains what it lacks of a file: the names of
a mesh's deform shapes, and the part of its image a mesh stands for.

## Alternatives

### A rig in the scene's own terms
- **For**: 3D skins have this form, so a weighted part would share their code. It would keep a
  mesh's shape names and UVs as the file has them. Unreal's Interchange turns every file into nodes
  of its own this way.
- **Against**: A rig has three forms, and each slot, key and constraint is translated twice. The
  rules that turn a file's keys into what a slot shows, and into a draw order, are written twice.
- **Rejected because**: 3D skins have a neutral form since the engine's skeleton holds less than a
  file does. The engine's rig was made to hold all of one.

### The games' loader beside the import
- **For**: Nothing is read by two sets of code, and the neutral scene does not change.
- **Against**: Two readings of one file have to be matched joint by joint, and other items hang
  from those joints. The writer has no place beside its reader.
- **Rejected because**: A figure and the scene around it are one import.

### The file's own records, kept as written
- **For**: The only form that could keep fields the editor has no use for. Reader and writer share
  one description of the file.
- **Against**: It checks the shape of a file and not what it means, so a game and the editor each
  still work out the clips and the draw order.
- **Rejected because**: What the two must agree on is the meaning.

## Consequences

- **Gains**:
  - A rig the editor accepts is one a game accepts, and is refused for the same reason.
  - Clips, constraints and events reach the editor in the form its preview plays.
  - What the editor writes is checked by the code a game reads it with.
  - A game that plays rigs links nothing large for it, and no MaterialX.
- **Costs**:
  - A change to the engine's rig changes the import and the export with it.
  - The neutral scene depends on the animation library, and holds one thing in an engine's terms.
  - Skins have two forms in one scene: a neutral one for 3D meshes, and the rig's for a figure.
  - Fields of the extension that the engine has no place for are lost when a file is read and
    written.
  - The extension gains an optional field for a mesh's part of its image. Without it, a file gives
    back a part cropped to what the mesh covers.
  - A file names its joints, slots and skins and gives them no ids, so one read again is matched by
    name. A renamed joint is a new one.
  - **Not verified**: a constraint of each kind written back, and a rig sent through Blender, whose
    exporter does not write the extension.
- **Revisit when**: another format has to carry slots and skins of attachments, or the engine's rig
  leaves out something artists need in a file.
