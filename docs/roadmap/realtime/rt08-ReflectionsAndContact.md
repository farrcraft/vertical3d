# RT8. Reflections and Contact

Milestone 8 of the [realtime rendering roadmap](../RealtimeRendering.md). Wet ground shows the
signs above it, and creases and the ground under a crate are darker.

- **Gated by**: how reflections are found.
- **Needs**: [RT5](rt05-EnvironmentLight.md). A method that reads the last frame also needs the
  motion of [RT7](rt07-AntiAliasing.md).
- **Leads to**: nothing.

## What exists

- **Nothing in the renderer reflects the scene**, and nothing darkens a crease.
- **A scene's depth can be read by a later pass**, when its target is built with sampled depth.
  `LitScene` stores no normals or roughness for a pass to read.
- **A second view of a scene can be drawn** into a target of its own, as a mirrored view would be.
- **The renderer builds no ray tracing structures.** moya's device back ends are separate from it.

## What it needs

- **Reflections of the scene** on wet ground and other smooth surfaces.
- **A fall back to the environment** of [RT5](rt05-EnvironmentLight.md) where a reflection finds
  nothing, with no visible border.
- **Reflections blurred by roughness**, so a drying street loses them gradually.
- **Contact shading**: creases and the ground under things darkened, because less of the
  surroundings reaches them. It dims the light of the surroundings, and not the light of a lamp.

## Decisions

- **How reflections are found**: in the picture already drawn, by drawing the scene again mirrored
  in a flat plane, or by tracing rays on a device that can. A device that cannot trace needs one
  of the others in any case.

## Done when

A puddle shows the neon sign above it, and keeps showing the environment as the sign leaves the
picture. As the ground's roughness rises, the reflection blurs and is gone with no step. A crate
on a lit floor looks as if it stands there.
