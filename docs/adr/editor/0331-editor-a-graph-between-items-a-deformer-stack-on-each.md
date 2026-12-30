# ADR-0331: Editor: a graph between items, a deformer stack on each

**Status**: accepted
**Date**: 2026-12-23
**Tags**: editor, animation
**Amends**: [ADR-0104](0104-editor-the-scene-evaluates-a-hierarchy-of-items.md)
**Documented in**: [editor/Scene.md](../../editor/Scene.md#hierarchy)

## Context

An item's result depends only on its own values, its curves and its ancestors. A lattice, a wrap,
a joint and a constraint each make one item's result depend on another item that is not its
parent. A mesh is bent by several operations in an order the artist chooses, and items that share
a geometry bend it differently. Playback and threads need to know exactly what each result was
made from. The document holds authored values alone, and every change to it can be undone.

## Decision

The scene evaluates a graph whose nodes are single results, such as an item's pose, its world
matrix or its shape. The graph is derived from what the items refer to and is never saved, a node
is given only the inputs it declares, and a change that would make a cycle is refused. Each mesh
item holds an ordered stack of deformers, which move points and never change the numbering of the
geometry.

## Alternatives

### One graph the document holds, for every operation
- **For**: Maya's form. Any value can feed any other, and an artist can build an operation from
  parts.
- **Against**: Every connection is saved, undone, migrated and shown, and can be broken by hand.
  The order of a mesh's deformers is spread over connections instead of read from a list.
- **Rejected because**: What an artist authors here is a list and a few references, and the graph
  can be worked out from them.

### A stack on each item, with no graph
- **For**: The least to build, and enough for a lattice that nothing else moves.
- **Against**: Each deformer that reads another item needs its own rule for when that item is
  ready. Nothing says what to compute again, or what may run at once.
- **Rejected because**: Joints, wraps and constraints all cross items, and they come next.

### A node for each whole item
- **For**: A smaller graph, and one place for everything an item computes.
- **Against**: A lattice that is the child of the mesh it bends needs the mesh's matrix, and the
  mesh's shape needs the lattice. That is a cycle between items and not between results.
- **Rejected because**: It refuses arrangements that artists use, and computes more than changed.

### Cycles allowed, with a warning
- **For**: Blender's form. No command fails, and the artist sorts the scene out later.
- **Against**: One link of the cycle is dropped, so the result depends on which one.
- **Rejected because**: Every reader, at every frame and on any number of threads, has to see one
  result. The hierarchy already refuses a cycle.

### Deformers on the shared geometry
- **For**: Every item that shows a geometry bends alike, and the stack is stored once.
- **Against**: Two items of one geometry could not follow different lattices or joints.
- **Rejected because**: A geometry is shared so that its items can be placed, dressed and posed
  apart.

### Deformers that may change the faces
- **For**: Blender's modifiers can also subdivide, mirror or cut, in the same list.
- **Against**: Selections, blend shapes, weights and slots name parts by number, and each would
  need a map through every operation that renumbers.
- **Rejected because**: Nothing the stack is for needs it, and every deformer would pay for it.

## Consequences

- **Gains**:
  - A result is computed again only when something it was made from changes, and results that do
    not depend on each other can run at once.
  - A node cannot read what it did not declare, so a missing dependency shows at once and not as a
    wrong frame in playback.
  - The document gains a list on each mesh item and no graph, so undo and old documents stay
    simple.
  - Joints, skins, constraints and particles are further kinds of node.
  - A property driven by another holds a reference to it, as a keyed property holds a curve, and
    the graph gains an input.
  - A simulation reads its own result of a step earlier. That is an input at another time, and not
    a cycle.
- **Costs**:
  - An artist cannot build an operation by wiring smaller ones together.
  - A command that adds a reference can fail, and has to say which items make the cycle.
  - Subdivision and modelling history need a place of their own, since a deformer cannot hold
    them.
  - Deriving the graph again after a change to the items' references costs time in large scenes.
- **Revisit when**: artists need to build operations from smaller ones, or an operation that
  changes the faces has to sit between two deformers.
