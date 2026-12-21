# ADR-0320: Editor: the world is seen right-handed

**Status**: accepted
**Date**: 2026-12-20
**Tags**: editor, camera, interchange, offline
**Documented in**: [editor/Scene.md](../../editor/Scene.md)

## Context

The editor's cameras use the camera profile's default hand, whose right is up × direction, so a
view down +z shows +x on its right. That draws the scene as the mirror of a right-handed world,
and the RIB export carries the same mirror because RIB's camera space is left-handed. glTF and
USD are right-handed, and Blender, Maya, Houdini and moya's Hydra delegate draw a file the way
its format defines. A face's normal is computed from its points, and the readers and writers
already turn each loop to the format's winding, so the only mirror is the way the editor looks.

## Decision

The editor sees its world as right-handed, with y up, as glTF, USD and Maya do. Its cameras take
the profile's other hand, whose right is direction × up. Its stock views are placed as Maya's
are, and every output that is drawn in a left-handed camera space, the RIB export and the
interactive render among them, carries a mirror in z.

## Alternatives

### Mirror one axis at the file boundary
- **For**: the editor, the RIB export and the demos keep the hand they have, and the change is
  confined to the readers and writers, as in Unity's and Unreal's importers.
- **Against**: every reader and writer has to mirror points, normals, rotations, keys, cameras
  and lights, and keep doing it for each property a format gains. The editor's coordinates
  would no longer be the file's, so a number typed in the editor differs from the same number
  in Blender.
- **Rejected because**: the suite exchanges scenes with right-handed tools as its main work, and
  a world that matches theirs makes every exchange faithful without a conversion to maintain.

### Keep the mirror and document it
- **For**: nothing changes.
- **Against**: every export and import is the mirror image of what the editor shows. A model
  turned to its left in the editor turns to its right in Blender and in moya's render of the USD
  export.
- **Rejected because**: a round trip through another tool would keep the numbers but show a
  different picture.

## Consequences

- **Gains**:
  - A scene looks the same in the editor, in Blender and in any USD viewer, and the editor's
    coordinates are the file's.
  - The glTF and USD readers and writers need no conversion beyond the winding.
- **Costs**:
  - Every view, the interactive render and the batch render show existing projects as their
    mirror image, and the editor's committed pictures change.
  - The RIB export and the delegate carry a mirror that a left-handed renderer needs.
  - The stock views move, so a Front view now looks from +z.
- **Revisit when**: the realtime demos load scenes from the editor and draw them with the
  default hand, so the two disagree again.
