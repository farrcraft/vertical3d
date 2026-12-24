# M2. Materials

Milestone 2 of the [production suite roadmap](../ProductionSuite.md). The editor gains materials:
OpenPBR records assigned to items and faces, edited in the Shading workspace, fed by texture sets
from outside painters, and rendered by moya. A render of the editor's scene stops being grey.

- **Gated by**: what a material is. How a scene is composed, drafted, because a material is the
  first record an asset publishes.
- **Needs**: [M1](m01-MeshAttributesAndExport.md), for UVs.
- **Leads to**: [M3](../production/m03-OneLookInBothRenderers.md), [M5](../production/m05-ShotsFromSharedAssets.md) and
  [M10](../production/m10-LightsAndTimeOfDay.md).
- **Plan**: [Materials](../../plans/completed/Materials.md), closed on 2026-12-23.

## What exists

The milestone is done, by the plan [Materials](../../plans/completed/Materials.md).

- **A scene holds materials.** `api/material` holds one as plain data: OpenPBR Surface's inputs,
  each a constant, a texture, a mesh attribute or the output of a MaterialX pattern node.
  [api/Materials.md](../../api/Materials.md) describes it, and the scene document saves it at schema
  version 7, as [editor/Files.md](../../editor/Files.md) describes.
- **An item or its faces wear one.** A geometry names slots, and each item gives each slot a
  material, with undo. [editor/Scene.md](../../editor/Scene.md#materials) gives the rules.
- **The Shading workspace edits them**, by a materials panel, a material editor and a pattern graph,
  beside a shaded view and one that moya renders. A script runs the same operations.
- **Texture sets are read by presets**: Painter's metallic and roughness export, OpenPBR's names,
  glTF's packing, common names, and a project's own.
- **moya renders them**, with a material on each face, in the interactive views, a batch and the RIB
  export. [editor/Rendering.md](../../editor/Rendering.md#materials) describes how they are sent.
- **glTF and USD carry them**, in and out, as [api/Interchange.md](../../api/Interchange.md)
  describes.
- **The shaded view draws a material's base colour** and nothing else of it.

## What it needs

- **A material record** in the scene document, holding OpenPBR's parameters, and MaterialX graphs
  for patterns as the decision sets.
- **Assignment** to an item, and to faces of a mesh, with undo.
- **The Shading workspace** edits a material: its parameters, its textures and its graph.
- **Texture sets read in** from Painter and Mari, mapped onto OpenPBR's inputs by their names.
- **moya renders the materials** through the `SceneTranslator` in place of the one matte surface,
  and through the RIB export for a batch.
- **glTF and USD carry materials**: import reads them, and the exports of
  [M1](m01-MeshAttributesAndExport.md) write them. glTF's material extensions map
  onto OpenPBR's lobes.

## Decisions

- **What a material is**: OpenPBR's parameters stored directly, or a MaterialX graph for every
  material. Painter's texture sets and glTF's extensions both map onto the parameters.
- **How a scene is composed**, drafted. A material is the first record an asset publishes in
  [M5](../production/m05-ShotsFromSharedAssets.md), so its record is shaped with references in mind.

## Done when

The robot, with a texture set from Painter, renders in moya from the editor with every map the
set holds. Its USD export renders the same in moya's Hydra delegate, held by the statistical
oracle.

The milestone closed on a set that Blender bakes, in the file names and channels of Painter's OpenPBR
preset. The suites check the renders on that set. No set exported by Painter itself has been read,
which [TODO.md](../../TODO.md#editor) holds.
