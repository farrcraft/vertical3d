# interchange

Scenes in no format's terms: nodes, polygon meshes, materials, cameras, lights, curves and keys. It
opens every glTF file the api reads. See [Interchange.md](../../docs/api/Interchange.md).

Its CMake target is `v3dlib_interchange`. A project outside the tree links it as
`v3d::interchange`.

- [api/Interchange.md](../../docs/api/Interchange.md) describes how to use it.
- Its classes and functions are in the [API reference](https://farrcraft.github.io/vertical3d/reference/namespacev3d_1_1interchange.html).
- `mesh/` (`v3d::interchange::mesh`) holds the parts of a `Mesh`: its attributes, creases and
  material slots.
- [api/README.md](../../docs/api/README.md) lists every library and what each one links.
