# Traversal

This page is for anyone writing kernel code that traces rays, or a device's traversal. Rays,
hits and the tests that intersect primitives are kernel code, in `moya/libmoya/kernel/geometry/`
and the namespace `v3d::moya::kernel::geometry`. Every device compiles them. Which primitives a
ray reaches is each device's own traversal.

## Rays

A `Ray` is the points `origin + t * direction` for `t` in `[start, end)`, at one `time` over
the shutter.

- **The direction need not be unit length.** A distance along a ray is measured in its
  direction's lengths, so a ray moved into an instance's space keeps its distances.
- **The interval is open at its end.** A primitive exactly at `end` is not met, so a shadow ray
  to a point on a light does not meet the light.
- **By default a ray starts at zero and has no end.**
- **A ray has a kind**: `kCameraRay`, `kShadowRay` or `kIndirectRay`, one bit each. An instance
  hidden from a ray's kind is not met, and neither is anything it places. A ray is a camera ray
  by default.

## Hits

A `Hit` is as small as every device can return it. HIP RT, OptiX and Embree each hand back the
same fields.

- **`distance`** along the ray, and the **`time`** of the ray.
- **`primitive`**, the index within the geometry the innermost instance places. `kNoPrimitive`
  means the ray met nothing, which `found()` reports.
- **`uv`**, the position on the primitive. For a triangle it is the weight of its second and
  third vertices, and for a quadric RI's parameters. For a segment of curves it is across the
  width and along the segment. A point has none, and its `uv` is zero.
- **`instances`**, the chain of instances that placed the primitive, outermost first, and
  **`depth`**, how many there are. The chain holds at most `kInstanceDepth`, which is 4.

A hit holds no point, normal or differential. The stage that shades it computes them from the
primitive, once, rather than for every hit a nearer one replaces.

## The traversal a stage takes

A stage that traces rays takes its traversal as a template parameter, and each device
instantiates the stages with its own. The concept `Traversal` names what one provides:

