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

renderer_->worldQuads()->submit(world, pass.get(), 0, renderer::World::Blend::Alpha);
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
- `Blend::Alpha` draws straight alpha over what is there. `Blend::Additive` adds the colour
  scaled by alpha and only ever lightens, so flames and sparks give the same result in any order.
  A canvas is drawn with one blend, so use one canvas per blend.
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

At equal keys, fields come first, a lower layer before a higher, so an effect lies beneath the
glyph it belongs to. Otherwise equal keys are grouped by texture, and glyphs by their bands, and
otherwise keep the order they were added. Rounding the
key to a tile row means fewer texture changes and so fewer draws. A key that is not a number is
drawn after every key that is.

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
world.clip(mask, canvas::PolygonClip::Keep::Inside, figure);     // in the plane z = 0 of figure
world.triangles(points, indices, colour, sheet);                 // cut as it is added
world.unclip();
```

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

### How the three primitives treat depth

| Primitive | In a pass with depth |
|---|---|
| `Canvas` quads | Neither test nor write. A UI stays on top of whatever the scene drew. |
| `canvas::Line` lines | Test and write. |
| `canvas::World` quads | Test, but do not write. |
