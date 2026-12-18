# M11. Scenes at Scale

Milestone 11 of the [production suite roadmap](../ProductionSuite.md). The editor gains a point
instancer, so a set can hold one prop many thousands of times. A street dressed that way opens,
draws and renders at interactive rates.

- **Gated by**: nothing.
- **Needs**: [M5](m05-ShotsFromSharedAssets.md), because the instanced props are published
  assets.
- **Leads to**: nothing.

## What exists

- **moya holds a prototype once.** Its `group` and `instance` kinds nest, up to four deep.
  `geometry::gather()` keeps each prototype once, and the traversal builds one hierarchy for each
  prototype and one for the world. [offline/Traversal.md](../../offline/Traversal.md) describes
  it. Its benchmark has a scene of instances.
- **Hydra reads USD's instancers** into groups and instances, and drops per-instance primvars,
  as [offline/Hydra.md](../../offline/Hydra.md#instancing) describes.
- **The editor shares geometry.** Mesh items refer to a shared geometry record, and the outliner
  shows how many share one. The `SceneTranslator` makes one prototype for each shared record, and
  the RIB export writes `ObjectBegin` and `ObjectInstance`.
  [editor/Scene.md](../../editor/Scene.md#shared-geometry) describes it.
- **The editor's views draw each item on its own.** `ShadedPass` draws an item at a time with a
  push constant. The realtime renderer's lit pass draws instanced, but the editor does not use
  it.
- **USD import reads an instanced prim as copies.**
- **There is no instancer or scatter item** in the editor, and no measurement of the editor with
  a large scene.

[ADR-0218](../../adr/editor/0218-editor-shared-geometry-is-a-record-mesh-items-refer-to.md) makes
shared geometry a record.

## What it needs

- **A point instancer item**: a list of prototypes, which are referenced assets, and a transform
  and a prototype for each point, as USD's `PointInstancer` holds them.
- **Scattering** points over a surface, by density, with a seed and per-point variation.
- **Instanced draws in the views**, through the realtime renderer.
- **moya receives the instancer** as instances of one prototype each, through the
  `SceneTranslator` and the RIB export.
- **USD reads and writes `PointInstancer`**, and import keeps an instanced prim as an instance.
- **Measurements** of opening, drawing and the first interactive picture, kept as a benchmark.

## Decisions

None. A choice that turns out to be hard to reverse, such as how an instancer's points are
stored in the scene document, gets an ADR in the milestone's plan.

## Done when

The street, dressed with 50,000 instances of ten published props, opens in under five seconds,
draws at 30 frames a second or more, and gives moya's first interactive picture within two
seconds.
