# ADR-0363: Editor: drivers add to a property's own value

**Status**: accepted
**Date**: 2027-01-01
**Tags**: editor, animation
**Documented in**: [editor/Animation.md](../../editor/Animation.md#what-is-keyed)

## Context

A driver sets one property from another: an elbow's turn raises a corrective shape, or one number
curls every finger. The property has a value of its own, from its keys or from the item, and can
have several drivers. Several drivers on one property add, and each has a weight that can be keyed.
What becomes of the property's own value is saved into the meaning of every rig with a driver, so a
later change would move them all.

## Decision

A driven property shows its own value plus the sum of its drivers, each multiplied by its weight.
The own value is the key's at that frame, or the item's when there are no keys.

## Alternatives

### The drivers' sum replaces the own value, by weight
- **For**: The rigger's curve alone gives the value. In Blender the property takes the driver's
  output unchanged, and in Houdini an expression computes the parameter's value in place of keys.
- **Against**: An animator cannot adjust a driven property. When drivers add and each has a weight,
  how much of the own value is left needs a rule of its own.
- **Rejected because**: An animator has to be able to correct what a rig does.

### Each driver says whether it adds or replaces
- **For**: Both uses are served, in the words of the engine's mapping constraint.
- **Against**: Drivers of both kinds on one property need an order.
- **Rejected because**: The sum is then no longer a sum, and the order has to be shown and edited.

## Consequences

- **Gains**:
  - One rule covers a property with no driver, one or many.
  - At weight 0 the property is as it was.
  - An animator can key a finger that a driver curls.
  - A corrective shape has an own value of 0, so the driver alone gives its value.
- **Costs**:
  - The value shown is not the value typed, so a panel has to show both.
  - A driver that must set a property exactly needs the own value at 0. A scale's own value is 1, so
    its driver gives the difference from 1.
  - Artists who know Blender or Houdini expect a driver to replace.
- **Revisit when**: rigs often need a property that its keys cannot move.
