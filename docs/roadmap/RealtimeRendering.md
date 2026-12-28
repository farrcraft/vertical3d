# Realtime Rendering: A Physically Based Scene

What `api/render/realtime` needs to draw a dense street at night, lit by neon and wet with rain,
in a game, and in what order. It is written for whoever decides what the games half of the tree
works on next.

The [reference game](https://github.com/farrcraft/vertical3d-v1-reference-game) sets the target.
It is played in the world of the reference film, so the realtime picture has to belong beside
moya's. Each milestone is proved in this tree first, by tests and a measured cost. The game then
takes it from a release.

The work is divided into [milestones](#the-milestones), each the size of one plan, with the
decisions that gate it and a check that says when it is done.

## Glossary

- **HDR (high dynamic range)**: a picture that holds light brighter than the screen can show.
- **Exposure**: the factor that scales a scene's light before it is shown.
- **Tone map**: the curve that brings a scene's light into the range a screen shows.
- **Mipmaps**: smaller copies of a texture, which a surface far away or at a slant is read from.
- **Local light**: a light with a place and a reach, such as a lantern, rather than the sun.
- **Environment light**: the light that arrives from all around, held as a picture of the
  surroundings, filtered once for each roughness.
- **Forward and deferred**: a forward pass lights each surface as it is drawn. A deferred one
  stores each pixel's surface first, and lights the pixels after.
- **Lobe**: one part of how a material reflects light, such as its coat, as OpenPBR divides it.

## What exists

The realtime renderer draws one lit look: cel shading, from a key light and a fill, with an outline
and cascaded shadows. Static and skinned models share its passes, and entities that share a model
are drawn together. A colour grade and full-screen passes follow the scene.
[Lighting.md](../api/rendering/Lighting.md) and
[ColourAndPost.md](../api/rendering/ColourAndPost.md) describe them. Each milestone's document says
what exists for it.

Four limits shape most of the milestones:

- **Light above white is lost**, because a lit scene is drawn into an sRGB target.
- **A material is a base colour and one texture**, and every lit surface is opaque.
- **A scene has one key light and a fill**, and nothing in it reflects its surroundings.
- **A pass draws into one colour image**, with one sample a pixel, and there are no compute passes.

Each pass is already timed on the GPU, with room for 64 spans in a frame, so a milestone's cost can
be measured.

## Rules for every milestone

- **The cel look stays, and stays the default.** An app that asks for nothing new draws what it
  draws today.
- **A feature that is off costs nothing**: no pass, no target and no memory.
- **Each milestone records its cost**, as the GPU time of its passes on a named GPU at 1920 × 1080,
  in a scene its plan describes.
- **Golden images hold only what a specification fixes exactly.** A lit picture is held to moya's
  by a statistical comparison, or to a value worked out by hand.
- **Every feature runs on a software driver**, so that the device tests cover it in CI, and on the
  driver the macOS release ships.

## The milestones

Each milestone is a document of its own in `realtime/`, and each is one plan's worth of work. It
says what exists in the tree for it, what it builds, the decisions that gate it, the milestones it
needs, and when it is done. When a milestone starts, it gets a plan in [plans/](../plans/), and its
document and this table link it.

The numbers begin with RT, because M and a number names a milestone of
[ProductionSuite.md](ProductionSuite.md).

| # | Milestone | What it builds | Gated by | Needs |
|---|---|---|---|---|
| RT1 | [Light above white](realtime/rt01-LightAboveWhite.md), started by [LightAboveWhite](../plans/LightAboveWhite.md) | A floating-point scene target, an exposure and a tone map | Which tone map | Nothing |
| RT2 | [Filtered textures](realtime/rt02-FilteredTextures.md) | Mipmaps, anisotropic filtering, compressed textures | Which compressed formats, in which container | Nothing |
| RT3 | [Physically based materials](realtime/rt03-PhysicallyBasedMaterials.md) | The whole glTF material, tangents, parts cut out or transparent, beside [M3](production/m03-OneLookInBothRenderers.md) | Realtime material evaluation, with M3 | RT1, RT2 |
| RT4 | [Many local lights](realtime/rt04-LocalLights.md) | Point, spot and rectangular lights at a bounded cost, a few with shadows | Forward with sorted lights, or deferred | RT3 |
| RT5 | [Environment light](realtime/rt05-EnvironmentLight.md) | A picture of the surroundings lighting a scene, blended and captured in place | Where an environment is filtered | RT3 |
| RT6 | [Glow](realtime/rt06-Glow.md) | Bright light spreading before the tone map | Nothing | RT1; RT3 for neon signs |
| RT7 | [Edges that hold still](realtime/rt07-AntiAliasing.md) | Anti-aliasing for edges, thin shapes and highlights | Multisampling, a temporal filter, or a choice | RT1, and RT4's decision |
| RT8 | [Reflections and contact](realtime/rt08-ReflectionsAndContact.md) | Wet ground that shows the signs above it, and darkened creases | How reflections are found | RT5; RT7 if it reads the last frame |
| RT9 | [Fog](realtime/rt09-Fog.md) | Fog by distance and height, brightened by the lights in it | A formula, or a grid | RT1, RT4 |
| RT10 | [Drawing only what is seen](realtime/rt10-ViewCulling.md) | The lit pass culled against the view, skinned entities included | Nothing | Nothing |

## The order

RT1, RT2 and RT10 need nothing, and can go at once. RT3 follows the first two, and RT4 and RT5
follow it. RT4's decision comes before RT7's, because it settles which kinds of anti-aliasing are
open. RT8 may need RT7, if its method reads the last frame.

```
RT1 Light above white ──┬──> RT3 Materials ──┬──> RT4 Local lights ──┬──> RT7 Edges
RT2 Filtered textures ──┘    (with M3)       │                       └──> RT9 Fog
                                             └──> RT5 Environment ─────> RT8 Reflections
RT1 ──> RT6 Glow (neon signs after RT3)
RT10 Drawing only what is seen
```

## Decisions it needs

Each is an ADR, written before the milestone it gates starts, from how established engines do it.
The [production survey](ProductionSuiteSurvey.md#materials) covers materials. Nothing here has
been surveyed for the other decisions.

| Decision | Gates |
|---|---|
| Which tone map, and how it agrees with moya's display transform. It amends [ADR-0066](../adr/rendering/0066-lighting-light-in-linear-draw-to-srgb.md), which has a lit scene draw into an sRGB target | RT1 |
| Which compressed textures are read, in which container | RT2 |
| How the realtime renderer evaluates a material | RT3 and M3 |
| Forward with sorted lights, or deferred | RT4, and what RT7 can choose |
| Where an environment is filtered | RT5 |
| Multisampling, a temporal filter, or a choice | RT7 |
| How reflections are found | RT8 |
| Fog as a formula, or in a grid | RT9 |

## Not in this roadmap

- **Baked lighting.** Lighting maps are baked by moya in M20.
- **Levels of detail**, which are M20's too.
- **Collision and moving a character**, which are [GamePlay.md](GamePlay.md)'s.
- **Light that bounces in realtime** beyond the environment.
- **A 2D look.** The canvases and cut-out figures are drawn as they are now.

## Done when

A test scene holds a street of a hundred local lights, a few of them casting shadows. It has neon
signs, wet ground, a skinned character, glass and fog. It runs from night to dawn, and its passes
fit in a frame of 60 a second at 1920 × 1080 on the GPU its plans name. The same materials under
the same lights agree with moya for each lobe the realtime renderer keeps. A demo in this tree
draws the new look, and the cel look draws the same bytes as before.
