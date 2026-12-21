# triplets

vcpkg overlay triplets: the tree's own `x64-windows`, `x64-windows-release`, `x64-linux`,
`arm64-linux`, `arm64-osx` and `arm64-osx-release`, which name the compiler in a package's ABI
by its version rather than a hash of its binary. Both `vcpkg-configuration.json` files name this
directory in `overlay-triplets`, and so does a consumer repository that uses the api.

[docs/contributing/Dependencies.md](../docs/contributing/Dependencies.md#the-triplets) says what
they change and why.