- **`nearest(ray, filter)`**: the hit nearest the ray's start within its interval that the
  filter counts, or a hit that found nothing. Among the parts of one figure it is the part in
  front, as [Figures](#figures) says.
- **`any(ray, filter)`**: whether a hit the filter counts lies within the interval. It stops at
  the first, as a shadow ray needs.

Both are `const`, since a launch traces from every pixel at once. Kernel code names no device,
so a test runs the same stages over any traversal.

A filter decides whether a hit counts. Its `counts(hit)` is given the hit whole, with its
distance, primitive, position on the primitive, time and chain of instances, and may change the
filter, as a shadow ray's gathers the light that passes. `kernel::geometry::EveryHit` counts every
hit, for a search of the geometry alone. The integrator's filters decide by a surface's opacity,
as [Integrator.md](Integrator.md#surfaces-that-are-cut-out) says.

- **A traversal asks the filter about every hit on a surface whose material is cut out.** It
  counts every other hit without asking, and may ask about those too, as it does about a solid
  face whose instance also lists a cut-out material.
- **A traversal asks about the places beyond one the filter refuses.** A ray that passes the near
  side of a cut-out sphere, quadric or curve is asked about its far side, so the far side shows
  and casts its shadow. `primitive::nearestAccepted()` holds the rule, and both traversals call it.
- **`any()` asks about each place on a primitive at most once for each ray**, so a filter that
  gathers sees each surface the ray crosses once. `nearest()` may ask about a hit on a figure's
  part twice, so a filter it is given gathers nothing.

Background: [ADR-0204](../adr/offline/0204-offline-stages-take-their-traversal-as-a-type.md)

## Figures

A cut-out figure is a drawing whose parts lie in one plane, so their distances along a ray say
nothing about which is in front. An instance names the figure it is a part of by a whole number
other than 0, and its place in the figure's order by another, as [Scene.md](Scene.md) says. Every
device's `nearest()` follows these rules, which `kernel/geometry/figure/` holds.

- **Among one figure's parts, the highest number a ray meets is in front**, whatever the distances
  are, and from either side of the plane. Of two parts with one number, the instance the scene
  made later is in front, and within a part the later triangle is.
- **A figure stands where the nearest of its hits that count lies.** The nearest figure is met
  first, and the hit given is its part in front, with that part's own distance. Two figures at
  one distance have no order that a client can rely on.
- **A surface that is no part of the figure hides what lies behind it.** Only the parts nearer than
  the nearest such surface are compared, so a ball halfway through a figure covers what it is in
  front of.
- **A hit's part is that of the innermost instance of its chain that names a figure.** Everything
  that instance places is in the part. Parts are of one figure only where the instances around
  them are the same too, so a figure in a group that is placed twice is two figures.
- **A `figure::Front` keeps the hit in front as a traversal finds hits in any order.** The
  traversal offers it every hit on a part, and does not end the ray at one, so no part hides
  another before it is seen. The front asks the filter only about a hit that would change what it
  keeps.
- **A ray is traced a second time in two cases**: where the part in front lies behind another
  surface, and where hits of the figure were let go while another figure was the nearest. The
  second look takes that figure's hits alone, up to the surface. Parts in one plane need it only
  where a ray meets more than one figure.
- **`any()` takes no notice of figures**, since it gives no hit.

A ray that passes a part goes on to the part below it, as
[Integrator.md](Integrator.md#through-the-parts-of-a-figure) says.

Background: [ADR-0342](../adr/offline/0342-offline-a-figures-parts-are-ordered-by-number.md)

## Triangles

`intersectTriangle` decides whether a ray meets a triangle within an interval, and where. It
meets either side.

- **The test is watertight**, by Woop, Benthin and Wald's method. A ray through an edge or a
  vertex that triangles share meets at least one of them, so a closed mesh has no gaps.
- **A `Shear` holds the ray made ready for it.** The axis the direction is longest along becomes
  z, and a shear turns the direction into +z. `Shear::of(ray)` is computed once for every
  triangle the ray meets.
- **An edge that rounds to zero is computed again in double precision**, so both triangles that
  share it decide a ray exactly on it the same way.
- **A distance that is not a number is no hit.**

## Points and quadrics

Points and RI's quadrics are intersected by moya's own kernel code, in
`kernel/geometry/primitive/Shapes.h`, so every device runs the same tests. Each is tested in its own
space. A `ShapeHit` gives the distance and the position on the surface.

- **A round point is a sphere** of half its width about its centre, and **a flat point a disk**
  of the same radius facing the ray, in the plane through its centre. `intersectSphere()` and
  `intersectFacing()` test them. A sphere's crossings come from the point on the ray nearest its
  centre, so a ray from far off keeps the radius.
- **A `Quadric` is one of RI's seven**, each a profile swept about z from +x by `thetamax`. Each
  reads RI's dimensions: a sphere cut at `zmin` and `zmax`, and a cone narrowing from its
  `radius` at z = 0 to its apex at `height`. A cylinder runs from `zmin` to `zmax`, and a
  hyperboloid is swept from the line `point1` to `point2`. A paraboloid has its `radius` at
  `zmax`, a disk lies at `height`, and a torus has a ring and a tube. Angles are radians.
- **`intersectQuadric()` keeps the nearer crossing within the quadric's sweep and limits.** The
  sphere, cone, cylinder, paraboloid and a rising hyperboloid are quadratics, whose roots are
  computed so that neither loses precision to the other. A disk, and a hyperboloid whose line
  lies flat, are planes.
- **The torus is a quartic**, solved in single precision. The ray first moves to where it passes
  nearest the torus's centre, with a direction of unit length, which keeps the coefficients
  small. `rootsIn()` then isolates each root between the polynomial's turning points, the roots of
  its derivative found the same way, and halves each interval that changes sign. A ray down the
  torus's axis passes through its hole.
- **The position on a quadric is RI's**: u along the sweep from 0 to 1, and v along the profile. v
  runs by latitude on a sphere, and by height on a cone, a cylinder or a paraboloid. It runs along
  the line of a hyperboloid, inwards on a disk, and around the tube of a torus. On a rising
  hyperboloid, v is the place along the line at the hit's height. On one whose line lies flat, it is
  the first place from `point1` whose distance from z is the hit's. A hyperboloid's sweep starts at
  its line's own angle at that place.
- **`quadricNormal()` gives the geometric normal** from the surface's implicit form.

A quadric's dimensions may each move over the shutter on their own times. `geometry::gather()`
samples them together at every time any of them is sampled at, which holds each between its own
samples exactly, and `sampledQuadric()` interpolates them. A point cloud's centres and widths
each keep their own samples.

## Curves

Curves are intersected by moya's own kernel code, in `kernel/geometry/primitive/Curves.h`, a
segment at a time and in the segment's own space. A segment's control points each hold a centre
and a radius: two to a linear segment, and four to a cubic one. Every cubic basis is converted to
Bézier when the scene is gathered, so there is one cubic test and one linear one.
[Geometry.md](Geometry.md#curves-into-segments) covers the conversion.

- **A round segment is the surface a sphere of the curve's radius sweeps** as it moves along the
  curve. A linear one is a sphere at each end and the cone that touches both. The cone's
  crossings are the roots of a quadratic, taken about the distance at which the ray passes
  nearest, so a segment far off keeps its radius.
- **A cubic segment is halved four times** in the ray's own frame, where the ray runs down z. A
  piece is passed over when the ray misses the box of its control points grown by their largest
  radius, which holds it. A hit on each piece left is refined by Newton's method on the swept
  surface. The guess is where the ray enters the piece's chord as a round linear segment, or
  else where it passes nearest the chord. A hit that does not settle within a thousandth of the
  radius of the surface is not one, and neither is one outside the segment.
- **A flat segment faces the ray.** The ray meets it where it passes within the radius of a point
  on the centre line, as the ray sees the curve. It meets the round segment at the same places.
  The hit is at the depth of the point the ray passes deepest inside, by the square of the
  distance from the point less the square of its radius. On a linear segment that is the least of
  a quadratic. On a cubic one it is refined by Newton's method on each piece left.
- **Two segments share the point where one ends and the next starts, and the next holds it.** A
  ray through a joint meets one segment, whichever traversal traces it. The segment that closes a
  curve holds its end too, so a round curve's ends are the spheres there.
- **A curve's width is exact.** A curve thinner than a pixel is met by a share of the pixel's rays
  as large as its share of the pixel, and nothing widens it.
- **A hit's `uv` is across the width and along the segment.** u runs from 0 to 1 with a half on
  the centre line, and is more to the left of the curve as the ray sees it. v runs from 0 at the
  segment's start to 1 at its end.
- **`curveNormal()` gives the geometric normal**: from the centre line at the hit's v on a round
  curve, and back along the ray on a flat one.
- **`curveDirection()` gives the direction the centre line runs** at the hit's v: a linear
  segment's chord, and a cubic segment's derivative. Where a cubic's derivative vanishes, because
  control points meet, it runs along the segment's chord.
- **A curve's shading point holds that direction as `fibre`**, in world space and of unit length,
  and its place across the width as `across`, twice the hit's u less one. `across` runs from -1
  on the right to 1 on the left as the ray sees the curve, with zero on the centre line. The
  frame's tangent is the fibre less its part along the shading normal, so a model that reads a
  fibre's direction finds it there. The shading normal is unchanged. A surface that is not a
  curve has a fibre and an `across` of zero. A hair meets the fibre at minus `across`, as
  [Materials.md](Materials.md#hair) says.

A segment's control points move linearly between their samples, as a point's centre and width
do. `geometry::gather()` samples a set of curves' points and widths together at every time either
is sampled at, which holds each between its own samples exactly.

Background: [ADR-0208](../adr/offline/0208-offline-curves-are-swept-and-converted-to-bezier.md),
[ADR-0211](../adr/offline/0211-offline-a-round-curve-is-swept-by-a-sphere.md)

## Leaving a surface

`offsetStart(point, normal)` moves the start of a ray that leaves a surface off it, along the
geometric normal, so the ray does not meet the surface again where it starts. The normal points to
the side the ray leaves by. It need not be unit length, as only its direction counts. A normal of
zero, or one with a component that is infinite or not a number, leaves the point where it is.

- **Each coordinate moves by a count of representable floats** in proportion to the unit normal,
  so the move grows with the point's distance from the origin, as the hit's rounding does.
- **Near the origin, where floats are densest, it moves by a fixed fraction of the unit normal.**

This is Wächter and Binder's method. A ray that starts at an offset point needs no `start`
above zero.

## Camera rays

`kernel::camera::Camera` is RI's camera as kernel code reads it, looking down +z of its own
space with x to the right and y up. `camera::fromScene(scene)` builds it from the camera the
scene's options name.

- **A raster position maps onto the screen window.** The window spans the image, from its top
  left at the raster's origin. While the camera gives none, a frame at least as wide as it is
  tall spans `-aspect` to `aspect` across and -1 to 1 down. A taller one spans -1 to 1 across and
  `-1 / aspect` to `1 / aspect` down. The aspect is the options' `frameAspect`, or the
  resolution's times the pixel aspect while that is zero.
- **A perspective camera's screen is the plane z = 1**, scaled by the tangent of half the field
  of view. An orthographic camera's is the plane z = 0, in camera space's units.
- **A ray's direction has a z of one in camera space**, so a distance along it is the depth of the
  point it reaches. Its interval is the clipping planes'.
- **Depth of field draws a point on the lens.** The lens's radius is the focal length over twice
  the f-stop, and every ray through one pixel meets at the focal distance. A camera whose
  f-stop, focal length or focal distance is not positive and finite is a pinhole. Only a
  perspective camera has a lens, so an orthographic camera does not blur.
- **A ray's time is drawn over the shutter**, from its opening to its close.
- **The camera's transformation is its first sample.**

Options that name no camera take every camera parameter's fallback, which is RI's default:
orthographic, at the origin.

## Gathering the scene

`geometry::gather(device, config, scene, logger)` gathers every prototype the scene's instances
reach from the world into a `geometry::Prototypes`, each in its own space, with the instances
that place them. A surface's displacement runs on the device, by the colour configuration.
`gather(scene, logger)` is the same gather for a caller with no device: it runs displacement on a
device of one thread, made for the gather, by the default configuration.

- **A kind is gathered by its category.** An instance's prototype that is a group or a volume is
  placed as one. Every quadric is converted alike, and each other surface by its kind's
  converter. A prototype of any other kind is left out, and reported.

- **A prototype placed many times is held once.** A `Geometry` is a mesh, a point cloud, a
  quadric or a set of curves. It says its `Form`: triangles, round points, flat points, a quadric,
  or the segments of curves, linear or cubic and round or flat.
  - A mesh's triangles are a run of the triangles every mesh holds, with the face each was cut
    from. Its points are three per triangle at each of its samples, one sample after another, and
    the faces are cut where the first sample's points lie.
  - A point cloud holds each point's centre and width at each sample. A cloud that gives a width
    for some points but not all takes its constant width, and is reported.
  - A quadric holds its dimensions at each sample.
  - A subdivision surface becomes a mesh's triangles, cut from its limit surface to the options'
    edge length in pixels and displaced, as [Geometry.md](Geometry.md#tessellation-and-displacement)
    says. Each triangle keeps the face of the control mesh it was cut from, and each sample's
    points are evaluated on the one surface. A displacement that does not fit, and a height
    beyond the surface's bound, are reported.
  - A set of curves holds each segment's control points at each sample, with the curve it was
    cut from and whether it closes its curve. Curves whose widths are neither one per vertex nor
    one per varying value take their constant width, and are reported.
- **Each geometry and group keeps its index in the scene** as its `id`. The world's is
  `Group::kWorld`, which no object has.
- **`gather(device, config, scene, logger, cache)` places what a `geometry::Cache` holds.**
  A geometry the cache holds is placed as it was made, with its reports, and only the others are
  made and kept there. A subdivision surface is placed from the cache only when it is measured
  from the same dicing camera, edge length and placement as it was cut for. Otherwise it is cut
  again from the limit surface the cache keeps. The cache drops what the gather did not place,
  and `made()` names what it made, by the scene's index. Whoever owns the cache forgets a
  changed object's geometry before it gathers again.
- **An instance names its prototype**, a geometry or a group, and its transformation into the space
  of the group that holds it. It keeps its index in the scene. Its `camera`, `shadow` and
  `indirect` parameters give the kinds of ray it is visible to.
- **A group comes after every group it holds.** The world is the group of every instance in no
  group. A group's instances, and the world's, follow their indices.
- **Some instances are left out, and each reason is reported once**:
  - an instance of a group that holds the instance's own group, directly or through another
    group. A group that holds itself would otherwise have no bounds.
  - an instance that would be deeper in a chain than a hit records. It is still held where a
    shorter chain reaches it, and each traversal leaves it out where it is too deep.
  - an instance of a subdivision surface that cannot be refined, for the reasons
    `geometry::subdivision::Surface::validate()` gives.
  - an instance of curves that cannot be cut into segments, for the reasons `geometry::cut()`
    gives.
  - an instance of a mesh whose faces cannot be cut: a negative count of vertices, counts that
    do not add up to the indices, or an index outside the points.

  `Prototypes::reports` holds the reports, and the log has them too.
- **An instance whose prototype was removed places nothing**, and one whose group was removed is
  placed by nothing.
- **The shutter is the camera's.** `Prototypes::open` and `close` hold it.

## Motion

Each instance's transformation and each mesh's points keep every sample the scene holds, at
their own times. Two objects need not share times or a count of samples. The interpolation is
kernel code in `kernel/geometry/Motion.h`, so every traversal and the placing below read one
motion.

- **A time is held to the shutter.** A ray before the shutter opens is traced as at the opening,
  and one after it closes as at the close. A hit keeps its ray's own time.
- **A mesh's points are interpolated linearly** between the two samples around a time.
  `sampleAt()` reads them, and a time outside the samples takes the nearer end.
- **A transformation is decomposed at each sample** by `geometry::decompose()`, into a
  translation, a rotation and an upper triangular matrix that holds its scale and shear, the form
  HIP RT's and OptiX's frames take. A `kernel::geometry::Key` holds the three. A linear part that
  mirrors keeps a rotation, and its scale mirrors.
- **`transformAt()` interpolates between the keys around a time**: the translation and the scale
  linearly, and the rotation the shortest way at an even speed. Each key's rotation takes the
  sign nearer the key before it, so the shortest way is the one the samples meant.
- **An instance with one sample holds still**, and is traced by its matrix as it stands, with no
  decomposition.

Background: [ADR-0201](../adr/offline/0201-offline-each-scene-object-keeps-its-own-sample-times.md),
[ADR-0270](../adr/offline/0270-offline-a-transformation-decomposes-into-rotation-and-triangular-scale.md)

## Placing the scene

`geometry::flatten(prototypes, time)` places every primitive the prototypes' instances reach as it
stands at a time, in runs, one run for each chain of instances. Triangles are placed in world space.
Points, quadrics and the segments of curves are held in their own space. Each run is a
`PlacedShapes` with the transformation into it from the world, since a sphere stretched by a
transformation is no longer a sphere. With no time, it places them as they stand when the shutter
opens. `geometry::World` holds the result in a device's memory, and `view()` gives it to kernel
code as a `kernel::geometry::Placed`. `flatten(scene, logger)` gathers the scene and places what it
gathers.

- **Each instance in the world places its prototype**, and an instance of a group places every
  instance in the group inside its own transformation. Runs follow the instances' indices.
- **A run is visible to the kinds of ray every instance of its chain is visible to.**
- **A chain deeper than a hit records is left out.**
- **A primitive is its index within its geometry**, which is its index within its run. A hit then
  names the same primitive whichever traversal found it, and `Placed` gives the hit's geometric
  normal and its face from the chain, the primitive and the ray. A point's radius is half its
  width.

## The brute-force traversal

`kernel::geometry::BruteForce` tests every placed primitive for every ray, moving the ray into each
run of points, quadrics or curves. It is slow, and it is the reference every other traversal is
compared with. Its `nearest()` keeps the nearest hit within the ray's interval that the filter
counts, and its `any()` stops at the first the filter counts. It asks the filter about every hit,
and tests each primitive once in one look over them. A run hidden from the ray's kind is passed
over. It traces the triangles as they were placed, so it is right for a ray at the time they were
placed at.

## The hit view

The hit view is a picture of what rays hit, which lights nothing. `view::hits(device, scene, logger,
time, tracer)` traces one camera ray through the centre of each pixel and of the lens, at a point
over the shutter, through the hierarchy unless the brute-force traversal is asked for. The scene is
placed at that time, for the brute-force traversal and for each hit's normal and face. It
returns why the device cannot run kernel code, when the hierarchy is asked for.
`view::writeHits()` writes it as an EXR file of float channels, and `moya --hits` writes the hit
view of a RIB file. [CommandLine.md](../manual/moya/CommandLine.md) lists the options `--hits` takes
and refuses.

| Channel | A pixel whose ray hit | A pixel whose ray met nothing |
|---|---|---|
| `depth` | the hit's depth along the camera's view | infinity |
| `normal` | the geometric normal in world space: by a triangle's winding, from a round point's centre, a quadric's surface or a round curve's centre line, and back along the ray for a flat point or a flat curve | zero |
| `instance` | the index of the innermost instance | -1 |
| `face` | the face of its mesh, the curve of its segment, the point it met, or 0 for a quadric | -1 |
| `coverage` | one | zero |

The beauty is black.

## The hierarchy

`accel::build(device, bounds, clip, options)` builds a bounding volume hierarchy over primitives
by their boxes, in host memory, in `moya/libmoya/accel/` and the namespace `v3d::moya::accel`.
`clip` gives the bounds of the part of a primitive inside a box. `accel::triangleClip` does that
for triangles of three points each.

- **Each node is split by the surface area heuristic**, over 32 bins of the centroids along each
  axis. A step costs as much as a test of one primitive.
- **Spatial splits are tried where a node's best halves overlap**, by more than 1e-5 of the root's
  area. 32 bins in space along each axis clip each primitive to the bins it crosses, and a
  primitive split this way is referenced from each leaf that holds part of it.
- **Spatial splits add at most a budget of references**, by default as many as there are
  primitives. Each node shares what is left of its part between its halves by their counts.
- **A node of eight references or fewer becomes a leaf** when that costs less than splitting it.
  A node 64 deep is a leaf however many it holds.
- **The binary hierarchy collapses to nodes of eight children.** A node opens its child of the
  largest area that is not a leaf until it holds eight, or every child is a leaf.
- **The hierarchy is the same on every run.** Splits depend only on the primitives. A node of 4096
  references or more builds its halves on separate threads, each into a part of its own, and
  joins them in order.

A `device::cpu::Node`, the layout the CPU traverses, holds up to eight children, packed from the
first slot, each with its box at full precision. The boxes are stored plane by plane, so a SIMD
test reads one plane of every child at once. A child is another node's index, `kLeaf` with its
first reference and a count, or `kEmpty` with an empty box. The root is the first node, and a
hierarchy of no primitives has one node of empty slots. `accel::cost()` gives a hierarchy's cost
by the surface area heuristic.

Background: [ADR-0205](../adr/offline/0205-offline-the-hierarchy-is-eight-wide-at-full-precision.md)

## A hierarchy over motion

`accel::buildMoving(device, count, sweep, begin, end, options)` builds a hierarchy over
primitives that move, over a time range. `sweep` gives a primitive's bounds over any part of the
range as an `accel::LinearBox`: a box at the part's start and one at its end, with the box at a
time between interpolated linearly.

- **Each node covers a time range**, and bounds each of its primitives over that range.
- **A node is split by its primitives or by time**, whichever costs less by the surface area
  heuristic. A split by primitives bins their centroids at the middle of the range, as `build()`
  does. A split by time halves the range, keeps every primitive on both sides, and bounds each
  again over its half. It pays where motion turns back within the range, as a bounce or a turn
  does, so that bounds over the whole range are loose. A box's area is its area averaged over its
  range, which three points give exactly. There are no spatial splits.
- **A split by time is bounded**, because it doubles the references below it. It is taken only
  where it also costs less than a leaf, and no path from the root splits by time more than eight
  times. A node of more than eight primitives that no split helps, such as primitives that all
  move together, is halved in order, so the build always ends.
- **The binary hierarchy collapses to eight children** as a still one does, each node opening the
  child of the largest area times its share of the range. `Options::temporal` turns time splits
  off, and `accel::cost()` weights each child by its share of the range.

A `device::cpu::MotionNode` holds each child's box at the start and end of its range, and the
range. A ray outside a child's range does not reach it. It is twice the size of a `Node`.

The bounds that `sweep` gives are exact where the motion allows it.

- **A moving triangle's** points move along lines between samples. The bounds at the range's ends
  are pushed out until they hold each point at every sample inside the range, which is then
  enough to hold them between.
- **A box moved by an instance that moves** sweeps each corner along a curve. Between two keys,
  each coordinate of a corner is `a0 + a1 w + (b0 + b1 w) cos(θ w) + (c0 + c1 w) sin(θ w)` of the
  fraction `w` along the segment, where θ is the angle the rotation turns. `accel::sweepBox()`
  pushes the bounds out by how far each corner strays from them. That is found where the
  coordinate turns back, by halving the segment wherever a bound on how fast its slope changes
  allows a turn. A corner that swings outside the boxes at the range's ends stays inside.
- **Each bound is rounded outward** from double precision to single.

Background: [ADR-0207](../adr/offline/0207-offline-the-hierarchy-splits-motion-by-time.md)

## A hierarchy per prototype

`accel::assemble(device, prototypes)` builds a hierarchy for each geometry and each group of a
scene's prototypes, and one for the world. Still hierarchies are held in one array of nodes and
moving ones in one of moving nodes, with one array of references. An `accel::Assembly` gives each
one's root, and whether it moves.

- **A geometry's hierarchy is built once**, however many instances place it, and its leaves hold
  the indices of its primitives within it. One that holds still is built as `build()` builds one:
  a mesh over its triangles with spatial splits, and points and curves over their boxes without.
  A mesh is built without spatial splits where a chain of instances gives one of its faces a
  cut-out material, so each triangle lies in one leaf and a ray meets it once. A chain's
  materials are those its innermost instance that names any lists, and a cut-out one in a slot no
  face of the mesh has leaves the splits. `geometry::slot::CutOuts` answers for each geometry.
  `accel::Assembler` builds a mesh again when whether it is cut out changes.
  One that moves is built as `buildMoving()` does, over the shutter.
- **A point is bounded** by its centre and half its width, which `accel::pointSweep()` bounds
  over a time range as a moving triangle's points are bounded.
- **A segment of curves is bounded** by its control points, each grown by its radius, whose hull
  holds it. `accel::curveSweep()` bounds it over a time range. Each bound is the least or
  greatest of lines between samples, so bounds that hold at the samples inside the range hold
  throughout.
- **A quadric is one primitive.** `accel::quadricBounds()` gives the box of its whole surface of
  revolution from the least and greatest of each dimension, so it holds whatever the sweep. Over
  a time range, `accel::quadricSweep()` takes each dimension's least and greatest at the samples
  inside the range and at its ends, which hold the quadric throughout, and the bounds hold still.
- **A group's hierarchy is built over its instances**, with no spatial splits. A group moves when
  an instance in it moves, or places something that moves. One that holds still bounds each
  instance by its prototype's box with its eight corners moved by its transformation.
- **A moving group bounds each instance over each range its builder asks for**, by its
  prototype's bounds over that range. An instance that holds still moves those bounds at each
  end of the range. One that moves sweeps its prototype's box over the whole range along its
  keys, as `sweepBox()` does. Groups are built in their order, so each member's bounds are known.
- **The world's hierarchy is a group's**, over the instances in no group.

A `device::cpu::Instance` is an instance as the CPU traverses it. It holds the inverse of its
transformation while it holds still, and its keys while it moves. It names its prototype's root
and whether that moves, its geometry or `kGroup`, its index in the scene and its visibility. A
`device::cpu::Geometry` gives a geometry's form and where its samples are held.

## Rebuilding what changed

`accel::Assembler(device, config, logger)` keeps a scene's hierarchies as the scene changes. It
gathers on the device, by the colour configuration. `update(scene)` brings the hierarchies to the
scene's version, and gives the same assembly `assemble()` builds from the same prototypes: the two
are one routine, which `assemble()` runs keeping nothing. `prototypes()` and `assembly()` give
what the last update made.

- **The assembler is a consumer of the scene.** It keeps the version it last built from, and asks
  `changes()` for every object that changed since. The first update builds every hierarchy.
- **The prototypes are gathered again through a `geometry::Cache`.** The assembler forgets each
  changed object's geometry first, so the gather makes that geometry again and places every other
  as it was made. A subdivision surface is also cut again when its dicing camera, its edge length
  or its nearest placement moved.
- **The cache keeps each material's programs too.** A gather compiles a material again when its
  object changed, when a node or connection of its network changed, was made or was removed, or
  when the shader search path changed. It compiles it again too when the primvars the materials
  before it read are not those it was compiled after, so a kept material is numbered as a gather
  of no cache numbers it. A camera's or an option's edit compiles nothing. `compiled()` names the
  materials the last gather compiled, by the scene's index. A material compiled again reads its
  OSL shaders' files again and makes its OSL groups again. A kept material keeps its groups.
- **A geometry's hierarchy is built again only when its geometry was made again.** Its nodes
  count from its own first node and its leaves name its own primitives, so the same nodes are
  placed wherever its geometry lands.
- **A group's hierarchy, and the world's, is built again** when the group or one of its
  instances changed, or when it holds other instances than it was built over. It is built again
  too when whether it moves changed, or one of its instances' prototypes was built again. A
  moved instance builds the hierarchies that hold it, and each that holds those, and no
  geometry's.
- **An edit of materials alone builds no hierarchy.** That is an edit of nothing but an instance's
  `material`, or of nothing but a mesh's or a subdivision surface's `slot`. The kept geometry
  takes its new slots. A mesh is still built again where the edit changes whether it is cut out,
  and a subdivision surface where it changes how a face is displaced.
- **What an update no longer places is dropped**, from the cache and from the hierarchies it
  keeps. A removed prototype's instances place nothing, as `gather()` leaves them out.
- **`builtGeometries()` and `builtGroups()` name what the last update built**, by the scene's
  index, and `Group::kWorld` for the world.

`view::trace(device, prototypes, assembly, rays)` traces rays through an assembly an assembler
made, as `view::trace()` traces them through one `assemble()` builds.

## The CPU's traversal

`device::cpu::Traversal` traverses the hierarchies from the world's root, testing a node's eight
children at once: as one AVX register for AVX2 and AVX-512, and as two SSE registers for SSE4.2.
On arm64 the box test is written without intrinsics, and the compiler vectorises it with Advanced
SIMD. Each of its maximums and minimums keeps its second operand when the comparison fails, as the
x86 instructions do, so every instruction set reaches the same children at the same distances.

- **A ray's time is held to the shutter.** A moving node stands at that time as a still one, each
  child's box interpolated, and a child whose range does not hold the time left empty. A moving
  geometry, and a moving instance's transformation, are interpolated at that time.
- **A box is entered at its near planes and left at its far ones**, chosen per axis by the sign of
  the ray's direction. An empty child's near plane lies beyond its far one, so no ray reaches it.
  A distance that is not a number, from a ray along a box's plane, is passed over.
- **The far distance is widened** by Ize's bound of 1 + 2γ(3), so a ray that grazes a box is never
  lost to rounding.
- **`nearest()` tests the leaves it reaches nearest first**, and pushes the nodes it reaches
  farthest first, so the nearest is visited next. A node entered beyond the closest hit so far is
  passed over. `any()` stops at the first hit the filter counts.
- **The filter is asked about a hit only on a chain that lists a cut-out material.** Each instance
  holds whether any material it lists is cut out, or that it names none. The filter reads the
  face's own material, and counts a hit on a solid face. The ray carries the
  answer of the innermost instance that names one as it enters instances, so a solid surface
  costs no more than before.
- **A search follows figures only in a scene that has one.** `Traversal::figures` says whether any
  instance is a part. The search is compiled twice, and the one without figures does none of
  their work. In the other, a chain carries the part of a figure it places. A hit on a part goes
  to the search's front, and does not shorten the ray. `any()` always takes the one without.
- **A leaf of a geometry's hierarchy tests each primitive by the geometry's form**: a triangle,
  a round or flat point, the quadric, or a segment of curves, as it stands at the ray's time.
  The test is `kernel::geometry::Primitives::meets()`, over every primitive's values at each
  sample, which HIP RT's custom functions run too.
- **A leaf of a group's hierarchy enters each of its instances.** The ray is moved into the
  instance's prototype's space by the inverse of its transformation at the ray's time, and
  traverses the prototype's hierarchy there. A distance along the
  moved ray reaches the point the same distance along the ray it was moved from, so hits inside
  and outside an instance are compared by their distances alone.
- **A ray enters an instance only when the instance is visible to its kind**, and only when its
  chain holds fewer instances than a hit records.
- **A hit names the same primitive as the brute-force traversal's**: the primitive's index within
  its geometry, with the chain of instances the ray entered to reach it, outermost first.

`view::Tracing` holds a scene's prototypes on a device: their primitives placed at a time for
the brute-force traversal, and the device's traversal, of the hierarchies or of the placed
primitives as its tracer says. One made
from an assembly holds the hierarchies alone, and refuses the brute-force traversal.
`view::trace(device, prototypes, rays, tracer)` traces a list of rays and gives each one's
nearest hit and whether anything lies on it. Through the brute-force traversal it places the
scene again for each time a ray holds, so each ray is traced against the scene at its own time.
`view::trace(device, tracing, rays)` traces a list through a tracing already on the device, in
one launch. Each returns why the device cannot run kernel code, when the hierarchy is traced
through.

The brute-force traversal is the oracle for instances, motion, points and quadrics too. Its
triangles are moved into the world and the hierarchy's rays into each instance, so the two round
apart, and their distances agree within a tolerance rather than exactly.

## HIP RT's traversal

On an AMD GPU, HIP RT traverses the scene, and its hardware tests boxes and triangles where the
kernels' target names the GPU, as every target does on Windows. Under a generic target, which Linux
has, HIP RT tests them in software. Every other
primitive is tested by moya's own code, in a custom function. `device::hip::Traversal` is the
traversal kernel code takes, and `HipDevice::traversal()` builds it from the prototypes alone. HIP
RT has no use for the CPU's assembly.

- **A still mesh is a HIP RT triangle mesh**, over its points in the GPU's memory. Its triangles
  are tested in hardware, and agree with the CPU's within the hardware's rounding.
- **Points, quadrics and the segments of curves are lists of boxes**, each bounded by the sweep
  the CPU's builder bounds it by. A custom function tests each through
  `kernel::geometry::Primitives::meets()`, the test the CPU's traversal runs, so the two agree
  exactly.
- **A primitive that deforms is one box for each segment between its geometry's samples.** Each
  box bounds the primitive over its segment alone. The first segment reaches back to the
  shutter's opening, and the last on to its close. The custom function refuses a ray whose time
  falls in another segment, and tests the primitive at the ray's time. A mesh whose points move
  is tested by moya's triangle test, not in hardware.
- **Instances are HIP RT instances**, in scenes within scenes. A group is one HIP RT scene for
  each depth a chain places it at, so an instance a chain would hold deeper than `kInstanceDepth`
  is left out of that scene alone. A scene is built only when it places something.
- **A moving instance holds its keys as HIP RT's frames**, at their own times. A frame is the
  key's translation, its rotation as an axis and an angle, and its upper triangular scale. A
  still instance has one frame, its transformation decomposed. HIP RT interpolates frames as
  `transformAt()` interpolates keys.
- **A ray's kind is HIP RT's mask.** An instance's mask holds the kinds of ray it is visible to,
  and an instance visible to none is left out.
- **A cut-out surface asks the filter.** A mesh some cut-out chain reaches has a geometry type of
  its own, whose filter function asks moya's filter. A mesh no cut-out chain reaches is solid, and
  has none. A custom function asks the filter itself, through `nearestAccepted()`, so the far side
  of a cut-out sphere is met. Either asks only when the hit's chain is cut out, and asks about
  each place once.
- **A mesh a figure's chain reaches has a filter function too**, solid or not. In a search for the
  nearest hit, it and the custom function give a hit on a part to the front and refuse it. HIP RT
  then goes on to the parts behind it. The slots hold each instance's figure and
  number.
- **A hit is filled from HIP RT's**: its distance, primitive and uv, and the ray's own time. Each
  level's instance ID is its index among its HIP RT scene's instances. A table of slots for each
  scene maps it to the instance's index in the scene, and the depth counts the levels a hit
  holds.
- **A traversal built after another keeps what nothing touched.** `Device::traversal()` takes an
  `Earlier`: the traversal before, and the geometries the assembler built again since. A
  geometry is kept when the shutter is the same, its hierarchy was not built again, and its type
  is the same. A scene is kept when its group, at the same depth, places the same instances as
  before: each a kept geometry or scene, with the same mask and frames. Everything else is built
  again, and nothing is refit. The prototypes and the slots are copied whole each time. The CPU
  keeps nothing through `Earlier`, since its assembly is already the assembler's.

Background: [ADR-0193](../adr/offline/0193-offline-moya-owns-its-ray-acceleration-structure.md),
[ADR-0269](../adr/offline/0269-offline-hip-rt-bounds-a-deforming-primitive-per-time-segment.md)

## OptiX's traversal

On an NVIDIA GPU, OptiX traverses the scene, and its hardware tests boxes and triangles. Every
other primitive is tested by moya's own code, in an intersection program. OptiX's motion keys
are evenly spaced over one time range, so moya computes them from its own motion.
`device::cuda::Traversal<F...>` is the traversal kernel code takes, and `CudaDevice::traversal()`
builds it from the prototypes alone.

- **A traversal lists the filters it is traced with.** OptiX's programs make no indirect calls,
  so the any-hit and intersection programs choose the filter a ray was traced with from that
  list. A ray traced with a filter the list does not hold fails the compile.
  `cuda::DeviceTraversal` lists the three the stages trace with: every hit, a camera or indirect
  ray's `opacity::Keeping`, and a shadow ray's `opacity::Passing`. A module of programs defines
  its any-hit and intersection programs once, with `MOYA_CUDA_TRACING(traversal)` from
  `device/cuda/Tracing.h`, for the one traversal its programs trace through. A module that
  defines neither traces nothing, and one that defines only one fails to load.

- **A still mesh is a geometry of triangles**, tested in hardware. It agrees with the CPU within
  the hardware's rounding. A triangle's barycentrics weight its second and third points, as a
  hit's `uv` does.
- **Points, quadrics and the segments of curves are custom primitives**, each a box with an
  intersection program that runs `kernel::geometry::Primitives::meets()`. OptiX's own curves and
  spheres are not used, so the CPU, HIP RT and OptiX test them alike.
- **A geometry that deforms has motion keys** over the shutter: its points at each key for a
  mesh, and a box at each key for custom primitives. A deforming mesh is then tested in hardware.
  The keys are the geometry's samples when those are evenly spaced. Otherwise they lie on the
  coarsest even grid that holds every sample time, when one needs at most four times as many
  keys as there are samples. Failing that, there are four times as many keys, evenly spaced. A
  key's points are `sampleAt()` at its time, and its box bounds the primitive from the key
  before it to the key after, so a box holds the primitive whichever samples lie between keys.
- **A moving instance holds an SRT motion transform**, above the instance that places its
  prototype. Its keys are `transformAt()` at evenly spaced times over the shutter. There are
  enough of them that no two neighbours rotate by more than 20 degrees, and they lie on a grid
  that holds every sample time where one fits as a geometry's does. OptiX interpolates the
  rotation linearly and normalises it, which strays from `transformAt()`'s even speed by
  hundredths of a degree at that spacing. A still instance holds its matrix.
- **A ray's time is held to the shutter**, as OptiX holds a time outside a key range at the
  nearer end.
- **A group is an instance acceleration structure for each depth a chain places it at**, as on
  HIP RT. An instance a chain would hold deeper than `kInstanceDepth` is left out of that
  structure alone. The world's is the one a ray starts from. The pipeline's graph depth is
  `2 * kInstanceDepth + 1`, which counts each structure and motion transform a chain can pass.
- **An instance's ID is its index in the scene.** A hit reads its chain from the instances on its
  path, outermost first, and skips motion transforms, so no table of slots is needed. A table of
  placings, by the same index, gives the geometry an instance places and whether its materials
  make its chain solid or cut out, which the any-hit and intersection programs read.
- **A ray's kind is OptiX's visibility mask.** An instance's mask holds the kinds of ray it is
  visible to, and an instance visible to none is left out.
- **A cut-out surface asks the filter in an any-hit program.** An instance whose chain is solid
  turns any-hit off, so one geometry serves solid and cut-out chains. A mesh with a face that some
  chain gives a cut-out material calls any-hit once for each triangle a ray crosses. A custom
  primitive asks the filter in its intersection program, through `nearestAccepted()`, and reports
  the place accepted, so its geometry turns any-hit off. Opacity micromaps are not used.
- **A mesh a figure's chain reaches runs the any-hit program too**, and no instance of it turns
  any-hit off. In a search for the nearest hit, the any-hit and intersection programs give a hit
  on a part to the front and ignore it. The placings hold each instance's figure and number.
- **A hit is filled from OptiX's**: the distance, the primitive's index within its geometry, its
  barycentrics or the `uv` the intersection program reported, and the ray's own time.
- **What a change rebuilds depends on the render.** A render the editor's session drives builds
  for fast building and updating. A mesh made again with the same triangles, its points alone
  moved, is updated in place. A render of moya.exe builds for fast tracing and compacts each
  structure. Each session tells the device which with `Device::building()` as it starts, and the
  device builds for fast tracing until it is told. A mesh is updated in place only when the
  traversal before was built for updating too. Either way, a geometry nothing touched is kept as
  on HIP RT, and every instance acceleration structure that holds a change is built again.

Background: [ADR-0193](../adr/offline/0193-offline-moya-owns-its-ray-acceleration-structure.md),
[ADR-0277](../adr/offline/0277-offline-optix-takes-even-motion-keys-moya-computes.md),
[ADR-0278](../adr/offline/0278-offline-optix-nests-instances-as-moyas-scene-does.md)

## Speed

`moya_bench`, in `moya/bench/`, times the hierarchies over seven fixed scenes and prints one
Markdown table. Its numbers mean something only in a Release build:

```
out/build/x64-Release/moya/bench/moya_bench.exe            # every instruction set the processor runs
out/build/x64-Release/moya/bench/moya_bench.exe --isa avx2 # one
out/build/hip-release/moya/bench/moya_bench.exe --gpu     # the GPUs' tables alone, with a GPU back end
```

- **There are seven scenes**, each the same on every run:
  - a rippled grid of about a million small triangles.
  - 32 large triangles that cross one another.
  - 32768 round cubic curves.
  - a patch of 20000 triangles, placed 1024 times through two levels of instances.
  - 200 rectangles that overlap in one plane, about fifty of them under the middle.
  - the same 200 rectangles as the parts of one figure, which shows what the order costs.
  - a grid of 130000 triangles that rises over the shutter, and 64 patches whose instances move
    across it.
- **It times each scene's gather and its build**, the build at each instruction set, and counts
  the bytes of the hierarchies' nodes, references, instances and keys for each primitive. A
  primitive's own points are not counted, and an instanced geometry's primitives are counted once.
- **It traces a million coherent rays and a million incoherent ones** at each instruction set and
  gives the fastest of three traces, in millions a second. The coherent rays come straight down
  over the scene, as a camera's do. The incoherent ones start at random inside the scene's box,
  in random directions at random times. A ray is traced for its nearest hit and for whether it
  meets anything, so each is two traversals. The rays are in the device's memory before the
  traces are timed, and their hits are read after, so the time is the traversal's alone.
- **A second table times the integrator over a lit room.** Its floor is the million small
  triangles, with four walls and no ceiling. A white dome lights it, and a rect, a disk and a
  sphere light hang inside. Every surface is diffuse. It renders 256 by 256 pixels at 16 samples,
  at each instruction set. It gives the samples a second, the rays a second over the paths, the
  rays a sample, and the shares of the time in traversal, in materials' programs and in texture
  lookups. The rates are of the passes alone, without the gather and the build. The room is timed
  three times and the fastest kept, then counted once, as
  [Integrator.md](Integrator.md#profiling-a-render) describes.
- **The same table times a textured room**: the lit room with one material on every surface,
  OpenPBR's base under a coat. Its base colour is an image of 1024 by 1024 texels the benchmark
  writes, and its specular roughness is the image's red. The floor's `st` runs over the image
  four times each way.
- **A third table times the lit room with outputs.** These are the outputs a compositor asks for:
  - five light path expressions, split by the first bounce's scattering, by emission and by
    caustics;
  - the rect light in the group `key` and the disk light in the group `fill`, with a channel of
    each;
  - Cryptomatte layers of objects and of materials, and a deep file.

  It renders with the plain lit room in each of three rounds, and keeps the fastest of each. It
  gives the samples a second and that rate as a share of the plain room's. It also gives the
  shares of the time the host takes after each pass to merge Cryptomatte coverage and deep lists.
- **A fourth table times scenes of media, subsurface and hair**, at the lit room's pixels and
  samples. It gives what the second table gives, but for the textures' shares, and the shares of
  the time in tracking, grid lookups, programs and the hair model. Tracking's share holds the
  traversal, grid lookups and programs it makes.
  - The fog room is the lit room filled with ground fog. Its grid is 128 voxels along the floor's
    side, up to the walls' height, written to an OpenVDB file the benchmark makes. Its density
    falls to 1/e over a quarter unit above the floor, and varies across it by half in waves.
  - The subsurface room is the lit room with a statue of three balls stacked in its middle, whose
    OpenPBR surface walks a subsurface below it.
  - The hair lock is 16384 round cubic b-spline strands hanging from a band, under a distant key
    light from above and a dim dome, seen from the side.
- **Built with OSL, two tables time the lit room in OSL beside its twin in MaterialX.** A build
  without OSL says that it times no OSL room.
  - The OSL room's floor is OpenPBR. One OSL pattern gives its base colour, two colours mixed by
    a noise of the position, and its specular roughness, which follows the same noise. Its walls
    are an OSL surface of closures, a rough dielectric's reflection layered over Oren-Nayar's
    diffuse. The twin computes the same in MaterialX's nodes: the noise, the mix and the
    roughness in standard nodes, and the walls as MaterialX's `surface` over a `layer` of the
    same two BSDFs. The benchmark writes the two shaders' sources where the system keeps
    temporary files, compiles each to an `.oso` beside it, and the room reads the `.oso` files.
  - The first table times the integrator over each room as the second table does, at each
    instruction set. A program's share holds the OSL groups it runs.
  - The second gives the milliseconds each room's two materials take to compile, the fastest of
    three, each let go outside its time. An OSL material's compilation builds its group and has
    LLVM compile it. For the OSL room it also gives the milliseconds each shader takes to compile
    from its source, as `oslc` compiles it.
- **A table of sampling times path guiding and manifold walks**, each beside a twin that has it
  off, at each instruction set. Each scene renders 128 by 128 pixels at 256 samples.
  - The guided room is a closed grey room lit only by the sun through a square gap in its
    ceiling, guided. Its twin is the same room unguided. Its samples run past the field's default
    limit of 128, so the field freezes and the last half of the samples draw from it.
  - The caustic ball is a smooth glass ball marked as a caster on a grey floor, under a small
    sphere light. Its light samples walk through the glass. Its twin has walks off, and finds the
    caustic only when a path from the floor refracts through the glass onto the light.
  - A row gives the fastest of three renders' milliseconds, the samples a second, and the
    relative mean squared error of the picture's luminance against a converged picture. That is
    each pixel's squared difference over the square of the converged luminance plus 0.01,
    averaged over the pixels. The converged picture is the scene with guiding or walks on, at 16
    times the samples, drawn from another frame's numbers. It is rendered once, at the newest
    instruction set timed, since every instruction set gives the same picture.
  - Samples a pixel are a power of two, so a render cannot be given its twin's time. A last
    column gives the error at the twin's time instead, the error times the render's time over
    the twin's, taking the error to fall as one over the time.
- **Two tables time hdMoya, the Hydra render delegate**, over the scenes written as USD stages in
  memory. The benchmark is a Hydra host of the delegate, which it loads through Plug from
  `hdMoya/` beside itself, as moya.exe does. A stage makes the scene the benchmark makes, object
  for object, but for instancing. Hydra makes each prototype a group of its own, so a geometry
  placed more than once, or in a group, lies one group deeper.
  - The first gives the delegate's sync of each fixed scene's stage and the painted room's. A
    sync runs from making the render index over the stage to the end of the index's sync, which
    leaves the delegate's scene committed. It is the fastest of three.
  - The second renders the painted room's stage interactively on the CPU, at the lit room's
    pixels and samples, and makes the session's four edits through USD. For each build it gives
    the time from the edit to the end of the host's sync and execute, what the build rebuilt, and
    the time from the edit to the first picture. That picture is the first the delegate writes to
    an 8-bit buffer bound to the beauty, which the host reads every millisecond. Beside each is the
    first picture of a render session over the room in the same run, on the CPU at the same
    instruction set, as the editor's render runs one.
- **Built with a GPU back end, it times the GPU too**, in tables of its own after the CPU's,
  each row naming the GPU. A build with both back ends times the first GPU of each, CUDA's and
  then HIP's, and a back end whose GPU does not open says why. `--gpu` prints the GPUs' tables
  alone.
  - The first traces the same rays through the back end's traversal, HIP RT or OptiX. Its build
    is the host's assembly and the back end's structures, and it has no column of bytes.
  - The second times the integrator over the lit, textured, fog and subsurface rooms and the hair
    lock. In place of the shares of every thread's time in traversal and the rest, it gives each
    stage's share of the passes' time. The stages are intersect, a medium, a surface and the
    shadow rays, and every other stage summed. The rest is the host's work between launches.
  - The third and fourth time the room with outputs and the painted room's edits, as the CPU's
    do.
  - The fifth times the painted room and the mixed room with their paths shaded unsorted and
    sorted by material.
  - The last is the table of sampling, its converged pictures rendered on the GPU.
- **`--quick` is a short pass**, the scenes 256 times smaller and 1024 rays of each kind traced
  once, and the rooms at 16 by 16 pixels and 4 samples. The textured room's image is then 64
  texels to a side, and the fog's grid 8 voxels. The table of sampling's scenes are then 8 by 8
  pixels at 32 samples. moya's suite runs it in every build so
  the benchmark does not rot, and each GPU suite runs it where its GPU is present.
- **`moya/bench/Baseline.md` holds a run** on one machine, so a later change is measured against
  it on the same machine. Two runs differ by up to a tenth in their rates.

`moya_bench_boxes`, in `moya/bench/boxes/`, times builds of the CPU library against one another,
over three scenes of triangles and on one thread. It fails when they find different hits.
`scripts/portable/boxes.sh` builds it on an arm64 machine, with a second box test written with
Advanced SIMD's intrinsics, and times that against the one moya is built with. It needs none of
libmoya, and its hierarchies are its own, so its rates are not `moya_bench`'s.

### Against Embree

Embree's own papers give its numbers in a renderer, with shading and sampling counted, on the
processors of their year. None gives a traversal alone or its thread count, so these figures
bound the gap rather than measure it. moya's are the baseline's, on an 8-core Ryzen 7 5800X from
2020 running 16 threads, with no shading.

| | moya, baseline | Embree, published |
|---|---|---|
| Coherent rays, about a million triangles | 11 to 12.5 Mrays/s, two traversals each | 38 to 59 Mrays/s with simple shading, single rays, 4-core i7-4770, Embree 2.2 [1] |
| Incoherent rays, about a million triangles | 10 to 11 Mrays/s, two traversals each | 12 to 20 Mrays/s path traced with full shading, single rays, 4-core i7-4770, Embree 2.2 [1] |
| Path traced, about a million triangles | 6.5 to 6.8 Mrays/s over the lit room's paths, diffuse, spectral, four lights, 31 to 33% of the time in traversal | 12 to 20 Mrays/s path traced with full shading, single rays, 4-core i7-4770, Embree 2.2 [1] |
| Build with spatial splits | 1.35 s for 1.05M triangles | 0.2 s for 0.8M triangles, with the scene's setup, 16 cores of two E5-2690s, Embree 2.2 [1] |
| Build by binned surface area, no spatial splits | not timed apart | 142 ms for 0.8M triangles, 4-core i7-4770, Embree 2.2 [1] |
| Memory | 57.5 bytes a triangle for the hierarchy, and 40 for its points and face | 68 to 76 bytes a triangle in all for the fastest BVH8, 35 to 38 for the smallest, Embree 3.0 [2] |
| Motion | 6 to 7 Mrays/s, two segments | 17 to 122 Mrays/s path traced over 3 to 33 segments, 22-core E5-2699 v4 [3] |

- **On triangles, moya traverses several times more slowly than Embree did in 2014**, on a newer
  processor with twice the cores. Its coherent rays come no faster than its incoherent ones,
  where Embree's are two to four times faster, and its 32-triangle scene traces at 8.5 Mrays/s,
  near its million-triangle one. Most of a ray's cost in these scenes does not grow with the
  scene.
- **Its build with spatial splits is five to seven times slower** for each triangle, against
  Embree's times that also take in the scene's setup.
- **Its memory is above Embree's**: about 98 bytes a triangle in all, against 68 to 76 for
  Embree's fastest BVH8.
- **In the path tracer, traversal takes 31 to 33 percent of the time.** Traversal alone there
  runs about 20 million traversals a second, as the benchmark's incoherent rays do at two
  traversals each. The integrator's other stages take the rest, so a traversal twice as fast
  makes the lit room about a fifth faster.
- **No comparison is made for curves or instances.** Embree's hair paper gives frames a second,
  not rays [4], and its instancing papers give frames a second over whole renders [5].

ADR-0193's cost is that moya's CPU traversal reaches Embree's speed. By these figures it does
not yet.

1. Wald, Woop, Benthin, Johnson and Ernst, "Embree: A Kernel Framework for Efficient CPU Ray
   Tracing", ACM Transactions on Graphics 33(4), 2014, Tables 1, 2 and 4.
   <https://www.sci.utah.edu/~wald/Publications/2014/embree/embree.pdf>
2. Benthin, Wald, Woop and Áfra, "Compressed-Leaf Bounding Volume Hierarchies", HPG 2018,
   Table 1, on two 28-core Xeon Platinum 8180s.
   <https://www.embree.org/papers/2018-HPG-compressedleafbvh.pdf>
3. Woop, Áfra and Benthin, "STBVH: A Spatial-Temporal BVH for Efficient Multi-Segment Motion
   Blur", HPG 2017, Table 2. <https://www.embree.org/papers/2017-HPG-msmblur.pdf>
4. Woop, Benthin, Wald, Johnson and Tabellion, "Exploiting Local Orientation Similarity for
   Efficient Ray Traversal of Hair and Fur", HPG 2014, Table 2.
   <https://www.sci.utah.edu/~wald/Publications/2014/hair/hair.pdf>
5. Benthin, Woop, Wald and Áfra, "Improved Two-Level BVHs using Partial Re-Braiding", HPG 2017,
   Table 1. <https://www.embree.org/papers/2017-HPG-openmerge.pdf>
