# ADR-0359: Editor: an id alone matches one leftover layer

**Status**: accepted
**Date**: 2026-12-30
**Tags**: editor, images
**Amends**: [ADR-0356](0356-editor-layers-match-by-id-name-then-pixels.md)
**Documented in**: [editor/Scene.md](../../editor/Scene.md#figures)

## Context

A layer of a PSD that is read again has to find the part it was, and its id can belong to another
layer by then. GIMP numbers the layers by their place in the stack at each export. PhotoCraft does
the same for a document of its own. It keeps the ids of a PSD it opened, but gives a deleted
layer's id to a new layer. Nothing in a file says that its ids changed, so a match by id alone can
silently give a part another layer's picture.

## Decision

A layer takes the part with its id and its name, then the part with its name where only one of each
has it, then the one missing part with identical pixels. The id alone is used last, only when one
new layer and one missing part are left, and no layer matched by its name has another id than
before. The console names a layer matched by its id alone, and a command corrects a wrong match.

## Alternatives

Each rule was run over 113 pairs of files saved by Krita, GIMP and PhotoCraft before and after an
edit. Many pairs were made to break the match by id, so the counts compare the rules and do not show
how often a mistake happens. A pair is wrong when a layer takes another layer's part. It is
incomplete when no layer does, but a layer that should have matched arrives as new. The chosen rule
got 43 right, 64 incomplete and 6 wrong. All 6 are a new layer with a deleted layer's id.

### The id before the pixels
- **For**: A layer that was renamed and repainted keeps its part wherever ids last. 54 pairs were
  right and 24 incomplete.
- **Against**: 35 pairs were wrong. Adding one layer and renaming another is enough in GIMP.
- **Rejected because**: Ordinary edits give parts the wrong picture.

### The id after the pixels, for any number of layers
- **For**: Several layers renamed and repainted at once keep their parts. With the check on the ids
  of layers matched by name, 59 pairs were right and 36 incomplete.
- **Against**: 18 pairs were wrong with that check, and 27 without it. The check fails when each
  layer whose id changed was also renamed and repainted.
- **Rejected because**: 11 of the 18 were wrong with no reused id, some after one layer was added
  and one renamed and repainted.

### The id only where the ids are out of stack order
- **For**: Ids out of order show that the program keeps them. 45 pairs were right, 67 incomplete
  and 1 wrong.
- **Against**: The ids can also be in order in a file from a program that keeps them. One layer
  renamed and repainted there is then matched by hand.
- **Rejected because**: It gives up the most common use of an id.

### No match by id alone
- **For**: It is the simplest rule, and no pair was wrong. 41 were right and 72 incomplete.
- **Against**: Every layer both renamed and repainted is matched by hand.
- **Rejected because**: One such layer in a file is ordinary work, and its id usually finds it.

## Consequences

- **Gains**:
  - A layer that was only renamed keeps its part, even where the program numbered its layers again,
    unless another missing layer has the same pixels.
  - One layer both renamed and repainted keeps its part where its id lasted.
  - A match by id alone can only be wrong when a part's layer was deleted and another was added.
- **Costs**:
  - A new layer that reuses a deleted layer's id takes its part, until the artist corrects it.
  - Two or more layers both renamed and repainted are matched by hand, even where ids last.
  - One such layer is also matched by hand when another layer is new or missing.
- **Revisit when**: a file can show that the program that saved it keeps its layers' ids.
