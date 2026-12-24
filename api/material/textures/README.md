# material_textures

Texture sets, the images a painter writes for one surface, read into a material and written from
one by presets that say how the files are named and packed.

Its CMake target is `v3dlib_material_textures`. A project outside the tree links it as
`v3d::material_textures`. The default presets are the documents in [presets/](presets/).

- [api/Materials.md](../../../docs/api/Materials.md#texture-sets) describes how to use it.
- Its classes and functions are in the [API reference](https://farrcraft.github.io/vertical3d/reference/namespacev3d_1_1material_1_1textures.html).
- [api/README.md](../../../docs/api/README.md) lists every library and what each one links.
