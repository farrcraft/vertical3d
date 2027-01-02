# ADR-0356: Editor: layers match by id, name, then pixels

**Status**: amended
**Date**: 2026-12-30
**Tags**: editor, images
**Amended by**: [ADR-0359](0359-editor-an-id-alone-matches-one-leftover-layer.md)
**Documented in**: [editor/Scene.md](../../editor/Scene.md#figures)

## Context

A PSD is read again after layers are repainted, renamed, moved and added, and each layer has to
find the part it was. A PSD can hold an id for each layer. Photoshop, GIMP and PhotoCraft write
one, and Krita does not. GIMP numbers its layers again by their place at each export, and PhotoCraft
does so for a document that was not opened from a PSD. Artists often change a layer's name, and two
layers can share one.

## Decision

A layer takes the part with its id and its name, or else the part with its name where only one of
each has it. After those it takes the part with its id, and last the one missing part with
identical pixels. A layer that matches nothing is new, and the artist can match any layer by hand.

## Alternatives

### By id, and by name in a file without ids
- **For**: It is simple to explain, and right wherever ids last.
- **Against**: Where a program numbers its layers again, every part takes another layer's picture.
- **Rejected because**: The mistake is large, and nothing in the file shows that it happened.

### By name alone
- **For**: It works with every program, and an artist can predict it.
- **Against**: Each rename loses the layer's part. Layers that share a name cannot be told apart.
- **Rejected because**: Renaming layers is ordinary work.

### Asking the artist about each layer that changed its name
- **For**: Nothing is guessed.
- **Against**: A large file asks many questions at each read, and a script cannot answer them.
- **Rejected because**: Most changes have one likely answer, and a wrong one can be put right.

## Consequences

- **Gains**:
  - A layer keeps its part when it is repainted, moved or renamed in a program that keeps ids.
  - A layer renamed in a program without ids keeps its part when its paint is unchanged.
  - A file whose layers were numbered again still matches by name.
- **Costs**:
  - Two layers that swap names swap parts.
  - A layer both renamed and repainted in a program without ids has to be matched by hand.
  - The rule has four passes, so the console has to say how each layer that changed was matched.
- **Revisit when**: every supported program writes ids that last.
