# interchange_rig

The engine's glTF extension, `V3D_rig`, read into cut-out rigs with their clips, and into the events
and constraints of a model. It writes rigs too.

Its CMake target is `v3dlib_interchange_rig`. A project outside the tree links it as
`v3d::interchange_rig`.

- [api/Interchange.md](../../../docs/api/Interchange.md#rigs-in-gltf) describes how to use it.
- [api/Models.md](../../../docs/api/Models.md#cut-out-rigs-in-gltf) describes the extension.
- `constraint/` (`v3d::interchange::rig::constraint`) reads the constraints of a rig or a model.
- `write/` (`v3d::interchange::rig::write`) writes a scene's cut-out figures into a glTF document,
  and holds what the glTF writer shares with it.
- Its classes and functions are in the [API reference](https://farrcraft.github.io/vertical3d/reference/namespacev3d_1_1interchange_1_1rig.html).
- [api/README.md](../../../docs/api/README.md) lists every library and what each one links.
