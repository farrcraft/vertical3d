# brep

Boundary representation meshes with half-edge topology and named attributes on their parts,
which the editor models with, and flat areas cut into triangles.

Its CMake target is `v3dlib_brep`. A project outside the tree links it as `v3d::brep`.

- [editor/Scene.md](../../docs/editor/Scene.md#meshes) describes it, in the editor that uses it.
- `flat::cut()` in [flat/Cut.h](flat/Cut.h) cuts a flat area into triangles.
- [flat/Edit.h](flat/Edit.h) adds, moves and removes the points and the fixed edges of a flat mesh.
- Its classes and functions are in the [API reference](https://farrcraft.github.io/vertical3d/reference/namespacev3d_1_1brep.html).
- [api/README.md](../../docs/api/README.md) lists every library and what each one links.
