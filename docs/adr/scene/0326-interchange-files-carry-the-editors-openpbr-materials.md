# ADR-0326: Interchange: files carry the editor's OpenPBR materials

**Status**: accepted
**Date**: 2026-12-20
**Tags**: interchange, materials, offline, build
**Amends**: [ADR-0123](0123-interchange-file-readers-fill-a-neutral-scene.md), [ADR-0295](0295-interchange-the-gltf-writer-is-the-reader-reversed.md), [ADR-0296](0296-interchange-the-usd-writer-is-the-reader-reversed.md)
**Documented in**: [api/Interchange.md](../../api/Interchange.md)

## Context

The neutral scene holds what both files and the editor share, and each writer is its reader
reversed. A material is OpenPBR's inputs, which USD holds in full through MaterialX and glTF
holds in its core and its material extensions, the newest of them still drafts. Blender and
Maya write a MaterialX network and a `UsdPreviewSurface` on one USD material, and tools without
MaterialX read only the second. moya already renders `UsdPreviewSurface`, glTF's material and
Standard Surface by translating them onto OpenPBR. OpenUSD is built without MaterialX here.

## Decision

The neutral scene holds the editor's material in full, and a mesh's faces name its slots, so
each format maps that material and notes what it drops. glTF carries its core and every
ratified `KHR_materials_` extension, one primitive to a slot. USD carries OpenPBR in the `mtlx`
context with a `UsdPreviewSurface` derived from it, faces as `GeomSubset`s, OpenUSD is built with
MaterialX, and both readers translate onto OpenPBR by the same translations moya renders with.

## Alternatives

### A material both files can hold
- **For**: Each writer is exact within what it holds.
- **Against**: The common part is little more than `UsdPreviewSurface`, so the editor's own
  material loses its coat, subsurface and fuzz on a trip through USD.
- **Rejected because**: USD is the form assets are published in, and it holds every input.

### The source file's network kept beside the material
- **For**: A material exported unchanged is written exactly as it was read.
- **Against**: An edited material and its kept source drift apart, with two truths in one scene.
- **Rejected because**: The material is the one truth, and a file is a view of it.

### glTF's drafts written as well
- **For**: OpenPBR's coat, fuzz and scattering reach glTF more closely.
- **Against**: Drafts can change, and readers that do not know them see a different surface.
- **Rejected because**: A file should read the same in every engine, so a draft is adopted when
  Khronos ratifies it.

### OpenPBR in USD alone
- **For**: One network on each material.
- **Against**: Viewers and tools without MaterialX see no material.
- **Rejected because**: A derived preview costs nothing to read where it is not wanted.

### A mapping of the interchange library's own
- **For**: Import does not depend on moya's tables.
- **Against**: A file imported and the same file rendered by moya can look different.
- **Rejected because**: Import and render should agree, so the translations have one home.

## Consequences

- **Gains**:
  - A USD export keeps every input, and a glTF export carries what engines read.
  - Tools with and without MaterialX each read a USD export's material.
  - A file reads as moya renders it.
  - `.mtlx` files that a USD file refers to are read, and OpenUSD checks the shaders written.
- **Costs**:
  - The neutral scene is the editor's material, wider than glTF holds, so glTF's notes grow.
  - A `UsdPreviewSurface` is an approximation, and can disagree with the network in another
    renderer.
  - OpenUSD's interchange library depends on MaterialX.
  - moya's translations move to a library both import and moya link.
- **Revisit when**: Khronos ratifies glTF extensions aligned with OpenPBR, or USD gains a
  material form that tools without MaterialX read in full.
