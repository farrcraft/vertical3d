# Animation Mixing — Several Clips at Once, Additive Layers and Events

Drafted 2026-12-20 against `6b2b97f5`. When this plan closes, a game plays several clips on one
skeleton or rig at once. A mixer holds layers, applied from lowest to highest. Each layer plays one
clip at a time, crossfades into the next over a time set for that pair of clips, and can queue
clips to follow. A layer can be weighted, masked to some joints, or added on top of the layers below
it, so a wave plays over a walk and a breath over both. A clip holds event keys with a name and an
integer, number and text value, and the mixer reports the events a step passes. The mixer serves
the 3D models the engine already skins and the cut-out rigs of [CutOutFigures](CutOutFigures.md).

Spine's runtime holds this as its animation state, and its licence rules it out for the games built
on the engine. Unity's animator layers, Godot's `AnimationTree` and ozz-animation's blending hold
the same ideas in other forms.

---

## What the survey found

The tree was read at `6b2b97f5`.

**One clip plays, fading from one other.** `ecs::component::Playback` holds a clip, its time, and
the clip it is fading from, with the fade's progress and duration. `play()` starts a clip and fades
from the one before. `advance()` steps both clips and the fade on the fixed step, and
`interpolate()` draws between steps. A third clip started during a fade drops the clip being
faded from.

**Poses mix two at a time.** `animation::blend(from, to, weight)` lerps translations and scales and
slerps rotations, over every joint. There is no additive blend, no difference of two poses, and no
weight for each joint.

**A clip keys whole transforms.** A `Channel` keys one joint's translation, rotation or scale, step,
linear or cubic spline, as glTF stores it. `sample()` leaves a joint the clip does not key as it
was, so a clip that keys only an arm already leaves the legs alone.

**Events are times the game knows.** `Clock::crossed()` and `Playback`'s `crossed()` count how many
times a step passed a time the game names. No clip holds a named event, and no event carries a
value.

