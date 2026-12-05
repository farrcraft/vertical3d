# ADR-0283: Offline: moya.exe renders a USD stage through the delegate

**Status**: accepted
**Date**: 2026-12-05
**Tags**: offline, interchange
**Documented in**: [offline/Hydra.md](../../offline/Hydra.md)

## Context

A pipeline renders USD on a farm from the command line. OpenUSD's own command line, usdrecord,
needs OpenGL, which the tree does not build, and husk needs Houdini. Every renderer that renders
USD from the command line ships a program of its own for it: Cycles and kick read USD beside their
own formats, and husk and Redshift read USD alone. moya.exe already renders RIB with options for
the device, checkpoints, denoising and describing the scene, and the delegate's suite needs a way
to render a stage as a host does.

## Decision

moya.exe renders a USD file by loading hdMoya through Plug and driving it with the stage's scene
index, as a host does, so RIB and USD share one executable and its options. moya writes the
render products itself, as the `output` objects the delegate makes of them, through the writer a
RIB render uses. The settings prim, camera and frames follow husk: what the command line names,
then what the stage names, then the stage's only camera, with one delegate kept across a range of
frames.

## Alternatives

### A second executable that reads USD alone
- **For**: moya.exe links nothing of OpenUSD's, and the program could render with any delegate,
  as husk and Redshift's command line do.
- **Against**: Every option and check moya.exe has is written again, and the two drift apart.
  Rendering with other delegates is not what moya ships.
- **Rejected because**: Every build of moya already builds OpenUSD, so a second program saves
  nothing and repeats moya.exe.

### A harness in the suites alone, and husk for a pipeline
- **For**: No command line of moya's has to read USD.
- **Against**: A farm without a Houdini licence cannot render a stage with moya.
- **Rejected because**: A USD file has to render with no OpenGL and no Houdini.

### A reader of USD that does not go through the delegate
- **For**: A shorter path from a stage to the scene, as Arnold's first USD translator was.
- **Against**: It is a fourth client walking a source into the scene, beside RIB, the editor and
  the delegate, and the command line no longer renders what a host renders. Arnold has since moved
  its reader onto its delegate.
- **Rejected because**: Each idea is read in one place, and the command line has to test the
  delegate.

### The command line reads the render buffers and writes the files
- **For**: husk and Cycles write ordinary images this way, and the delegate needs no writer.
- **Against**: A render product's channels, format and file are already moya's `output` objects,
  which moya writes for RIB. Reading buffers back writes only what Hydra's formats hold.
- **Rejected because**: moya writes the same files for RIB and USD through one writer.

## Consequences

- **Gains**:
  - A farm renders USD and RIB with one program and the same options.
  - The command line runs the delegate as a host does, so a USD render from it tests the
    delegate, and printing the scene shows what the delegate built.
  - A stage's products are written as a RIB file's outputs are, in every format moya writes.
- **Costs**:
  - moya.exe loads OpenUSD's libraries and Plug's plugins, and a USD render needs them beside it.
  - The command line is a Hydra host, with a render index and a pass of its own, which no other
    part of the tree needs.
  - A stage with several cameras and no camera named fails rather than guessing.
- **Revisit when**: OpenUSD ships a command line that renders through a delegate with no OpenGL,
  or moya is asked to render with other delegates.
