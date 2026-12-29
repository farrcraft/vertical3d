# M21. Generators

Milestone 21 of the [production suite roadmap](../ProductionSuite.md). A mesh item gains
operations that make faces, held live and not applied: a mirror, an array, a boolean and others
like them. The artist edits half a hull or one link of a chain, and sees the whole.

- **Gated by**: where generators run, and how a made part names its source.
- **Needs**: [M6](../completed/m06-EvaluationAndDeformers.md), whose evaluation they join.
- **Leads to**: nothing.

## What exists

- **Every modelling operation is applied at once.** `api/brep/Operations.h` holds them. Undo takes
  one back, and nothing keeps its settings to change later.
- **There is no mirror, array or boolean** in the editor or in `api/brep`. A manipulator cannot
  mirror an item.
- **Items can share one geometry**, so repeated parts can be placed by hand as items.
- **Parts are named by number.** A selection, a script and each attribute on a mesh name a vertex,
  an edge or a face by its place in the mesh.

[M6](../completed/m06-EvaluationAndDeformers.md) gives a mesh item a stack of deformers, which move
points and keep that numbering.
[ADR-0331](../../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md) leaves
an operation that makes faces out of the stack. Its readers take faces from the evaluated mesh, so
a generator needs no change to them.

## What it needs

- **A list of generators on a mesh item**, in order, each with a name, a switch and values that
  can be keyed. Commands add, remove, reorder and switch them, with undo, from a script or a menu.
- **Generators**:
  - A mirror across a plane or another item, which joins the points on the plane.
  - An array along an offset, about an item or along a curve, with a count.
  - A boolean with another mesh item: join, cut or keep what they share.
  - A bevel of edges by their sharpness or angle, and a shell of a thickness.
- **A source for each made part.** Each made face names the authored face it came from, or none.
  It takes the material slot, the UVs and the other attributes of its source.
- **Picking through that source.** A click on a made face selects the authored face, or nothing
  where there is none.
- **Apply**: a command replaces the authored mesh with what the generators make. It carries blend
  shapes and weights where each part has a source, and says what it drops where one has none.
- **The views, the renders and the exports** show the made mesh. An array that nothing deforms is
  sent to moya as instances.

## Decisions

- **Where generators run.** After the deformers, they work on a mesh already posed, and blend
  shapes and weights keep the authored numbering. A mirror then mirrors the pose, so a character
  modelled as one half cannot raise one arm unless the mirror is applied before it is rigged.
  Before the deformers, a mirrored half can be posed apart, as Blender's order of a mirror and
  then an armature has it. Weights and blend shapes then have to be carried to the made points.
  The record chooses one, or both.
- **How a made part names its source**: a map from each made part, or an attribute on the made
  mesh.

## Done when

A prop is made from half a body with a mirror, a row of rivets with an array, and a hole cut by a
keyed boolean. Editing the half changes the whole in every view. It renders in moya and exports as
glTF and USD as the editor shows it.