**What Spine's mixer does.** Spine 4.3's `AnimationState` holds tracks applied from lowest to
highest, each overriding only what its clip keys. A track entry has a weight, a time scale, a delay,
a loop, an end, and a flag that adds it to the tracks below. A default fade time and one for each
pair of clips set how long a change takes, and 4.3 adds an easing curve for the fade. An empty entry
fades a track to or from the rest pose. Thresholds say whether a clip fading out still fires events
and still swaps attachments and draw order. Listeners hear an entry start, be interrupted, end,
complete a loop and fire an event.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| [0316](../../adr/scene/0316-animation-a-mixer-plays-clips-on-a-stack-of-layers.md) | How a mixer holds layers and applies them to a pose and a rig | [1](#step-1--the-record-the-mixer) |
| [0317](../../adr/scene/0317-animation-clips-key-named-events-with-default-values.md) | What an event key holds, and how a step reports the events it passed | [2](#step-2--the-record-events) |

Each record step researches how established tools make the choice, and the owner chooses among the
options before the record is drafted. A record that a later step shows is not needed is listed as a
number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-the-mixer) | The record: the mixer | `docs/adr` | **0316** | done |
| [2](#step-2--the-record-events) | The record: events | `docs/adr` | **0317** | done |
| [3](#step-3--masked-and-additive-poses) | Masked and additive poses | `api/animation` | — | done |
| [4](#step-4--the-mixer) | The mixer | `api/animation` | 0316 | done |
| [5](#step-5--event-keys) | Event keys | `api/animation` | 0317 | done |
| [6](#step-6--the-mixer-on-an-entity) | The mixer on an entity | `api/ecs` | 0316 | done |
| [7](#step-7--the-mixer-on-a-rig) | The mixer on a rig | `api/animation` | 0316 | done |
| [8](#step-8--events-from-gltf) | Events from glTF | `api/asset/media`, `api/model` | 0317 | done |
| [9](#step-9--the-documents) | The documents | `docs` | — | done |

## What blocks what

```
3 Poses ─────────────┐
1 ADR ───────────────┴──> 4 Mixer ──┬──> 6 Entity ──────────────────┐
2 ADR ──> 5 Event keys ─────────────┤                               │
CutOutFigures 9 Rig ────────────────┴──> 7 Rig ────────────────────┤
CutOutFigures 2 ADR, 5 Event keys ───────> 8 glTF events ──────────┴──> 9 Documents
```

Step 3 depends on nothing. Step 4 needs its record and step 3's arithmetic. Step 5 needs its
record, and the mixer to report through. Step 6 puts step 4's mixer on an entity. Step 7 needs
CutOutFigures' rig as well as the mixer. Step 8 needs the event keys, and the extension that
CutOutFigures' record defines. Step 9 reads the documents as a whole.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each commit builds the objects of the files it
  changes in the `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** `v3dtest_animation`, `v3dtest_ecs` and `v3dtest_asset_media` pass. Each step with
  code adds cases, and `failsfirst.ts` is run on the branch before it is pushed, to show that each
  new case fails without it.
* **No picture changes.** A model played as `Playback` plays it draws as before, and every
  committed reference image still compares byte for byte.
* **The demos run.** Every demo that plays a skinned model runs with no validation message.

---

## Working beside the open plans

* **CutOutFigures.** That plan's rig blends two clips with `blend()`, and takes the attachments and
  draw order of the clip with more weight. Step 7 of this plan plays a rig through the mixer, under
  the thresholds the record of step 1 decides. Step 8 adds event keys to the extension that
  CutOutFigures' record defines, by an amendment to that record.
* **AnimationConstraints.** Constraints solve after the mixer has written the pose. A constraint's
  weight can be keyed in a clip, and the mixer mixes that key as it mixes a joint's.
* **This plan takes ADR-0316 and ADR-0317.**
* **Each commit names its paths**, with `git commit -- <paths>`.

---

### Step 1 — The record: the mixer

The record answers four questions. It reads how Spine's `AnimationState`, Unity's
`Animator` layers and Playables, Godot's `AnimationTree`, Unreal's slots and layered blends, and
ozz-animation's blending and additive jobs hold the same work.

* **Tracks or a graph.** A stack of tracks, each overriding the ones below where its clip keys, as
  Spine and Unity's layers do. Or a graph of blend nodes, as Godot's `AnimationTree` and Unreal's
  animation graph are. The record weighs what a game writes to play a walk with a wave over it under
  each.
* **What an entry holds.** A clip, a weight, a time scale, a delay, a loop, an end, whether it adds
  to the tracks below, and a mask of the joints it moves. The fade's duration from a default and
  from a table of pairs, and its easing. A fade to and from the rest pose. What happens when a clip
  is started on a track that is still fading.
* **A rig's discrete tracks.** A clip that keys an attachment or a draw order cannot be blended. The
  record says which entry's keys hold while two entries fade, as Spine's thresholds say.
* **Notices to the game.** Listeners called as entries start, end and loop, or a list of what
  happened that the game reads after each step. The engine steps animation in `simulate()`, so the
  record says how either keeps a game's simulation independent of the frame rate.

**Decided, on 2026-12-20**, in
[ADR-0316](../../adr/scene/0316-animation-a-mixer-plays-clips-on-a-stack-of-layers.md), which amends
[ADR-0070](../../adr/scene/0070-animation-cpu-sampling-playback-on-the-fixed-step.md):

* **A stack of layers**, applied from lowest to highest, as Spine's tracks, ozz-animation's
  layers and DragonBones' layers are. They are called layers because `animation::Track` already
  names a keyed value. The game chooses what each layer plays. A graph of blend nodes or a state
  machine can be built over the stack later, as Godot's `AnimationTree` and Unity's Playables are
  built over a shared mixer.
* **An entry holds Spine 4.3's fields and a mask.** It has a clip, a weight, a time scale, a
  delay, a loop, a start and an end, and whether it adds to the layers below. Its mask is a
  weight for each joint, as ozz-animation's is. A fade's length comes from the entry, else from a
  table of clip pairs, else from a default, and an easing curve shapes it. An empty entry fades a
  layer to or from the rest pose.
* **A clip started during a fade joins a chain.** Every entry still fading keeps playing, and
  leaves the chain when the entry fading in has finished, as Spine's mixing chain does. The pose
  stays continuous and every entry stays state that is drawn between steps.
* **Attachments and draw order follow Spine's thresholds.** An outgoing entry's attachment and
  draw order keys hold while the fade's progress is below that entry's thresholds. The defaults
  are Spine's, so the incoming entry's keys win at once.
* **Notices are a list the game reads after each step.** An entry starting, being interrupted,
  ending and completing a loop, and each event, are listed in order. No game code runs inside
  the step.
* **The mixer's component replaces `Playback`**, since a mixer with one layer plays one clip.
* **Rejected**: a graph of blend nodes, a state machine on each layer, and `Playback` kept beside
  the mixer. Also rejected: fading from the pose an interrupted fade reached, inertialization,
  listeners called during the step, and the entry with more weight giving the discrete keys.

### Step 2 — The record: events

The record answers two questions. It reads how Spine, Unity's animation events, Godot's
method tracks and glTF's `extras` hold an event.

* **What an event key holds.** A name, and Spine's integer, number and text values, each with a
  default the key can override. Whether an audio event holds a sound to play, or a name the game
  maps to a sound through `api/audio`.
* **Which events a step reports.** Every key the step passed, on every track, in time order. Whether
  a clip that is fading out still reports its events, and whether that depends on its weight.

**Decided, on 2026-12-20**, in
[ADR-0317](../../adr/scene/0317-animation-clips-key-named-events-with-default-values.md), which amends
[ADR-0313](../../adr/scene/0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md):

* **An event is defined once, as Spine's are.** A model or a rig defines each event by a unique
  name, with an integer, a number and a text value as defaults. An event may hold a sound's path,
  with a volume and a balance, which makes it an audio event. A key names the event at a time and
  may override each value.
* **The mixer plays no sound.** The game hands an audio event to `api/audio`, as Spine's runtimes
  leave sounds to the game.
* **A step reports every key it passed** on every layer, by time and then by layer. A looping
  clip reports a key on every loop the step passes, including several loops in one step.
* **Direction, not weight, decides a fade.** An entry fading in always reports. An entry fading
  out reports only while the fade's progress is below its event threshold, which defaults to
  never, as Spine's does.
* **The engine's glTF extension carries the events**, the fields above, since glTF has no
  convention for timed events.
* **Rejected**: values held by each key alone, typed event objects and events with a duration,
  a method name with arguments, a weight threshold, every playing clip reporting, and the mixer
  playing a sound.

### Step 3 — Masked and additive poses

**Open.** `api/animation` gains the arithmetic step 4 mixes with, beside `blend()`. A blend takes a
weight for each joint, so a layer can move only an arm. `difference(pose, reference)` gives the
change from a reference pose to a pose, and `add(base, change, weight)` adds a weighted change on
top of a base. A clip is made additive by taking its difference from a reference pose, such as its
own first frame.

**Done when** tests find that a masked blend leaves the joints outside the mask as they were. Adding
a difference at full weight to its reference gives the pose back. Adding at half weight turns a
rotation half way, and adds two changes in either order to the same pose.

**State, 2026-12-21: committed as 43667e05.** `api/animation/Pose.h` and `Pose.cxx`
add `blend(from, to, mask, weight)`, `difference(pose, reference)` and `add(base, change,
weight)` with a masked form; the unmasked `blend()` shares their joint helper and behaves as
before. A mask is a `std::span<const float>`, a joint past its end weighted 0. A change is a
`Pose`: translation moved, the turn after the reference's taken the short way, and the scale's
factor. `api/animation/tests/PoseTest.cxx` is new, with twelve cases, listed in
`api/animation/tests/CMakeLists.txt`. `docs/api/Animation.md` gains the rows and a section on
masks and additive poses. `v3dtest_animation` and `v3dtest_ecs` pass.

**State, 2026-12-21: verify fix, committed as be8478c6.** The verify tree's clang-tidy found
`readability-math-missing-parentheses` at `PoseTest.cxx:50`; the product in `moved()` is now
parenthesised. `Pose.cxx` and `PoseTest.cxx` build clean in `out/build/verify`, and
`v3dtest_animation` passes in x64-Debug.

### Step 4 — The mixer

**Open.** `api/animation` holds the mixer of ADR-0316. It holds layers of entries, steps them by a
time, and writes a pose. An entry holds a clip, a weight, a mask of a weight for each joint, a time
scale, a delay, a loop, a start and an end, and whether it adds to the layers below. A fade's length
comes from the entry, else from a table of clip pairs, else from a default, and an easing curve
shapes it. A clip started during a fade joins the layer's chain of fading entries, which each leave
when the entry fading in has finished. Each step lists its notices: an entry starting, being
interrupted, ending and completing a loop. A clip's data is shared, and the mixer holds only each
entry's times, weights and fades, so many figures can play one clip. The mixer reads no file and
draws nothing.

**Done when** tests find a walk on layer 0 and a wave on layer 1 masked to the arm give the walk's
legs and the wave's arm. An additive breath on layer 2 moves the chest on top of both. A change of
clip fades over the time set for that pair of clips, else over the default, and an entry's own
time overrides both. An eased fade reaches half its weight where its curve says. A queued clip
starts when the one before reaches its end, after its delay. A fade to the rest pose ends at the
rest pose. Starting a clip during a fade keeps the pose continuous, and a third started while both
still fade keeps all three. An entry leaves the chain, and is listed as ended, once any entry above
it has fully faded in, so a layer interrupted again and again holds only the fades still running.
A time scale of two reaches the clip's end in half the time. The notices of a step list each start,
interruption, end and completed loop in order.

**State, 2026-12-21: finished.** `api/animation/Mixer.h` and `Mixer.cxx`
hold the mixer and `sample(mixer, clips, &pose)`, and `Fades.h` and `Fades.cxx` hold the default
fade, the table of pairs and the default easing. `tests/MixerTest.cxx` tests the pose and
`tests/MixerTimingTest.cxx` the times, the queue and the notices. Both `CMakeLists.txt` list them,
and `docs/api/Animation.md` has a section on the mixer. `v3dtest_animation` and `v3dtest_ecs` pass.
The four sources build clean in the `verify` tree. What the later steps need to know:

* **Step 5** lists an event key as a notice. `Mixer::advance()` moves an entry through each loop,
  and `Notice::at` orders the list.
* **Step 6** matches the entries of two steps by `Entry::id`. A looping entry's time is held
  wrapped, so its unwrapped time is `completed * length + time`.
* **Step 7** reads `Mixer::layers()` as `sample()` does. A clip is an index, so it names a rig's
  clip as well. `Entry::share()` is the eased share. An entry gains its thresholds there.
* **An entry leaves a chain once any entry above it has faded in**, not only the newest, as the
  owner chose on 2026-12-21. `Mixer::travel()` cuts the step where each fade finishes, and
  `settle()` ends the entries that fade covers. The lowest entry left has always faded in.

### Step 5 — Event keys

**Open.** A model or a rig defines its events, and a clip holds event keys, as ADR-0317 has them.
An event has a unique name, an integer, a number and a text value as defaults, and an optional
sound's path with a volume and a balance. A key names its event, holds its time, and may override
each value. The mixer lists the events a step passed among its notices, and plays no sound.

**Done when** tests find a step that passes two keys on two layers lists both by time, and two at
the same time by layer. A looping clip reports a key on every loop, twice for a step that passes
two loops. An entry fading in reports its first key at once. An entry fading out reports nothing by
default, and reports while the fade is below an event threshold it is given. A key's values
override its event's defaults.

**State, 2026-12-21: finished.** `api/animation/Event.h` and `Event.cxx` hold
`Event`, its `Values`, its `Key`, `at(key)` and the checks of events and of keys. `Clip` and
`rig::Clip` hold `events`, the keys, and `rig::Rig` holds `events`, the definitions. `Mixer.h` and
`Mixer.cxx` report the keys: `step(seconds, clips)` takes the clips, `Start` and `Entry` have an
`eventThreshold`, and a `Fired` notice holds the key's and the event's index. `tests/EventTest.cxx`
and `tests/MixerEventTest.cxx` are new, `tests/MixerTimingTest.cxx` names the new kind, both
`CMakeLists.txt` list the files, and `docs/api/Animation.md` has a section on events. What the
later steps need to know:

* **Step 6** passes the model's clips to `step()`. Without them it reports no events.
* **Step 7** gives `step()` a form that takes a rig's clips. `Mixer::Stretch` holds an entry's keys
  as a span of `Event::Key`, which both kinds of clip have. `Entry::share(ahead)` reads a fade
  part way through a step.
* **Step 8** gives `model::Model` its event definitions, since `api/model` holds a model's clips. It
  checks a file's events and keys with `Event::validate()`, and counts an event key in a clip's
  duration.
* **An outgoing entry's threshold** is compared with the eased fade above it that has gone
  furthest, since any fade above it that finishes ends it.

**State, 2026-12-21: verify fix, in the same commit.** The verify tree's clang-tidy found
`travel()` too complex and an unused using declaration. `Mixer::finishing()` now finds the next
fade to finish, and `tests/MixerEventTest.cxx` no longer names `Event`. These two and
`tests/MixerTimingTest.cxx` build clean in `out/build/verify`, and `v3dtest_animation`,
`v3dtest_ecs` and `v3dtest_asset_media` pass in x64-Debug.

### Step 6 — The mixer on an entity

**Open.** `api/ecs` gains a component that holds a mixer for an entity, stepped in `simulate()`
after `snapshot()`. It is drawn between steps as `Playback` is, with its earlier value kept as
`Previous<>`: each entry's time, weight and fade are interpolated, and the pose is sampled from
the result. The component replaces `Playback`, and every caller of `Playback` in the tree and its
demos moves to it.

**Done when** tests find an entity's mixer steps on the fixed step and draws between steps as
`Playback` did, with a pose that changes continuously across a fade and across a chain of fades.
No `Playback` is left in the tree. The model the lit device tests skin draws as before.

**State, 2026-12-21: finished.** `animation::interpolate()` in
`api/animation/Mixer.h` and `Mixer.cxx` draws a mixer between two steps.
`api/ecs/component/Mixer.h` and `Mixer.cpp` replace `Playback.h` and `Playback.cpp`, which are
deleted. The component holds an `animation::Mixer` and a shared pointer to the clips `step()`
reads event keys from. `api/render/realtime/entity/Poses.cpp` and `Poses.h` sample it, and
`SkinTest.cpp` and `LitCrowdTest.cpp` play through it. No demo played a clip.
`api/animation/tests/MixerInterpolateTest.cxx` and `api/ecs/tests/MixerTest.cpp` are new,
`PlaybackTest.cpp` is deleted, and the `CMakeLists.txt` of `api/ecs` and of both suites list the
files. `docs/api/Animation.md`, `ECS.md` and `rendering/Lighting.md` describe it.
`v3dtest_animation`, `v3dtest_ecs`, `v3dtest_render` and `v3dtest_render_device` pass, and the
pictures the device tests write are the same bytes as before. `Mixer.cxx` and `MixerTest.cpp`
build clean in `out/build/verify`.

* **An entry that ended in a step** is drawn standing still until that step's fade has finished,
  so the end of a fade does not jump. `Playback` dropped it at once.
* **Step 7** draws a rig between steps with the same `interpolate()`, as it holds no clip.

### Step 7 — The mixer on a rig

**Open.** A rig plays through the mixer. Joint channels mix as a skeleton's do, and a slot's colour
mixes as a number does. An outgoing entry's attachment and draw order keys hold while the fade's
progress is below that entry's thresholds, which default to the incoming entry's keys winning at
once.

**Done when** tests find a rig with a walk on one layer and a hand swap on another shows the walk
and the swapped hand. A fade between two clips that key different attachments shows the incoming
clip's attachment at once by default, and the outgoing clip's until the fade passes a threshold the
entry is given. Draw order follows the same rule.

**State, 2026-12-21: finished.** `api/animation/rig/Layers.h` and `Layers.cxx` hold
`rig::sample(rig, mixer, clips, &pose)`. `Mixer.h` and `Mixer.cxx` gain a `step()` that takes a
rig's clips, `attachmentThreshold` and `drawOrderThreshold` on `Start` and `Entry`,
`Layer::showing()`, and `Mixer::holds()`, which events share. The sampling of a clip moved from
`rig/Pose.cxx` to `rig/internal/Sample.h` and `Sample.cxx`, beside the new `Mix.h`, `Mix.cxx` and
`Reach.h`. `tests/MixerRigTest.cxx` is new, both `CMakeLists.txt` list the files, and
`docs/api/Animation.md` has a section on a rig through a mixer. `v3dtest_animation`,
`v3dtest_ecs`, `v3dtest_asset_media`, `v3dtest_render` and `v3dtest_render_device` pass. The six
changed sources build clean in `out/build/verify`. What the later steps need to know:

* **What the record leaves open** was settled here. A sequence's image holds with its attachment.
  What a joint inherits changes at once. In a chain, the oldest entry that still holds shows. A mask
  weighs a slot by the joint it stands on, and does not hold back the draw order.
* **Step 8** reports a rig's events through `step(seconds, clips)` with the rig's clips.
* **No component plays a rig.** `ecs::component::Mixer` holds a model's clips, so a game steps and
  samples a rig's mixer itself.

### Step 8 — Events from glTF

**Open.** `model::Model` gains its event definitions, as `Rig::events` holds a rig's.
`api/asset/media` reads events and event keys from the engine's glTF extension into a
model or a rig and its clips: each event's name, values, sound, volume and balance, and each key's
time and overrides. A fixture made by the Blender script of CutOutFigures step 10 holds events,
from markers on Blender's timeline. ADR-0317 amends CutOutFigures' record to add the fields.

**Done when** the fixture's events read into its clips with their names, times and values, and a
mixer playing the clip reports them. A file with a broken event is refused with its reason: a key
naming no event, two events of one name, or a value of the wrong kind.

**State, 2026-12-21: finished.** `model::Model` has `events()`. The file's `V3D_rig` defines a
model's events in `events` and a rig's in `rigs[].events`, and an animation's `V3D_rig` keys them in
the same two places. `api/asset/media/internal/EventFields.h` and `EventFields.cpp` read both for
`loader/Gltf.cpp`, `internal/RigReader.cpp` and `internal/RigAnimation.cpp`.
`make_rig_fixtures.py` keys `figure.glb`'s events from Blender's timeline markers.
`api/asset/media/tests/GltfEventsTest.cpp` and `ChangedGlb.h` are new, and `GltfRigTest.cpp` uses
the second. `docs/api/Models.md` has a section on events, and `docs/api/Animation.md` links it.
`v3dtest_animation`, `v3dtest_ecs`, `v3dtest_asset_media`, `v3dtest_render` and
`v3dtest_render_device` pass. The changed sources build clean in `out/build/verify`.

* **A Blender marker holds a name and a frame alone**, so the script gives the values a key
  overrides.
* **A model with no skeleton has no clips**, so its event keys are left out and noted.
* **A model's events are tested from a changed fixture**, since no committed file holds a model with
  events.

### Step 9 — The documents

[Animation.md](../../api/Animation.md) gains a section on the mixer: layers, entries, fades
and their chains, masks, additive layers, thresholds, notices and events. [ECS.md](../../api/ECS.md)
describes the mixer's component, which replaced `Playback`. [Models.md](../../api/Models.md) states
what the reader takes from an event key. The changelog records the mixer and its events.

**Done when** each document states its rule in full and the plan moves to `completed/`.

**State, 2026-12-21: finished.** The documents were read as a whole against the code. The steps
before had already written the sections on the mixer, its events, its component and events in glTF.
`docs/api/Animation.md` now also says how a fading layer's entries are blended, how `Fades` is
filled, and what `play()` keeps when its clip is already playing. `docs/api/ECS.md` says that the
component plays a model's clips alone, and where a game finds the events a notice names.
`docs/api/Models.md` says that a volume and a balance are not held to a range.
`docs/api/rendering/TexturesAndMeshes.md` named the deleted `ecs::component::play()`, and
`LinesAndWorldQuads.md` now links the mixer. The parameters that `scripts/docs.ts` reported in
`api/animation/Mixer.h` and `api/animation/rig/Layers.h` are documented. The comment on
`MeshRegistry::clip()`, the description of `api/model` and two roadmaps name the mixer and its
events. What is left is the
orchestrator's: the move to `completed/` and the entries in `docs/TODO.md`.

## Outcome

Closed on 2026-12-21, with every step done. `animation::Mixer` plays clips on layers, each with a
weight, a mask, a speed, a queue and fades that chain, and `Fades` holds a time for each pair of
clips. A layer can be added to those below it. One mixer plays a model's skeleton or a cut-out rig,
whose attachments and draw order follow thresholds. Models and rigs define events, clips key them,
and each step lists its events and what its entries did. The glTF loaders read events from
`V3D_rig`. `ecs::component::Mixer` replaced `Playback`, and draws every fade between steps.

* **What turned out differently.** An entry leaves a chain once any entry above it has faded in,
  not only the newest, as the owner chose in step 4. An entry that ended in a step is drawn until
  that step's fade has finished, where `Playback` dropped it at once. No demo played a clip, so
  only the device tests moved from `Playback`. `model::Model` gained its event definitions in step
  8, with the reader, rather than in step 5.
* **What was left open.** Two items, for [TODO.md](../../TODO.md):
  * `MeshRegistry` keeps a model's clips and drops its events, so a game that loads a model by path
    cannot look up the event a notice names without reading the file again.
  * No component plays a cut-out rig, so a game steps, interpolates and samples a rig's mixer
    itself.
