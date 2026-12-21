# Animation and particle effects

This page is for someone writing an app against the api. It covers `api/animation`, which holds
skeletons, poses, clips, curves and tracks, and the particle effects in `api/ecs/effect`. Both
depend on glm alone and hold no device, so both can be used and tested headless. Which clip plays
and when an effect fires is the game's decision. [ECS.md](ECS.md) covers the components that
step these from entities. Terms are defined in the [glossary](README.md#glossary).

- [Animation](#animation)
- [Particle effects](#particle-effects)

## Animation

Animation data and arithmetic are in `v3d::animation`
([api/animation/](../../api/animation/), `v3dlib_animation`). Playing an animation on an entity is
`ecs::component::Playback`, covered in [ECS.md](ECS.md#playback).

| Type or function | What it is |
|---|---|
| `Channel` | One joint's translation, rotation or scale keyed in time, as glTF stores it. Interpolation is step, linear or cubic spline. |
| `Clip` | A named set of channels and a duration. |
| `sample(clip, time, &pose)` | Writes the joints a clip animates into a pose at a time. Joints the clip does not animate are left as they were. Times before the first key hold the first key; times after the last hold the last. A time that is not finite reads as the first key. |
| `Pose` | Every joint's local translation, rotation and scale, in skeleton order. |
| `rest(skeleton)` | The skeleton's rest pose. Sample a clip over this. |
| `blend(from, to, weight)` | Mixes two poses: lerps translations and scales, slerps rotations. Weight 0 is `from`, 1 is `to`. |
| `blend(from, to, mask, weight)` | Mixes two poses joint by joint, each joint by the weight times its weight in the mask. |
| `difference(pose, reference)` | The change from a reference pose to a pose, held as a pose. |
| `add(base, change, weight)` | Adds a weighted change on top of a base. A masked form weighs each joint as the masked blend does. |
| `palette(skeleton, pose, &out)` | The matrices a vertex is skinned by: each joint made global, then multiplied by its inverse bind. A skeleton in its bind pose gives identity matrices. `out` is resized, so it can be reused across frames. |
| `Clock` | A duration and whether it loops. It holds no time itself. |
| `SpriteClip` | A sequence of sprite sheet regions, each shown for its own duration, over a `Clock`. |
| `Track<T>` | A value keyed in time and lerped, such as a colour over a particle's life. |
| `Curve` | One number keyed on frames, each key with its own interpolation and slopes, which an animator shapes. |

### Masks and additive poses

A mask is a weight for each joint, in skeleton order, so a clip can move only an arm.

- **A masked blend** weighs each joint by the weight times the joint's weight in the mask. A joint
  past the mask's end has a weight of 0, so it stays as `from` has it. Each joint's weight is held
  between 0 and 1, and a weight that is not finite is 0. A joint weighted 0 is `from`'s exactly,
  and one weighted 1 is `to`'s.
- **A change** is a pose. Its translation is how far the joint moved, its rotation the turn that
  follows the reference's own, and its scale the factor the joint grew by on each axis. A joint
  that did not change is the default joint. A turn is taken the short way round, so half a change
  turns half of the short way. A reference scale of 0 on an axis gives a factor of 1 there.
- **Adding** moves each translation by the weighted change, turns each rotation by the change
  slerped from no turn, and grows each scale by the factor lerped from 1. A weight of 1 added to
  the reference gives back the pose the change was taken from. The weight is held between 0 and 1,
  and a weight that is not finite adds nothing.
- **Order.** Two changes added in either order give one pose, except that two turns about
  different axes give a different pose in each order.
- **Sizes.** Poses of different sizes differ by a change of nothing, as many joints as the pose
  has. A change of a different size from the base adds nothing, and a masked blend of poses of
  different sizes gives `from`.
- **An additive clip** is a clip sampled and then taken as a difference from a reference pose,
  such as the clip's own first frame. Adding that change plays the clip on top of whatever the
  base pose is doing, so a breath plays over a walk.

### Clock

A `Clock` keeps no time of its own. Whoever plays something keeps the time and passes it to
the clock's functions.

- `advance(time, step)` returns the time a step later. A looping clock's time is kept
  **unwrapped**, so two steps either side of the loop point still interpolate forwards. A clamped
  clock holds at its duration.
- `sample(time)` wraps an unwrapped time into `[0, duration]`. Pass its result to
  `animation::sample()`.
- `crossed(from, to, marker)` counts how many times a step passed a marker time, such as a
  footstep. A step that ends exactly on the marker passes it; one that starts on it does not. Each
  marker is therefore reported once however the steps fall. A marker at the duration is reported
  once when a clamped clip stops, and on every wrap of a looping one. A step that starts or ends at
  a time that is not finite passes nothing, nor does a marker that is not a number. A count too
  large for a `uint32_t` is held at its largest value.
- `finished(time)` is true when a clamped clip has reached its end. A looping one never has.
- A duration of zero or less is a clock that never moves.

### Curve

A `Curve` is what an editor keys. Each `Curve::Key` has a frame, a value, an interpolation and
an in and an out slope, in value per frame.

- A key's interpolation says how the curve leaves it for the next key. `Step` holds the value,
  and `Linear` draws a straight line. `Bezier` draws a cubic Hermite segment, whose end slopes
  are the key's out slope and the next key's in slope.
- Before the first key the curve holds the first key's value, and after the last it holds the
  last's. A curve with no keys is 0, and a frame that is not finite reads as the first key.
- An automatic key has its slopes worked out whenever the keys change. Its slope is that of the
  line through the keys either side, and it is flat at a peak, a trough, the first key and the
  last, so the curve never overshoots those. A key that is not automatic keeps the slopes it was
  given.
- `set(frame, value)` replaces the value of the key on that frame, keeping its interpolation and
  slopes, or adds an automatic Bezier key. Two frames within `SAME_FRAME` are one frame.
- `remove(frame)` takes away the key on that frame.
- `shift(frames, offset)` moves the keys on those frames along by the offset, each keeping its
  value, interpolation and slopes. A key that stays on a frame a moved key lands on is replaced.
  An offset that is not finite moves nothing.
- `slopes(frame, { .in, .out })` gives the key on that frame slopes of its own, and it stops being
  automatic. Slopes that are not finite change nothing.
- `Curve::validate(keys)` returns the reason keys cannot make a curve: a key that is not finite,
  or keys that do not rise in frame. The reason names the key. Construction throws for keys
  `validate()` refuses, so keys read from a file are checked with `validate()` first.

### SpriteClip and Track

- `SpriteClip` holds its frames as resolved uv pairs, not region names. Build it from the sprite
  sheet when the sheet loads, and build it again when the sheet reloads. `frame(time)` returns
  the frame showing at an unwrapped time. `SpriteClip::validate(frames)` returns the reason
  frames cannot make a clip: there are none, or one has no duration. Construction throws for
  frames it refuses.
- `Track<T>` takes keys in rising time. A time that is not finite reads as the first key.
  Without a period it holds the first key before it and the last after it. With a period it
  wraps, and the last key blends into the first, so a day cycle needs no repeated key at
  midnight. `T` is anything `glm::mix` accepts. `Track<T>::validate(keys, period)` returns the
  reason keys cannot make a track: there are none, they are out of order, or one lies outside
  the period. Construction throws for keys it refuses.

### Cut-out rigs

A cut-out figure is painted parts on 2D joints, in `v3d::animation::rig`
([api/animation/rig/](../../api/animation/rig/)). A `Rig` holds the setup and nothing of a figure
being played, so many figures share one. A `Pose` is one figure's state. The library reads no file
and draws nothing. `asset::media` reads a rig from glTF ([Models.md](Models.md#reading-a-rig)), and
`render::realtime::canvas::Figure` draws its parts in the world
([LinesAndWorldQuads.md](rendering/LinesAndWorldQuads.md#drawing-a-cut-out-figure)).

| Type or function | What it is |
|---|---|
| `Joint` | A translation, an angle, a 2D scale, a shear and what it inherits, relative to its parent. Angles are radians, counter-clockwise, with y up. A parent comes before its children. |
| `Slot` | A place in the draw order on one joint. It names the attachments it can show and shows one or none. It has a colour, an optional dark colour for a two-colour tint, and a blend mode of normal, additive, multiply or screen. |
| `Skin` | Maps each slot's names to attachments, and owns joints that exist only while it is shown. Skin 0 is the default. |
| `attachment::Region` | A rectangle of an image placed on the slot's joint by an offset, a turn, a scale and a size. |
| `attachment::Mesh` | Triangles with uvs, weighted to joints, with targets that deform keys weight. |
| `attachment::LinkedMesh` | Another mesh's shape with its own images and colour. It bends by its source's deform keys, or by its own. |
| `attachment::Clipping`, `BoundingBox`, `Point`, `Path` | A clipping polygon, a polygon for hit tests, a place and direction, and a path for constraints. None is drawn. |
| `Image` | A texture by name and the rectangle of uvs an attachment's 0 to 1 uvs map onto. |
| `Clip` | Joint channels and tracks of inheritance, colour, attachment, deform, sequence and draw order. |
| `rest(rig)` | The setup pose. Sample a clip over it. |
| `sample(rig, clip, time, &pose)` | Writes what the clip keys into the pose. |
| `blend(from, to, weight)` | Mixes two poses. |
| `world(rig, pose, &out)` | Each joint's 2D affine matrix in the rig's space. |
| `parts(rig, pose, skin, &out)` | What the figure draws, in draw order. |
| `outline(rig, pose, skin, slot)` | Where a slot's bounding box, point or path stands. |

**Joints.** A joint inherits all of its parent's transform, or only the translation, or all but
the turn and any mirroring, or all but the scale, or all but the scale and any mirroring. A shear
turns the joint's x and y axes on their own, after its angle.

**Vertices.** A mesh's, clipping polygon's, bounding box's and path's points are in the rig's space
with every joint in its setup pose, as a glTF skinned mesh's are. A point with no influences moves
with its slot's joint. A weighted point moves by each joint's change from its setup pose, times
its weight. A region and a point stand in their joint's space.

**Sampling.** Joint, colour and deform channels are step, linear or cubic spline, as glTF's are.
Angles are lerped as they are, so a key a full turn from the last turns a full turn. Inheritance,
attachment, sequence and draw order tracks hold each key until the next. A time before a track's
first key holds that key, and one after its last holds the last. A track that names a joint, slot
or attachment the rig lacks, or holds too few values, is skipped. A draw order key that does not
list every slot once is skipped too. An empty draw order key is the setup order.

**Sequences.** A sequence track keys an attachment's image by a mode, a starting image and a delay
for each image. Hold shows the key's image. Once runs forward and stops at the last image, and
Loop wraps. Pingpong runs forward then back. The three reverse modes run the other way. A sequence
keyed for one attachment leaves any other attachment the slot shows on its setup image.

**Blending.** `blend()` lerps translations, scales and colours, and turns angles and shears the
short way round. It lerps the deform weights of one mesh. The attachments, sequence images, draw
order and inheritance come from `from` at a weight up to one half and from `to` above it.

**Parts.** `parts()` skips a slot that shows nothing, shows an attachment that is not drawn, or
stands on a joint the skin leaves out. A joint a skin owns is left out while another skin is shown,
with every joint below it. A slot's name the skin lacks is looked up in skin 0. A region gives four
corners, bottom left first and counter-clockwise, and two triangles. A mesh gives its vertices
deformed, then moved by its joints. Each part carries its image, uvs on the image's texture, the
slot's colour times the attachment's, the dark colour of a slot that has one, and the slot's blend
mode. A clipping attachment gives a `ClipStart` holding its polygon and whether parts are kept
outside it. A `ClipEnd` follows its end slot, or the end of the order when it has none or names
its own slot. One clip is open at a time, and another met while it is open is ignored. `out` is
reused, so a caller can keep one list across frames.

Background: [ADR-0313](../adr/scene/0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md)

Background: [ADR-0070](../adr/scene/0070-animation-cpu-sampling-playback-on-the-fixed-step.md)

## Particle effects

Particle simulation is in `v3d::ecs::effect` ([api/ecs/effect/](../../api/ecs/effect/)). The
component that steps an emitter from an entity is in [ECS.md](ECS.md#emitter), and drawing
particles is in [rendering/](rendering/README.md).

### Emitter and State

An `Emitter` describes what is spawned and how it moves and looks. A `State` holds the
particles an emitter has made and its own `Random`.

| Emitter field | Meaning |
|---|---|
| `rate` | Particles per second. |
| `cap` | How many may live at once. Spawns beyond it are dropped. Default 256. |
| `lifeMin`, `lifeMax` | Lifetime in seconds, drawn between these. |
| `shape`, `extent` | Where particles are born: `Point`, `Sphere` (radius `extent.x`) or `Box` (half size `extent`). |
| `direction`, `spread` | The centre of the launch cone, and its half angle in radians: 0 is along `direction`, pi is any way. |
| `speedMin`, `speedMax` | Launch speed in units per second. |
| `acceleration` | Gravity or a steady wind, in world space. |
| `drag` | The fraction of its velocity a particle loses per second. |
| `sway`, `swayRate` | A sideways drift added only when drawn, like a snowflake's. It never affects the simulation. |
| `size`, `colour` | `Track`s over a particle's life, from 0 at birth to 1 at death. |

- **The spawn shape and direction are in the emitter's own space**, turned into the world by
  the orientation passed to `step()`. A muzzle flash therefore follows the way its gun faces.
  `acceleration` is in world space, because gravity does not turn with the emitter.
- **A particle's position is in world space.** It stays where it was born when the emitter
  moves on.
- **A seeded `State` gives the same particles on every run.** Pass the seed to its constructor.

### The functions

| Function | What it does |
|---|---|
| `step(emitter, &state, origin, orientation, seconds)` | Moves the existing particles, then spawns the particles `rate` adds up to over the step. |
| `burst(emitter, &state, origin, orientation, count)` | Spawns `count` particles at once, up to the cap. |
| `travel(emitter, &state, seconds, wind)` | Ages, moves and removes particles without spawning. |
| `spawn(emitter, &state, position, orientation)` | Adds one particle at a world position, unless at the cap. |
| `owing(&state, rate, seconds)` | How many whole particles a rate has earned, keeping the fraction. A rate below zero, or not a finite number, earns nothing. |

- Each `Particle` keeps `previous`, its position before the last step. A renderer draws it
  between `previous` and `position` by alpha. A particle born this step has `previous` equal
  to `position`.
- A particle whose life ends is removed by swapping the last particle into its place. The order
  of particles is therefore not the order they were born in.
- `Particle::life()` is how far through its life a particle is, from 0 to 1.

### Weather

`Weather` describes rain or snow over a region that the caller moves with the view.
`fall(emitter, &weather, &state, minimum, maximum, seconds)` steps it:

- `intensity` eases towards `target` at `ease` per second. The game sets `target` and `wind`.
  The target is held between 0 and 1, a target that is not finite is ignored, and an ease
  below zero moves nothing. An intensity set outside 0 to 1 by the game is not clamped; it
  eases towards the target from wherever it is.
- `density` is particles per second per square unit of ground at full intensity. Particles are
  born across the region's top face (the `maximum` height). `+y` is up.
- A particle that falls below `minimum` is removed. One that leaves across a side re-enters at
  the opposite side, with its previous position moved too, so nothing streaks across the view
  as the region moves.

When an effect fires and what the weather does are the game's decisions. The api provides a
rate, a burst and an intensity, and nothing that chooses them.

Background: [ADR-0072](../adr/scene/0072-particles-an-emitter-component-owns-its-particles.md)
