# M1. Mesh Attributes and Export

Milestone 1 of the [production suite roadmap](../ProductionSuite.md). A mesh gains the data a
look needs: UVs, normals, vertex colours and creases. The editor gains its first ways out other
than RIB: glTF for the games half and USD for other tools. Every later milestone renders or
exports a mesh with these attributes.

- **Gated by**: how a mesh stores its attributes. What the suite writes for glTF and USD.
- **Needs**: nothing. It can start now.
- **Leads to**: [M2](../production/m02-Materials.md), [M4](../production/m04-UvsAndSubdivision.md) and
  [M6](../production/m06-EvaluationAndDeformers.md).
- **Plan**: [MeshAttributesAndExport](../../plans/completed/MeshAttributesAndExport.md),
  closed on 2026-12-20.

## What exists

The milestone is done, by the plan
[MeshAttributesAndExport](../../plans/completed/MeshAttributesAndExport.md).

- **A mesh holds named attributes on its parts.** `api/brep` keeps layers on points, numbered
  edges, faces and corners: UVs, colours, the `flat` and `sharp` flags and custom normals that
  shading derives from, and creases. [editor/Scene.md](../../editor/Scene.md#meshes) gives the
  rules.
- **Every modelling operation keeps them**, and undo restores them with the shape. The
  primitives are made with UVs. Commands set the shading, the creases and the colours.
- **The scene document stores them**, one blob for each attribute, at geometry version 2, as
  [editor/Files.md](../../editor/Files.md) describes.
- **glTF and USD import read them**, and note what they leave out.
- **The views and moya draw them.** The shaded view draws the normals and colours, and the
  `SceneTranslator` and the RIB export send `N`, `st` and `Cs`. Creases are saved and
  exported but not sent to moya, which reads them only on a subdivision surface.
- **The editor exports glTF and USD**, by `interchange::writeGltf()` and
  `interchange::usd::write()`, with meshes, cameras, lights, the hierarchy and keys.
  `project::export_scene` runs either, or the RIB export, from a script.
  [api/Interchange.md](../../api/Interchange.md) gives what each writes.
- **The editor sees its world right-handed**, as glTF and USD do, so an export shows what the
  editor shows.

## What it needs

- **Attributes on `api/brep`**: UVs, normals and vertex colours on corners, and creases on edges
  and vertices.
- **Every modelling operation keeps them**: extrude, inset, split and merge give new corners
  values interpolated from their neighbours. Undo restores them.
- **The scene document stores them**, with a migration for documents that have none.
- **glTF and USD import read them**, and note what they still drop.
- **moya receives them**, through the `SceneTranslator` and the RIB export, so a render shows
  smooth normals and can look up a texture.
- **glTF and USD export** of meshes with their attributes, cameras, lights, the hierarchy and
  keys, through the neutral scene of `api/interchange`.
- **A command for each export**, so a script and a headless run can export.

## Decisions

- **How a mesh stores its attributes**: fixed fields on faces and corners, or named layers of any
  type. Not surveyed.
- **What the suite writes for glTF and USD**: the up axis, the unit of length, names, and how a
  key's interpolation maps onto each format's.

## Done when

The robot's body, modelled in the editor, exports as glTF that a demo loads and as USD that
moya's Hydra delegate renders. A round trip through Blender keeps its UVs, normals, creases and
keys.
