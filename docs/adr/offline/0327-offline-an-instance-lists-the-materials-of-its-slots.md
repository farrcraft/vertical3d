# ADR-0327: Offline: an instance lists the materials of its slots

**Status**: accepted
**Date**: 2026-12-20
**Tags**: offline, materials
**Documented in**: [offline/Scene.md](../../offline/Scene.md)

## Context

An instance in moya's scene names one material, and an instance with none takes the material of
the instance that places it. A USD mesh binds materials to face sets, and the editor maps a
geometry's slots to materials per item. A material's cut-out, its displacement, the GPU's sort of
paths by material and Cryptomatte's material layer all follow the material a hit finds. A mesh
shared by many instances can wear a different look on each, and an interactive edit of one
face's material should not rebuild the scene's hierarchy.

## Decision

A mesh holds a slot for each face, as a uniform integer, and an instance names a list of
materials, one for each slot. A hit finds its face's slot and takes that entry of the nearest
instance that names a list, as it takes a single material now. RIB and the Hydra delegate fill
the same: a USD mesh's face sets become its slots and their bindings the list.

## Alternatives

### A kind for a set of faces and its material
- **For**: USD's `GeomSubset` and Hydra's geometry subsets, read as they are.
- **Against**: The devices still need a slot for each face, so the kind is lowered to the same
  table. The material is fixed on the set, so instances of one mesh cannot differ.
- **Rejected because**: It is the chosen form with a layer in front and the sharing taken away.

### A mesh split into one mesh a material
- **For**: Nothing in moya changes, and glTF's primitives are split already.
- **Against**: A subdivision surface split at a material's edge smooths and displaces
  differently, and cracks there. An edit of one face rebuilds two meshes and their hierarchies.
- **Rejected because**: A material should not change a surface's shape.

### One material that switches on a face's value
- **For**: No change to the scene's kinds.
- **Against**: Many materials become one, which loses the sort by material, the material layer
  of Cryptomatte, cut-outs and displacement per material, and the sampling of emissive meshes.
- **Rejected because**: moya keeps each material's own work apart, and the switch merges it.

### A copy of the mesh for each material, with its other faces turned off
- **For**: HdPrman's form, which keeps a subdivision surface whole at a material's edge.
- **Against**: A mesh is built as many times as it has materials, and each hit tests faces that
  are turned off.
- **Rejected because**: A slot on each face keeps the surface whole without the copies.

## Consequences

- **Gains**:
  - A mesh keeps its whole topology, so subdivision and displacement are not cut at a material.
  - Instances of one mesh wear different looks, as the editor's items do.
  - Editing one face's material edits one primvar, and no hierarchy is rebuilt.
  - The form is Arnold's, Cycles', OSPRay's and OptiX's, so the GPU devices take it directly.
- **Costs**:
  - A cut-out, the build without spatial splits and displacement are decided per slot, not per
    chain of instances.
  - Each hit reads a face's slot before it finds its material.
  - RIB gains a list of materials on an instance, in moya's own syntax.
- **Revisit when**: A material is chosen per point or per primitive of a kind that has no faces,
  such as a curve or a point instancer's prototype.
