# M4. UVs and Subdivision

Milestone 4 of the [production suite roadmap](../ProductionSuite.md). The editor gains UV layout,
automatic and by hand, over UDIM tiles, and subdivision surfaces drawn as moya renders them. An
asset can be modelled as a cage and textured across many tiles.

- **Gated by**: nothing.
- **Needs**: [M1](../completed/m01-MeshAttributesAndExport.md), for UVs and creases on a mesh.
- **Leads to**: [M20](m20-BakingLodsAndCollision.md).

## What exists

- **moya subdivides through OpenSubdiv.**
  [moya/libmoya/geometry/subdivision/](../../../moya/libmoya/geometry/subdivision/) uses
  OpenSubdiv's `Far` API for Catmull-Clark, Loop and bilinear schemes. It reads RenderMan's
  crease, corner and hole tags, and refines adaptively.
  [offline/Geometry.md](../../offline/Geometry.md) describes it. Hydra maps USD's schemes and
  tags onto it.
- **moya reads UDIM tiles**, `<UDIM>` from 1001 to 1100, as
  [offline/Textures.md](../../offline/Textures.md) describes.
- **The editor has no subdivision**, and `api/brep` has none. A mesh already holds creases on
  its edges and vertices, which the editor saves and the USD export writes. Nothing sends them
  to moya, which reads them only on a subdivision surface.
- **A mesh holds UVs.** The primitives are made with them, and every operation carries them, as
  [editor/Scene.md](../../editor/Scene.md#meshes) describes.
- **There is no UV unwrap** in the tree, and no xatlas in `vcpkg.json` or `ports/`.
- **There is no UV view** in the editor.

## What it needs

- **Automatic unwrap and packing** through xatlas, as a command with undo.
- **Seams** marked on edges, and an unwrap that cuts along them.
- **A UV view**: an area editor that shows and edits a mesh's UVs, with selection and the
  manipulators, over UDIM tiles.
- **A subdivision surface flag on a mesh item**, with a scheme and a level, and creases on its
  edges and vertices.
- **The views draw it subdivided** through OpenSubdiv, as moya renders it.
- **moya receives the cage**, with its scheme and tags, through the `SceneTranslator` and the RIB
  export, rather than a mesh subdivided by the editor.
- **glTF and USD export** write the cage with its scheme for USD, and the subdivided mesh for
  glTF.

## Decisions

None. A choice that turns out to be hard to reverse, such as where the editor's subdivision runs,
gets an ADR in the milestone's plan.

## Done when

The cat's body, a cage of a few hundred faces, unwraps onto three UDIM tiles, draws subdivided in
the views, and renders subdivided in moya with its creases.
