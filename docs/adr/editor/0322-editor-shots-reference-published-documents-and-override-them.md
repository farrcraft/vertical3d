# ADR-0322: Editor: shots reference published documents and override them

**Status**: proposed
**Date**: 2026-12-20
**Tags**: editor, files, interchange, materials
**Documented in**: [editor/Files.md](../../editor/Files.md)

## Context

A film shares each asset across many shots, and each shot changes some of it. The editor's
document is a SQLite file with undo through named commands, and it holds data USD does not:
mesh attributes by layer, creases, commands and scripts. USD has no undo, and every editor that
edits USD layers directly has built its own and shows the user which layer an edit lands in.
Tools that translate to and from USD lose data on the round trip, as Maya's release notes list.
moya, its Hydra delegate and outside tools read USD.

## Decision

A shot's document refers to a published version of another document, and the shot keeps its
changes to what it refers to as overrides in its own document, one value at a time, with undo.
A reference resolves to the published editor document, and every published version is also
written as USD beside it for moya and other tools. Records that can be referenced, such as
materials, carry an id that is stable across saves and versions, and an override names a
record's id and one of its values by name.

## Alternatives

### References that resolve to the published USD
- **For**: One published form, the one every outside tool reads.
- **Against**: A shot sees the asset through a translation, and whatever USD cannot hold is lost
  between the asset and the shot.
- **Rejected because**: A shot should see the asset as its artist made it.

### USD layers as the document
- **For**: One format, with USD's references, inherits and variants for free, as Omniverse holds
  its scenes.
- **Against**: Undo has to be built over USD, every edit needs a target layer, and the editor's
  own data needs schemas of its own to survive.
- **Rejected because**: It gives up the document's undo and its data for a form the editor can
  write anyway.

## Consequences

- **Gains**:
  - Undo, commands and scripts cover overrides as they cover every other edit.
  - A shot sees an asset's data exactly as it was authored.
  - USD is still written for every published version, so moya and other tools read it.
  - A material's inputs are stored by name, so an override of one input is a change to that
    input alone.
- **Costs**:
  - Each version is published in two forms, which the publish step must keep consistent.
  - The editor builds its own resolution of references, beside USD's resolver.
  - Ids that are stable across documents must be kept on every record a reference can name.
- **Revisit when**: The editor's data can all be held in USD with no loss, or a USD editing
  layer with undo becomes a library the editor can use.
