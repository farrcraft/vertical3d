# ADR-0292: Offline: emission and media are shaded where met

**Status**: accepted
**Date**: 2026-12-09
**Tags**: offline, lighting, shaders, volumes
**Amends**: ADR-0287
**Documented in**: [offline/Lights.md](../../offline/Lights.md#mesh-lights)

## Context

A material's light is made on the host from an emission that folds to a constant. A mesh light's
radiance is one colour, and its triangles are drawn by area alone. An OSL group is never folded,
so an OSL surface gives no light and its closures give no medium. A MaterialX emission or medium
that varies over a surface is reported and left out for the same reason. A light sample carries
only its point, so nothing can shade the surface where a sample lands.

## Decision

A material that may emit is shaded for its emission where a path meets it and where a light
sample lands on it. The host weighs each emitting triangle by running the material at points of
it, and an emission that folds to a constant skips the shading. A medium that does not fold is
the one the closures give where the path crosses into the surface.

## Alternatives

### Fold an OSL group's emission when it looks constant
- **For**: A constant emitter costs nothing per point, as a folded MaterialX emission does.
- **Against**: OSL does not report every call that reads the point, so a group that traces or
  reads a named space would light the scene with the value at one point.
  [Cycles](https://github.com/blender/cycles/blob/main/src/scene/shader_nodes.h) treats an OSL
  node as always varying and never merges two, for the same reason.
- **Rejected because**: It is the silent wrong picture ADR-0289 rejects, and it leaves a varying
  emission unsolved.

### Shade where met, and draw triangles by area alone
- **For**: Cycles gives an OSL emitter an estimate of one
  ([shader.cpp](https://github.com/blender/cycles/blob/main/src/scene/shader.cpp)).
  [appleseed](https://github.com/appleseedhq/appleseed/blob/master/src/appleseed/renderer/kernel/lighting/lighttypes.cpp)
  weighs every emitting shape alike, and OSL's
  [testrender](https://github.com/AcademySoftwareFoundation/OpenShadingLanguage/blob/main/src/testrender/simpleraytracer.cpp)
  picks a light's triangles uniformly. Building the lights shades nothing.
- **Against**: A mesh whose emission varies strongly, such as a screen with one bright patch,
  sends most samples where little light is.
- **Rejected because**: moya already weighs a volume light's bricks by running its program on the
  host, and the host runs OSL groups whichever device renders. appleseed leaves the same estimate
  as work to do.

### Emission only where a path meets it
- **For**: [Arnold](https://help.autodesk.com/cloudhelp/ENU/AR-Core/files/ac-shading/ac-surface-shaders/ac-standard-surface/arnold_user_guide_ac_standard_surface_ac_standard_emission_html.html)
  and [RenderMan](https://rmanwiki.pixar.com/x/GHcGC) leave a shader's emission to rays and sample
  only explicit mesh lights. Nothing is estimated and no light is made.
- **Against**: A small bright emitter is found by chance, and its noise falls only with more
  samples.
- **Rejected because**: An emitting material is a light in moya, and an OSL one would converge
  more slowly than the same surface in MaterialX.

### The group run as a volume at points inside the surface
- **For**: Cycles runs a material's volume output, and
  [Arnold](https://help.autodesk.com/cloudhelp/ENU/AR-Core/files/ac-shapes/arnold_user_guide_ac_shapes_ac_volumes_html.html)
  a mesh's volume shader, at each point inside, so the medium varies through its interior.
- **Against**: A surface closure answers at the surface, not inside it. Tracking through a medium
  that varies needs a bound on it, and a group gives none.
- **Rejected because**: That is a volume shader's meaning. A material's volume terminal already
  runs per point.

### Fold an OSL group's medium at one point
- **For**: The medium stays one per material, and a path's state does not grow.
- **Against**: A group that varies would fill every entry with the value at one point.
- **Rejected because**: It is ADR-0289's rejected alternative again.

## Consequences

- **Gains**:
  - OSL surfaces emit and enclose media, and ADR-0289 stands.
  - A MaterialX emission or medium that varies is no longer reported and left out.
  - A textured emitter is sampled by where its light is.
  - The medium of a surface is the closures' answer where the path crosses, as in OSL's own
    renderer.
- **Costs**:
  - A light sample on a varying emitter runs the material there, and a light sample carries its
    triangle and its place on it.
  - Building the lights shades points of each emitting triangle, and an edit of an emitter's
    material shades them again.
  - A group that reads the camera or traces skews its estimate, which adds noise.
  - Each surface a path is inside carries a medium of its own where the medium varies, and a
    shadow ray copies it.
  - A surface whose medium varies holds a different uniform medium on each entry, not a field.
  - On a device without OSL an OSL emitter lights nothing.
- **Revisit when**: OSL reports every call that reads the point, or building the lights of a
  scene's emitters costs a measurable share of an interactive edit.
