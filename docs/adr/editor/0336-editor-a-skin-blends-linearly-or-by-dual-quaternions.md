# ADR-0336: Editor: a skin blends linearly or by dual quaternions

**Status**: accepted
**Date**: 2026-12-26
**Tags**: editor, skinning, interchange
**Amends**: [ADR-0333](0333-editor-exports-bake-only-the-deformation-a-format-lacks.md)
**Documented in**: [editor/Scene.md](../../editor/Scene.md#skins)

## Context

A skin moves a point by a blend of its joints' motions. A linear blend is what glTF and the engine
play, and it makes a limb thinner where a joint twists far: a tube twisted by 90 degrees between two
joints keeps half its cross-section. Blending the motions as dual quaternions keeps the tube round,
and makes a bend bulge. UsdSkel can name either method for a mesh, and neither format can hold a mix
of the two. Under ADR-0333 an export bakes what a format lacks, so a dual quaternion skin would
reach glTF as fitted targets that a game cannot pose.

## Decision

A skin blends linearly unless it is set to dual quaternions, which each skin chooses for all its
points. glTF is given a dual quaternion skin as a linear one, with its joints and weights, and a
note gives the greatest distance between the two shapes. USD is given the method the skin has.

## Alternatives

### Linear blending alone
- **For**: Every format and the engine play it, so the editor, a game and a file always agree.
- **Against**: A shoulder or a forearm that twists far needs extra joints to share the twist. A USD
  file that names dual quaternions reads as another shape.
- **Rejected because**: A film character is rendered from the editor, and its shape should not be
  held to what a game plays.

### Both methods, mixed by a value on each point
- **For**: Maya's and Houdini's form. An artist keeps the volume of a twist and avoids the bulge of
  a bend on one mesh.
- **Against**: No format holds the mix, so a file always differs from the editor. The value has to
  be painted, saved and carried through every modelling operation.
- **Rejected because**: It adds a second map to paint on every character, and nothing outside the
  editor can read it. A mix can be added later without changing a skin that has none.

### A dual quaternion skin baked for glTF
- **For**: ADR-0333's own rule. The file shows the shape the editor shows.
- **Against**: The mesh no longer follows its joints. A game cannot blend or retarget its animation,
  and a long one needs many targets.
- **Rejected because**: A character is exported to a game to be posed there, and the difference in
  shape is smaller than the loss of its skin.

### A dual quaternion skin written to glTF with no note
- **For**: Blender's form. The file is the same, and the export reports less.
- **Against**: The shape changes and nobody is told.
- **Rejected because**: An artist can add twist joints or choose the linear method, but only after
  learning that the two differ.

## Consequences

- **Gains**:
  - A new skin looks the same in the editor, in a glTF file and in a game with four influences to a
    point.
  - A limb that twists keeps its volume in a render without added joints, when its skin is set so.
  - A skin read from USD keeps its method, and one written to USD is posed there as in the editor.
  - Every skin reaches glTF as a skin, which a game can pose.
- **Costs**:
  - A dual quaternion skin has another shape in glTF and in a game than in the editor.
  - The choice is for a whole skin, so a mesh that twists in one place and bends in another gets the
    bulge with the volume.
  - Dual quaternions blend only a turn and a move. A joint's scale and shear are blended linearly
    beside them, so a scaled joint costs more to compute.
  - The export works out both shapes at each frame to say how far they differ.
- **Revisit when**: a format or the engine gains dual quaternions or a mix of the two methods, or
  artists need both on one mesh.
