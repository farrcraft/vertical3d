# M2. Materials

Milestone 2 of the [production suite roadmap](../ProductionSuite.md). The editor gains materials:
OpenPBR records assigned to items and faces, edited in the Shading workspace, fed by texture sets
from outside painters, and rendered by moya. A render of the editor's scene stops being grey.

- **Gated by**: what a material is. How a scene is composed, drafted, because a material is the
  first record an asset publishes.
- **Needs**: [M1](../completed/m01-MeshAttributesAndExport.md), for UVs.
- **Leads to**: [M3](m03-OneLookInBothRenderers.md), [M5](m05-ShotsFromSharedAssets.md) and
  [M10](m10-LightsAndTimeOfDay.md).
- **Plan**: [Materials](../../plans/Materials.md).

## What exists

- **The editor has no material.** Its item kinds are mesh, camera, light, group and curve. Import
  logs a material as unsupported, as [editor/Files.md](../../editor/Files.md) describes.
- **Every render uses one material.** `SceneTranslator::material()` in
  [vertical3d/src/render/SceneTranslator.cxx](../../../vertical3d/src/render/SceneTranslator.cxx)
  makes a RenderMan `matte` surface in white and assigns it to every instance. The RIB export
  writes `Surface "matte"` once.
- **The exports carry no material.** The USD export binds one diffuse `UsdPreviewSurface`,
  coloured by `displayColor`, to every mesh, so a USD renderer shades it as the RIB export is
  shaded. The glTF export writes no material. [api/Interchange.md](../../api/Interchange.md)
  describes both.
- **The Shading workspace** is a perspective view shaded smooth, with the properties beside it.
- **moya renders OpenPBR.** [moya/libmoya/material/](../../../moya/libmoya/material/) compiles
  MaterialX graphs into a node program every device runs, with OpenPBR Surface as its surface.
  OSL patterns join the same networks. [offline/Materials.md](../../offline/Materials.md)
  describes them.
- **moya's texture cache** reads tiled EXR by tile, with UDIM tiles, as
  [offline/Textures.md](../../offline/Textures.md) describes.
- **RIB and USD name materials.** RIB names them through `Surface`, or `Pattern` and `Bxdf`.
  Hydra reads `material` prims in the `mtlx` or universal context.
- **No texture set from Painter or Mari is read anywhere.**

[ADR-0190](../../adr/offline/0190-offline-materials-are-a-bsdf-library-and-materialx-graphs.md)
and [ADR-0202](../../adr/offline/0202-offline-a-material-is-a-network-of-shading-nodes.md)
decide moya's side.

## What it needs

- **A material record** in the scene document, holding OpenPBR's parameters, and MaterialX graphs
  for patterns as the decision sets.
- **Assignment** to an item, and to faces of a mesh, with undo.
- **The Shading workspace** edits a material: its parameters, its textures and its graph.
- **Texture sets read in** from Painter and Mari, mapped onto OpenPBR's inputs by their names.
- **moya renders the materials** through the `SceneTranslator` in place of the one matte surface,
  and through the RIB export for a batch.
- **glTF and USD carry materials**: import reads them, and the exports of
  [M1](../completed/m01-MeshAttributesAndExport.md) write them. glTF's material extensions map
  onto OpenPBR's lobes.

## Decisions

- **What a material is**: OpenPBR's parameters stored directly, or a MaterialX graph for every
  material. Painter's texture sets and glTF's extensions both map onto the parameters.
- **How a scene is composed**, drafted. A material is the first record an asset publishes in
  [M5](m05-ShotsFromSharedAssets.md), so its record is shaped with references in mind.

## Done when

The robot, with a texture set from Painter, renders in moya from the editor with every map the
set holds. Its USD export renders the same in moya's Hydra delegate, held by the statistical
oracle.

The suites check this on a set that Blender bakes, in the file names and channels of Painter's
OpenPBR preset. No set exported by Painter itself has been read.
