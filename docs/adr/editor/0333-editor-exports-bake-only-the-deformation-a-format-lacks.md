# ADR-0333: Editor: exports bake only the deformation a format lacks

**Status**: amended
**Date**: 2026-12-23
**Tags**: editor, interchange, animation
**Amended by**: [ADR-0336](0336-editor-a-skin-blends-linearly-or-by-dual-quaternions.md), [ADR-0352](0352-editor-a-shape-after-the-skin-is-exported-beneath-it.md)
**Documented in**: [editor/Files.md](../../editor/Files.md#the-scene-an-export-writes)

## Context

A mesh in the editor is bent by a stack of deformers, and games and other tools read it from glTF
or USD. Neither format has a lattice or a wrap. Both have blend shapes with keyed weights, and USD
can also hold a mesh's points at each frame, where glTF has only targets and skins to move points
with. A game sets a blend shape's weight itself, to choose an expression, so a weight is worth more
than the motion it was keyed with. A USD mesh cannot be relied on to hold both blend shapes and
points at each frame, since OpenUSD's own baking of skins ignores the points.

## Decision

An export keeps each deformation the format can hold, so blend shapes stay named targets with
keyed weights, and bakes the rest. A lattice or a wrap that does not move is baked into the mesh's
shape, and one that moves becomes points at each frame in USD and fitted targets in glTF. The
targets are as few as keep every point within a set distance, and a note names each deformer that
was baked. A blend shape beneath a lattice or a wrap that does not move is carried through the bend.
It keeps its name and weight if every point then stays within that distance at every frame, and is
baked if not.

## Alternatives

### One glTF target for each frame
- **For**: Houdini's form. Every frame is exact, its normals included, and nothing is fitted.
- **Against**: The file grows with the length of the shot and not with how the mesh moves. A
  sway that a few fitted targets hold takes one for every frame, and engines limit how many a mesh
  may have.
- **Rejected because**: Games load glTF, and a long shot would not load in some of them.

### Every deformer baked, blend shapes included
- **For**: One rule for every stack, and each file shows what the editor showed.
- **Against**: The weights and the names of the targets are gone, though both formats hold them.
- **Rejected because**: A game could no longer set an expression.

### One frame of the deformed mesh, with a note
- **For**: A small, plain mesh that every reader shows. Blender's glTF export does this for a
  lattice when it applies modifiers.
- **Against**: The mesh stands still.
- **Rejected because**: The motion is what was authored, and both formats can carry it.

### The deformers left out, with a note
- **For**: The authored points are written unchanged, so an import gives back the mesh that was
  modelled.
- **Against**: The file shows a shape that the editor never showed.
- **Rejected because**: An export is for showing the result elsewhere. The scene document
  keeps the authored mesh.

### The export refused until the artist bakes
- **For**: Nothing is approximated unasked. Maya's USD writer does this for a blend shape that
  another deformer acts beside.
- **Against**: The artist does by hand what the export can do, and has to keep the baked copy in
  step with the original.
- **Rejected because**: It stops exports that would have been right.

### The motion turned into joints and a skin
- **For**: Every engine plays skins, and they cost less to store and play than targets.
- **Against**: A few joints only approximate a bend, and the file gains a skeleton that nobody made.
- **Rejected because**: Choosing joints is the artist's work, so it suits a command and not an
  export.

## Consequences

- **Gains**:
  - A game sets and mixes the blend shapes an artist made, by name.
  - A lattice's or a wrap's motion reaches tools that have neither.
  - A baked glTF motion takes as much space as the motion is complex, however long it is.
  - A deformer added later is baked until a format can hold it, with no new rule.
- **Costs**:
  - A blend shape beneath a moving lattice or wrap is baked with it, and loses its own weight.
    In USD so is every other blend shape on that mesh.
  - A blend shape beneath a still lattice or wrap may be kept in one export and baked in the next,
    since a change to the bend or the weights can take it past the distance.
  - An import does not give back the lattice or the wrap that was baked.
  - Baked glTF points are off by up to the set distance, and their normals are approximate.
  - A motion that travels along a mesh needs many more targets than one that bends it as a whole.
  - Baked USD points make a stage that grows with the points and the frames.
  - The export evaluates every frame of a moving mesh, and fits targets to them for glTF.
  - A reader without targets or keyed points shows the mesh at rest.
- **Revisit when**: glTF can hold a mesh's points at each frame, or either format gains a lattice
  or a wrap that other tools read.
