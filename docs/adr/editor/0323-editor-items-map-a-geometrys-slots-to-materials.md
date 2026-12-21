# ADR-0323: Editor: items map a geometry's slots to materials

**Status**: accepted
**Date**: 2026-12-20
**Tags**: editor, materials, files, interchange
**Documented in**: [editor/Scene.md](../../editor/Scene.md)

## Context

A mesh item refers to a geometry that several items can share, and a mesh holds named layers on
its faces that every operation carries to the faces it makes. A material is assigned to a whole
item or to some of its faces. Items that share a geometry need different looks for instances at
scale, and a shot will override one item's look without editing the asset's geometry. USD puts
face sets on a mesh and binds materials per prim, and glTF gives each primitive one material.

## Decision

A geometry holds an ordered list of named slots, and each face holds the number of its slot in
an integer face layer named `material`. Each item maps the geometry's slots to materials, so
items that share a geometry can map them differently. A face whose slot is mapped to nothing, or
whose number names no slot, has no material, and renders and exports as a surface with none.

## Alternatives

### Slots and their materials on the geometry
- **For**: One place for everything, and the shape of a glTF mesh.
- **Against**: Items that share a geometry share its look, so a different look needs a copy.
- **Rejected because**: It defeats shared geometry for instances and for a shot's overrides.

### Materials listed on the item, numbered by the geometry's faces
- **For**: The look is the item's, and the geometry holds only numbers.
- **Against**: No one owns the list's length. Removing or reordering a slot renumbers the shared
  face layer and every sharing item's list together.
- **Rejected because**: The slots belong to the shape, so the shape should own them.

### Slots linked to the mesh or to the object, one by one
- **For**: Blender's form, where each slot chooses where its material lives.
- **Against**: A material can be in two places, with two counts of slots to keep in step, which
  Blender's own tracker describes as hard to follow.
- **Rejected because**: It has the costs of both forms above.

### A material's id on each face
- **For**: No indirection, as Houdini's material path on a face has it.
- **Against**: The look is part of the geometry, so it cannot differ between items or be
  overridden without editing the geometry.
- **Rejected because**: It defeats shared geometry, as the first option does.

### Sets of faces for each material
- **For**: Maya's and USD's form, written directly as face sets.
- **Against**: Sets can overlap or leave faces out, and every operation must renumber them.
- **Rejected because**: A face layer is one value a face, carried by every operation already.

## Consequences

- **Gains**:
  - Items that share a geometry can wear different looks, and a shot overrides one slot's
    material on one item without touching the geometry.
  - Every operation and undo keeps a face's slot, as they keep every face layer.
  - The slots and the mapping write as a USD mesh's face sets and each prim's bindings.
- **Costs**:
  - An item cannot add a slot of its own; a slot is a property of the shape.
  - Merging two geometries matches their slots by name and renumbers one's faces.
  - The white matte stops being what every surface renders with, so a scene with no material
    renders in moya's surface for none.
- **Revisit when**: Looks are assigned to parts of a mesh that faces cannot describe, such as by
  a procedural selection that changes as the mesh deforms.
