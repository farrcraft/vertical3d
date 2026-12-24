# Animation Constraints — IK, Physics and Rules That Pose a Skeleton While It Plays

Drafted 2026-12-20 against `6b2b97f5`. When this plan closes, a skeleton or a cut-out rig holds
constraints that pose its joints each step, after its clips have played. IK puts the end of a
chain of one or two joints on a target. A transform constraint makes joints follow another joint, or
drives one property from another. A path constraint lays joints along a curve. A physics constraint
lets hair, cloth and tails swing, spring back and fall under gravity and wind on the fixed step. A
slider poses the skeleton with a frame of a clip chosen by a joint's position or turn. A clip can
key a constraint's weight. The constraints read from glTF with the engine's extension, and the
editor's IK and constraints use the same solvers.

Spine's runtime solves these each frame, and its licence rules it out for the games built on the
engine. The production roadmap's [M8](../../roadmap/production/m08-ConstraintsIkAndClips.md) gives the
editor IK and constraints and bakes them to keys. This plan solves them while a game runs, in
`api/animation`, where the editor can call the same code.

---

## What the survey found

The tree was read at `6b2b97f5`.

**Nothing poses a joint but a clip.** `sample()` writes a clip into a `Pose`, `blend()` mixes two
poses, and `palette()` makes each joint global and multiplies it by its inverse bind. There is no
step between the clips and the palette where a solver could change the pose. The editor has no IK
and no constraint either.

**The engine steps simulation on a fixed step.** An app's `simulate(float step)` runs on the
`Accumulator` in seconds, and `Previous<>` with `interpolated()` draws between steps.
`ecs::component::Mixer` already steps clips this way. Nothing in the tree simulates a spring or a
body.

**Curves exist for a path.** `api/curve` holds Bezier, Catmull-Rom and NURBS curves with their
evaluation. It does not give a point at a length along a curve.

**What Spine's constraints do.** Spine 4.3 holds five kinds, each with a weight that a clip can key.
They are solved in the order the author lists them. The skeleton works out each joint's world
transform just before a constraint needs it.

* **IK** aims one bone at a target, or bends two so the child's tip reaches it. Two-bone IK bends
  one way or the other, and softens as the chain nears its full reach. One bone can stretch to
  reach, or compress, and scales its width with its length if asked.
* **Transform** makes bones follow a target bone's translation, rotation, scale and shear, each
  with its own weight and offset, in world or local space, matched or added. In 4.3 any property of
  the source can drive any property of the bone, within limits.
* **Path** lays bones along a path attachment, by position and spacing, and turns them along its
  tangent or as a chain.
* **Physics** springs a bone's translation, rotation, scale and shear towards where its clips put
  it. Inertia, strength, damping, mass, wind and gravity shape the motion. It steps at a rate of its
  own and is reset by a key or when a figure jumps.
* **Slider** poses the skeleton with one frame of a clip. The frame is keyed, or read from a bone's
  property across a range.

---

## Decisions

