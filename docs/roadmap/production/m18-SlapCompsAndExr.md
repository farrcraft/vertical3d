# M18. Slap Comps and EXR for Compositors

Milestone 18 of the [production suite roadmap](../ProductionSuite.md). The editor gains slap
comps: a node graph over moya's live render, its AOVs and its light groups, so a render is judged
in its final form while it refines. moya's EXRs are named so that outside compositors read every
channel. Final compositing stays outside.

- **Gated by**: what the suite writes for EXR channel names and Cryptomatte.
- **Needs**: nothing. moya's compositing output is built, so it can start now.
- **Leads to**: nothing.

## What exists

- **moya writes the outputs a compositor uses.** [moya/libmoya/channel/](../../../moya/libmoya/channel/)
  holds the channels and Cryptomatte, and [moya/libmoya/lpe/](../../../moya/libmoya/lpe/) holds
  light path expressions. A light's `lightGroup` names its group, and a group's channel is an
  expression over it. Deep EXR holds colour, alpha, depth and IDs with a manifest.
  [offline/Compositing.md](../../offline/Compositing.md) and
  [offline/Output.md](../../offline/Output.md) describe them, with the channel names.
- **EXR is moya's own.** moya reads and writes EXR in
  [moya/libmoya/exr/](../../../moya/libmoya/exr/). `api/image` handles BMP, JPEG, PNG, TGA and SVG
  only. `api/image/production` reads and writes a flat EXR of one layer through OpenImageIO, with
  its colour space, and refuses a deep one.
- **The render view shows four channels**: the beauty, the denoised beauty, albedo and normal.
  It shows no AOV or light group. A batch from the editor writes PNG through `moya.exe`.
  [editor/Rendering.md](../../editor/Rendering.md) describes both.
- **There is no image node graph** in the tree. imagetool converts, crops, packs and unpacks.

## What it needs

- **EXR's layers and deep samples in `api/image/production`**, so the editor and imagetool read
  everything moya writes. `api/colour` holds OpenColorIO already.
- **Every channel in the render view**: any AOV, light group or Cryptomatte matte, shown through a
  colour transform.
- **A comp graph**: nodes that read the render's channels, grade, merge, mask by Cryptomatte and
  transform colour, through OpenImageIO.
- **The graph applied live** in the render view as the render refines, and **to a batch**, writing
  the comp beside the render.
- **EXR named for compositors**: moya's channels, light groups, Cryptomatte and deep images named
  as Nuke, Resolve and Blender read them, with a test that reads them back by those names.
- **Batches written as EXR** with every channel the render settings name.

## Decisions

- **What the suite writes for EXR channel names and Cryptomatte**: the layer and channel names,
  the parts of a multi-part file, and the Cryptomatte metadata.
- **Whether the suite grows a final compositor** does not gate this milestone. A decision for one
  adds a milestone after it.

## Done when

A slap comp that regrades the neon light group updates as the live render refines, and the same
graph runs over a batch. The shot's EXRs open in Resolve and Blender with every AOV, light group
and Cryptomatte matte named and working.
