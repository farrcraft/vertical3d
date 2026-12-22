# ADR-0318: Animation: constraints solve in listed order into a solved pose

**Status**: amended
**Date**: 2026-12-21
**Tags**: animation, assets, skinning, interchange
**Amends**: [ADR-0313](0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md)
**Amended by**: [ADR-0330](0330-animation-a-rigs-solved-pose-holds-everything-a-clip-poses.md)
**Documented in**: [api/Animation.md](../../api/Animation.md), [api/Models.md](../../api/Models.md)

## Context

IK, transform, path and physics constraints and sliders change a skeleton's or a rig's joints
after its clips have played. A solver works on world transforms, while a pose holds each joint
relative to its parent, and a 3D joint has no shear to hold every solved transform exactly. One
constraint can read a joint another writes, and two can write the same joint. Figures share one
skeleton, and are drawn between fixed steps from interpolated playing state
([ADR-0070](0070-animation-cpu-sampling-playback-on-the-fixed-step.md)). A clip has to turn
constraints on and off and steer them, and the engine's glTF extension has to carry them.

## Decision

A skeleton or a rig lists its constraints, which solve in that order, each mixing by its weight over
what the ones before it left. Solving reads the skeleton and the clips' pose without changing
them and writes a separate solved pose, which holds each joint's local and world transforms and is
what drawing reads. A clip can key every number and switch of a constraint but not the joints it
names, and the engine's glTF extension holds the constraints in solving order.

## Alternatives

### An order worked out from what each constraint reads and writes
- **For**: An author cannot list constraints in a wrong order. Blender's dependency graph orders
  bones this way.
- **Against**: Two constraints that write one joint have no natural order, and a loop has to be
  refused or cut. Adding one constraint can reorder the others.
- **Rejected because**: Some results need an order the author chooses. A function that suggests an
  order, and names a constraint that reads what a later one writes, gives the help without taking
  the choice.

### A priority number on each constraint
- **For**: An author controls the order without moving anything in a list.
- **Against**: Equal numbers still need the list to settle them, so the order is held in two places.
- **Rejected because**: The list alone says the same thing.

### Solving in place in the clips' pose
- **For**: There is one kind of pose, and everything that reads one works unchanged. Unreal's
  skeletal controls and Godot's skeleton modifiers change the pose they are given.
- **Against**: The pose the clips gave is lost, and a spring needs it as its place of rest. A solved
  3D transform with a shear cannot be written back to a joint.
- **Rejected because**: It loses both the input and part of the result.

### World transforms in every pose
- **For**: One object holds everything about a figure's joints.
- **Against**: Every pose a mixer samples, blends or adds carries matrices that are wrong once a
  local value changes.
- **Rejected because**: Only the solved pose needs world transforms.

### Keys for a constraint's weights alone
- **For**: Every key is a number that mixes smoothly, and the format is small.
- **Against**: A clip cannot flip a knee, slide joints along a path or run a slider.
- **Rejected because**: Spine's figures key all of these, and the extension's shape should be fixed
  once.

### Keys for the joint a constraint targets
- **For**: A hand changes what it holds with one key.
- **Against**: Two targets cannot be mixed, so the limb jumps. What a constraint reads would change
  while it plays, so an order that was right could become wrong.
- **Rejected because**: Moving the target joint, or fading between two constraints, does the same
  smoothly.

## Consequences

- **Gains**:
  - An author gets any order they want, and the same list gives the same result on every run.
  - Two constraints on one joint have a defined result, and a loop cannot arise.
  - Solving can run in the fixed step and again when drawing, without building up on its own result.
  - A game can set a constraint's values, or move its target joint, between sampling and solving.
  - The lists of Spine's constraints and of one Blender bone's stack carry over in their own order.
- **Costs**:
  - A list in a bad order solves wrongly with no error unless the author asks for the check.
  - There is a second kind of pose, and whatever reads a posed figure needs a form that takes it.
  - A pose holds each constraint's values as well as its joints, and the mixer mixes them.
  - A switch cannot be mixed, so it changes at once in a fade.
  - Each solver has a form for a skeleton's joints and one for a rig's.
  - Blender's order between bones has to be turned into one list by whatever writes the file.
- **Revisit when**: glTF gains a standard for constraints, or authors often have to repair the order
  of their lists by hand.
