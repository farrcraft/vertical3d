# ADR-0286: Offline: OSL nodes run as groups inside the node program

**Status**: amended
**Date**: 2026-12-07
**Tags**: offline, shaders
**Amends**: ADR-0223
**Amended by**: ADR-0289
**Documented in**: [offline/Materials.md](../../offline/Materials.md#the-node-program)

## Context

A material's network may hold OSL nodes beside MaterialX nodes, each feeding the other. moya
compiles MaterialX nodes into a program over registers that one interpreter runs on every
device, reading textures through moya's cache. OSL compiles its nodes into a
group that LLVM compiles, and runs only on the CPU and through OptiX. MaterialX's own OSL
implementations differ from moya's program in the last bits. Cycles compiles every node of a
material to OSL once OSL is on, while Arnold and RenderMan link OSL nodes to their own.

## Decision

Each set of OSL nodes connected to one another without a MaterialX node between them is one group,
and the group is one instruction of the material's program. The instruction gives the group the
registers of the MaterialX outputs it reads, as per-point user data, and writes the registers that
the group's outputs feed. MaterialX nodes stay in the program wherever OSL nodes are.

## Alternatives

### The whole material in OSL once one node is
- **For**: OSL's optimiser sees the whole material, and Cycles works this way.
- **Against**: Every MaterialX node needs a second implementation in OSL, the same node gives
  other bits beside an OSL node than without one, and a device that cannot run OSL loses the
  whole material.
- **Rejected because**: A MaterialX node would not give one answer.

### OSL nodes only where nothing feeds them
- **For**: A group never reads a register, and its parameters are constants.
- **Against**: An OSL node could not take a MaterialX node's output, such as a texture
  coordinate or a mask.
- **Rejected because**: Networks feed both ways, and the scene allows them to.

## Consequences

- **Gains**:
  - A MaterialX node gives the same answer in every material, with or without OSL beside it.
  - The program's constant folding and its texture lookups are unchanged, and a device that
    cannot run OSL still runs the MaterialX part of a material.
  - An OSL node is joined by the same rules for names and connections as a MaterialX node.
- **Costs**:
  - One interpreter no longer runs every instruction on every device: the group's instruction
    runs only where OSL does.
  - OSL's optimiser sees each group alone, and cannot fold across the MaterialX nodes between
    two groups.
  - A value passes from registers to OSL's user data and back at each group, and a network that
    alternates between the two languages makes a group for each OSL part.
- **Revisit when**: moya's program runs on a device through OSL, or OSL runs on every device
  moya renders on.
