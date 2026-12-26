# RT5. Environment Light

Milestone 5 of the [realtime rendering roadmap](../RealtimeRendering.md). A scene is lit by its
surroundings, so metal and wet ground have something to reflect.

- **Gated by**: where an environment is filtered.
- **Needs**: [RT3](rt03-PhysicallyBasedMaterials.md).
- **Leads to**: [RT8](rt08-ReflectionsAndContact.md).

## What exists

- **The light from around a scene is one fill**, a strength added before the bands. It has no
  colour of its own and no picture.
- **No image is a cube map.** An `Image` can have layers, and a view of them as an array.
- **A texture can hold floats**, by `TextureFactory`'s `Texels`, but its sampler filters nothing.
- **moya renders dome lights** from an environment picture, as
  [Lights.md](../../offline/Lights.md) describes. That gives this milestone a picture to be held
  to.

## What it needs

- **An environment**: a picture of the surroundings filtered for each roughness, with a diffuse
  part.
- **A blend of two environments**, so a night turns into a dawn.
- **An environment captured at a place in the scene** and used near it, because a street is not
  lit by the open sky alone.

## Decisions

- **Where environments are filtered**: on the device as an app runs, ahead of time by a tool, or
  both.

## Done when

A row of spheres from smooth to rough, in metal and in plastic, agrees with moya's render under
the same environment. A test scene blends from a night to a dawn with no visible step. A sphere
under an awning reflects the awning and not the sky.