| ADR | Decides | Step |
|---|---|---|
| [0318](../../adr/scene/0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md) | How a skeleton holds constraints, the order it solves them in, and where solving sits between the clips and the palette | [1](#step-1--the-record-constraints-on-a-skeleton) |
| [0319](../../adr/scene/0319-animation-physics-springs-advance-once-per-engine-step.md) | How a physics constraint keeps state and steps, and how a game resets it | [2](#step-2--the-record-physics) |
| [0328](../../adr/scene/0328-animation-a-kind-of-constraint-is-a-class.md) | What a kind of constraint is in code, and who can add one | [3](#step-3--solving-in-order) |
| [0330](../../adr/scene/0330-animation-a-rigs-solved-pose-holds-everything-a-clip-poses.md) | A rig's solved pose holds its slots, so a slider can pose them | [8b](#step-8b--sliders-pose-a-rigs-slots) |

Each record step researches how established tools make the choice, and the owner chooses among the
options before the record is drafted. A record that a later step shows is not needed is listed as a
number with no record, as the ADR index requires.

---

## The steps

| | What | Where | ADR | State |
|---|---|---|---|---|
| [1](#step-1--the-record-constraints-on-a-skeleton) | The record: constraints on a skeleton | `docs/adr` | **0318** | done |
| [2](#step-2--the-record-physics) | The record: physics | `docs/adr` | **0319** | done |
| [3](#step-3--solving-in-order) | Solving in order | `api/animation` | 0318, **0328** | done |
| [4](#step-4--ik) | IK | `api/animation` | 0318 | done |
| [5](#step-5--transform-constraints) | Transform constraints | `api/animation` | 0318 | done |
| [6](#step-6--path-constraints) | Path constraints | `api/animation`, `api/curve` | 0318 | done |
| [7](#step-7--physics) | Physics | `api/animation` | 0319 | done |
| [8](#step-8--sliders) | Sliders | `api/animation` | 0318 | done |
| [8b](#step-8b--sliders-pose-a-rigs-slots) | Sliders pose a rig's slots | `docs/adr`, `api/animation` | **0330** | done |
| [9](#step-9--constraints-on-an-entity) | Constraints on an entity | `api/ecs`, `api/render/realtime` | 0318, 0319 | done |
| [10](#step-10--constraints-from-gltf) | Constraints from glTF | `api/asset/media` | 0318 | done |
| [11](#step-11--the-documents) | The documents | `docs` | — | done |

## What blocks what

```
1 ADR ──> 3 Order ──┬──> 4 IK ─────────┐
                    ├──> 5 Transform ──┤
                    ├──> 6 Path ───────┤
2 ADR ──────────────┼──> 7 Physics ────┼──> 9 Entity ──┐
AnimationMixing 3 ──┴──> 8, 8b Sliders ┴──> 10 glTF ───┴──> 11 Documents
```

Step 3 needs its record. Steps 4 to 8 each add a kind of constraint to step 3's order, and can be
done in any order. Step 7 also needs its own record. Step 8 needs AnimationMixing's additive poses
for an additive slider. Step 8b follows step 8, and steps 9 and 10 follow it, since both read what a
solved pose holds. Step 9 puts constraints and their physics state on an entity. Step 10 reads every
kind from the extension. Step 11 reads the documents as a whole.

## How every step is verified

* **The build and the gates.** Everything compiles at `/W4 /WX`, and cpplint, `/analyze`,
  clang-tidy and every review gate stay clean. Each commit builds the objects of the files it
  changes in the `verify` tree, and the whole tree is analysed before the branch is pushed, as
  [Linting.md](../../contributing/Linting.md#analysing-a-change) has it.
* **The suites.** `v3dtest_animation`, `v3dtest_curve`, `v3dtest_ecs` and `v3dtest_asset_media`
  pass. Each step with code adds cases, and `failsfirst.ts` is run on the branch before it is
  pushed, to show that each new case fails without it.
* **Solvers are tested in 2D and in 3D.** A cut-out rig's joints turn about one axis, and a model's
  turn freely. Every solver has cases of both.
* **No picture changes.** A skeleton with no constraint poses as before, and every committed
  reference image still compares byte for byte.

---

## Working beside the open plans

* **CutOutFigures.** That plan's record defines the rig and the engine's glTF extension. The record
  of step 1 says how constraints sit in a rig, including those a skin owns, and amends
  CutOutFigures' record to add the extension's constraint fields.
* **AnimationMixing.** Constraints solve after the mixer has written the pose. A key of a
  constraint's weight mixes as a joint's key does. A slider samples a clip as a track does.
* **M8.** The editor's IK, aim, parent and point constraints call this plan's solvers, and bake
  their results to keys. A rig the editor exports can keep its constraints rather than bake them.
* **This plan takes ADR-0318, ADR-0319, ADR-0328 and ADR-0330.**
* **Each commit names its paths**, with `git commit -- <paths>`.

---

### Step 1 — The record: constraints on a skeleton

The record answers four questions. It reads how Spine's update cache, Unity's Animation
Rigging jobs, Godot's `SkeletonModifier3D` stack, Unreal's Control Rig and Blender's constraint
stack order and solve constraints.

* **Where solving sits.** Constraints change a `Pose` after the clips and before `palette()`. A
  solver works on world transforms, so the record says whether a pose gains world transforms
  worked out as solving needs them, or a separate solved pose holds them.
* **The order.** An order worked out from what each constraint reads and writes, or the order the
  author lists them in, as Spine's list and Blender's stack are. What happens when two constraints
  write one joint.
* **2D and 3D.** Whether each solver has one form for a joint that turns about one axis and one for
  a joint that turns freely, or one form that holds both. A two-bone chain bends in a plane either
  way, and the record says how a 3D chain names its plane with a pole target, as M8 asks.
* **Keyed values.** Which of a constraint's values a clip can key: its weights, its target, its
  bend direction. A skin that owns a constraint turns it on and off.

**Decided, on 2026-12-21**, in
[ADR-0318](../../adr/scene/0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md),
which amends [ADR-0313](../../adr/scene/0313-animation-cut-out-rigs-are-gltf-with-an-engine-extension.md):

* **The listed order.** Constraints solve in the order the author lists them, and a later one mixes
  over what an earlier one left. A function suggests an order and names a constraint that reads what
  a later one writes.
* **A separate solved pose** holds each joint's solved local and world transforms, and drawing reads
  it. The clips' pose is only read.
* **A clip can key every number and switch of a constraint**, but not the joints it names. A number
  mixes as a joint's does, and a switch changes at once, as what a joint inherits does.
* **Rejected**: an order worked out by the engine, a priority number, solving in place, world
  transforms in every `Pose`, keys of weights alone, and keys of a target joint.

Settled by the research:

* Each solver has a form for a rig's joints and one for a skeleton's, as ADR-0313 accepted.
* A 3D chain takes an optional pole joint, and without one bends in the plane its pose gives.
* A target is always a joint.
* A skin lists the constraints it owns, which are off while a skin that does not own them shows.
* The extension holds constraints as one array in solving order, keyed through
  `KHR_animation_pointer`.
* A `Skeleton` joint has no shear, so step 5's shear is a rig's alone.

### Step 2 — The record: physics

The record answers three questions. It reads how Spine's physics constraint, Unity's
Dynamic Bone and Magica Cloth, Unreal's AnimDynamics and Rigid Body node, and Godot's
`SpringBoneSimulator3D` step their springs.

* **What a constraint holds and what an instance holds.** The settings are shared by every figure
  that uses a rig. The velocities and the last positions belong to one figure. The record says
  where each lives, and how two figures that share a rig stay apart.
* **How it steps.** On the engine's fixed step, or at a rate of its own inside it, as Spine's is.
  How it is drawn between steps. How the result stays the same on every run, so a replay matches.
* **How it is reset.** A figure that jumps across the world would swing wildly. The record says how
  a game resets the springs, and whether a clip can key a reset.

**Decided, on 2026-12-21**, in
[ADR-0319](../../adr/scene/0319-animation-physics-springs-advance-once-per-engine-step.md):

* **A spring steps once for each engine step**, solved in closed form, so it is stable at any
  stiffness and its settings are in units per second.
* **Springs are interpolated and solved again at draw.** The offsets of the last two steps are
  interpolated, and every constraint is solved on the drawn pose without advancing a spring. The
  solver therefore runs in `simulate()` and at draw, from a const skeleton.
* **The game says when a figure jumped.** The springs follow the figure's transform. `reset` puts
  them at rest, and `carry` forgets the movement and keeps the swing.
* **Rejected**: a rate on each constraint, one finer rate for every spring, blending two solved
  poses, drawing the last step, detecting a jump by distance, and a game that passes in each
  movement.

Settled by the research:

* The settings sit with the shared skeleton or rig. Each figure holds its own copyable state beside
  its mixer: each channel's offset from its clips, its velocity, and the joint's last place.
* Wind and gravity are inputs to the step, and nothing is random.
* A clip can key a reset, for one physics constraint or all. It takes effect when a step passes it,
  as an event key does, and follows the event threshold in a fade. The extension holds it.
* A figure's first step, and a constraint just turned on, start at rest. At weight 0 a spring keeps
  stepping.
* After a reset or a carry the game settles the springs' `Previous<>` with the transform's.

### Step 3 — Solving in order

`api/animation` gains a list of constraints for a skeleton, solved in the order step 1 decides
between the clips and the palette. Each constraint has a weight from 0 to 1, where 0 leaves the pose
as the clips put it.

**Done, on 2026-12-21.** [Animation.md](../../api/Animation.md#constraints) states the rules. The
objects of its sources are clean in the `verify` tree. `failsfirst.ts` has yet to run on the branch.
What the later steps build on:

* **A kind of constraint is a class**, as [ADR-0328](../../adr/scene/0328-animation-a-kind-of-constraint-is-a-class.md)
  has it, so a game can add its own. It derives from `constraint::Solver` for a skeleton and from
  `rig::constraint::Solver` for a rig. Its `constraint::Constraint` names the joints it reads and
  writes and holds its numbers and switches. Number 0 is the weight and switch 0 is whether it is
  on, so a kind numbers its own from 1.
* **A solver mixes by the weight itself**, as a kind with a weight for each channel has to.
  `solve()` skips one that is off or has a weight of 0.
* **`Solved::place()`** puts a joint relative to its parent or in the skeleton's or rig's space, and
  carries the joints below it.
* **A mask** weighs a constraint as the first joint it writes, so a kind lists its main joint first.
* **Step 7** adds the springs' state, which `solve()` does not take yet. A spring keeps stepping at
  a weight of 0, so stepping cannot rely on `solve()` calling the constraint.
* **Step 8** gives a slider the joints its clip moves as its `writes`.
* **Step 9** calls `solve()` where `entity::Poses` builds a palette. Nothing outside `api/animation`
  solves constraints yet.
* **Step 10** checks indexes when it reads a file. Solving and sampling skip a bad one in silence.
* **The compiler does not list the kinds.** Steps 4 to 8 each add a kind, and step 10 needs a test
  that reads every one of them. The editor and a writer test for each kind at run time, and report
  one they do not recognise.

**Done when** tests find a skeleton with no constraint poses and gives its palette as before. A
constraint of weight 0 changes nothing. Two constraints, one reading what the other writes, solve
in the order they are listed, and the suggested order puts the writer first.

### Step 4 — IK

One joint aims at a target. Two joints bend so the tip of the second reaches a target,
bent one way or the other, and softened as the chain nears its full reach. A single joint can
stretch to reach, or compress. A 3D chain bends towards a pole target. A weight mixes the solved
pose with the pose the clips gave.

**Done, on 2026-12-21.** [Animation.md](../../api/Animation.md#inverse-kinematics) states the rules.
`constraint::Ik` and `rig::constraint::Ik` hold the two forms, and `api/animation/internal/Chain`
the arithmetic they share. The objects of its sources are clean in the `verify` tree.
`failsfirst.ts` has yet to run on the branch. What the later steps build on:

* **Softness is a fraction of the chain's full reach**, not a distance, so it holds at any size of
  figure. A file that gives a distance has to be converted.
* **The tip is a setting**: a point in the last joint's space on a skeleton, and a length along its
  x axis on a rig. Solving cannot read a rig joint's `length`, so step 10 fills it in.
* **Only a single joint stretches or compresses.** The switches do nothing on a chain of two.
* **Step 10** checks that `second` stands below `first`, and that neither the target nor the pole
  stands below the chain. Solving does not.

**Done when** tests find a two-bone arm's tip on a target within reach, and the arm straight
towards a target out of reach. The bend flips with its direction, and with its pole target in 3D.
Softness slows the chain as it straightens, without the snap of a hard limit. A stretching joint
reaches a far target. A weight of a half lands between the two poses.

### Step 5 — Transform constraints

Joints follow a target joint's translation, rotation, scale and shear, each with a weight and an
offset, in world or local space, matched or added to. A mapping drives any one property from
another, within limits, as Spine 4.3's does. Only a rig's joints have shear.

**Done, on 2026-12-21.** [Animation.md](../../api/Animation.md#following-a-joint) states the rules. The
objects of its sources are clean in the `verify` tree. `failsfirst.ts` has yet to run on the
branch. What the later steps build on:

* **There are two kinds.** `constraint::Transform` makes joints follow a target, and
  `constraint::Mapping` drives one property of one joint from one property of another. Each has a
  form for a rig in `rig::constraint`. Spine 4.3 holds both in one constraint, so a file that maps
  several properties becomes several mappings.
* **`constraint::Space`** says whether a joint is read or posed in the world or relative to its
  parent. `internal::Placed` and `rig::internal::Placed` take a joint apart in either space and
  put it back, which a spring or a slider can use.
* **An added change is measured from a `rest` in the settings**, because solving cannot read the
  skeleton's rest pose. `Transform::placeOf()` gives it. Step 10 fills it in, and a mapping's
  `sourceRest` and `jointRest`.
* **A clip cannot key the spaces or the rests.** They are neither numbers of the constraint nor
  switches.
* **Step 10** checks that a target stands below none of the joints that follow it, and that
  `joints` is not empty. Solving does not.

**Done when** tests find a joint matching its target's rotation at full weight and half way at half
weight. An offset holds as the target moves. Added mode adds the target's change to the joint's own
pose. A mapping turns a wheel as its axle moves, and stops at its limit.

### Step 6 — Path constraints

Joints lie along a curve from `api/curve`, at a position and spacing given as a length or a
fraction of the curve. They turn along the curve's tangent, or as a chain that keeps each joint's
length. `api/curve` gains the point at a length along a curve, which the constraint needs.

**Done, on 2026-12-21.** [Animation.md](../../api/Animation.md#laying-joints-along-a-path) and
[Curves.md](../../api/Curves.md#a-point-at-a-length) state the rules. The objects of its sources are
clean in the `verify` tree. `failsfirst.ts` has yet to run on the branch. What the later steps build
on:

* **`curve::Measured`** gives the point and direction at a length, and the first place a straight
  distance away, which a chain uses to keep each joint's length.
* **`v3dlib_animation` links `v3dlib_curve` publicly**, as `constraint/Path.h` holds a curve. The
  manifest in `cmake/v3dApiLibraries.cmake` lists it.
* **A rig's solver is given a `rig::constraint::Subject`**: the rig, the clips' pose and the skin. A
  path needs them to find what its slot shows. A slider can use them too.
* **A rig follows the path its slot shows**, and a skeleton a curve in its settings that moves
  rigidly with one joint.
* **The layout cannot be keyed**: what the position and spacing are given in, and how joints turn.
* **Spine's chain with scale has no equal here**, which lengthens each joint to reach the next.
* **Step 10** checks that a skeleton's target stands below none of the joints, that its curve passes
  `curve::validate()`, and that joints are listed after those above them. It makes a rig's
  constraint after the rig's slots, skins and attachments, which its reads are worked out from.

**Done when** tests find the point at a length along a straight curve and along a quarter circle
within a tolerance. A chain of joints on a quarter circle lies on it with even spacing, each turned
along its tangent. Moving the position slides the chain along the curve.

### Step 7 — Physics

A physics constraint springs a joint's translation, rotation, scale and shear towards
where the clips and earlier constraints put it. Its settings are inertia, strength, damping, mass,
wind, gravity and a limit on speed, each channel with a weight of its own. It steps and resets as
step 2 decides.

**Done, on 2026-12-21.** [Animation.md](../../api/Animation.md#springing-a-joint) states the rules. The
objects of its sources are clean in the `verify` tree. `failsfirst.ts` has yet to run on the
branch. What the later steps build on:

* **`constraint::Physics` and `rig::constraint::Physics` each spring one joint**, so a chain has a
  constraint for each. `internal/Swing` holds the arithmetic they share, and `internal/Damped` the
  closed form.
* **A figure's state is a `Springs`**, a value with a `Spring` for each constraint. One type serves
  a skeleton and a rig.
* **`step()` moves the springs and solves, and `solve()` with springs only reads them.** Step 9
  calls the first in `simulate()`, and the second at draw with `interpolate(from, to, alpha)`.
* **A skeleton's solver is given a `constraint::Subject`**, as a rig's is: the skeleton, the clips'
  pose and the figure's spring. A slider can use it.
* **A spring is held in the figure's space**, so a carry is drawn without a jump, and a reset is
  drawn as a cut. Neither needs the springs' `Previous<>` settled, as step 2 expected.
* **A keyed reset is `constraint::Keys::resets`**, which a mixer lists as a `Reset` notice.
  `Springs::reset(mixer, clips)` follows it, between the mixer's step and the springs'. Step 9 calls
  it.
* **Damping is a rate, not the share of speed kept in a frame**, and gravity is not divided by the
  mass. Step 10 converts a file that has them otherwise. It also checks that a time of a reset is
  finite, and gives a skeleton's `tip`.
* **A rig's cases are in `api/animation/tests/rig/constraint`**, and a skeleton's in
  `api/animation/tests/constraint`.

**Done when** tests find a joint at rest stays at rest. A joint whose parent moves swings and
settles back where the clips put it. More damping settles it sooner. Gravity and wind pull it down
and across. Two figures on one rig swing apart. The same steps give the same pose on every run.
A reset puts the joint where the clips put it, with no velocity. A carry forgets the movement and
keeps the swing. A stiff spring stays stable. Solving at draw changes no state.

### Step 8 — Sliders

A slider poses the skeleton with one frame of a clip. The frame is keyed, or read from a
joint's property across a range, in world or local space. A slider can loop, and can add its pose
on top as an additive track does.

**Done, on 2026-12-21.** [Animation.md](../../api/Animation.md#sliding-through-a-clip) states the
rules. The objects of its sources are clean in the `verify` tree. `failsfirst.ts` has yet to run on
the branch. What the later steps build on:

* **`constraint::Slider` and `rig::constraint::Slider` each share a clip** by pointer. Step 10 gives
  a slider the clip after reading it, as the joints it writes are worked out from the clip.
* **A skeleton's slider poses joints alone.** What its clip keys of other constraints, events and
  resets does nothing. [Step 8b](#step-8b--sliders-pose-a-rigs-slots) says what a rig's slider
  poses.
* **An added change is measured from the clip's frame at `reference`**, a setting that a clip cannot
  key. Step 10 gives it the time that a file's clip is at rest.
* **The range is given as two ends and two times.** A file that gives an offset and a scale is
  converted.
* **`internal::Property` and `rig::internal::Reading`** read a joint's property for a mapping and a
  slider.
* **Step 10** checks that the clip's joints are in the skeleton or the rig. Solving skips the whole
  slider when one is not.

**Done when** tests find a slider driven by a joint's turn picks the clip's frame for that turn. A
looping slider wraps past the clip's end. An additive slider adds its frame's change to the pose.

### Step 8b — Sliders pose a rig's slots

The owner chose on 2026-12-22 that a slider on a rig applies every key of its clip, not its joints
alone. Turning a painted face by a slider needs the attachments, colours, deforms and draw order its
clip keys.

**Done, on 2026-12-22.** [Animation.md](../../api/Animation.md#sliding-through-a-clip) states the
rules. The objects of its sources are clean in the `verify` tree. `failsfirst.ts` has yet to run
on the branch. Where step 8's notes differ for a rig, these hold. What the later steps build on:

* **`rig::Solved::pose()`** holds the joints, slots, draw order and constraints' values as solved.
  `parts()` and `outline()` take a `rig::Solved` in place of the pose, so an entity's figure is
  drawn from its solved pose alone.
* **A slider applies everything but events and resets**, as Spine's does. What cannot be mixed is
  the frame's at any weight above 0, which is a mixer layer's rule and Spine's.
* **A slider's keys of constraints** reach only those listed after it. `constraint::Order` reads
  joints alone, so it reports neither that nor a slider listed after a path whose slot it changes.
* **`rig::internal::Frame`** lays one time of a clip over a pose, for a mixer's layers and a slider.
* **Step 10** has nothing to report for a rig's slider whose clip keys slots. A skeleton's slider
  still ignores its clip's keys of constraints.

**Done when** tests find a slider that deforms a mesh, swaps an attachment and fades a colour by a
joint's turn. A slider at half weight mixes the colour and the deform half way. A rig with no slider
draws as before.

### Step 9 — Constraints on an entity

**Done, on 2026-12-22.** [ECS.md](../../api/ECS.md#constraints-on-an-entity) and
[Lighting.md](../../api/rendering/Lighting.md#skinned-models) state the rules. The objects of its
sources are clean in the `verify` tree. `failsfirst.ts` has yet to run on the branch. What the later
steps build on:

* **`entity::poses()` solves the constraints of an entity's mesh** with the springs of its `Mixer`,
  and builds the palette from the solved pose.
* **`Mixer` holds its springs and shares its skeleton**, so one `Previous<Mixer>` covers both.
* **`component::Figure` plays a cut-out rig**, stepped by `animate()`. The game draws its parts.
* **Neither lets a game change the pose before it is solved**, such as to move a target to the
  ground. That game samples, steps and solves with `api/animation` itself.

`api/ecs` holds each entity's constraint state beside its playback. Constraints solve in
`simulate()` after the clips, and physics steps there. An entity drawn between steps interpolates
its mixer and its springs, and solves its constraints again without stepping a spring.

**Done when** tests find an entity's IK holds a foot on a target as its walk plays, and its physics
swings a tail as it turns, both stepped on the fixed step. The drawn pose changes continuously
between steps.

### Step 10 — Constraints from glTF

**Done, on 2026-12-22.** [Models.md](../../api/Models.md#constraints-in-gltf) states the format and the
rules. `v3dtest_asset_media`, `v3dtest_animation` and `v3dtest_ecs` pass in x64-Debug. The objects
of its sources are clean in the `verify` tree. `failsfirst.ts` has yet to run on the branch. What
the later steps build on:

* **`api/asset/media/internal/constraint/` reads both kinds.** `SkeletonConstraints` and
  `RigConstraints` hold a table for each type of the fields a clip can key.
* **`skins/constrained.glb` holds Blender's constraints**, and `constrained_poses.json` the poses
  Blender solves. IK, a Copy Transforms with a keyed influence and a Spline IK agree to 0.004
  of a unit. Blender turns a chain's last bone until its end is on the curve, so the script lists
  the bone at that end too.
* **Nothing writes the extension but the fixtures' scripts.** Only a constraint named in
  `written()` of the script is converted, and Blender's exporter bakes any other.

`api/asset/media` reads every kind of constraint from the engine's glTF extension into a
skeleton or a rig, with their keyed values and resets. A Blender script beside CutOutFigures'
writes a fixture from Blender's own IK, copy-transform and spline constraints and a spring set
up in its extension. The record of step 1 says the fields, and amends CutOutFigures' record to add
them. A Blender constraint with no equal here is written as its baked keys, and the script says
which.

**Done when** the fixture reads into a skeleton whose constraints match the script's, and plays to
the poses Blender gives at the same times for the kinds Blender solves alike. A file with a broken
constraint is refused with its reason.

### Step 11 — The documents

**Done, on 2026-12-22.** Steps 3 to 10 each wrote the rules they added, so this step read the
documents against the code and filled what was missing.

* **[Animation.md](../../api/Animation.md#constraints)** gains a table of the kinds, a list of its
  sections, and the default of a path's weights. It said a rig's joint of no length feels only its
  turns, which holds for its rotation and not for its translation.
* **[ECS.md](../../api/ECS.md#constraints-on-an-entity)** says how a mesh with no `Mixer` is drawn.
* **[Models.md](../../api/Models.md#constraints-in-gltf)** said a slider's `reference` is what its
  source is measured from. It is the time of the frame an added change is measured from. It also
  said a transform's scale offset is added, where it multiplies. It now says what each loader reads.
* **[Curves.md](../../api/Curves.md#a-point-at-a-length)** already described the point at a length. It
  left out that the library links `v3dlib_type`.
* **The api's index** gains a task and two terms.
* **M8 and CutOutAuthoring** name the solvers and link to the reference, not to this plan.
* **Three comments were wrong or short**, in `rig/constraint/Physics.h`, `rig/Clip.h` and
  `loader/Gltf.h`.

[Animation.md](../../api/Animation.md) describes each kind of constraint, its settings, the order they
solve in, and physics. [ECS.md](../../api/ECS.md) describes the state an entity holds.
[Models.md](../../api/Models.md) states what the reader takes from a constraint.
[Curves.md](../../api/Curves.md) describes the point at a length. M8 names the solvers its editor
constraints call. The changelog records the constraints.

**Done when** each document states its rule in full and the plan moves to `completed/`.

## Outcome

Closed on 2026-12-22, with every step done. A skeleton or a cut-out rig lists constraints, which
solve in that order after its clips into a solved pose that drawing reads. There are six kinds: IK
of one or two joints, transform, mapping, path, physics and slider. Each has a form for a skeleton
and one for a rig, and a game can add a kind of its own. A clip keys any of their numbers and
switches, and a mixer mixes them. Physics steps once for each engine step, from springs each figure
holds, and is drawn between steps. An entity's `Mixer` or `Figure` steps and solves them. The glTF
loaders read every kind from `V3D_rig`. A figure set up in Blender with IK, a Copy Transforms and a
Spline IK plays to within 0.004 of a unit of Blender's own poses.

* **What turned out differently.** The mapping became a kind apart from the transform constraint,
  where Spine 4.3 holds both in one. A physics constraint springs one joint, so a chain has one for
  each. Step 8b was added when the owner chose that a rig's slider applies everything its clip keys,
  so a rig's solved pose holds its slots and draw order too, as ADR-0330 has it. A carry or a reset
  needs no change to the springs' previous value, as step 2 expected it would. Entities gained
  `Figure`, the first component to play a cut-out rig.
* **What was left open.** Two items, in [TODO.md](../../TODO.md):
  * A game cannot change an entity's pose before its constraints solve, such as to put an IK target
    on the ground, without stepping and solving through `api/animation` itself.
  * A rig's slot holds the deform weights of one mesh, so a clip that bends two meshes in one slot
    loses one of them.
* **What the roadmaps hold.** The editor's constraints, their baking and IK along more than two
  joints are in [M8](../../roadmap/production/m08-ConstraintsIkAndClips.md). Rigs the editor writes are
  in [CutOutAuthoring](../../roadmap/CutOutAuthoring.md). Until then only the fixtures' scripts write
  constraints to a file.
* **Not yet run.** `failsfirst.ts` has not run on the branch for this plan's cases. It runs before
  the branch is pushed.
