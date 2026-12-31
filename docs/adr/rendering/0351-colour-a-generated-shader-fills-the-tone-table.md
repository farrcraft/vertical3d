# ADR-0351: Colour: a generated shader fills the tone table

**Status**: accepted
**Date**: 2026-12-30
**Tags**: colour, lighting, shaders
**Amends**: [ADR-0066](0066-lighting-light-in-linear-draw-to-srgb.md)
**Documented in**: [api/Colour.md](../../api/Colour.md#the-display-transform-as-a-shader)

## Context

A lit scene drawn into an `_SRGB` target loses all light above white. A scene in a floating-point
target keeps it, and needs a tone map to bring it into the range a screen shows. moya writes its
pictures through OpenColorIO's ACES 2.0 view, and a scene drawn by both renderers should look the
same. No game links OpenColorIO, so the realtime renderer cannot call it. The view changes fastest
in very saturated colours, where a small table is visibly wrong.

## Decision

A lit scene may draw into a floating-point target, and is then shown through moya's own display
transform. A tool writes the shader OpenColorIO generates for that transform, and the shader is
committed. For an app's first floating-point scene the GPU fills a table with it, of 128 linear
half-float entries a side and light up to 128 times white, which agrees with OpenColorIO within 4
of 255.

## Alternatives

### A formula such as AgX or a fitted ACES curve
- **For**: A few lines of shader, with no table. Godot offers both.
- **Against**: Its colours are not moya's, however its constants are fitted.
- **Rejected because**: One scene would have two looks.

### A committed table of 64 entries a side
- **For**: No generated shader and no pass to fill it. About 1 MB at 10 bits a channel. Unity's HDRP
  takes a baked table of about this size.
- **Against**: Very saturated colours are 9 to 14 of 255 from OpenColorIO's answer.
- **Rejected because**: The error can be seen, and is worst in the blues and reds a neon light or a
  spark is drawn in.

### A committed table of 128 entries a side
- **For**: The accuracy of the chosen table, with no generated shader.
- **Against**: 16 MB in the repository and in every program that links the renderer, and as much
  again in the history each time the transform changes.
- **Rejected because**: The GPU makes the same table from a shader of a few hundred lines.

### Light up to 16 times white, within 2 of 255
- **For**: The table's entries are closer together, so its error is smaller.
- **Against**: Grey stops at 249 of 255, so no light in the scene is shown as white.
- **Rejected because**: A picture that cannot reach white is a larger fault than 4 of 255 in a few
  saturated colours.

### The generated shader run on every pixel
- **For**: OpenColorIO's answer with no table and no error. Blender's viewport does this.
- **Against**: The transform has a search and many powers for each pixel, in every frame and at the
  screen's full size.
- **Rejected because**: A game pays the cost every frame for a difference of at most 4 of 255.

## Consequences

- **Gains**:
  - A realtime picture and moya's agree in colour, and the renderer still builds without
    OpenColorIO.
  - The table is made only for an app that asks for a floating-point scene. Unreal fills its own
    tone table on the GPU too.
- **Costs**:
  - A generated file is committed. It has to be written again when OpenColorIO or the built-in
    configuration changes, and only a build with OpenColorIO can find that it is out of date.
  - The first floating-point scene waits for the table, which holds 16 MB of GPU memory.
  - Very saturated colours can be 4 of 255 from moya's.
  - The look is ACES's. White paint in white light is shown well below the screen's white.
- **Revisit when**: a screen brighter than a standard one is supported, or an app needs a tone
  map of its own.
