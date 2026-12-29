# M6. Evaluation and Deformers

Milestone 6 of the [production suite roadmap](../ProductionSuite.md). The editor gains an evaluator
that computes one item from others, and the first deformers that run on it: a lattice, blend
shapes and a wrap. Every later character and effects milestone runs on this evaluator.

- **Plan**: [EvaluationAndDeformers](../../plans/completed/EvaluationAndDeformers.md), done on 2026-12-29.
- **Gated by**: nothing. How the editor evaluates is decided.
- **Needs**: [M1](m01-MeshAttributesAndExport.md), because a deformer moves a
  mesh's points and its attributes with them.
- **Leads to**: [M7](../production/m07-JointsAndSkins.md), [M13](../production/m13-ParticlesAndRain.md),
  [M15](../production/m15-SmokeAndSteam.md) and [M21](../production/m21-Generators.md).

## What exists

The milestone is done, by the plan [EvaluationAndDeformers](../../plans/completed/EvaluationAndDeformers.md).

- **A graph computes one item from others.** Each item has a node for each of its results, and each
  node names the results it reads. A result is computed again only when one of them changes. The
  hierarchy is one kind of input. [editor/Scene.md](../../editor/Scene.md#the-graph) describes it.
- **A mesh item has a stack of deformers**, applied in order, each with a name, a switch and numbers
  that can be keyed. [editor/Scene.md](../../editor/Scene.md#deformers) gives the rules.
- **The kinds are the blend shape, the lattice, the wrap and the skin.** The skin is
  [M7](../production/m07-JointsAndSkins.md)'s.
- **The results of each frame are kept**, up to a gigabyte, and an edit drops only what is made from
  it. [editor/Animation.md](../../editor/Animation.md#kept-frames) says more.
- **Several threads evaluate a frame**, and give the result one thread does. While the scene plays,
  the next frames are evaluated ahead.
- **Every reader takes the deformed mesh**: the views, the picker, the interactive render, a batch,
  and the RIB, glTF and USD exports.
- **glTF's morph targets and UsdSkel's blend shapes are read and written**, with their weights and
  keys. The exports bake a lattice's and a wrap's motion, as
  [editor/Files.md](../../editor/Files.md#deformed-meshes) describes.
- **The properties editor and the outliner list a mesh's deformers**, and a script runs every
  operation on them.

[ADR-0120](../../adr/editor/0120-editor-a-frame-is-evaluated-not-posed-into-items.md) makes an
evaluation a value that changes nothing in the document.

## What it needs

- **An evaluator between items.** Each evaluator declares the inputs it reads and the outputs it
  writes. An item's result is computed from its inputs and recomputed only when one changes.
- **A stack of deformers on each mesh item**, applied in order after the item's own geometry.
- **Results cached by time**, so playback of a range reuses what is evaluated, and an edit
  invalidates only what depends on it.
- **Evaluation that never writes to the document.** Undo, autosave and the scene document see
  only authored values.
- **The editor's parenting moved onto the evaluator**, so the hierarchy is one kind of input.
- **Evaluation on several threads**, giving the same result as on one.
- **Deformers**:
  - A lattice: a box of control points that bends the points inside it.
  - Blend shapes: targets of point offsets, with keyable weights. glTF's morph targets are read
    in rather than dropped.
  - A wrap: one mesh's points follow another mesh's surface.
- **Deformed meshes reach every consumer**: the views, the interactive render, a batch, and the
  exports of [M1](m01-MeshAttributesAndExport.md).

## Decisions

- **How the editor evaluates** is decided by
  [ADR-0331](../../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md):
  a graph between items, and an ordered stack of deformers on each mesh.
- **What a deformed mesh is written as** in glTF and USD is decided by
  [ADR-0333](../../adr/editor/0333-editor-exports-bake-only-the-deformation-a-format-lacks.md):
  blend shapes keep their targets and weights, and a lattice's or a wrap's motion is baked.

## Done when

The robot's antenna bends by a keyed lattice, and its face changes by a keyed blend shape. Cached
playback of every frame of the shot equals evaluation from scratch, on one thread and on many.
