# Path guiding

This page is for anyone changing how moya learns where light comes from while it renders. Path
guiding keeps a field of where light arrived from in earlier samples, and draws directions from
it. It is off by default, and the options' `guiding` turns it on.

The field is host code in `moya/libmoya/guide/`, in the namespace `v3d::moya::guide`. What kernel
code reads and adds to is in `kernel/guide/`, in `v3d::moya::kernel::guide`. When the field
learns is decided by `integrate::internal::Guiding`, in `moya/libmoya/integrate/`.
[Integrator.md](Integrator.md#path-guiding) says how a bounce draws a direction from the field,
and [Volumes.md](Volumes.md#tracking-through-a-medium) how a medium does.

## The field

- **The field is moya's own.** The host trains it, and kernel code samples it on every device,
  from the same source. No library takes part.
- **The field is an SD-tree.** A binary tree over space holds, in each leaf, a quadtree over the
  sphere of directions. The same field serves surfaces and media.
- **The tree over space halves a cube.** A render's field is over the box that bounds the world's
  hierarchy. The cube has the centre of that box, and its longest side. The root halves it across
  x, and each half across the axis after its parent's. A point outside the cube is in the leaf
  nearest it.
- **A leaf splits by its count.** At an update, a leaf that took more than 12000 training samples
  times the square root of the samples a pixel the iteration drew splits in half. Each half keeps
  a copy of the leaf's quadtree and half its count, and splits again by the same rule.
- **A quadtree divides the square of directions.** A direction maps to the unit square by the
  cylinder's map, which keeps area: x is half of one more than its z, and y its angle about z over
  a whole turn. Each leaf holds two quadtrees. Directions are drawn from the one the last iteration
  trained, and training samples add to the other. A leaf that has learned no light does not guide.
- **A quadtree follows the light.** At an update, the next training quadtree divides each quadrant
  that held more than a hundredth of the leaf's light, down to a depth of 20. It leaves the rest
  undivided, so a quadrant that lost its light is merged. A leaf quadrant that is divided shares
  its light evenly among its quarters, which divide by the same rule. A leaf that has learned
  nothing divides evenly, into 256 cells.
- **A direction is drawn from the quadtree** node by node. Each node draws a column by the first
  random number, then a quadrant within it by the second. Each is drawn in proportion to its light,
  and its number is stretched over what it chose. The leaf quadrant's square is drawn evenly. The
  density is the product of each chosen quadrant's share times four, over 4π.
- **A render with guiding off** builds no field and records no training samples.

Background: [ADR-0297](../adr/offline/0297-offline-moya-trains-and-samples-its-own-guiding-field.md)

## When the field learns

- **The field trains in iterations that double.** It is updated when a pixel's sample count
  reaches each power of two, 1, 2, 4 and on, from the samples of the iteration just ended alone.
  It freezes after the last update at or below the options' `guidingLimit`, 128 samples by
  default, and the render's later samples all use the frozen field. A limit of zero freezes it
  before it learns anything. A pixel's first sample is unguided.
- **A frozen field takes no training samples**, and the paths keep no points for it.
- **A pass that crosses an update is split at it**, so every pixel's samples before the update
  train the field before any sample after it is drawn. The same field results on any thread count
  and however the samples are split into passes.
- **Every sample stays in the picture**, at full weight, those drawn while training included.
- **A pixel that adaptive sampling stopped** adds no more training samples. The same pixels stop
  on every run, so the field is the same.
- **A coarse pass trains nothing**, since its samples never reach the film.
- **A checkpoint holds the tree** as it stands after the checkpoint's last pass, with what it has
  taken since its last update, as [Film.md](Film.md#checkpoints) says. A resumed render continues
  from it with the bytes of a render that never stopped. A pass that a stop drops part way leaves
  the tree as it was before the pass.
- **An edit that restarts a session resets the field**, which then trains again from nothing, so
  the session ends with the bytes of a fresh render, as
  [Interactive.md](Interactive.md#what-a-build-keeps) says.

Background: [ADR-0298](../adr/offline/0298-offline-a-guiding-field-trains-in-doubling-iterations-then-freezes.md)

## Training samples

- **A path keeps the points it scatters from**, at each bounce whose sample is not specular and
  does not enter a subsurface's medium, and at each scattering event in a medium but a walk's. It
  keeps the point's leaf and the direction it leaves along. It keeps the light it has gathered so
  far, and its throughput along the direction before Russian roulette times the direction's
  density. It keeps its first 12 points, as many as the bounces a path makes by default, and no
  more. [Integrator.md](Integrator.md#the-path-state) says where a device holds them.
- **A path trains the field when it ends**, with one training sample for each point it kept, in
  that point's leaf and along its direction.
- **A training sample's weight is the luminance of the light that arrived along its direction,
  over the density that direction was drawn with.** At each wavelength, that is the light the path
  gathered after it left the point over the throughput times density the point kept. A wavelength
  with none of that throughput weighs nothing. The luminance is Y of the four wavelengths, or of
  the colour in the RGB build. Dividing by the density makes a cell's sum estimate the light
  arriving through it, however often guiding drew it.
- **The tree adds each weight as a 64-bit fixed-point integer**, in units of 2^-20 and held to
  2^28, so the same samples in any order give the same tree. A weight that is not above zero adds
  nothing, and still counts as a sample.

## The field on each device

- **Every device trains by the same kernel code.** A training sample is added to the current
  tree's cells by 64-bit integer atomics, on the CPU and on each GPU. Between iterations the host
  reads the sums back, splits and refines the tree from them, and gives each device the flattened
  tree for the next iteration. A GPU samples a guided direction as the CPU does.
- **The host holds the field.** A GPU renders from its own copy of the field's arrays. The host
  uploads it before a pass when its field has changed since: after an update, at a freeze, and
  when a dropped pass puts back what the field had taken. After each pass, while the field
  trains, the host reads the copy's sums and counts back into its own, before it updates the
  field. A checkpoint therefore holds what a GPU's passes took.
- **A GPU path's light reaches the points it kept after its light sample.** A GPU traces a
  shadow ray in a stage of its own, after its path has gone on. The wave therefore holds the
  count of points the path had kept when it took the sample, as
  [Integrator.md](Integrator.md#the-stages-on-a-gpu) says.
- **A GPU's guided picture agrees with the CPU's** within the tolerance of the reference renders,
  and its field takes what the CPU's takes. They differ only where a triangle's hardware test
  rounds a ray to the other side of an edge.

Background: [ADR-0300](../adr/offline/0300-offline-every-device-trains-the-guiding-field-in-kernel-code.md)

## What guiding gains

`moya_bench` times a guided room beside its unguided twin, each against a converged picture, as
[Traversal.md](Traversal.md#speed) says. In that room a guided sample costs about what an
unguided one does, and its error is little lower.
