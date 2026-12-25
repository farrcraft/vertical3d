# Realtime Rendering: A Physically Based Scene

What `api/render/realtime` needs to draw a dense street at night, lit by neon and wet with rain,
in a game, and in what order. It is written for whoever decides what the games half of the tree
works on next.

The [reference game](https://github.com/farrcraft/vertical3d-v1-reference-game) sets the target.
It is played in the world of the reference film, so the realtime picture has to belong beside
moya's. Each section below is proved in this tree first, by tests and a measured cost. The game
then takes it from a release.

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

- **One lit look.** `renderer::Lit` draws a key light and a fill, quantised into three flat bands,
  with an outline. [Lighting.md](../api/rendering/Lighting.md) describes it. A game can replace
  its shaders, and the replacement reads the same data.
- **A material is a base colour and one texture.** `renderer::Lit::Object` holds both. A model's
  vertex is a position, a normal and a UV, with no tangent. The glTF loader keeps nothing else of
  a material.
- **Lit surfaces are opaque.** The lit pipelines do not blend, and no part of a texture is cut
  away by its alpha.
- **Cascaded shadows** from the one light, in a layered map of up to four cascades.
- **The scene is drawn into an sRGB target.** `lighting::LitScene` requires one, so light above
  white is lost before the grade reads it.
- **A grade and full-screen passes.** `renderer::Grade` looks each pixel up in a colour table, and
  `renderer::FullScreen` runs a fragment shader over a target.
  [ColourAndPost.md](../api/rendering/ColourAndPost.md) describes both.
- **Every texture has one mip level.** Nothing makes mipmaps, and no sampler filters
  anisotropically.
- **Textures are in one array**, and an object names its own by a slot. A material can therefore
  use more textures with no new descriptor sets.
- **Objects are in a storage buffer**, and entities that share a model are drawn together.
- **A pass draws into one colour image**, with one sample a pixel. There are no compute passes.
- **`entity::meshes()` submits every entity.** Only a cascade's static casters are culled.
  `type::Frustum` tests a box against a view.
- **Each pass is timed on the GPU**, with room for 64 spans in a frame.
- **Skinned meshes are drawn and shadowed** by the same passes.
- **The materials exist outside the renderer.** `api/material` holds OpenPBR's parameters, which
  the editor edits and moya renders.

## Rules for every section

- **The cel look stays, and stays the default.** An app that asks for nothing new draws what it
  draws today.
- **A feature that is off costs nothing**: no pass, no target and no memory.
- **Each section records its cost**, as the GPU time of its passes on a named GPU at 1920 × 1080,
  in a scene its plan describes.
- **Golden images hold only what a specification fixes exactly.** A lit picture is held to moya's
  by a statistical comparison, or to a value worked out by hand.
- **Every feature runs on a software driver**, so that the device tests cover it in CI, and on the
  driver the macOS release ships.

## The work, in order

Each section is the size of one plan. A section names the decisions that gate it and what it needs
first.

### 1. Light above white

A lit scene can be drawn into a floating-point target. An exposure and a tone map carry it into
the range the grade reads. The exposure is set by the app, or follows the scene's brightness at a
rate the app gives. World quads and particles drawn into the scene are lit light as well, so a
spark can be brighter than white.

- **Gated by**: which tone map, and how it stays in agreement with moya's display transform. moya
  goes through OpenColorIO.
- **Needs**: nothing.

### 2. Filtered textures

A texture is uploaded with its mipmaps, made on upload or read from the file, and sampled with
anisotropic filtering. A colour texture is averaged in linear light, and a normal map's texels are
made unit length again. Textures can be uploaded compressed, because a material's maps take
several times the memory of one base colour.

- **Gated by**: which compressed formats and which container are read, and whether imagetool
  writes them.
- **Needs**: nothing.

### 3. Physically based materials

This is [M3](production/m03-OneLookInBothRenderers.md) of the production roadmap, which owns the
evaluation, the editor's views and the comparison with moya. A game needs these beside it:

- The glTF loader keeps metalness, roughness, normal, occlusion and emission, with their textures.
  A vertex gains a tangent, read from the file or worked out from the UVs.
- A part can be cut out by its alpha, in the lit pass and in the shadow pass.
- A part can be transparent: lit, sorted back to front, and drawn after the opaque parts.
- The app chooses between the cel look and this one for each scene.

- **Gated by**: how the realtime renderer evaluates a material, which gates M3.
- **Needs**: sections 1 and 2.

### 4. Many local lights

Point, spot and rectangular lights on entities, each with a colour, an intensity in the units glTF
and the editor use, and a reach. A pixel is lit only by the lights near it, so the cost follows
how many lights overlap and not how many the street has. A bounded number of them cast shadows,
chosen by how much of the picture each affects. A shadow whose light and casters have not moved is
kept.

- **Gated by**: how lights reach a pixel: forward with the lights sorted into cells of the view,
  or deferred. The choice also settles how transparent parts are lit, whether a pass needs several
  colour images, and which anti-aliasing is open to section 7.
- **Needs**: section 3.

### 5. Light from the surroundings

A scene is lit by an environment: a picture filtered for each roughness, with a diffuse part.
Metal and wet ground have something to reflect. Two environments can be blended, so a night turns
into a dawn. A street is not lit by the open sky alone, so an environment can also be captured at
a place in the scene and used near it.

- **Gated by**: whether environments are filtered on the device as an app runs, or ahead of time
  by a tool, or both.
- **Needs**: section 3.

### 6. Glow

Light from bright surfaces spreads around them, as it does in a lens. A neon tube is an emissive
material whose light passes white, and the glow follows from its brightness with no mark on the
material. The glow is added before the tone map. An emissive surface lights nothing by itself, so
a sign also has a light from section 4, and the editor's export can carry both.

- **Gated by**: nothing.
- **Needs**: section 1. A neon sign also needs section 3's emission.

### 7. Edges that hold still

Edges, thin wires and small highlights do not crawl or flicker as the camera moves.

- **Gated by**: multisampling, a temporal filter, or a choice of the two. A temporal filter needs
  how far each pixel moved, so the lit pass would write the motion of each object and of each
  skinned pose. Multisampling needs a forward pass to be cheap, and does not steady a highlight.
- **Needs**: section 1, and section 4's decision.

### 8. Reflections and contact

Wet ground shows the signs above it, and not only the environment. Creases and the ground under a
crate are darker, because less of the surroundings reaches them. What a reflection cannot find
falls back to section 5's environment with no visible border. Roughness blurs a reflection, so a
drying street loses it gradually.

- **Gated by**: how reflections are found: in the picture already drawn, by drawing the scene
  again mirrored in a flat plane, or by tracing rays on a device that can. A device that cannot
  trace needs one of the others in any case.
- **Needs**: section 5. A method that reads the last frame also needs section 7's motion.

### 9. Fog

Fog by distance and by height, in the lit pass and over transparent parts and particles. The key
light and the local lights brighten the fog around them, so a lantern has a halo and a dawn has
shafts.

- **Gated by**: whether the fog is evaluated as a formula for each pixel, or held in a grid over
  the view that lights are gathered into. Only the grid gives lit fog, and it needs compute passes
  or many layers drawn.
- **Needs**: sections 1 and 4.

### 10. Drawing only what is seen

`entity::meshes()` leaves out what is outside the view, by the bound each registry entry has
already. A skinned entity's bound follows its pose, so it is culled in the lit pass and in a
cascade. The same test serves the shadow of a local light. Choosing a mesh by its distance is
[M20](production/m20-BakingLodsAndCollision.md)'s, and uses the same walk over the entities.

- **Gated by**: nothing.
- **Needs**: nothing.

## What blocks what

```
1 Light above white ──┬──> 3 Materials (M3) ──┬──> 4 Local lights ──┬──> 7 Edges
2 Filtered textures ──┘                       │                     └──> 9 Fog
                                              └──> 5 Surroundings ─────> 8 Reflections
1 ──> 6 Glow
10 Drawing only what is seen
```

- **Sections 1, 2 and 10 need nothing**, and can go at once.
- **Section 4's decision comes before section 7's**, because it settles which kinds of
  anti-aliasing are open.
- **Section 8 may need section 7**, if its method reads the last frame.

## Decisions it needs

Each is an ADR, written before the section it gates starts, from how established engines do it.
The [production survey](ProductionSuiteSurvey.md#materials) covers materials. Nothing here has
been surveyed for the other decisions.

| Decision | Gates |
|---|---|
| Which tone map, and how it agrees with moya's display transform. It amends [ADR-0066](../adr/rendering/0066-lighting-light-in-linear-draw-to-srgb.md), which has a lit scene draw into an sRGB target | 1 |
| Which compressed textures are read, in which container | 2 |
| How the realtime renderer evaluates a material | 3, as M3 |
| Forward with sorted lights, or deferred | 4, and what 7 can choose |
| Where an environment is filtered | 5 |
| Multisampling, a temporal filter, or a choice | 7 |
| How reflections are found | 8 |
| Fog as a formula, or in a grid | 9 |

## Not in this roadmap

- **Baked lighting.** Lighting maps are baked by moya in M20.
- **Levels of detail and collision shapes**, which are M20's too.
- **Light that bounces in realtime** beyond the environment.
- **A 2D look.** The canvases and cut-out figures are drawn as they are now.

## Done when

A test scene holds a street of a hundred local lights, a few of them casting shadows. It has neon
signs, wet ground, a skinned character, glass and fog. It runs from night to dawn, and its passes
fit in a frame of 60 a second at 1920 × 1080 on the GPU its plans name. The same materials under
the same lights agree with moya for each lobe the realtime renderer keeps. A demo in this tree
draws the new look, and the cel look draws the same bytes as before.
