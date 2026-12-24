# M10. Lights and Time of Day

Milestone 10 of the [production suite roadmap](../ProductionSuite.md). The editor gains the
lights moya already renders: area, dome and mesh lights, light linking and IES profiles. It also
gains a sky and a sun keyed together, so a scene can turn from night to dawn.

- **Gated by**: nothing.
- **Needs**: [M2](../completed/m02-Materials.md), since a mesh light and a lit street are judged
  on materials.
- **Leads to**: nothing.

## What exists

- **The editor has three kinds of light.** `Light` in
  [vertical3d/src/scene/item/Light.h](../../../vertical3d/src/scene/item/Light.h) is a point,
  distant or spot light. Its emission holds a colour, an intensity, a cone and a falloff, each
  keyable.
- **They reach moya as two kinds.** The `SceneTranslator` makes a point or spot light a sphere
  light of radius zero, and a distant light a distant light. The RIB export writes RenderMan's
  `pointlight`, `distantlight` and `spotlight`. A scene with no lights gets a camera light.
- **Import reads few lights.** glTF's punctual lights read as the same three kinds. USD reads
  sphere and distant lights, and notes the rest.
- **moya renders every UsdLux light**: rect, disk, sphere, cylinder, distant, dome and mesh
  lights, and emitting volumes. [moya/libmoya/light/](../../../moya/libmoya/light/) also holds IES
  profiles, light and shadow linking, light groups and the light tree.
  [offline/Lights.md](../../offline/Lights.md) describes them.
- **There is no sky model and no sun** anywhere in the tree.

## What it needs

- **Rect, disk, dome and mesh lights** as editor items, with their shapes drawn in the views and
  their parameters keyable. A dome light takes an environment image.
- **Light linking and shadow linking**: which items a light lights and which cast its shadows,
  set on the light.
- **IES profiles** on a light.
- **Light groups** on a light, for [M18](m18-SlapCompsAndExr.md)'s comps.
- **glTF and USD**: USD's lights read and written in full, and glTF's punctual lights written.
- **A sky model and a sun**, driven by one time of day, which keys the sun's direction and colour
  and the sky's light together.

## Decisions

None. The choice of sky model, which constrains moya's dome light, gets an ADR in the milestone's
plan if it is hard to reverse.

## Done when

The street is lit by its neon signs as mesh and rect lights. The sign over the door lights only
the door. The street renders from night to dawn as the sun and sky are keyed.
