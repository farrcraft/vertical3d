# RT3. Physically Based Materials

Milestone 3 of the [realtime rendering roadmap](../RealtimeRendering.md). A model from a file is
drawn with its whole material: metal, roughness, normals, occlusion and emission.
[M3](../production/m03-OneLookInBothRenderers.md) of the production roadmap owns the evaluation,
the editor's views and the comparison with moya. This milestone holds what a game needs beside it.

- **Gated by**: how the realtime renderer evaluates a material, which also gates M3.
- **Needs**: [RT1](../completed/rt01-LightAboveWhite.md) and [RT2](rt02-FilteredTextures.md). It
  shares M3's evaluation.
- **Leads to**: [RT4](rt04-LocalLights.md), [RT5](rt05-EnvironmentLight.md), and the neon signs of
  [RT6](rt06-Glow.md).

## What exists

- **There is one lit look.** `renderer::Lit` draws a key light and a fill in three flat bands,
  with an outline. [Lighting.md](../../api/rendering/Lighting.md) describes it. An app can replace
  its shaders, and a replacement reads the same data.
- **A material is a base colour and one texture**, in `Lit::Object`. `Model::Material` in
  [api/model/Model.h](../../../api/model/Model.h) keeps no more, so the glTF loader drops the
  rest.
- **A vertex is a position, a normal and a UV**, with no tangent.
- **Lit surfaces are opaque.** The lit pipelines do not blend, and no part of a texture is cut
  away by its alpha.
- **Every texture is in one array**, and an object names its own by a slot. A material can use
  more textures with no new descriptor sets.
- **The materials exist outside the renderer.** `api/material` holds OpenPBR's parameters, which
  the editor edits and moya renders. [Materials.md](../../api/Materials.md) describes them.

## What it needs

- **The whole material from glTF**: metalness, roughness, normal, occlusion and emission, with
  their textures.
- **A tangent on a vertex**, read from the file or worked out from the UVs.
- **Parts cut out by alpha**, in the lit pass and in the shadow pass.
- **Transparent parts**: lit, sorted back to front, and drawn after the opaque ones.
- **A choice of look for each scene**, between the cel look and this one.

## Decisions

- **How the realtime renderer evaluates a material.** M3 states the choice, and the
  [survey](../ProductionSuiteSurvey.md#materials) covers it. The ADR takes a game's needs into
  account as well as the editor's.

## Done when

A demo in this tree draws a glTF model with every map, a part cut out by its alpha and a pane of
glass. M3's comparison test covers the materials a game loads. A scene in the cel look draws the
same bytes as before.
