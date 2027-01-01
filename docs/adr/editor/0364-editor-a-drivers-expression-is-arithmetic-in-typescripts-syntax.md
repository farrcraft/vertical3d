# ADR-0364: Editor: a driver's expression is arithmetic in TypeScript's syntax

**Status**: accepted
**Date**: 2027-01-01
**Tags**: editor, animation, files
**Documented in**: [api/Scripting.md](../../api/Scripting.md)

## Context

A driver can hold an expression over several properties, such as half of one turn plus the greater
of two others. It is saved in the document, runs for every frame, and runs on several threads at
once. Its result may depend only on its inputs, since a kept frame is thrown away only when an input
changes. A document can come from a stranger. The editor's console and scripts are TypeScript, run
on QuickJS ([ADR-0153](0153-editor-scripts-are-typescript-run-on-quickjs.md)).

## Decision

An expression is arithmetic in TypeScript's syntax, parsed and run by our own code. It has numbers,
named inputs, arithmetic, comparisons, a choice by `? :` and a fixed list of functions from `Math`.
It has no variables, loops or calls to anything else.

## Alternatives

### Whole TypeScript, run on QuickJS
- **For**: Nothing is out of reach, and there is no subset to explain.
- **Against**: A runtime is used from one thread, so each thread needs its own. A script can keep
  state between frames, which makes a kept frame wrong. A document would carry code that runs when
  it is opened.
- **Rejected because**: Nothing could promise that a result depends only on its inputs. Blender
  drivers can be any Python, and one outside a simple subset does not run until the user trusts the
  file.

### SeExpr
- **For**: Disney made it for expressions that artists type, with noise and curves built in.
  RenderMan has a node for it, and Krita uses a fork.
- **Against**: It is a second language beside TypeScript, and a large dependency for arithmetic.
- **Rejected because**: An artist would learn another syntax for what the console already writes.

### A graph of boxes that the artist wires
- **For**: There is nothing to type, and each part's value can be seen. MotionBuilder's Relations
  constraint is made this way.
- **Against**: A sum of three terms takes several boxes. The scene's graph is derived and never
  authored
  ([ADR-0331](0331-editor-a-graph-between-items-a-deformer-stack-on-each.md)).
- **Rejected because**: A short formula is easier to read and change as text.

## Consequences

- **Gains**:
  - It is the syntax an artist types in the console.
  - It cannot read a clock, a file or the scene, so one set of inputs always gives one result, and a
    stranger's document is safe to open.
  - It runs on any thread. Blender evaluates a similar subset of Python itself, for speed on many
    cores, and runs it with scripts turned off.
  - It can grow towards TypeScript without breaking a saved expression.
- **Costs**:
  - The parser is ours to keep right, and has to give what QuickJS gives for the same text.
  - An artist who needs a loop or a table has to write a script that sets keys.
  - The subset has to be listed, and a refusal has to say what is outside it.
- **Revisit when**: artists often need more than the subset holds.
