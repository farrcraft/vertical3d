# RT4. Many Local Lights

Milestone 4 of the [realtime rendering roadmap](../RealtimeRendering.md). A street is lit by a
hundred lanterns, signs and windows, and a few of them cast shadows.

- **Gated by**: how lights reach a pixel: forward with sorted lights, or deferred.
- **Needs**: [RT3](rt03-PhysicallyBasedMaterials.md).
- **Leads to**: [RT7](rt07-AntiAliasing.md) and [RT9](rt09-Fog.md).

## What exists

- **A scene has one key light and a fill**, in `lighting::Settings`. No light is an entity.
- **The key light casts cascaded shadows**, in a layered map of up to four cascades. Every shadow
  is drawn again each frame.
- **A pass draws into one colour image**, and there are no compute passes.
- **Objects are in a storage buffer** the lit shaders read, which lights could be held in as well.
- **The editor has point, distant and spot lights**, and glTF carries them with their intensities.
  [M10](../production/m10-LightsAndTimeOfDay.md) adds area lights to the editor.

## What it needs

- **Point, spot and rectangular lights on entities**, each with a colour, a reach, and an
  intensity in the units glTF and the editor use.
- **A pixel lit only by the lights near it**, so the cost follows how many lights overlap, and not
  how many the street has.
- **Shadows from a bounded number of lights**, chosen by how much of the picture each affects.
- **Shadows that are kept** while their light and casters have not moved.
- **Lights read from a glTF file** with the model that holds them.

## Decisions

- **How lights reach a pixel**: a forward pass with the lights sorted into cells of the view, or a
  deferred one. The choice also settles how transparent parts are lit, whether a pass needs
  several colour images, and which anti-aliasing is open to [RT7](rt07-AntiAliasing.md).

## Done when

A test street of a hundred local lights is drawn with a few of them casting shadows. Its plan
records the GPU time with ten lights and with a hundred, at the same overlap, and the two are
close. One light of each kind agrees with moya's render of it.
