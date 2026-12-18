# M16. Farm Jobs

Milestone 16 of the [production suite roadmap](../ProductionSuite.md). The editor and the pipeline
command line write render jobs as Open Job Description templates, which a farm such as OpenCue or
Deadline Cloud runs, or a local runner. The farm stays outside the suite. Every machine renders a
frame to the same picture.

- **Gated by**: what the suite writes for OpenJD.
- **Needs**: nothing for the editor's jobs, so it can start now.
  [M5](m05-ShotsFromSharedAssets.md) for the pipeline command line's.
- **Leads to**: nothing.

## What exists

- **The editor renders batches on one machine.** `render::Batch` in
  [vertical3d/src/render/Batch.h](../../../vertical3d/src/render/Batch.h) writes a RIB file for
  each frame of the range and each camera, then runs `moya.exe` on several at once. A frame is
  done when moya exits cleanly and its picture exists. The RIB files stay, for a farm or another
  RenderMan renderer. [editor/Rendering.md](../../editor/Rendering.md) describes it.
- **A headless run drives the editor from a script.** `vertical3d-headless` takes a script, a
  project and a number of processes. [editor/Scripting.md](../../editor/Scripting.md) describes
  it.
- **`moya.exe` renders one job.** It reads RIB or a USD stage, writes EXR or PNG, picks a device,
  and resumes from a checkpoint. [offline/RunningAndTesting.md](../../offline/RunningAndTesting.md)
  lists its options.
- **A frame renders the same on every run.** A sample depends on its pixel, index, dimension and
  a seed that includes the frame, and samples accumulate in a fixed order. The same device and
  build give the same picture. A GPU matches the CPU within a statistical tolerance.
- **There is no job format** beyond the RIB files, and no OpenJD.

[ADR-0194](../../adr/offline/0194-offline-stateless-samples-one-picture-per-device.md),
[ADR-0220](../../adr/editor/0220-editor-a-headless-run-is-a-console-program-of-its-own.md) and
[ADR-0221](../../adr/editor/0221-editor-a-batch-runs-frames-at-once-each-on-a-share-of-threads.md)
decide determinism, the headless run and the batch.

## What it needs

- **OpenJD templates** written by the editor's batch: a step for each camera, a task for each
  frame, and the RIB files or USD stage as job attachments.
- **The same templates from the pipeline command line**, for a published shot.
- **A local runner**, so a job renders on one machine without a farm, through OpenJD's own
  runner.
- **Submission** to OpenCue and Deadline Cloud, documented and tested against OpenCue.
- **Paths that resolve on any machine**: textures, grids and references named through
  [M5](m05-ShotsFromSharedAssets.md)'s resolver or relative to the job.
- **A check that frames match**: a frame rendered on two machines with the same device compared
  for identity.

## Decisions

- **What the suite writes for OpenJD**: the template's parameters and steps, how a frame range
  and cameras expand into tasks, and how the job's files are attached.

## Done when

A shot submitted as an OpenJD job runs on OpenCue across two machines and on the local runner.
Each frame is identical to the editor's batch render of it on the same device.
