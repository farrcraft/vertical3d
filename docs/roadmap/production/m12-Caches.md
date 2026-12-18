# M12. Caches

Milestone 12 of the [production suite roadmap](../ProductionSuite.md). The editor reads caches
from outside simulators and groomers: Alembic curves for grooms, and OpenVDB sequences for smoke,
steam and fog. It draws them and renders them with motion blur. The effects milestones build on
the same caches.

- **Gated by**: what the suite writes for Alembic and OpenVDB.
- **Needs**: nothing. It can start now.
- **Leads to**: [M13](m13-ParticlesAndRain.md), [M14](m14-Grooming.md) and
  [M15](m15-SmokeAndSteam.md).

## What exists

- **moya reads OpenVDB grids.** `volume::read()` in
  [moya/libmoya/volume/Grid.h](../../../moya/libmoya/volume/Grid.h) reads one named float grid
  and converts it to NanoVDB. RIB names a grid through `Volume "blobbydso:impl_openvdb"`, and USD
  through `OpenVDBAsset` fields. [offline/Volumes.md](../../offline/Volumes.md) describes it.
- **moya renders curves.** Its `curves` kind is linear or cubic, flat or round, with a width that
  can move over the shutter. Hair scatters by Chiang's model through MaterialX's hair BSDF. Hydra
  reads basis curves and points, and samples points, widths and transforms over the shutter.
- **The editor has curve items.** [vertical3d/src/scene/item/Curve.h](../../../vertical3d/src/scene/item/Curve.h)
  holds a curve of `api/curve`'s types, with a width, and the `SceneTranslator` and the RIB export
  send them to moya.
- **There is no Alembic** in the tree. The USD port builds without its Alembic plugin.
- **There is no sequence of grids.** A volume reads one file, nothing in a volume moves over the
  shutter, and a RIB `Volume` keeps its first pose.
- **The editor sends no motion to moya.** It writes no shutter and no motion samples.

## What it needs

- **Alembic read** through its C++ library: curves with widths, and points, over frames.
- **OpenVDB sequences**: a grid named by a frame pattern, read at each frame.
- **A cache item** in the editor that refers to the files, with a frame offset and a rate.
- **Caches drawn in the views**: curves as lines and grids as bounds or slices.
- **Motion blur from the editor**: a shutter in the render settings, and motion samples for
  transforms and for cached points sent to moya.
- **Motion in moya's volumes**: a grid's velocity, or two grids blended across the shutter.

## Decisions

- **What the suite writes for Alembic and OpenVDB**: which Alembic schemas it reads, how a frame
  sequence is named, and which grid names it expects.

## Done when

A groom from Blender as Alembic curves, and a steam sequence as OpenVDB, placed in a scene, draw
in the views at every frame and render in moya with motion blur.
