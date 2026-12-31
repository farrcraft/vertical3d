# Lines and world quads

The two primitives that draw in world space, through the camera of the pass: one-pixel lines,
and textured quads with corners anywhere in the world.

## Lines

`canvas::Line` draws one-pixel lines in **world space**, through the camera of the pass. The
editor's grid, axes, wireframes and manipulators are lines.

```cpp
canvas::Line lines;
lines.clear();
lines.line(from, to, colour);
lines.polyline(points, colour, /* closed */ true);
lines.box(min, max, colour);                                 // twelve edges
lines.circle(centre, axisU, axisV, radius, 32, colour);      // axisU and axisV need not be unit or perpendicular

lines.push();
lines.transform(modelMatrix);   // or translate(offset)
// ...
lines.pop();

renderer_->lines()->submit(lines, pass.get());
```

- A pass with no camera set draws the lines in clip space.
- **In a pass with depth, lines test and write depth**, so solid geometry in front hides them.
  To draw lines over a scene instead, submit them to a pass without depth.
- Lines are always one pixel wide.
- `canvas::Line::clip()` takes a rectangle in the pixels of the image, not in world space. The
  transform does not apply to it.

## World quads and sprites

`canvas::World` draws textured quads with four corners, and textured triangle lists, in **world
space**, through the pass camera. Use it for sprites standing on a ground plane, particles, tile
highlights and parts that bend.

```cpp
canvas::World world;
world.clear();
world.tint(glm::vec4(1.0F, 0.8F, 0.6F, 1.0F));   // multiplies every quad added after it
canvas::World::Corners corners = {a, b, c, d};  // in order around the edge
world.quad(corners, colour);
world.quad(corners, uv0, uv1, glm::vec4(1.0F), textureHandle);   // uv0 at the first corner, uv1 at the third
world.triangles(points, indices, colour, textureHandle);         // World::Point holds a position and a uv
world.quad(corners, uv0, uv1, {.colour = colour, .dark = glm::vec3(0.2F), .blend = canvas::World::Blend::Additive}, textureHandle);

renderer_->worldQuads()->submit(world, pass.get());
```

- Corners go in perimeter order, as `grid::tileCorners` returns them. Any convex quad comes out
  whole.
- A triangle list takes its points and three indices for each triangle, each naming one of its own
  points. A list whose indices name a point it does not have, or are not whole triangles, draws
  nothing. One colour covers the whole list. The transform and the tint apply to its points as
  they do to a quad's corners, and it shares a batch with quads of the same texture.
- `tint()` lasts until it is set again. `clear()` resets it to white.
- **There are two tints.** `canvas::World::tint()` is multiplied into each quad as it is added,
  so it suits a canvas built every frame, or part of one. `submit()` takes a tint as its last
  argument, white by default, which the vertex stage multiplies into every quad as the canvas
  is drawn. Use it to light a canvas kept across frames, such as a ground of thousands of tiles
  under the time of day, without building it again. Each submission keeps its own tint, so one
  canvas can be drawn twice in a frame in two lights. The two tints multiply together.
- **A picture is painted.** A quad or a triangle list takes a `World::Paint` in place of its
  colour: the colour, an optional dark colour, and a blend mode. The plain colour form is a
  normal paint with no dark colour. Text is always drawn normal.
- **Everything blends premultiplied.** `Blend::Normal` lays a picture over what is there by its
  alpha. `Blend::Additive` adds its colour scaled by its alpha and only ever lightens, so flames
  and sparks give the same result in any order. `Blend::Multiply` multiplies what is there by
  the colour and only darkens. `Blend::Screen` lightens by the inverse of multiply and never goes
  past white. Each blend mode leaves the target's alpha as normal would.
- **A floating-point target keeps light above white**, and there a colour may be above white too.
  Normal and additive work as they do below it. Multiply brightens where its colour is above white.
  Screen adds its colour, and scales what is behind by one minus that colour, held between 0 and 1.
  A screened colour at or above white therefore replaces what is behind it. Light behind that is
  already above white can come out darker under screen, so use additive over it. A GPU without the
  `dualSrcBlend` feature holds a screened colour at white.
- **A dark colour is a two-colour tint.** The picture takes the dark colour where its texture is
  black and the colour where it is white, mixing between. A picture with no dark colour leaves
  dark texels dark.
