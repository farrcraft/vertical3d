# ADR-0280: Offline: the Hydra delegate is built for the tree and Blender

**Status**: accepted
**Date**: 2026-12-05
**Tags**: offline, build, interchange
**Documented in**: [contributing/Dependencies.md](../../contributing/Dependencies.md#the-openusd-overlay-port), [offline/Hydra.md](../../offline/Hydra.md#blender)

## Context

moya renders a USD stage as a Hydra render delegate, so OpenUSD has to be built with its imaging
libraries. vcpkg's port builds imaging only with OpenGL, which the tree does not use, and OpenUSD
builds Hydra without OpenGL when its GL, Metal and Vulkan support are all off. That build of the
port takes about twice as long and makes an archive about half as large again. A delegate loads
only in a host built against the same OpenUSD: its version, its namespace and its libraries.
Production renderers keep one delegate source and build it once for each host they support.

## Decision

The overlay port's `imaging` feature builds Hydra with no OpenGL, and the port has no feature
that builds OpenGL. The delegate, `hdMoya`, lives in `moya/hydra` and is built with every build
of moya, against the tree's OpenUSD. It is also built against Blender's OpenUSD, and is loaded
there by a Python add-on in the tree.

## Alternatives

### A separate `hydra` feature beside vcpkg's `imaging`
- **For**: `imaging` keeps the meaning it has in vcpkg's port.
- **Against**: `imaging` would include everything in `hydra`, and would still bring OpenGL into
  a tree that has none.
- **Rejected because**: Nothing in the tree needs OpenGL, so a feature that builds it serves no
  one.

### Imaging built whenever OpenUSD is
- **For**: Every build has the same OpenUSD, with one less feature to choose.
- **Against**: The editor's reader, the interchange suite and the Linux jobs would pay for Hydra
  without using it, in a CI cache that is close to its limit.
- **Rejected because**: Only moya reads Hydra.

### The delegate behind an option of its own
- **For**: A build of moya would not need Hydra, as moya's GPU back ends are optional.
- **Against**: The delegate is a client of moya's scene, as the RIB client is, and its suite
  compares a USD scene with the RIB file of the same scene.
- **Rejected because**: A build of moya without its USD client would stop checking that its
  clients agree.

### The tree's OpenUSD alone
- **For**: One build, with no Python and no dependency on another application's libraries.
- **Against**: The delegate would load only in moya's own command line and in hosts built
  against the same release, and its source would never be built against a second OpenUSD.
- **Rejected because**: A delegate that no USD application loads is not used the way delegates
  are used.

### Houdini as well
- **For**: Solaris and husk are where most production pipelines render USD.
- **Against**: Houdini's OpenUSD is an older release, built with the HDK, and a build needs a
  Houdini install on every machine and runner.
- **Rejected because**: Blender is free and installed here, and gives the same test of a second
  OpenUSD. Houdini can be added as another build of the same source.

## Consequences

- **Gains**:
  - The tree builds no OpenGL, in any feature of any port.
  - Every build of moya has its USD client, and every suite run compares USD with RIB.
  - The delegate's source is built against two releases and two namespaces of OpenUSD, so it
    stays portable to other hosts.
  - Blender renders through moya with Hydra feeding the delegate from Blender's scene rather than
    a USD stage.
- **Costs**:
  - Every build of moya, the HIP and CUDA jobs included, builds OpenUSD with Hydra, which doubles
    the port's cold build time and makes its archive about 160 MB larger.
  - The overlay port differs from vcpkg's in its features, and each update of the port has to
    remove the GL dependencies and the `vulkan` feature again.
  - The Blender build needs Blender's prebuilt libraries, which are large and served through Git
    LFS, and it has to follow each Blender release's OpenUSD.
  - The add-on is Python in a tree that otherwise allows Python only in Blender fixture
    generators.
- **Revisit when**: A tool in the tree needs OpenUSD's GPU half, such as a Storm viewport, or a
  production user needs the delegate in Houdini.
