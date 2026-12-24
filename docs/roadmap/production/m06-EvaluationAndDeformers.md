# M6. Evaluation and Deformers

Milestone 6 of the [production suite roadmap](../ProductionSuite.md). The editor gains an evaluator
that computes one item from others, and the first deformers that run on it: a lattice, blend
shapes and a wrap. Every later character and effects milestone runs on this evaluator.

- **Plan**: [EvaluationAndDeformers](../../plans/EvaluationAndDeformers.md).
- **Gated by**: nothing. How the editor evaluates is decided.
- **Needs**: [M1](../completed/m01-MeshAttributesAndExport.md), because a deformer moves a
  mesh's points and its attributes with them.
- **Leads to**: [M7](m07-JointsAndSkins.md), [M13](m13-ParticlesAndRain.md),
  [M15](m15-SmokeAndSteam.md) and [M21](m21-Generators.md).

## What exists

- **A frame is evaluated, not posed into items.** `Scene::evaluate()` evaluates the current frame
  and `Scene::evaluate(frame)` any frame. The result is an `Evaluation` in
  [vertical3d/src/scene/evaluation/Evaluation.h](../../../vertical3d/src/scene/evaluation/Evaluation.h):
  two maps keyed by item, `Placed` and `Pose`, held as a copy. A keyed property takes its curve's
  value. An edit to a keyed property at the current frame stays pending until the frame is set.
- **The hierarchy is the only relation between items.** A world matrix is the parent's world
  matrix times the local one, and a child inherits the whole matrix. `Scene::parent()`,
  `children()`, `ancestors()` and `uppermost()` hold it, and `command::Group` and
  `command::Parent` change it.
- **What can be keyed is fixed for each kind.** `properties(kind)`, `declares()` and `added(kind)`
  in [vertical3d/src/scene/Properties.h](../../../vertical3d/src/scene/Properties.h) list the
  paths. The kinds are mesh, camera, light, group and curve.
- **Nothing is cached across times.** The scene keeps its latest evaluation, keyed by frame,
  revision and whether pending edits show.
- **The scene is read and changed on one thread.** A batch evaluates each frame on its own, and
  runs frames as separate moya processes.
- **No deformer exists anywhere.** There is no lattice, blend shape or wrap. `api/model`'s `Model`
  has no morph targets, and the glTF reader in
  [api/interchange/internal/Reader.cxx](../../../api/interchange/internal/Reader.cxx) logs and
  drops morph targets and their keyed weights.

[ADR-0104](../../adr/editor/0104-editor-the-scene-evaluates-a-hierarchy-of-items.md) chose the
hierarchy over a dependency graph while nothing needed one.
[ADR-0120](../../adr/editor/0120-editor-a-frame-is-evaluated-not-posed-into-items.md) names the
evaluation as the place where constraints, drivers and evaluated geometry go.
[editor/Animation.md](../../editor/Animation.md) and [editor/Scene.md](../../editor/Scene.md)
describe the evaluation and the hierarchy.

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
  exports of [M1](../completed/m01-MeshAttributesAndExport.md).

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
