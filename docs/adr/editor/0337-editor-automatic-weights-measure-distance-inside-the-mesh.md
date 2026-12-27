# ADR-0337: Editor: automatic weights measure distance inside the mesh

**Status**: accepted
**Date**: 2026-12-26
**Tags**: editor, skinning, meshes
**Documented in**: [api/brep/weight/Automatic.h](../../../api/brep/weight/Automatic.h)

## Context

Binding a mesh to joints gives each point a weight for each joint near it, and an artist then
corrects those weights by hand. Straight distance gives a finger some of the weight of the finger
beside it, so the weights have to follow the mesh's shape. The meshes are of every kind: a
character in several pieces, an open surface, one with more than two faces at an edge, and the flat
mesh of a cut-out figure, which has no inside. A character has around 50,000 points and 100 joints.
The same mesh and joints have to give the same weights on every run.

## Decision

A joint's distance from a point is the length of the shortest path between them inside the mesh,
which is measured along straight lines through a grid of cells. A joint's weight falls with a power
of that distance, and distances below a small least one count as equal. The grid's resolution
and the falloff are settings, and a joint outside the mesh and a point that gets no weight are
reported.

## Alternatives

### Heat spread over the surface
- **For**: Blender's method. It is smooth, and it tells fingers apart however close they are.
- **Against**: Each piece of a mesh is weighed alone, so weights differ where two pieces meet, and a
  piece no joint warms gets none. It needs a sparse solver, which can fail on a mesh with holes.
- **Rejected because**: Characters are commonly made of several pieces, and those are the meshes it
  handles worst.

### Bounded biharmonic weights
- **For**: The smoothest weights, with no falloff to choose. Unity's 2D animation uses them on flat
  meshes, and Houdini has a biharmonic method for solid ones.
- **Against**: The inside has to be cut into tetrahedra, and a solver run for every joint. TetGen
  is under the AGPL, and fTetWild takes up to two minutes for most models. An open surface has no
  inside to cut.
- **Rejected because**: It adds two large dependencies, and refuses or slows on the meshes an artist
  is still working on.

### Heat spread through the grid's cells
- **For**: It takes every mesh the grid does, and its weights are smoother than those of a distance.
- **Against**: It needs a solver over every cell in the mesh, for each joint. The weights depend on
  a time or a strength of heat that means nothing to an artist.
- **Rejected because**: A distance gives weights an artist can predict, with no solver, from the
  same grid.

## Consequences

- **Gains**:
  - Any mesh with a face can be weighed: in pieces, open, flat, or with more than two faces at an
    edge.
  - Pieces that touch are weighed as one, so their weights agree where they meet.
  - A flat mesh and a solid one use the same function, which takes joints as straight segments.
  - The tree gains no dependency.
- **Costs**:
  - Parts closer together than about two cells are joined, so close fingers or lips share weights
    until the grid is made finer.
  - A finer grid is slow: twice as many cells along a side take about ten times as long.
  - The weights are less smooth than those of heat or of a biharmonic method. They bend sharply
    where one joint takes over from another, and an artist may have to smooth them.
  - A piece that floats apart from the rest, with no joint in it, gets no weight.
  - A joint has to lie in the mesh. One just outside it is reported, and moves nothing.
  - Results can differ between platforms in the last bits, since each has its own power function.
- **Revisit when**: weights made for close parts need correcting on most characters, or the tree
  gains a sparse solver for another reason.
