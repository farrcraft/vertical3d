# Animation and particle effects

This page is for someone writing an app against the api. It covers `api/animation`, which holds
skeletons, poses, clips, constraints, curves and tracks, and the particle effects in
`api/ecs/effect`. Both hold no device, so both can be used and tested headless. Which clip plays and
when an effect fires is the game's decision. [ECS.md](ECS.md) covers the components that step these
from entities. Terms are defined in the [glossary](README.md#glossary).

- [Animation](#animation)
  - [Masks and additive poses](#masks-and-additive-poses)
  - [Mixer](#mixer)
  - [Events](#events)
  - [Constraints](#constraints)
  - [Clock](#clock)
  - [Curve](#curve)
  - [SpriteClip and Track](#spriteclip-and-track)
  - [Cut-out rigs](#cut-out-rigs)
- [Particle effects](#particle-effects)

## Animation

Animation data and arithmetic are in `v3d::animation`
([api/animation/](../../api/animation/), `v3dlib_animation`). It links `v3dlib_curve`, whose curves
[path constraints](#laying-joints-along-a-path) follow, and `v3dlib_type`. Playing an animation on
an entity is `ecs::component::Mixer`, or `ecs::component::Figure` for a cut-out rig, covered in
[ECS.md](ECS.md#mixer).

| Type or function | What it is |
|---|---|
| `Channel` | One joint's translation, rotation or scale keyed in time, as glTF stores it. Interpolation is step, linear or cubic spline. |
| `Clip` | A named set of channels, a duration, [event keys](#events) and [keys of constraints](#keying-a-constraint). |
| `Event` | Something a clip tells the game at a time in it, with a name, default values and an optional sound. |
| `sample(clip, time, &pose)` | Writes the joints a clip animates into a pose at a time. Joints the clip does not animate are left as they were. Times before the first key hold the first key; times after the last hold the last. A time that is not finite reads as the first key. |
| `Pose` | Every joint's local translation, rotation and scale, in skeleton order, and the values its [constraints](#constraints) solve with. |
| `rest(skeleton)` | The skeleton's rest pose. Sample a clip over this. |
| `blend(from, to, weight)` | Mixes two poses: lerps translations and scales, slerps rotations. Weight 0 is `from`, 1 is `to`. |
| `blend(from, to, mask, weight)` | Mixes two poses joint by joint, each joint by the weight times its weight in the mask. |
| `difference(pose, reference)` | The change from a reference pose to a pose, held as a pose. |
| `add(base, change, weight)` | Adds a weighted change on top of a base. A masked form weighs each joint as the masked blend does. |
| `palette(skeleton, pose, &out)` | The matrices a vertex is skinned by: each joint made global, then multiplied by its inverse bind. A skeleton in its bind pose gives identity matrices. `out` is resized, so it can be reused across frames. |
| `Solved` | Where a skeleton's [constraints](#constraints) put its joints, each relative to its parent and in the skeleton's space. |
| `solve(skeleton, pose, &solved)` | Poses the joints by the skeleton's constraints, over the pose its clips gave. |
| `Springs` | One figure's [springs](#springing-a-joint), kept from each step to the next. |
| `step(skeleton, pose, motion, &springs, &solved)` | Moves a figure's springs on by a step, and poses the joints with them. |
| `solve(skeleton, pose, springs, &solved)` | Poses the joints with a figure's springs as they stand, to draw them. |
| `palette(skeleton, solved, &out)` | The matrices a vertex is skinned by, from a solved pose. |
| `Mixer` | Plays several clips on one figure at once, on layers, with fades and queues. |
| `Fades` | How long a mixer takes to change clips: a default, and a time for each pair that has its own. |
| `sample(mixer, clips, &pose)` | Writes the pose a mixer's layers make over a pose. |
| `interpolate(from, to, alpha)` | A mixer part way between two steps, to sample from when drawing. |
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

### Mixer

A `Mixer` ([api/animation/Mixer.h](../../api/animation/Mixer.h)) plays clips on a stack of layers,
applied from lowest to highest. Each layer plays one clip at a time. A clip is an index into the
clips of a model or [a rig](#a-rig-through-a-mixer), and the mixer holds only where each stands, so
many figures play one set of clips.
The mixer is a value, reads no file and draws nothing. Which clip plays, and when, is the game's
decision.

```cpp
animation::Mixer mixer(fades);
mixer.play(0, { .clip = walk, .end = clips[walk].duration, .loops = true });
mixer.play(1, { .clip = wave, .end = clips[wave].duration, .mask = arm });
...
mixer.step(step, clips);                        // in simulate()
...
animation::Pose pose = animation::rest(skeleton);
animation::sample(mixer, clips, &pose);         // when drawing
```

**Entries.** `Mixer::Start` says what to play and how:

| Field | Meaning |
|---|---|
| `clip` | The clip's index, or `Mixer::none` for an empty entry, which moves nothing. |
| `begin`, `end` | The part of the clip that plays, in seconds into it. `end` is usually the clip's duration. A part shorter than a millisecond is a still pose. |
| `loops` | Whether the clip starts again at its end, or holds its last pose. |
| `weight` | How much of the clip shows over the layers below, from 0 to 1. |
| `speed` | Seconds of the clip played in a second. One below 0 or not finite is 0. |
| `adds` | Whether the clip is added to the layers below. What is added is its change from its own pose at `begin`. |
| `mask` | The joints the clip moves, as [a mask](#masks-and-additive-poses), or null for every joint it keys. |
| `fade` | The seconds its fade in takes. Without one, the mixer's `Fades` give it. |
| `easing` | The fade's `Curve`, or null for the easing of the mixer's `Fades`. |
| `eventThreshold` | How far the clip still reports its [events](#events) while it is faded from, from 0 for never to 1 for until it ends. |
| `attachmentThreshold` | How far a rig's clip keeps its attachments and their sequences while it is faded from, on the same scale. |
| `drawOrderThreshold` | How far a rig's clip keeps its draw order while it is faded from, on the same scale. |
| `restart` | Whether `play()` starts the clip again when the layer is already playing it. |

- **`play(layer, start)`** starts a clip now and drops what was queued on the layer. Playing the
  clip the layer is already playing changes nothing, unless `restart` is set, so a game can call it
  every step. The call then keeps what is queued and ignores the other fields of `start`. A clip
  that holds its last pose is still playing.
- **`queue(layer, start, delay)`** starts a clip after the last one on the layer reaches its end,
  and then `delay` seconds. A looping clip is at its end when the loop it is then on finishes. A
  clip that already holds its last pose, an empty entry and a layer that plays nothing are at their
  end already, so the delay counts from the next step.
- **`weight(layer, value)`** and **`speed(layer, value)`** change the entry a layer is playing. A
  blend driven by a value, such as walk to run by speed, is two layers whose weights the game sets.
- Both `play()` and `queue()` return the entry's id, which its notices carry.

**Layers.** A layer changes only the joints its clip keys and its mask allows. Every other joint
shows the layers below, and the lowest layer plays over the pose `sample()` is given. While a layer
fades, each of its entries is first applied to the layers below by its own weight and mask. The
results are then blended from the oldest entry to the newest, each by its share of its fade.

**Fades.** A fade's length is the entry's own, else the time `Fades` holds for that pair of clips,
else the default of `Fades`. A length of 0 is a cut, and a mixer with no `Fades` cuts. A pair is
ordered, so a change and the change back have their own times. The easing curve gives the share of
the fade that is done by the part of its time that has passed. Both run from 0 to 1, so the curve is
keyed 0 at frame 0 and 1 at frame 1. A fade with no curve is a straight line.

```cpp
auto fades = boost::make_shared<animation::Fades>(0.2F);       // the default, in seconds
fades->set({ .from = walk, .to = run }, 0.4F);                 // one pair's own time
fades->set({ .from = animation::Mixer::none, .to = walk }, 0.1F);  // from an empty entry
```

Many mixers can share one `Fades`.

- **An empty entry** fades a layer out to the layers below, or to the rest pose on the lowest layer.
  A clip played after it fades in from there. The first entry on a layer has nothing to fade from
  and starts at full weight, so play an empty entry first to fade it in.
- **A clip started during a fade** joins a chain, and the pose does not jump. An entry leaves the
  chain once any entry above it has faded in, since that one covers it. A layer interrupted again
  and again therefore holds only the fades still running. An entry replaced before its fade had
  begun shows nothing yet and leaves at once.

**Stepping.** `step(seconds, clips)` moves every layer on, and reads the clips for their event keys
alone. Without the clips it reports no events. A clip's end, a fade's end and a queued clip's
start each happen at their own time within the step, so a long step gives what several short ones
do. A step that is not finite or not above 0 moves nothing.

**Drawing between steps.** `interpolate(from, to, alpha)` takes the mixer before a step and after
it, and gives one to sample part way between. It has no queue, fades or notices, so it is never
stepped.

- Each entry's time, weight and fade are drawn part way. A looping entry's time runs forwards
  through the end of its loop.
- An entry that started during the step is drawn from its begin, its fade starting from nothing.
- An entry that ended during the step stands still until the fade that covered it has finished, so
  the pose does not jump at the end of a fade.
- A cut shows the new entry for the whole of the step.

**Notices.** `notices()` lists what happened in the last step, by time and then by layer. Each holds
its kind, its layer, the entry's id and clip, and the seconds into the step. A `Fired` one also
holds the key's place in the clip and the event it names, and a `Reset` one the key's place. What
`play()` did since the step before is listed at the start of the next one. The next step replaces
the list, so a game reads it after each step.

| Kind | When |
|---|---|
| `Started` | The entry began to play. |
| `Interrupted` | Another entry started after it on its layer, from `play()` or the queue. |
| `Ended` | It stopped playing, as an entry above it on its layer had faded in, or it was replaced before its own fade had begun. |
| `Completed` | It reached its end. A looping entry lists one for each loop, up to 1024 in a step, and an entry being faded from still lists them. A still pose lists one, on its first step, and an empty entry lists none. |
| `Fired` | It passed an event key, as [Events](#events) describes. |
| `Reset` | It passed a key that puts [springs](#springing-a-joint) at rest. |

Background: [ADR-0316](../adr/scene/0316-animation-a-mixer-plays-clips-on-a-stack-of-layers.md)

### Events

A clip keys events, such as a footstep, a sound or a hit, and a mixer reports the ones a step
passes. An `Event` ([api/animation/Event.h](../../api/animation/Event.h)) is defined once by a model
or a rig, which holds its own in `Model::events()` or `Rig::events`. Each has a name no other event
there has, and defaults for an integer, a number and a text value. An audio event also has the path
of a sound, and its defaults hold the sound's volume, 1 for unchanged, and its balance, from -1 on
the left to 1 on the right.

A clip's `events` are `Event::Key`s in the order of their times. A key has a time in seconds into
the clip, the index of its event, and any value it overrides. `Event::at(key)` gives what the
event carries there: the key's values, and the event's defaults for those it leaves out.

```cpp
mixer.step(step, clips);
for (const animation::Mixer::Notice& notice : mixer.notices()) {
    if (notice.kind == animation::Mixer::Notice::Kind::Fired) {
        const animation::Event& event = events[notice.event];
        const animation::Event::Values values = event.at(clips[notice.clip].events[notice.key]);
        ...
    }
}
```

- **Which keys.** An entry passes the keys in the part of its clip that plays, both ends included.
  Every layer reports, whatever its weight.
- **Once.** A step that ends on a key reports it, and the next one does not. A key where the entry
  begins is reported by its first step.
- **Loops.** A looping entry reports a key on every loop, up to 1024 loops in a step. Where a loop
  begins again, the key at its end is listed first, then `Completed`, then the key at its begin. A
  loop that another entry replaces at that moment leaves out the key at its begin.
- **Fades.** The clip a layer is playing reports every key, however little of its fade has passed. A
  clip being faded from reports a key only while the fade is below the entry's `eventThreshold`, at
  the key's own moment. The fade is read after its easing. In a chain, it is the fade above the
  entry that has gone furthest. The threshold is 0 unless the entry sets it, so an outgoing clip
  reports nothing.
- **Sounds.** The mixer plays none. The game hands an audio event to `api/audio`.
- **Checking.** `Event::validate(events)` returns the reason events cannot be defined together: one
  has no name or another's name, or a number that is not finite. `Event::validate(keys, events)`
  returns the reason keys cannot go in a clip: one names no event, its time is negative or falls, or
  a number is not finite.
- **In a file.** The glTF loaders read a model's and a rig's events and their keys from the engine's
  extension, as [Models.md](Models.md#events-in-gltf) describes.

Background: [ADR-0317](../adr/scene/0317-animation-clips-key-named-events-with-default-values.md)

### Constraints

A constraint poses joints after the clips have, such as a foot held on a target. A `Skeleton` and a
[`Rig`](#cut-out-rigs) each list theirs in `constraints`. Each is a `constraint::Solver`
([api/animation/constraint/](../../api/animation/constraint/)), or a `rig::constraint::Solver` for a
rig. Many figures share them, so a solver holds no state of a figure. Only a
[physics constraint](#springing-a-joint) needs any, which each figure holds in its own `Springs`.

```cpp
animation::Pose pose = animation::rest(skeleton);
animation::sample(mixer, clips, &pose);             // where the clips put the joints
animation::solve(skeleton, pose, &solved);          // where the constraints put them
animation::palette(skeleton, solved, &matrices);
```

These are the kinds the library holds. Each has a class of the same name in
`v3d::animation::constraint` for a skeleton and in `v3d::animation::rig::constraint` for a rig. A
game can [add its own](#writing-a-solver).

| Kind | What it does |
|---|---|
| [`Ik`](#inverse-kinematics) | Points one joint at a target, or bends two so that the end of the second reaches it. |
| [`ChainIk`](#a-chain-of-three-joints-or-more) | Bends three joints or more so that the end of the last reaches a target. |
| [`Transform`](#following-a-joint) | Makes joints follow a target joint's place, turn and scale. |
| [`Mapping`](#driving-one-property-with-another) | Drives one property of a joint from a property of another. |
| [`Path`](#laying-joints-along-a-path) | Lays joints along a curve. |
| [`Physics`](#springing-a-joint) | Lets a joint swing, spring back and fall. |
| [`Slider`](#sliding-through-a-clip) | Poses the figure with one frame of a clip. |

- **The order.** Constraints solve in the order they are listed. Each reads what those before it
  left, and mixes over it by its own weight. Of two that pose one joint, the later mixes over the
  earlier.
- **The solved pose.** `solve()` reads the skeleton and the pose and changes neither. It writes a
  `Solved`, which holds each joint relative to its parent in `local()` and in the skeleton's space
  in `world()`. The same pose always gives the same result, so solving can run in `simulate()` and
  again when drawing. A game can change a constraint's values, or move its target joint, in the
  pose before it solves.
- **What does not solve.** A constraint that is off, has a weight of 0, or names a joint the
  skeleton lacks changes nothing. A skeleton with no constraint gives the palette its pose gives.
- **A rig.** `rig::solve(rig, pose, skin, &solved)` takes the skin that is shown. A skin lists the
  constraints it owns in `Skin::constraints`. A constraint some skin owns does not solve while a
  skin that does not own it is shown.
- **A rig's solved pose** also holds what each slot shows, the draw order and the constraints'
  values, since a [slider](#sliding-through-a-clip) can change them. `pose()` gives them as they
  stand. `parts()` and `outline()` each have a form that takes a `rig::Solved` in place of the pose,
  so a figure with constraints is drawn from its solved pose alone.

#### A constraint's values

A `constraint::Constraint` holds a name, the joints the constraint reads, the joints it writes, and
its numbers and switches as they are set up. `reads` names a joint such as a target, and leaves out
the joints in `writes`. The first number is the weight, from 0 to 1. The first switch is whether the
constraint is on. What the others mean depends on the kind of constraint.

A pose holds a `constraint::Values` for each constraint, in the same order, and `rest()` fills them
from the setup. `weight()` holds the weight between 0 and 1, and gives 0 for one that is not finite.
A constraint solves with its setup when the pose has no values for it, or values of another length.

A glTF file can hold every kind of constraint but `ChainIk`, with its keys and resets. It does not
hold the `side` of an `Ik`.
[Models.md](Models.md#constraints-in-gltf) lists the fields.

#### Keying a constraint

A clip's `constraints` hold a `constraint::Keys`, which keys any number or switch of a constraint
by its index. A clip cannot key the joints a constraint names. A number's keys are step, linear or
cubic spline, and a switch holds each key until the next. Keys that are malformed, or name a
constraint, a number or a switch that is not there, are skipped.

- **Numbers mix** as a joint's translation does, in `blend()`, `difference()` and `add()` and
  through a [mixer](#mixer). An angle is mixed as the number it is, not the short way round.
- **Switches do not.** `blend()` takes each from `from` at a weight up to one half and from `to`
  above it. `add()` keeps the base's. On each layer of a mixer the newest entry gives the switches
  its clip keys, from the moment it starts and at any weight above 0. The rest show the layers
  below.
- **A mask** weighs a constraint as it weighs the first joint the constraint writes. A switch
  changes where that weight is above 0.
- Poses with different numbers of constraints keep the first's values.

#### Checking the order

`constraint::Order` reads the constraints of a skeleton or a rig. Nothing calls it while a figure
plays. It is for an editor, or for whatever writes a file.

- **What counts as reading.** A constraint reads what another writes when that one poses a joint in
  its `reads`, a joint above one of those, or a joint above one it poses itself. Two constraints
  that pose one joint have no order between them, unless one also has a joint in its `reads` that
  the other moves.
- **`late()`** lists each constraint that reads what one listed after it writes, with the joint.
- **`suggested()`** gives an order with every writer before its readers. Constraints with no order
  between them stay as listed. A loop has no right order, so its first listed constraint goes first,
  and `late()` always reports at least one of a loop.
- **Joints alone count.** A rig's slider that shows a path, or keys another constraint's values, is
  not seen as writing what that constraint reads. The author lists it first.

#### Inverse kinematics

Inverse kinematics (IK) turns joints so that the end of the last one, its tip, reaches a target
joint. `constraint::Ik` ([Ik.h](../../api/animation/constraint/Ik.h)) solves it on a skeleton, and
`rig::constraint::Ik` ([Ik.h](../../api/animation/rig/constraint/Ik.h)) on a rig.

```cpp
skeleton.constraints.push_back(boost::make_shared<constraint::Ik>(constraint::Ik::Settings{
    .name = "left leg", .first = thigh, .second = shin, .target = heel, .pole = knee, .tip = glm::vec3(0.0F, 0.4F, 0.0F) }));
```

- **The chain.** With only `first` set, that joint turns to point its tip at the target. With
  `second` set, both joints bend to put the tip of the second on the target. `second` stands below
  `first`. The target and the pole are not below either.
- **The tip.** A skeleton's `tip` is a point in the last joint's own space. A rig's `length` is a
  distance along the last joint's x axis, usually the joint's `length`.
- **Out of reach.** A chain of two is straight towards a target that is too far. It folds back on
  itself when the target is nearer than the difference of its joints' lengths.
- **The turn.** Joints turn in the skeleton's or the rig's space and keep their shape, so the tip
  reaches the target under an uneven scale too. The weight is the share of each joint's turn that
  is made, and of a single joint's change in length.
- **What does not solve.** A chain of two where either joint has no length is left alone. A single
  joint with no length still turns on a rig, and is left alone on a skeleton.
- **Aiming with an up direction.** A single joint on a skeleton makes the shortest turn to its
  target, which leaves its roll to chance. Give it a `pole` joint and a `side`, a direction in its
  own space, and the side turns to face the pole as the joint aims. A camera's side is its top, and
  its pole stands above it. A pole alone is not used. Neither is a side that runs along the joint's
  length, nor a pole in line with the target.

A clip can key these values, and `Ik` names the index of each:

| Value | Kind | What it does |
|---|---|---|
| `SOFTNESS` | number | How soon a chain of two slows as it straightens, as a fraction of its full reach from 0 to 1. Default 0. |
| `BEND` | switch | Which way a chain of two bends. Default on. |
| `COMPRESS` | switch | Lets a single joint shrink along its length to a target nearer than its tip. Default off. |
| `STRETCH` | switch | Lets a single joint grow along its length to a target past its tip. Default off. |
| `UNIFORM` | switch | Scales a single joint's width by the same factor as its length. Default off. |

- **Softness.** Without it, a chain snaps straight as its target passes the full reach. With a
  softness of 0.1, the tip begins to fall behind the target at 0.9 of the reach, and the chain is
  straight when the target is at 1.1. In between, the tip stops short of the target. At the full
  reach it is short by a quarter of the softness.
- **The bend on a rig.** The second joint turns counter-clockwise from the first when `BEND` is on,
  and clockwise when it is off. The two swap when the joint the chain stands on is mirrored, so a
  figure that is turned over bends as its mirror image.
- **The bend on a skeleton.** With a `pole` joint, the chain bends towards the pole when `BEND` is
  on and away from it when it is off. Without one, the chain bends in the plane it stands in before
  it solves, the way it is bent already when `BEND` is on. A pole in line with the target gives no
  direction, and is not used.
- **A straight chain** on a skeleton has no plane of its own. Without a pole it bends about a
  direction taken from the first joint's axes, which turns with the joint but can be any way round.
  Give a chain that can stand straight a pole, or bend it a little in its clips.

#### A chain of three joints or more

`constraint::ChainIk` ([ChainIk.h](../../api/animation/constraint/ChainIk.h)) bends a longer chain
on a skeleton, such as a tail, a spine or a cat's hind leg, and `rig::constraint::ChainIk`
([ChainIk.h](../../api/animation/rig/constraint/ChainIk.h)) on a rig. Use `Ik` for one joint or two,
which it solves exactly.

```cpp
skeleton.constraints.push_back(boost::make_shared<constraint::ChainIk>(constraint::ChainIk::Settings{
    .name = "tail", .joints = { root, middle, end }, .target = lure, .pole = above, .tip = glm::vec3(0.0F, 0.2F, 0.0F) }));
```

- **The chain.** `joints` lists the joints from the chain's start, each below the one before it. The
  target and the pole are below none of them. The tip, the weight and `SOFTNESS` are as `Ik` has
  them, and a clip keys the two numbers by the same indices.
- **How it solves.** The whole chain first turns about its start to point its tip at the target. It
  then bends or straightens on that line by FABRIK. This moves the joints' places along the chain
  from the tip and back from the start, keeping each length. It makes at most 32 passes.
- **How near it comes.** The tip of a target in reach is within a hundred-thousandth of the chain's
  reach from it, near the full reach too.
- **One pose gives one result.** Nothing is kept from the last solve, so a figure can be solved at
  any time in any order. A chain whose tip is on its target already stays as it is.
- **Out of reach.** The chain is straight towards a target that is too far. A chain with one joint
  longer than all the others together folds back on itself when the target is too near.
- **The full reach.** Without softness, the last of the bend straightens quickly as the target
  reaches the full reach. A softness slows it, as it does for two joints.
- **The twist.** Each joint after the first bends without turning about its own length, so it keeps
  the twist its clips gave it. The first joint turns with the whole chain.
- **The bend on a skeleton.** The chain keeps the shape it has, opened or closed. With a pole, the
  side that most of the chain bends to turns to face the pole. Without one, the bend turns with the
  chain the shortest way. A straight chain bends towards its pole, or without one to the side that
  its first joint's x axis faces. When x runs along the chain, it is the y axis.
- **The bend on a rig.** The chain bends the way it is bent already. A straight one turns its later
  joints counter-clockwise, and clockwise when the joint the chain stands on is mirrored.
- **What does not solve.** A joint with no length is passed over, and turns with the one before it.
  A chain with no length at all is left alone.

Background: [ADR-0362](../adr/scene/0362-animation-chains-of-three-joints-or-more-solve-by-fabrik.md)

#### Following a joint

A transform constraint makes joints follow a target joint, such as a sword that takes a hand's
place. `constraint::Transform` ([Transform.h](../../api/animation/constraint/Transform.h)) solves
it on a skeleton, and `rig::constraint::Transform`
([Transform.h](../../api/animation/rig/constraint/Transform.h)) on a rig.

```cpp
skeleton.constraints.push_back(boost::make_shared<constraint::Transform>(constraint::Transform::Settings{
    .name = "sword in hand", .joints = { sword }, .target = hand, .scale = glm::vec3(0.0F) }));
```

- **The joints.** Every joint in `joints` follows the target as it stood before the first of them
  was posed. They are posed in the order listed. The target stands below none of them.
- **The space.** `from` says whether the target's place is read in the skeleton's or the rig's
  space, `Space::World`, or relative to its parent, `Space::Local`. `to` says the same of the place
  each joint is given. Both are the world by default.
- **The weights.** Translation, rotation, scale and, on a rig, shear each have a weight, and the
  constraint's own weight multiplies them all. Translation has one for each axis of the space in
  `to`, and scale one for each of the joint's own axes. A channel with a weight of 0 stays as it
  was.
- **The offset** moves, turns and scales what the joints follow, along the target's own axes. A
  joint that follows at full weight stands as a child of the target would, and keeps its place
  beside the target as the target moves, turns or is mirrored. An uneven scale of the target scales
  the joint along its own axes, where it would shear a child that is turned.
- **Matching.** Without `ADD`, each joint goes from its own place to the target's by the weights.
  It turns the short way round.
- **Adding.** With `ADD`, the target's change since `rest` is added to each joint: how far it moved
  and turned, and the factor it grew by. Fill `rest` with `Transform::placeOf(solved, target,
  from)`, where `solved` is the skeleton solved at its rest pose, before it has the constraint. In
  the world, the target's change includes any movement of the whole figure's root. Use
  `Space::Local` for a figure whose clips move it.
- **Shear.** A skeleton's joints have no shear to follow. Posed in the world, a joint keeps the
  shear it stands with. Posed relative to its parent, it has none. On a rig in the world, a joint's
  shear is that of its y axis.

A clip can key these values, and `Transform` names the index of each. A value of several numbers is
in consecutive places, and the name gives the first.

| Value | Kind | On a skeleton | On a rig |
|---|---|---|---|
| `TRANSLATION` | numbers | the weights on x, y and z | the weights on x and y |
| `ROTATION` | number | the weight | the weight |
| `SCALE` | numbers | the weights on x, y and z | the weights on x and y |
| `SHEAR` | number | none | the weight |
| `OFFSET_TRANSLATION` | numbers | x, y and z | x and y |
| `OFFSET_ROTATION` | numbers | a quaternion's x, y, z and w | an angle in radians |
| `OFFSET_SCALE` | numbers | the factors on x, y and z | the factors on x and y |
| `OFFSET_SHEAR` | numbers | none | the shear of x and y in radians |
| `ADD` | switch | adds the target's change | adds the target's change |

Weights are held between 0 and 1 and default to 1. A clip mixes a quaternion's four numbers
separately, and the solver makes them unit length.

#### Driving one property with another

A mapping drives one property of a joint from one property of another, such as a wheel's turn from
how far its axle has moved. `constraint::Mapping`
([Mapping.h](../../api/animation/constraint/Mapping.h)) solves it on a skeleton, and
`rig::constraint::Mapping` ([Mapping.h](../../api/animation/rig/constraint/Mapping.h)) on a rig.

```cpp
using Property = rig::constraint::Mapping::Property;
figure.constraints.push_back(boost::make_shared<rig::constraint::Mapping>(rig::constraint::Mapping::Settings{
    .name = "roll", .source = axle, .from = Property::TranslationX, .joint = wheel, .to = Property::Rotation,
    .inputEnd = circumference, .outputEnd = -glm::two_pi<float>(), .add = true, .clamp = false }));
```

- **The properties** are a translation, rotation or scale on one axis, and on a rig the rotation
  and the shear of the y axis. The source's is `from` and the joint's is `to`. Each is relative to
  the joint's parent, unless `sourceSpace` or `jointSpace` is `Space::World`.
- **The ranges.** The source's range, from `INPUT_START` to `INPUT_END`, is taken onto the joint's,
  from `OUTPUT_START` to `OUTPUT_END`. Either can run downwards. A source's range of no width gives
  the output's start.
- **The limit.** With `CLAMP`, a source outside its range leaves the joint at the nearer end of its
  own. Without it, the joint goes on past the end at the same rate.
- **Matching and adding.** The result replaces the joint's property, by the weight. With `ADD` it
  is added to the property instead, and multiplies a scale. A replaced rotation turns the short way
  round. An added one turns by the whole result, so use it for a wheel that turns many times.
- **A skeleton's rotations** are about one of the joint's own axes. They leave out any turn about
  the other two. They are measured from `sourceRest` and `jointRest`, usually each joint's rest
  rotation.
- **Whole turns.** A rig's rotation relative to its parent counts whole turns. Any other rotation
  is read as the angle nearest the middle of the source's range, so a range can run past half a
  circle.
- **What does not solve.** A range that is not finite changes nothing.

A clip can key these values, and `Mapping` names the index of each:

| Value | Kind | Default |
|---|---|---|
| `INPUT_START`, `INPUT_END` | numbers | 0 and 1 |
| `OUTPUT_START`, `OUTPUT_END` | numbers | 0 and 1 |
| `ADD` | switch | off |
| `CLAMP` | switch | on |

#### Laying joints along a path

A path constraint lays joints along a curve, such as a tail along a bend or a train on its track.
`constraint::Path` ([Path.h](../../api/animation/constraint/Path.h)) solves it on a skeleton, and
`rig::constraint::Path` ([Path.h](../../api/animation/rig/constraint/Path.h)) on a rig.

```cpp
using constraint::Layout;
figure.constraints.push_back(boost::make_shared<rig::constraint::Path>(figure, rig::constraint::Path::Settings{
    .name = "tail", .joints = { root, middle, tip }, .slot = bend, .layout = { .turn = Layout::Turn::Chain } }));
```

- **The curve on a skeleton** is a [`curve::Curve`](Curves.md) in the space of the joint `target`,
  and moves, turns and scales with it. The target stands below none of the joints.
  `Path::through()` makes one from Bezier points, each a handle, a point and a handle.
- **The path on a rig** is the `attachment::Path` that `slot` shows. It moves with the slot's joint,
  or bends with the joints that weight it. Without a path in the slot, or while the skin leaves out
  the slot's joint, the constraint changes nothing. The constraint is made with the rig, and lists
  every joint that moves a path the slot can show as one it reads. Make it again after changing
  those.
- **The position** says where the first joint stands. It is a fraction of the curve's length, or a
  length in the skeleton's or the rig's space, as `layout.position` says.
- **Past the ends.** A closed curve goes round again. An open one goes on in a straight line.
- **Along the tangent.** With `Turn::Tangent`, each joint stands the spacing past the one before it,
  and turns the way the curve runs there. The spacing is a length, or a fraction of the curve's, as
  `layout.spacing` says.
- **As a chain.** With `Turn::Chain`, every joint keeps its length. Each starts where the one before
  it ends, and turns so that its own end is on the curve too. The spacing is then a gap between
  them, and is usually 0. A rig joint's length is its `length`. A skeleton joint's is the distance
  to the next joint listed, and the last turns the way the curve runs.
- **The turn.** A rig's joint turns its x axis along the path, and then by `OFFSET`. The offset
  turns the other way when the slot's joint is mirrored. A skeleton's joint turns its `axis` along
  the curve, by default its y axis. It turns the shortest way, so it keeps its roll, and a row of
  joints does not twist.
- **The weights.** Translation has a weight for each axis of the skeleton's or the rig's space, and
  rotation has one. The constraint's own weight multiplies them. Each joint is mixed from where it
  stood before the first of them moved.
- **Constant speed.** Distances are true ones along the curve as it stands. A rig's path whose
  `constantSpeed` is false is measured by its own `lengths` instead, and a point moves evenly by
  each curve's parameter. Joints then bunch up where a curve's handles are short.
- **What does not solve.** A curve that has no length, or that cannot be evaluated, changes nothing.

List a joint after any joint above it. A clip can key these values, and `Path` names the index of
each. Weights are held between 0 and 1 and default to 1.

| Value | Kind | On a skeleton | On a rig |
|---|---|---|---|
| `POSITION` | number | where the first joint stands, default 0 | the same |
| `SPACING` | number | how far apart the joints stand, default 0 | the same |
| `TRANSLATION` | numbers | the weights on x, y and z | the weights on x and y |
| `ROTATION` | number | the weight | the weight |
| `OFFSET` | number | none | the angle added to each joint, in radians |

#### Springing a joint

A physics constraint springs a joint towards where its clips and the constraints before put it.
Hair, a tail or a cape then swings as its figure moves, falls under gravity and is blown by the
wind.
`constraint::Physics` ([Physics.h](../../api/animation/constraint/Physics.h)) solves it on a
skeleton, and `rig::constraint::Physics`
([Physics.h](../../api/animation/rig/constraint/Physics.h)) on a rig. A chain has one constraint for
each joint, each listed after the one above it.

```cpp
skeleton.constraints.push_back(boost::make_shared<constraint::Physics>(constraint::Physics::Settings{
    .name = "tail", .joint = tail, .tip = glm::vec3(0.0F, 0.3F, 0.0F), .tuning = { .strength = 60.0F, .gravity = 9.8F } }));
...
mixer.step(step, clips);                                          // in simulate()
springs.reset(mixer, clips);                                      // the resets its clips key
animation::Pose pose = animation::rest(skeleton);
animation::sample(mixer, clips, &pose);
animation::step(skeleton, pose, { .seconds = step, .place = transform.matrix() }, &springs, &solved);
...
const animation::Springs drawn = interpolate(before, springs, alpha);   // when drawing
animation::solve(skeleton, drawnPose, drawn, &solved);
```

- **On an entity**, `ecs::component::Mixer` and `ecs::component::Figure` hold the springs and step
  them, as [ECS.md](ECS.md#constraints-on-an-entity) describes.
- **The figure's state.** The settings are shared by every figure. How far each joint is from its
  place, and how fast it moves, are in the figure's `Springs`
  ([Springs.h](../../api/animation/Springs.h)). It is a value, and a copy swings on apart.
- **Stepping.** `animation::step()` and `rig::step()` move the springs on once and solve every
  constraint. Call one in each `simulate()`, with the pose at the end of the step. A spring is
  solved exactly over the step, so it is stable at any strength, and the same steps give the same
  pose on every run.
- **Drawing.** `solve()` with springs only reads them. Keep the springs from before the step, and
  solve the drawn pose with `interpolate(from, to, alpha)`. `solve()` without springs leaves a
  physics constraint's joint where it was.
- **What moves a spring.** A joint's end stays behind as the joint moves or turns, whether its clips
  or the figure's transform moved it. `Motion::place` takes the figure's space to the world at the
  end of the step.
- **The channels.** Translation springs the joint's origin, rotation turns the joint, and scale
  stretches it along its length. On a rig, shear turns the x axis alone, by the same spring as the
  rotation, and the two weights add. Each has a weight. Only the rotation's is above 0 by default.
- **The end of the joint** is a skeleton constraint's `tip`, a point in the joint's space. On a rig
  it is the joint's `length` along its x axis. A longer joint turns less for the same movement or
  push. The rotation of a rig's joint of no length feels only the joint's own turns, and its scale
  feels nothing. A skeleton's with its tip on its origin neither turns nor stretches. The
  translation springs whatever the length.
- **A skeleton's joint** swings in any direction and never spins about its own length.
- **Wind and gravity.** `Motion::wind` and `Motion::gravity` are directions in the world, whose
  lengths multiply each constraint's `WIND` and `GRAVITY`. By default the wind blows along x and
  things fall along -y. A game whose y runs down gives its own gravity, and one with gusts changes
  the wind in each step. Both are held for the step.
- **The units** of a movement, a limit, the wind and gravity are the skeleton's or the rig's own,
  whatever size the figure is placed at.

**When a figure jumps**, the game says so, before the next step. Without it the springs swing as if
the figure had crossed the distance, at most at the limit.

- `springs.reset()` puts every spring at rest, and `reset(index)` one constraint's. The joint
  stands where the clips put it, with no velocity. The next step only notes where it stands. It is
  drawn as a cut.
- `springs.carry()` forgets how the figure's transform changes before the next step, and keeps the
  swing. What the clips do in that step is still felt.
- **A clip can key a reset.** `constraint::Keys::resets` holds the time of each, and the constraint
  it is for or none for every one. A mixer lists it as a `Reset` notice when a step passes it, by
  the same rules as an [event key](#events), the `eventThreshold` included.
  `springs.reset(mixer, clips)` follows the notices.
- A figure's first step starts at rest. A constraint that has just been turned on, or that the rig's
  skin has just brought back, starts at rest too. At a weight of 0 a spring keeps stepping, unseen.

A clip can key these values, and `Physics` names the index of each. `Settings::tuning` holds the
first seven.

| Value | Kind | What it does | Default |
|---|---|---|---|
| `INERTIA` | number | How much of the joint's movement is felt, from 0 to 1. At 0 only wind and gravity move it. | 1 |
| `STRENGTH` | number | The pull back to its place, for each unit or radian away. | 100 |
| `DAMPING` | number | The pull against its speed, for each unit or radian a second. It settles soonest near twice the square root of the strength times the mass. Above that it creeps back. | 10 |
| `MASS` | number | Divides the strength, the damping and the wind, but not gravity. At least 0.0001. | 1 |
| `WIND` | number | The push along the wind. | 0 |
| `GRAVITY` | number | The speed gained in a second along gravity. | 0 |
| `LIMIT` | number | The fastest movement that is felt, in units a second. | 100, or 5000 on a rig |
| `TRANSLATION` | numbers | The weights on x, y and z of the skeleton's space, or on x and y of the rig's. | 0 |
| `ROTATION` | number | The weight. | 1 |
| `SCALE` | number | The weight along the joint's length. | 0 |
| `SHEAR` | number | The weight, on a rig alone. | 0 |

Background: [ADR-0319](../adr/scene/0319-animation-physics-springs-advance-once-per-engine-step.md)

#### Sliding through a clip

A slider poses a figure with one frame of a clip, such as a hand that closes as one number changes,
or a head that turns through its clip as a joint turns. `constraint::Slider`
([Slider.h](../../api/animation/constraint/Slider.h)) solves it on a skeleton, and
`rig::constraint::Slider` ([Slider.h](../../api/animation/rig/constraint/Slider.h)) on a rig.

```cpp
using Property = rig::constraint::Mapping::Property;
figure.constraints.push_back(boost::make_shared<rig::constraint::Slider>(rig::constraint::Slider::Settings{
    .name = "look", .clip = turning, .source = rig::constraint::Slider::Source{ .joint = dial, .property = Property::Rotation },
    .inputStart = -1.0F, .inputEnd = 1.0F }));
```

- **The clip.** The slider shares the clip, and works out what it poses from it when it is
  made. Make the slider again after changing the clip. A slider with no clip poses nothing.
- **What it poses.** On a skeleton it poses the joints the clip keys, and only the parts of each
  that are keyed. The clip's keys of constraints do nothing. On a rig it poses everything the clip
  keys: joints, attachments, sequences, colours, deforms, the draw order and constraints' values.
  The clip's events and resets do nothing on either, as they belong to a clip that plays.
- **Constraints a rig's slider keys.** Only one listed after the slider solves with the values. One
  listed before it has solved already.
- **A keyed frame.** Without a `source`, the frame is the one at `TIME`, in seconds into the clip.
- **A frame from a joint.** With a `source`, `TIME` is not used. The source's property is read as
  [a mapping](#driving-one-property-with-another) reads one, in the space the source names. Its
  range, from `INPUT_START` to `INPUT_END`, is taken onto the times from `TIME_START` to `TIME_END`.
  The times can run backwards. A range of no width gives `TIME_START`.
- **Looping.** Without `LOOP`, a source outside its range gives the nearer end of the times, and a
  time outside the clip gives the clip's nearer end. With it, the source goes on past its range at
  the same rate, and the time wraps into the clip's duration. The end of the clip is then its start.
- **Matching.** Without `ADD`, each joint goes from where it stood to the frame by the weight. A
  rig's colours, deform weights and constraints' numbers do the same.
- **Adding.** With `ADD`, the frame's change since the clip's frame at `reference` is added to each
  joint, by the weight, as [`add()`](#masks-and-additive-poses) adds one. On a rig the change of
  each colour, deform weight and constraint's number is added too, and a colour is held between 0
  and 1.
  The reference is the clip's start by default. A clip whose rest is in its middle gives that time.
- **What cannot be mixed** on a rig is the frame's at any weight above 0, with `ADD` or without: an
  attachment, a sequence's image, the draw order, a constraint's switch and what a joint inherits.
- **Deform weights** mix from 0 on a mesh that the pose does not bend. A mesh that the frame does
  not bend keeps the pose's weights.
- **A mask** weighs a slider that poses no joint as it weighs joint 0.
- **What does not solve.** A time that is not finite changes nothing.

A clip can key these values, and `Slider` names the index of each:

| Value | Kind | Default |
|---|---|---|
| `TIME` | number | 0 |
| `INPUT_START`, `INPUT_END` | numbers | 0 and 1 |
| `TIME_START`, `TIME_END` | numbers | 0 and the clip's duration |
| `ADD` | switch | off |
| `LOOP` | switch | off |

#### Writing a solver

A kind of constraint derives from `constraint::Solver` and defines `solve(values, subject, &pose)`,
which moves joints with `Solved::place()`. It mixes by `values.weight()` itself, and poses only the
joints in its `writes`. A game can add a kind of its own this way. The subject is the figure: a
`constraint::Subject` ([Subject.h](../../api/animation/constraint/Subject.h)) holds the skeleton,
the pose the clips gave and the figure's spring for this constraint. A `rig::constraint::Subject`
([Subject.h](../../api/animation/rig/constraint/Subject.h)) holds the rig, the pose the clips gave,
the skin and the spring. What a slot shows now, and a constraint's values now, are in the
`rig::Solved`.

A kind that keeps state between steps also defines `advance()`, which writes the figure's `Spring`
([Spring.h](../../api/animation/Spring.h)). `step()` calls it before `solve()` at any weight, with
the step as the figure sees it: its seconds, how the world seems to have moved, and the wind and
gravity in the figure's space.

- `place(joint, local)` puts a joint relative to its parent, and `place(joint, world)` puts it in
  the skeleton's space. Either carries every joint below it. `above(joint)` is what the joint is
  relative to.
- A skeleton's joint placed with a shear keeps it in `world()`. `local()` has no shear, so it gives
  the nearest translation, rotation and scale.
- A rig's joint keeps what it inherits. The turn of its x axis becomes its angle, the nearest to the
  one it had, and a shear turns its y axis alone. A mirroring becomes a negative scale of y.
- A joint whose parent is scaled to nothing stands where it is placed, and keeps its local
  transform.
- On a rig, `show(slot, shown)` changes what a slot shows, `reorder(order)` changes the draw order,
  and `steer(constraint, values)` changes what a constraint listed later solves with.

Background: [ADR-0318](../adr/scene/0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md)

Background: [ADR-0328](../adr/scene/0328-animation-a-kind-of-constraint-is-a-class.md)

Background: [ADR-0330](../adr/scene/0330-animation-a-rigs-solved-pose-holds-everything-a-clip-poses.md)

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
  line through the keys either side, held to at most three times the slope of the flatter of the two
  lines from the key to them. It is flat at a peak, a trough, the first key and the last. A cubic
  between two automatic keys therefore never passes the value of either, and a key that all but
  holds its neighbour's value is all but flat.
- A key that is not automatic keeps the slopes it was given, and the curve can pass its value.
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
and draws nothing. `asset::media` reads a rig from glTF ([Models.md](Models.md#reading-a-rig)),
[`interchange`](Interchange.md#the-scene) reads one into a scene, and
`render::realtime::canvas::Figure` draws its parts in the world
([LinesAndWorldQuads.md](rendering/LinesAndWorldQuads.md#drawing-a-cut-out-figure)).

| Type or function | What it is |
|---|---|
| `Joint` | A translation, an angle, a 2D scale, a shear and what it inherits, relative to its parent. Angles are radians, counter-clockwise, with y up. A parent comes before its children. |
| `Slot` | A place in the draw order on one joint. It names the attachments it can show and shows one or none. It has a colour, an optional dark colour for a two-colour tint, and a blend mode of normal, additive, multiply or screen. |
| `Skin` | Maps each slot's names to attachments, and owns joints and constraints that exist only while it is shown. Skin 0 is the default. |
| `attachment::Region` | A rectangle of an image placed on the slot's joint by an offset, a turn, a scale and a size. |
| `attachment::Mesh` | Triangles with uvs, weighted to joints, with targets that deform keys weight. `targetNames` names the targets, or is empty. |
| `attachment::LinkedMesh` | Another mesh's shape with its own images and colour. It bends by its source's deform keys, or by its own. |
| `attachment::Clipping`, `BoundingBox`, `Point`, `Path` | A clipping polygon, a polygon for hit tests, a place and direction, and a path for constraints. None is drawn. |
| `Image` | A texture by name and the rectangle of uvs an attachment's 0 to 1 uvs map onto. A mesh's uvs need not reach the edges of the rectangle. |
| `Rig::lit` | Whether a scene's lights light the figure. It is false when nothing says. The library does not use it, and whoever draws the figure may. |
| `Clip` | Joint channels, tracks of inheritance, colour, attachment, deform, sequence and draw order, [event keys](#events) and [keys of constraints](#keying-a-constraint). |
| `rest(rig)` | The setup pose. Sample a clip over it. |
| `sample(rig, clip, time, &pose)` | Writes what the clip keys into the pose. |
| `blend(from, to, weight)` | Mixes two poses. |
| `sample(rig, mixer, clips, &pose)` | Writes the pose a [mixer's](#a-rig-through-a-mixer) layers make over a pose. |
| `world(rig, pose, &out)` | Each joint's 2D affine matrix in the rig's space, before any constraint. |
| `compose(local, parent)`, `localise(world, parent, &local)` | One joint's matrix from its parent's and its own place, by the rule `world()` follows, and the place that gives a matrix. |
| `solve(rig, pose, skin, &solved)` | Poses the figure by the rig's [constraints](#constraints). |
| `parts(rig, pose, skin, &out)` | What the figure draws, in draw order. A form takes the solved pose instead of the pose. |
| `PolygonClip` | Cuts triangles to a polygon, for whoever draws the parts of a clip. |
| `outline(rig, pose, skin, slot)` | Where a slot's bounding box, point or path stands. A form takes the solved pose instead of the pose. |

**Joints.** A joint inherits all of its parent's transform, or only the translation, or all but
the turn and any mirroring, or all but the scale, or all but the scale and any mirroring. A shear
turns the joint's x and y axes on their own, after its angle.

**Vertices.** A mesh's, clipping polygon's, bounding box's and path's points are in the rig's space
with every joint in its setup pose. A point with no influences, or whose weights are all 0, moves
with its slot's joint, in a mesh whose other points are weighted too. A weighted point moves by each
joint's change from its setup pose, times its weight. A region and a point stand in their joint's
space.

**Deforms.** A pose's slot holds the weights of each mesh that its clips bend, in
`Pose::Slot::deforms`, by the mesh's index in the rig's attachments. A clip can so bend every mesh a
slot shows, one for each skin say, and whichever the slot shows is drawn bent. A mesh that is not in
the list is not bent.

**Binds.** Weighted points can be bound to their joints in another pose than the setup, with
`Vertices::binds`. Each `Bind` holds a joint and a matrix from the space the points are in to that
joint's own at the bind, as a glTF inverse bind matrix is. A point is then moved by each joint's
matrix in the rig's space times its bind, by weight. A joint with no bind moves the points as one
bound at its setup pose. A deform's offsets are in the points' own space, and are added before the
joints move them. A mesh so bound has its modelled shape at the bind, and not at the setup pose.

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

**Blending.** `blend()` lerps translations, scales, colours and constraints' numbers, and turns
angles and shears the short way round. It lerps deform weights, from or to 0 for a mesh that one of
the poses does not bend. The attachments,
sequence images, draw order, inheritance and constraints' switches come from `from` at a weight up
to one half and from `to` above it.

#### A rig through a mixer

A [`Mixer`](#mixer) plays a rig's clips as it plays a skeleton's, with the same layers, fades,
queues and notices. A clip is then an index into the rig's clips. `step(seconds, clips)` takes
those clips for their event keys, and `interpolate()` draws between steps.
`sample(rig, mixer, clips, &pose)`, in
[api/animation/rig/Layers.h](../../api/animation/rig/Layers.h), writes the pose. An entity holds a
rig and its mixer in `ecs::component::Figure`, covered in [ECS.md](ECS.md#figure).

```cpp
mixer.play(0, { .clip = walk, .end = clips[walk].duration, .loops = true });
mixer.play(1, { .clip = fist });
...
mixer.step(step, clips);                        // in simulate()
...
animation::rig::Pose pose = animation::rig::rest(rig);
animation::rig::sample(rig, mixer, clips, &pose);   // when drawing
```

- **What mixes.** Joint transforms, slot colours, deform weights and constraints' numbers mix by
  each entry's weight and fade. Angles and shears turn the short way round.
- **What does not.** An attachment, a sequence's image, the draw order, a constraint's switch and
  what a joint inherits cannot be mixed. On each layer the newest entry gives those its clip keys,
  from the moment it starts and at any weight above 0. The rest show the layers below.
- **Thresholds.** An entry being faded from keeps its attachments and their sequences while the fade
  is below its `attachmentThreshold`, and its draw order while the fade is below its
  `drawOrderThreshold`. The fade is read after its easing. In a chain, it is the fade above the
  entry that has gone furthest, and the oldest entry that still holds is the one that shows. Both
  thresholds are 0 unless the entry sets them, so the clip fading in changes them at once. What a
  joint inherits and a constraint's switches have no threshold, and always change at once.
- **Deform weights** mix from 0 for an entry that bends a mesh nothing else does. Where a layer's
  entries bend different meshes of a slot, each mesh fades by the entries that bend it.
- **A mask** weighs a slot as it weighs the joint the slot stands on, and a constraint as the first
  joint it writes. An attachment, a sequence, a switch and what a joint inherits change where that
  weight is above 0. The draw order belongs to the whole figure, so a mask does not hold it back.
- **An additive entry** adds each joint's movement and turn, the factor its scale grew by, and the
  change in each colour, deform weight and constraint's number, all from its own pose at `begin`. A
  turn of more than half a circle is kept. A colour is held between 0 and 1. What cannot be mixed
  is set, as any other entry sets it.

#### Drawing a rig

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

**Cutting to a clip.** `PolygonClip`
([api/animation/rig/PolygonClip.h](../../api/animation/rig/PolygonClip.h)) cuts a part to a clip's
polygon. `set(polygon, keep)` takes the polygon and which side of it is kept, `Inside` or
`Outside`. The polygon may be concave and may run either way round. One with fewer than three
corners, no area or edges that cross is refused: `set()` returns false and no polygon is held, and
the parts are drawn uncut. `cut(triangle, &kept)` gives what is left of a triangle as convex
polygons, whose corners are weights over the triangle's three. The caller blends the position, uv
and colour of the corners by them. The engine's world canvas and the editor's renders both cut so.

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
