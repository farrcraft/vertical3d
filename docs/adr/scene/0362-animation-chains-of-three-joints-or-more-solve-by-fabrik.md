# ADR-0362: Animation: chains of three joints or more solve by FABRIK

**Status**: accepted
**Date**: 2027-01-01
**Tags**: animation, skinning
**Documented in**: [api/Animation.md](../../api/Animation.md#inverse-kinematics)

## Context

The engine bends a chain of one or two joints exactly, by trigonometry. A tail, a spine or a cat's
hind leg has more joints, and many poses then reach the target, so the solver decides which one is
shown. It runs in the editor and in every game that keeps its constraints, and a later change would
move every rig posed with it. One pose always has to give one result, with nothing kept from the
frame before.

## Decision

A chain of three joints or more is solved by FABRIK, which moves the joints' places along the chain
from the end and back, keeping each length. Each solve starts from the pose it is given and has a
fixed limit of passes. The joints then turn to fit the places.

## Alternatives

What is said of the poses and the speed of each method comes from the paper by Aristidou and Lasenby
that introduced FABRIK, and is of their own tests.

### A Jacobian method with damping
- **For**: It changes all the turns together, so stiffness and limits for each joint are natural. It
  extends to several targets. The paper finds its poses smooth. Houdini's chain component uses one
  by default.
- **Against**: The damping trades accuracy for stability. Houdini's manual says that a larger value
  smooths snapping at the cost of accuracy. The paper finds these methods the slowest it tested.
- **Rejected because**: How a nearly straight chain behaves depends on the damping, and each joint
  costs more in a game.

### Cyclic coordinate descent
- **For**: It turns one joint at a time, which is simple, and a limit on each joint is direct.
  Unreal's manual gives those limits as the reason to choose it over FABRIK.
- **Against**: The joints near the end turn most. The paper finds that a chain can roll up, and that
  the motion can jump.
- **Rejected because**: Its poses need a correction before an animator can use them.

## Consequences

- **Gains**:
  - The bend is spread along the chain, and there is no damping to tune.
  - A target out of reach has a plain answer, a straight chain.
  - The same method serves a skeleton and a figure's plane.
  - The paper finds it faster than either alternative. Unreal offers it for chains, and Houdini for
    full body IK.
- **Costs**:
  - It solves for places, so each joint's twist has to be carried over from the pose.
  - Limits on a joint's turn fit it less directly.
  - It converges slowly as the target nears full reach, so a fixed limit of passes leaves a gap
    there unless that case is handled apart.
  - A straight chain with its target on its own line does not bend. It has to be bent before the
    first pass.
  - Houdini's manual calls it less stable than its physical solver for full body IK.
- **Revisit when**: chains need limits on each joint, or one solve has to reach several targets. A
  kind of constraint is a class, so another solver can be added beside this one.
