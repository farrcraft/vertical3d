# ADR-0334: Editor: a joint is keyed from its rest, each skin keeps its bind

**Status**: accepted
**Date**: 2026-12-24
**Tags**: editor, animation, skinning
**Documented in**: [editor/Scene.md](../../editor/Scene.md#the-scene)

## Context

A joint is a scene item, and an animator needs a pose it returns to when nothing poses it. A skin
needs to know where its joints stood when the mesh was bound to them, which need not be that pose.
Artists go on adding and moving joints after a mesh is bound and animated. A cut-out figure made of
image parts has no skin, and its slots and deforms still start from a setup pose. glTF keeps a bind
for each skin, and UsdSkel and the engine's skeleton keep one bind and one rest for each joint.

## Decision

A joint holds a rest pose relative to its parent, and its own values and keys are measured from
that rest, part by part. Each skin keeps, for each of its joints, the matrix from the mesh's space
to the joint's at the bind. A command takes a joint's current pose as its rest, and the animation
either follows the new rest or is measured again to keep its motion.

## Alternatives

### A rest, with keys that say where the joint stands
- **For**: Godot 4's form. A joint's numbers mean what every other item's do, and keys pass to and
  from files unchanged.
- **Against**: A changed rest does not reach the keys, so an animated joint ignores it. Angles near
  a turned rest can be close to locking and hard to read.
- **Rejected because**: A rig is corrected after it is animated, and its animation should follow.

### No rest, and a bind on each skin
- **For**: Close to Maya's form. A joint holds nothing that another item does not.
- **Against**: Only a skin can say where a joint returns to, and two skins may disagree.
- **Rejected because**: A cut-out figure with no skin would have no setup pose.

### Every joint's rest and bind, held at the top of the skeleton
- **For**: UsdSkel's form. One record describes the whole skeleton, and one bind serves every mesh.
- **Against**: Adding or moving a joint edits another item. Two meshes cannot be bound at different
  poses, though a glTF file can hold them.
- **Rejected because**: It gives one shared bind to meshes that may each need their own.

### The joint's own values as its rest, posed only by keys
- **For**: Rive's form. There is one set of numbers and nothing more to store.
- **Against**: Posing a joint without a key changes its rest, unless a mode says which is edited.
- **Rejected because**: Trying a pose should not alter the rig.

## Consequences

- **Gains**:
  - Clearing a joint's values returns it to rest, with or without a skin.
  - A rest that is changed carries the joint's animation with it.
  - Two meshes can be bound to one skeleton at different poses, and binding one again leaves the
    other alone.
  - A changed rest leaves every bind as it was.
  - Angles start from zero at the rest, however the joint is turned, so an animator can read them.
- **Costs**:
  - A joint's numbers say how far it is from rest, where any other item's say where it stands in
    its parent. The panels, the graph editor and scripts have to make the difference plain.
  - glTF and USD key where a joint stands, so an import and an export convert every key.
  - Changing the rest moves an animated joint unless the artist asks to keep the motion.
  - Keeping the motion rewrites the joint's keys, and between rotation keys it can differ slightly.
  - A mesh bound away from the rest is not in its modelled shape when the joints are at rest.
  - UsdSkel needs a skeleton for each bind, and the engine's skeleton holds only one.
  - The engine's cut-out points are held at the setup pose alone, so a mesh bound at another pose
    needs a bind added there.
- **Revisit when**: most animation comes from files and is edited little, so that converting keys
  costs more than a rest that carries them.
