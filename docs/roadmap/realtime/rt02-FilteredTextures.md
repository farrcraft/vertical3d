# RT2. Filtered Textures

Milestone 2 of the [realtime rendering roadmap](../RealtimeRendering.md). Textures are uploaded
with mipmaps and read with anisotropic filtering, so a long street does not shimmer. They can also
be uploaded compressed.

- **Gated by**: which compressed formats are read, and in which container.
- **Needs**: nothing.
- **Leads to**: [RT3](rt03-PhysicallyBasedMaterials.md).

## What exists

- **Every texture has one mip level.** `TextureFactory` in
  [vulkan/memory/TextureFactory.h](../../../api/render/realtime/vulkan/memory/TextureFactory.h)
  makes no others. The `Image` it fills can hold more, by its spec's `mipLevels`.
- **No sampler filters anisotropically.** `Sampler::Spec` in
  [vulkan/pipeline/Sampler.h](../../../api/render/realtime/vulkan/pipeline/Sampler.h) has a
  largest level and no setting for it.
- **A colour texture is read as linear light** when it is uploaded as sRGB, as
  `resource::MeshRegistry` uploads an albedo. Nothing marks a texture as a normal map.
- **Textures are uploaded uncompressed**, at 8 bits a channel or as four floats a texel.
- **Uploads do not wait for the GPU**, so a street can load as the game runs.

## What it needs

- **Mipmaps**, made on upload or read from the file. A colour texture is averaged in linear light,
  and a normal map's texels are made unit length again.
- **Anisotropic filtering** on a sampler, up to what the device allows.
- **Compressed textures**, because a material's maps take several times the memory of one base
  colour.
- **Atlases left as they are.** Text and sprites read the level they read today.

## Decisions

- **Which compressed formats and which container are read**, and whether imagetool writes them.

## Done when

A long, finely patterned floor seen at a slant holds still as the camera moves along it. A test
holds each mip level of a colour texture and of a normal map to values worked out by hand. A
compressed texture is drawn on each platform a release ships for, and its plan records the memory
saved.
