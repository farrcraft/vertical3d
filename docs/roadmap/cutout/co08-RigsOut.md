# CO8. Rigs Out

Milestone 8 of the [cut-out authoring roadmap](../CutOutAuthoring.md). A finished rig is exported
as glTF with its images packed into one atlas, by hand or by a script for a whole project.

- **Gated by**: nothing.
- **Needs**: [CO1](../completed/co01-RigsInTheScene.md) and [CO5](co05-KeysARigNeeds.md).
- **Leads to**: nothing.

## What exists

- **`gltf::write()` writes a figure** as a rig of `V3D_rig`, with an animation for each clip, as
  [Interchange.md](../../api/Interchange.md#rigs-written-as-gltf) describes.
  The editor exports through it, with each image in a file of its own beside a
  `.gltf`, or within a `.glb`.
- **`image::pack()` packs named images into one square sheet**, with a gutter of one texel, and
  premultiplies it, as [Images.md](../../api/Images.md#packing-a-sprite-sheet) describes.
  imagetool's `--pack` writes one with its table. A sprite is not turned or trimmed, and has no
  pivot.
- **A rig names a rectangle of a texture** for each image. A rectangle cannot be turned a quarter,
  or say what was trimmed from it.
- **The headless editor exports** a scene from a script.

## What it needs

- **A packer that turns a part** by a quarter turn where it fits better, trims its empty edges and
  keeps the offset, and keeps a pivot for each part.
- **Padding around each part**, with its edge pixels repeated, and an atlas premultiplied and
  marked so.
- **The same packing in imagetool.**
- **A rig that reads such an atlas**: the engine draws a turned and trimmed part where the whole
  one was, and `V3D_rig` carries what that needs.
- **An export that packs**, with the atlas beside the file or in it, and a mesh's UVs moved to
  match.
- **A script that exports every rig of a project**, headless.

## Decisions

None. How `V3D_rig` states a turned and trimmed part changes the extension, and gets an ADR in the
milestone's plan if it is hard to reverse.

## Done when

A figure exported with its atlas draws the same picture in the engine as it does with its separate
images. The atlas is smaller than one with no part turned or trimmed. One command exports every
rig of a project, and running it again writes the same bytes.
