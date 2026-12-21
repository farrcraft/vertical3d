# image_production

Images in the formats production tools exchange, among them EXR, TIFF, HDR and PSD, read and
written with the colour space each file states. It is the one api library that links OpenImageIO.
See [ProductionImages.md](../../../docs/api/ProductionImages.md).

Its CMake target is `v3dlib_image_production`. A project outside the tree links it as
`v3d::image_production`.

- [api/ProductionImages.md](../../../docs/api/ProductionImages.md) describes how to use it, and what
  it does with each format.
- Its classes and functions are in the [API reference](https://farrcraft.github.io/vertical3d/reference/namespacev3d_1_1image_1_1production.html).
- [api/README.md](../../../docs/api/README.md) lists every library and what each one links.
