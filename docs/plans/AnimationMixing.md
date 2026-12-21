# Animation Mixing — Several Clips at Once, Additive Layers and Events

Drafted 2026-12-20 against `6b2b97f5`. When this plan closes, a game plays several clips on one
skeleton or rig at once. A mixer holds tracks, applied from lowest to highest. Each track plays one
clip at a time, crossfades into the next over a time set for that pair of clips, and can queue
clips to follow. A track can be weighted, masked to some joints, or added on top of the tracks below
it, so a wave plays over a walk and a breath over both. A clip holds event keys with a name and an
integer, number and text value, and the mixer reports the events a step passes. The mixer serves
the 3D models the engine already skins and the cut-out rigs of [CutOutFigures](completed/CutOutFigures.md).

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
| 0316 | How a mixer holds tracks and applies them to a pose and a rig | [1](#step-1--the-record-the-mixer) |
| 0317 | What an event key holds, and how a step reports the events it passed | [2](#step-2--the-record-events) |

Each record step researches how established tools make the choice, and the owner chooses among the
options before the record is drafted. A record that a later step shows is not needed is listed as a
number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-the-mixer) | The record: the mixer | `docs/adr` | **0316** | open |
| [2](#step-2--the-record-events) | The record: events | `docs/adr` | **0317** | open |
| [3](#step-3--masked-and-additive-poses) | Masked and additive poses | `api/animation` | — | open |
| [4](#step-4--the-mixer) | The mixer | `api/animation` | 0316 | open |
| [5](#step-5--event-keys) | Event keys | `api/animation` | 0317 | open |
| [6](#step-6--the-mixer-on-an-entity) | The mixer on an entity | `api/ecs` | 0316 | open |
| [7](#step-7--the-mixer-on-a-rig) | The mixer on a rig | `api/animation` | 0316 | open |
| [8](#step-8--events-from-gltf) | Events from glTF | `api/asset/media` | 0317 | open |
| [9](#step-9--the-documents) | The documents | `docs` | — | open |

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
  [Linting.md](../contributing/Linting.md#analysing-a-change) has it.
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

**Open.** The record answers four questions. It reads how Spine's `AnimationState`, Unity's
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

### Step 2 — The record: events

**Open.** The record answers two questions. It reads how Spine, Unity's animation events, Godot's
method tracks and glTF's `extras` hold an event.

* **What an event key holds.** A name, and Spine's integer, number and text values, each with a
  default the key can override. Whether an audio event holds a sound to play, or a name the game
  maps to a sound through `api/audio`.
* **Which events a step reports.** Every key the step passed, on every track, in time order. Whether
  a clip that is fading out still reports its events, and whether that depends on its weight.

### Step 3 — Masked and additive poses

**Open.** `api/animation` gains the arithmetic step 4 mixes with, beside `blend()`. A blend takes a
weight for each joint, so a track can move only an arm. `difference(pose, reference)` gives the
change from a reference pose to a pose, and `add(base, change, weight)` adds a weighted change on
top of a base. A clip is made additive by taking its difference from a reference pose, such as its
own first frame.

**Done when** tests find that a masked blend leaves the joints outside the mask as they were. Adding
a difference at full weight to its reference gives the pose back. Adding at half weight turns a
rotation half way, and adds two changes in either order to the same pose.

### Step 4 — The mixer

**Open.** `api/animation` holds the mixer step 1 decides. It holds tracks of entries, steps them by
a time, and writes a pose. A clip's data is shared, and the mixer holds only each entry's times,
weights and fades, so many figures can play one clip. The mixer reads no file and draws nothing.

**Done when** tests find a walk on track 0 and a wave on track 1 masked to the arm give the walk's
legs and the wave's arm. An additive breath on track 2 moves the chest on top of both. A change of
clip fades over the time set for that pair of clips. A queued clip starts when the one before
reaches its end, after its delay. A fade to the rest pose ends at the rest pose. Starting a clip
during a fade keeps the pose continuous. A time scale of two reaches the clip's end in half the
time.

### Step 5 — Event keys

**Open.** A clip holds event keys as step 2 decides. The mixer reports the events a step passed on
each track.

**Done when** tests find a step that passes two keys reports both in time order. A looping clip
reports a key on every loop. A key passed by a clip fading out is reported, or not, as the record
says. A key's values override its event's defaults.

### Step 6 — The mixer on an entity

**Open.** `api/ecs` gains a component that holds a mixer for an entity, stepped in `simulate()`
after `snapshot()`. It is drawn between steps as `Playback` is, with its earlier value kept as
`Previous<>`. The record of step 1 says whether `Playback` stays as the component of one track, or
gives way to the mixer's. Every caller of `Playback` in the tree and its demos moves with the
record.

**Done when** tests find an entity's mixer steps on the fixed step and draws between steps as
`Playback` does, with a pose that changes continuously across a fade. The model the lit device
tests skin draws as before.

### Step 7 — The mixer on a rig

**Open.** A rig plays through the mixer. Joint channels mix as a skeleton's do, and a slot's colour
mixes as a number does. Attachment and draw order keys hold as the record of step 1 says.

**Done when** tests find a rig with a walk on one track and a hand swap on another shows the walk
and the swapped hand. A fade between two clips that key different attachments changes the
attachment where the record says.

### Step 8 — Events from glTF

**Open.** `api/asset/media` reads event keys from the engine's glTF extension into a clip, for a
model and for a rig. A fixture made by the Blender script of CutOutFigures step 10 holds events,
from markers on Blender's timeline. The record of step 2 says the fields, and amends CutOutFigures'
record to add them.

**Done when** the fixture's events read into its clips with their names, times and values, and a
mixer playing the clip reports them. A file with a broken event is refused with its reason.

### Step 9 — The documents

**Open.** [Animation.md](../api/Animation.md) gains a section on the mixer: tracks, entries, fades,
masks, additive tracks and events. [ECS.md](../api/ECS.md) describes the mixer's component and says
what became of `Playback`. [Models.md](../api/Models.md) states what the reader takes from an event
key. The changelog records the mixer and its events.

**Done when** each document states its rule in full and the plan moves to `completed/`.
