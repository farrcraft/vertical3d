# M1. Mesh Attributes and Export

Milestone 1 of the [production suite roadmap](../ProductionSuite.md). A mesh gains the data a
look needs: UVs, normals, vertex colours and creases. The editor gains its first ways out other
than RIB: glTF for the games half and USD for other tools. Every later milestone renders or
exports a mesh with these attributes.

- **Gated by**: how a mesh stores its attributes. What the suite writes for glTF and USD.
- **Needs**: nothing. It can start now.
- **Leads to**: [M2](m02-Materials.md), [M4](m04-UvsAndSubdivision.md) and
  [M6](m06-EvaluationAndDeformers.md).
- **Plan**: [MeshAttributesAndExport](../../plans/MeshAttributesAndExport.md).

## What exists

- **A mesh holds points and topology only.** `api/brep`'s
  [BRep.h](../../../api/brep/BRep.h) holds vertices, faces and half edges. A vertex holds its
  point. A face holds its normal and one half edge. A half edge holds its vertex, face, pair and
  next. There is no corner record, and no UV, vertex colour or crease.
- **The scene document stores the same three arrays.** A `geometry` record holds `vertices`,
  `edges` and `faces` as blobs, as [editor/Files.md](../../editor/Files.md) describes.
- **Import drops everything but points.** `interchange::Mesh` in
  [api/interchange/Mesh.h](../../../api/interchange/Mesh.h) holds a name, points, face counts and
  indices.
  - The glTF reader drops normals, UVs and colours without a note.
  - The USD reader drops primvars, normals, the subdivision scheme and creases without a note.
- **moya receives points and indices.** `Triangles::of` in
  [vertical3d/src/render/Triangles.h](../../../vertical3d/src/render/Triangles.h) gives points
  and indices, and the `SceneTranslator` builds moya's mesh from them. The RIB export writes
  `PointsPolygons` with `P` alone.
- **The only export is RIB**, through `project::export::rib`. There is no glTF or USD writer in
  the tree.

[ADR-0098](../../adr/editor/0098-editor-topology-changes-undone-from-snapshots.md) undoes topology
changes from snapshots, so attributes stored on the mesh are covered by the same undo.
[ADR-0123](../../adr/scene/0123-interchange-file-readers-fill-a-neutral-scene.md) has file
readers fill a neutral scene, which a writer can read from in turn.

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