- **The batch is cut where the pipeline or the vertex format changes, and nowhere else.** Normal
  and additive pictures and text share a pipeline, since an additive picture is drawn with its
  alpha written as 0. Multiply and screen have a pipeline each. A picture with a dark colour is
  drawn from a second vertex stream, `darkVertices()`, through pipelines of its own. Order the
  pictures of one texture by their paint where their order does not matter.
- A picture's vertex colour is premultiplied: its colour times its alpha, after the tint, with
  an additive picture's alpha 0. Its dark colour is multiplied by the same alpha. Text's colour
  stays straight.
- **A texture is premultiplied or straight**, as `resource::Textures::premultiplied()` says. A
  sheet `image::pack()` packed is premultiplied, and its texture is made premultiplied from the
  image's mark or requested so from its document. Any other texture is straight and is
  premultiplied after it is sampled, so it draws as it did with straight blending. Background:
  [ADR-0314](../../adr/rendering/0314-rendering-the-canvases-blend-premultiplied-alpha.md)
- A particle's paint is its colour and `component::Particles::blend`, so an emitter of sparks
  is additive and one of smoke normal.
- A pass with no camera set draws world quads in clip space.
- World quads are not clipped by a scissor rectangle and are not turned to face the camera.
  For a billboard, build the corners from the camera's right and up vectors. A polygon can clip
  them, as [Clipping to a polygon](#clipping-to-a-polygon) describes.
- Neither face of a world quad or triangle is culled, so its winding never hides it.
- A world canvas and a line canvas in the same pass are not sorted against each other by
  depth. The `layer` argument decides which is drawn first.

### Text in the world

`canvas::World::glyph(corners, glyph, colour)` stands a glyph drawn from its curves over a quad,
sharp at any distance and angle, as `Canvas::curves()` draws one on the screen. A
`canvas::World::Glyph` names the place in the em square each corner carries, with y upwards,
and where the glyph's data starts among its bands. It also names the float textures of its
curves and its bands, and its `contrast`, as [Canvas.md](Canvas.md#text-weight) describes. A run
of glyphs never merges with quads drawn another way. `ui::paint::CurveText` builds glyphs from a
laid-out paragraph and a transform into the world, so an app seldom builds one itself.

`canvas::World::field(corners, uv0, uv1, colour, texture, ramp, contrast)` stands an effect
drawn from a glyph's distance field over a quad, with `quad()`'s meaning for the corners and the
uv rectangle. Its `ramp`, from `canvas::fieldRamp()`, says where the effect is whole and where
it is gone, as `Canvas::text()` reads one. Its `contrast`, 0 unless given, is corrected as
text's is. A run of fields never merges with quads drawn another way.

### Depth order

**Quads draw in the order they were added.** What "further away" means is the game's decision:
in an isometric view a sprite is behind another when its feet are further up the ground plane,
not when it is further from the camera. In a pass with depth, world quads test depth but do not
write it. Solid geometry hides a world quad, and one world quad never hides another.

`DepthOrder` sorts quads for you by a key you compute:

```cpp
DepthOrder order;
order.clear();
order.quad(key, corners, uv0, uv1, colour, texture);   // larger key = further away
order.triangles(key, points, indices, colour, texture); // a triangle list
order.glyph(key, corners, glyph, colour);               // a glyph drawn from its curves
order.field(key, layer, corners, uv0, uv1, colour, texture, ramp);  // an effect beneath a glyph
order.into(&world);                                     // furthest first
```

A triangle list sorts by its key as a quad does. At equal keys, fields come first, a lower layer
before a higher, so an effect lies beneath the glyph it belongs to. Otherwise equal keys are grouped
by texture, then by the pipeline a picture's paint draws it with, and glyphs by their bands, and
otherwise keep the order they were added. Rounding the key to a tile row means fewer texture changes
and so fewer draws. A key that is not a number is drawn after every key that is.

#### Groups

A figure made of parts from more than one texture needs a group. Grouping by texture at equal
keys would draw its parts out of order, and giving each part its own key lets it interleave
with whatever stands at nearly the same depth.

```cpp
order.group(key);                                    // every entry until close() takes this key
order.quad(key, farArm, uv0, uv1, colour, arms);
order.triangles(key, body, indices, colour, bodies);
order.quad(key, nearArm, uv0, uv1, colour, arms);
order.glyph(key, nameTag, glyph, colour);
order.close();
```

- A group sorts as one item under its key and draws its entries in the order they were added.
  Nothing else at that key, another group included, is drawn between them.
- Inside a group nothing is grouped by texture, and fields are not put before glyphs. Add a
  label's effects before its glyphs.
- At equal keys a group sorts by its first entry's texture, as a quad would, and never as a
  field.
- Groups do not nest. Opening a group while one is open closes the first. `clear()` drops a group
  left open.
- A group's batches merge with those beside it only where they meet and share a texture. A
  figure that alternates between two textures cuts a batch at each change.
- Where every part of a figure samples one texture, one key on each part is enough: equal keys
  of one texture keep the order they were added. A group is needed once the parts span textures,
  or two figures can share a key.

### Clipping to a polygon

`World::clip()` cuts everything added after it to a polygon, until `unclip()`. It keeps what lies
inside the polygon, or what lies outside.

```cpp
const std::array<glm::vec2, 6> mask = {...};                     // in order around its edge
world.clip(mask, animation::rig::PolygonClip::Keep::Inside, figure);  // in the plane z = 0 of figure
world.triangles(points, indices, colour, sheet);                 // cut as it is added
world.unclip();
```

- `animation::rig::PolygonClip` makes the cut, as [Animation.md](../Animation.md#drawing-a-rig)
  describes. It draws nothing, so what is not a canvas can cut by it too.
- The polygon lies in the plane z = 0 of the current transform times the matrix given, the
  identity by default. What is added is cut by where it falls along that plane's z axis. A
  figure drawn in its own 2D space gives its polygon in that space.
- A polygon may be concave and may run either way round. One that crosses itself, has no area or
  has fewer than three corners is refused: `clip()` returns false and nothing is clipped.
- Quads, triangle lists, glyphs and fields are all cut. A cut corner blends the position, uv and
  colour of the corners around it. What is left is ordinary triangles, batched as any other, so
  a clip changes no pass and cuts no batch.
- Clips do not nest. Opening one while one is open replaces it. `clear()` ends a clip.
- The cut is made on the CPU as each entry is added. Its cost grows with the polygon's corners
  times the corners cut, so keep clip polygons small.
- In a `DepthOrder`, a clip lives in one group. `order.clip()` refuses when no group is open,
  and the clip ends at `order.unclip()` or at the group's end. It never reaches an entry outside
  its group.

Background: [ADR-0315](../../adr/rendering/0315-rendering-world-parts-are-clipped-on-the-cpu.md).

### Drawing a cut-out figure

`canvas::Figure` draws the parts of a posed cut-out rig, as `animation::rig::parts()` gives them
([Animation.md](../Animation.md#cut-out-rigs)). The game chooses the clip, the time, the skin, the
key and where the figure stands.

```cpp
rig::Pose pose = rig::rest(figure);
rig::sample(figure, clip, time, &pose);
rig::parts(figure, pose, skin, &parts);                    // kept across frames
drawer.draw(key, parts, textures, place, &order);         // one group under key
drawer.draw(parts, textures, place, &world);               // or straight onto the canvas
```

- A figure that plays several clips at once is sampled from a mixer instead, as
  [A rig through a mixer](../Animation.md#a-rig-through-a-mixer) describes.
- A figure with [constraints](../Animation.md#constraints) is solved after sampling, and `parts()`
  takes the solved pose in place of the pose.
- `place` puts the figure's 2D space in the world: the figure lies in the plane z = 0 of the
  matrix, with x right and y up.
- `textures` holds the texture of each of the rig's images, in the order of `Rig::images`. The
  game resolves each image's texture name, and images of one sheet name the same texture, so
  they share a batch. A part whose image has no texture in the list is drawn against white.
- A region is drawn as a quad and a mesh as a triangle list. Each is painted with its part's
  colour, dark colour and blend mode.
- The parts between a `ClipStart` and its `ClipEnd` are cut to the clip's polygon, inside or
  outside. A polygon that `World::clip()` refuses leaves those parts uncut.
- Into a `DepthOrder`, the figure is one group under its key, so it sorts as one item and keeps
  its draw order. A group left open is closed first, and the figure's group is closed after it.
  Onto a `World`, the parts are drawn through the canvas's transform and tint. Any open clip is
  closed first, and the figure's last clip is closed after it.
- A `Figure` keeps the vertices it converts, so one kept across frames stops allocating once it
  has drawn the largest figure.

### How the three primitives treat depth

| Primitive | In a pass with depth |
|---|---|
| `Canvas` quads | Neither test nor write. A UI stays on top of whatever the scene drew. |
| `canvas::Line` lines | Test and write. |
| `canvas::World` quads | Test, but do not write. |
