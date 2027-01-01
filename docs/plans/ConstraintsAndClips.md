# Constraints and Clips — Rigs Posed by IK, and Clips Blended

Drafted 2027-01-01 against `d1e715160`. This plan takes up [milestone
8](../roadmap/production/m08-ConstraintsIkAndClips.md) of [the production suite
roadmap](../roadmap/ProductionSuite.md), for release 0.5.0. When it closes, an animator poses a rig
in the editor with IK and constraints, and switches a chain between FK and IK. One property drives
another. Keys are kept as clips, and a walk blends into a turn. All of it bakes to keys, and a demo
plays the result.

Five questions wait on the owner. They are in [Waiting on the owner](#waiting-on-the-owner), and
[What blocks what](#what-blocks-what) says which steps can start before they are answered.

The plan follows these records:

* [ADR-0105](../adr/editor/0105-editor-animation-is-scalar-curves-on-item-properties.md): animation
  is scalar curves on item properties.
* [ADR-0120](../adr/editor/0120-editor-a-frame-is-evaluated-not-posed-into-items.md): an item holds
  only its authored values. What constraints and drivers make is in the evaluation.
* [ADR-0331](../adr/editor/0331-editor-a-graph-between-items-a-deformer-stack-on-each.md): the scene
  evaluates a graph of results, and a change that would make a cycle is refused. A driven property
  holds a reference to what drives it.
* [ADR-0332](../adr/editor/0332-editor-rigs-are-scene-items-translated-for-the-engine.md): the
  editor translates its joints into the engine's skeleton, which its constraints use.
* [ADR-0318](../adr/scene/0318-animation-constraints-solve-in-listed-order-into-a-solved-pose.md)
  and [ADR-0328](../adr/scene/0328-animation-a-kind-of-constraint-is-a-class.md): the engine solves
  constraints in the order listed, and each kind is a class.

## Terms

* **IK**: inverse kinematics. The joints of a chain turn so that its end reaches a target.
* **FK**: forward kinematics. Each joint of a chain is turned by its own keys.
* **Pole**: an item that a chain bends towards, such as one in front of a knee.
* **Own values**: what an item's properties are from its keys, or from the item when it has none,
  before anything else changes them.
* **Solved**: where an item is after the constraints.
* **Driver**: a rule that sets one property from others.
* **Clip**: a named set of keys, apart from the timeline. A **strip** is one placing of a clip on
  the timeline.
* **Bake**: to replace what poses an item with keys that give the same motion.

## What the survey found

The tree was read at `d1e715160`. Nothing was built or run.

**The engine solves one skeleton.**

* `animation::solve()` runs the `constraint::Solver` list of a `Skeleton` into a `Solved`. The kinds
  are `Ik`, `Transform`, `Mapping`, `Path`, `Physics` and `Slider`, each for a skeleton and for a
  rig.
* A constraint names joints of that skeleton by index, its target and its pole included. In the
  editor a target can be any item, so the skeleton that is solved needs a joint for it.
* `constraint::Ik` takes one joint or two. The glTF reader refuses more.
* `constraint::Ik` on one joint makes the shortest turn to the target. It reads no pole there, so an
  aimed camera or head has no up direction.
* `constraint::Transform` has an offset, and a weight for each axis. It follows one target.
* `constraint::Order` finds a constraint that reads what a later one writes, and suggests an order.

**The editor's evaluation has a place for constraints.**

* `evaluation::Evaluator` gives a `graph::Graph` two nodes for each item. `node::PoseNode` makes its
  `Pose` from the authored values and the curves. `node::PlacedNode` makes its `Placed` from that
  pose and its parent's `Placed`. A mesh has `StackNode` and `ShapeNode` as well.
* A node declares its inputs, `Graph::put()` refuses a cycle, and kept frames and threads follow
  from the declarations. A new kind of node needs no change to the graph.
* `game::Translation` makes an `animation::Skeleton` and a `Pose` from joints. It folds the items
  between two joints, and its `Source` is joints alone.
* Some readers take an item's place from `Pose::stands()`, which a constraint does not reach. They
  include `game::Translation`, `manipulator::Target`, `command::Placement`, `command::Place` and
  `exchange::Exporter`. Each has to be looked at when `Placed` and `Pose` can differ.

**The scene has a pattern to follow.**

* A `deform::Deformer` has a document id, a name, a kind, numbers and a reference to an item. Its
  numbers are keyed by paths such as `deformer.12.amount`, and its item can be missing until an undo
  puts it back. Constraints and drivers need the same.
* `Scene` holds each item's `Curves` by document id. `store::Scene` is at schema version 10, with a
  `curves` table keyed by owner and property.

**There is one timeline, and nothing above its keys.**

* `Timeline` holds a rate, a range, a frame and auto key. The `timeline` editor has a row for each
  selected item, and the `graph` editor draws the selected items' curves.
* The scene has no name for a set of keys. An import takes one clip of a figure, by name.

**The file formats carry less than the milestone needs.**

* `interchange::Scene` has one list of `channels`, with no name for the animation they are of. Its
  glTF `Writer` writes them as one animation with no name.
* Its glTF `Reader` puts every animation of a file in that list. When two animations key one part of
  a node, it reads the first and notes the rest. A file with a walk and a run loses one.
* The games' loader reads a model's constraints from `V3D_rig`, through
  `rig::constraint::SkeletonConstraints`. Nothing writes a skeleton's constraints, and the editor's
  import ignores them. Only a figure's are written.
* `V3D_rig` names only joints, so a target that is not a joint has to be written as one.
* `exchange::motion::Driven` makes an item's channels from its curves. An item that a constraint
  poses has no curves that say where it goes.

**The cat can be made to walk.** `cat.ts` finds each leg's turns by trigonometry. A hind leg has a
thigh, a shin and a foot, which is a chain of three. `diorama::playing()` loops the first clip of a
model, and blends nothing.

**Several files and directories are full.** A file has at most 1000 lines and a directory at most 15
headers. New code therefore goes in classes and directories of its own.

| Full or nearly | Size |
|---|---|
| `vertical3d/src/scene/Scene.cxx` | 993 lines |
| `vertical3d/src/store/Scene.cxx` | 928 lines |
| `vertical3d/src/document/Document.cxx` | 903 lines |
| `vertical3d/src/scene/exchange/Importer.cxx` | 849 lines |
| `vertical3d/src/scene/item`, `scene/exchange`, `app`, `api/interchange` | 15 headers each |
| `api/animation`, `api/animation/constraint`, `api/animation/internal` | 14 headers each |
| `vertical3d/tests/document` | 15 sources |

**The milestone's page is wrong or silent on these points.** Step 1 corrects it.

* It says no decision is needed beyond those of M6 and M7. There are five.
* It says aim is `constraint::Ik` on one joint. That has no up direction.
* It says glTF holds constraints. For a skeleton it is only read, and only by the games' loader.
* It does not say that clips need a place in the neutral scene, in the reader and in the writer.

## Waiting on the owner

Each question can be read by itself. The recommended option is first. No option is marked down for
the work it takes.

### Where does the editor hold a constraint, and what orders constraints?

A constraint makes one item follow others: a foot held by IK, a cup in a hand, a camera aimed at a
face. An IK constraint poses several joints at once. Two constraints can pose the same joint, and
one can read what another moved, so their order changes the result. The choice is saved in every
document. The cut-out roadmap later puts constraints on figures through the same tools. The engine
already solves a list, in order, for each skeleton or rig.

Established tools differ:

* **Blender** keeps a stack on each object and bone. Its manual says IK ignores its place in the
  stack and runs after the others. To change a joint after IK, the artist copies the chain.
* **Maya** makes each constraint a node in the scene, ordered by its connections.
* **MotionBuilder** makes constraints objects of the scene.
* **Unreal's Control Rig** runs solvers in an order the rigger lays out. **Spine** has one ordered
  list for each skeleton.

The options:

1. **One ordered list in the scene (recommended).** A constraint is a record of the document with an
   id, as a material is. It names the items it poses and those it reads. Each reads what the ones
   before it left. The panels show the constraints of the selected items, in their order.
   * *For*: It means what the engine's list means, so a game solves what the editor shows. Any order
     can be made, such as a twist after IK. Cameras, groups and joints are treated alike. It holds
     no matter how a rig is parented. A figure can use the list as it is.
   * *Against*: The list mixes constraints that have nothing to do with each other, so it is only
     useful filtered. When shots reference assets, a rule has to say that an asset's constraints run
     before the shot's.
2. **An ordered list on each item, with the graph ordering the items.** This is Blender's form, and
   that of the editor's deformers.
   * *For*: One pattern for deformers and constraints. A constraint goes where its item goes.
   * *Against*: IK poses joints that have lists of their own, so a fixed rule has to say which runs
     first. Some orders the engine can play cannot then be made or imported.
3. **Each constraint is an item in the hierarchy.** This is Maya's form.
   * *For*: Names, selection, keys, undo and overrides come from what items have.
   * *Against*: A constraint has no place, parent or children. The outliner fills with them. An
     order is still needed beside the hierarchy.
4. **A list on the topmost joint of each skeleton, and on each figure.** This is Spine's form.
   * *For*: The closest to the engine. A rig's list is short and its own.
   * *Against*: A skeleton is not an item here, so the list has to move when the topmost joint gets
     a parent. A camera or a prop has no skeleton. A constraint between two characters belongs to
     neither.

### How is a chain of more than two joints solved?

The engine bends one or two joints exactly, by trigonometry. A tail, a spine or a cat's hind leg has
more, and then many poses reach the target. The solver decides which one is shown. It runs in the
editor and in every game that keeps its constraints, so a later change would move every rig posed
with it. The engine requires that one pose always gives one result, with nothing kept from the frame
before.

Established tools offer several methods:

* **Houdini**'s chain component offers a Jacobian solver, its default, and CCD. Its full body IK
  offers FABRIK and a physical solver, and calls FABRIK the quicker and simpler.
* **Unreal** has FABRIK and CCD nodes for chains and a full body solver.
* **Blender** has an iterative solver, with a second one for robots.
* The paper on FABRIK reports smoother poses than CCD, which can roll a chain up, and far less time
  than Jacobian methods.

The options:

1. **FABRIK (recommended).** It moves the joints' places along the chain from the end and back,
   keeping each length, until the end is on the target. Each solve starts from the pose the clips
   gave, with a fixed limit of passes. The joints then turn to fit the places.
   * *For*: The bend is spread smoothly and stays near the animated pose. It needs no damping to
     tune. Being out of reach has a plain answer, a straight chain. A pole turns the whole chain. It
     works the same in a figure's plane.
   * *Against*: It solves for places, so twist has to be carried over from the pose. Limits on a
     joint's turn fit it less directly. It converges slowly near full reach, so that case needs its
     own handling.
2. **A Jacobian method with damping.** It changes all the turns together in small steps.
   * *For*: Stiffness and limits for each joint are natural. It extends to several targets, as a
     full body solver needs.
   * *Against*: The damping trades accuracy for stability near a straight chain. The end stops short
     or the chain shakes when it is set badly. It costs more for each joint in a game.
3. **CCD.** It turns one joint at a time towards the target, from the end.
   * *For*: The simplest, and limits on each joint are direct.
   * *Against*: Joints near the end turn most, so a chain curls. It needs a correction for that.

Each kind of constraint is a class, so a full body solver can be added later beside any of these.

### What does a driver do to a property that has a value or keys of its own?

A driver sets one property from another: an elbow's turn raises a corrective shape, or one number
curls every finger. The property may have keys already, and may have several drivers. The roadmap
has settled that several drivers on one property add, and that each has a weight that can be keyed.
What is open is what becomes of the property's own value. Changing this later would change every rig
with a driver.

Established tools mostly replace:

* **Blender**: a driver takes the property over, and its keys do not show.
* **Maya**: driven keys from several drivers are combined by a blend node, and a pair blend node
  mixes a constraint with keys.
* **Houdini**: an expression is the parameter's value.

The options:

1. **The drivers' sum is added to the property's own value (recommended).** The own value is the
   key's or the item's.
   * *For*: One rule for none, one or many drivers. At weight 0 the property is as it was. An
     animator can still key a finger that a driver curls. A corrective shape has an own value of 0,
     so nothing changes for it.
   * *Against*: The value shown is not the value typed, so the panel has to show both. A driver that
     must set a property exactly needs its own value at 0, or at 1 for a scale.
2. **The drivers' sum replaces the own value, by weight.**
   * *For*: The rigger's curve alone gives the value, as in Blender and Houdini.
   * *Against*: An animator cannot adjust a driven property. When drivers add and each has a weight,
     how much of the own value is left needs a rule of its own.
3. **Each driver says whether it adds or replaces**, as the engine's mapping constraint does.
   * *For*: Both uses, and the same words as the engine.
   * *Against*: Drivers of both kinds on one property need an order, so the sum is no longer a sum.

### What language is a driver's expression written in?

A driver has a second form: an expression over several properties, such as half of one turn plus the
greater of two others. It is saved in the document, runs for every frame, and runs on several
threads at once. The result may depend only on its inputs, since kept frames are thrown away only
when an input changes. The editor's console and scripts are TypeScript, run on QuickJS.

Established tools show the trade:

* **Blender** uses Python. It runs a small set of simple expressions itself, which is faster and
  works when scripts are not trusted. Any other expression waits until the user trusts the file.
* **Houdini** has an expression language for parameters, with Python as another.
* **SeExpr** is Disney's library for expressions an artist types. RenderMan and Krita's fork use it.
* **MotionBuilder** and **Unreal** wire boxes together instead of writing text.

The options:

1. **Arithmetic in TypeScript's syntax, parsed and run by our own code (recommended).** It has
   numbers, named inputs, arithmetic, comparisons, a choice by `? :`, and a fixed list of functions
   from `Math`. It has no variables, loops or calls to anything else.
   * *For*: It is the syntax an artist already types in the console. It cannot read a clock, a file
     or the scene, so the result is always the same and a document from a stranger is safe. It runs
     on any thread. It can grow towards TypeScript without breaking a saved expression.
   * *Against*: The parser is ours to keep right. An artist who needs a loop has to write a script
     that sets keys.
2. **Whole TypeScript, run on QuickJS for each frame.**
   * *For*: Nothing is out of reach, and there is one language with no subset to explain.
   * *Against*: Every thread needs a runtime of its own. A script can keep state between frames,
     which makes kept frames wrong. A document would carry code that runs when it is opened.
3. **SeExpr.**
   * *For*: Made for this, with noise and curves built in, and known from other tools.
   * *Against*: A second language beside TypeScript, and a large dependency for arithmetic.
4. **A graph of boxes that the artist wires.**
   * *For*: Nothing to type, and each part's value can be seen.
   * *Against*: The editor decided against graphs that an artist wires, in ADR-0331. A sum of three
     terms takes several boxes.

### How does a clip hold its keys?

A clip is a walk or a turn that is placed on the timeline, moved, repeated and blended with another.
It is also what a game plays by name. Today the document has one set of curves, each on one property
of one item. The form is saved in every document. The cut-out roadmap later keys things that are not
numbers, and plays clips through the engine's mixer.

Established tools:

* **Blender** keeps keys in Actions, and since 4.4 one Action can hold several objects' keys. Strips
  place Actions on tracks. The keys being edited lie over the strips.
* **Maya**'s Time Editor makes clips from a source that can be shared. A property that a clip drives
  cannot be keyed in the scene without a layer or a mute.
* **MotionBuilder** has takes, each a whole timeline, and a Story window that places clips on
  tracks.
* **Unreal** keeps each animation as an asset, which Sequencer places in sections.

The options:

1. **A clip is a record of the document with curves of its own (recommended).** Each curve is named
   by an item and a property, as the timeline's are. A strip places a clip by name and holds no
   keys. Opening a clip puts its curves in the timeline and the graph editor. A property keyed on
   the timeline itself shows those keys, and no strip moves it.
   * *For*: One walk is placed many times and corrected once. The editors and key commands work on a
     clip as they are. Whatever the timeline learns to key, a clip can hold. Each clip exports as
     one named animation.
   * *Against*: The animator has to know whether a clip or the timeline is being edited. A clip
     belongs to its items, so using it on another character takes a command that matches joints by
     name.
2. **A clip is a named range of the one timeline.** Game engines cut imported files this way.
   * *For*: Nothing new to edit, and nothing is copied. Enough for export alone.
   * *Against*: The walk sits somewhere on the timeline that plays as part of the shot. Moving keys
     changes a clip by accident. A strip would read the timeline that it is placed on.
3. **Each clip is a whole timeline, and one is current.** This is MotionBuilder's takes.
   * *For*: Simple to think about, and close to how a game's clips are made.
   * *Against*: Takes replace each other, so blending two needs something more above them.
4. **A clip holds the engine's form**, a pose of each joint over time.
   * *For*: What plays is what a game plays, and blending is the mixer's own.
   * *Against*: Cameras, lights and weights have no place in it. Slopes and angles past a turn are
     lost, so the graph editor has nothing to edit.

## Decisions

The numbers are reserved. Each record is written from the owner's answer.

| ADR | Decides | Step |
|---|---|---|
| 0361 | Where the editor holds a constraint, and what orders constraints | [1](#step-1--the-records) |
| 0362 | How a chain of more than two joints is solved | [1](#step-1--the-records) |
| 0363 | What a driver does to a property's own value | [1](#step-1--the-records) |
| 0364 | What language a driver's expression is written in | [1](#step-1--the-records) |
| 0365 | How a clip holds its keys | [1](#step-1--the-records) |

These smaller choices follow from rules the editor or the engine has. Each is the plan's unless the
owner says otherwise:

* **The engine solves.** The items that constraints join are made one `animation::Skeleton`, and
  `animation::solve()` runs on it. The editor has no solver.
* **An item keeps its own values.** A constraint changes where it is solved to be. Its keys and its
  numbers stay, and show again at weight 0.
* **A new constraint leaves its items where they are**, by its offset. An option puts them on the
  target.
* **Numbers are keyed by paths**, such as `constraint.12.weight`, as a deformer's are. The switches
  are not keyed, since a curve holds a number.
* **A target that is gone** leaves its constraint idle until an undo puts it back, as a deformer's
  is.
* **Two targets are two constraints**, mixed by their weights.
* **Point is a parent constraint** with no weight on its turn and scale.
* **A driver reads what is shown**, after the constraints, so an elbow bent by IK drives its shape.
  One that would read its own result is refused, with the items named.
* **Strips have no layers.** At most two strips of one item overlap, and the overlap is the blend.
  Its curve is a straight line until it is edited.
* **A blend turns each item the short way round, as a whole**, as the engine's mixer does. Every
  other number is mixed by itself.
* **A strip holds its ends**, as a curve does: the first key before it and the last one after it.
* **Baking puts a key on every whole frame**, as an export samples today. Baking in the scene is one
  undo.
* **An export bakes unless it is told to keep constraints**, since other tools do not read
  `V3D_rig`. Neither changes the scene. USD is always baked.
* **2D joints are refused** by the new commands until CO6 takes them.

## The steps

Lane 1 is the editor, and lane 2 is the libraries.

| Step | Does | Lane | Changes | State |
|---|---|---|---|---|
| [1](#step-1--the-records) | The records | Either | `docs/adr`, `docs/roadmap` | open |
| [2](#step-2--ik-along-a-longer-chain) | IK along a longer chain, and an aim with an up direction | 2 | `api/animation` | open |
| [3](#step-3--clips-in-the-neutral-scene) | Clips in the neutral scene and glTF | 2 | `api/interchange` | done |
| [4](#step-4--a-skeletons-constraints-in-the-neutral-scene) | A skeleton's constraints in the neutral scene and glTF | 2 | `api/interchange` | open |
| [5](#step-5--expressions) | Expressions | 2 | `api/script` | open |
| [6](#step-6--constraints-in-the-scene-and-the-document) | Constraints in the scene and the document | 1 | `vertical3d/src` | open |
| [7](#step-7--constraints-solved) | Constraints solved in the evaluation | 1 | `vertical3d/src` | open |
| [8](#step-8--constraints-by-command-and-in-the-panels) | Constraints by command and in the panels | 1 | `vertical3d/src` | open |
| [9](#step-9--ik-in-the-views) | IK in the views | 1 | `vertical3d/src` | open |
| [10](#step-10--the-switch-between-fk-and-ik) | The switch between FK and IK | 1 | `vertical3d/src` | open |
| [11](#step-11--drivers-by-a-curve) | Drivers by a curve | 1 | `vertical3d/src` | open |
| [12](#step-12--drivers-by-an-expression-and-the-panel) | Drivers by an expression, and the panel | 1 | `vertical3d/src` | open |
| [13](#step-13--clips-in-the-scene-and-the-document) | Clips in the scene and the document | 1 | `vertical3d/src` | open |
| [14](#step-14--clips-on-the-timeline) | Clips on the timeline | 1 | `vertical3d/src` | open |
| [15](#step-15--baking) | Baking | 1 | `vertical3d/src` | open |
| [16](#step-16--clips-and-constraints-in-files) | Clips and constraints in files | 1 | `vertical3d/src` | open |
| [17](#step-17--the-cat-walks) | The cat walks, and the milestone's check | 1 | `vertical3d`, `demos/diorama` | open |
| [18](#step-18--the-documents) | The documents | 1 | `docs` | open |

## What blocks what

```
lane 2:  1 ──> 2 ──┐
         3 ────────┴──> 4 ──> 16
         1 ──> 5 ──> 12

lane 1:  1 ──> 6 ──> 7 ──> 8 ──┬──> 9 ──> 10 ──> 17      (9 also needs 2)
                               └──> 11 ──┬──> 12 ──> 17  (11 also needs 1)
                                         └──> 13 ──┬──> 14 ──> 17
                                                   └──> 15 ──> 16 ──> 17 ──> 18
```

* **Step 3 needs no answer and no other step.** It can start now.
* **Step 1 is done a record at a time.** Step 2 needs 0362, step 5 needs 0364, step 6 needs 0361,
  step 11 needs 0363 and step 13 needs 0365. Each can start once its own record is accepted.
* **Step 4 needs 2 and 3.**
* **Step 7 needs 6, and step 8 needs 7.** Step 9 needs 2 and 8, and step 10 needs 9.
* **Step 11 needs 7 and 8.** Step 12 needs 5 and 11.
* **Step 13 needs 11**, since a clip can key a driver's weight and both change the evaluator. Step
  14 needs 13.
* **Step 15 needs 13**, so that it bakes constraints, drivers and strips.
* **Step 16 needs 3, 4 and 15.** Step 17 needs 10, 12, 14 and 16. Step 18 needs 17.

**Lane 2 takes steps 2 to 5, and lane 1 the rest.** The steps of a lane run one at a time, since
steps 3 and 4 share the glTF reader and writer, and lane 1's steps share the scene and the
evaluator. A lane 2 step runs beside any lane 1 step: it changes `api/` and `docs/api/`, and lane 1
changes `vertical3d/`, `docs/editor/`, `docs/manual/` and, in step 17, `demos/diorama/`. Step 1
changes only records and the roadmap. [MoyaMetal](MoyaMetal.md) changes none of these directories.

## How every step is verified

* `ctest`, the changed objects in the `verify` tree and the review gates pass, as
  [Testing.md](../contributing/Testing.md) and [Linting.md](../contributing/Linting.md) describe.
* Each new case fails without its change.
* A command has a case for its undo, and one that runs it from a script.
* A scene with no constraint, driver or clip evaluates to the bytes it did before, and computes no
  more results.
* A document of the schema before the step opens, and holds what it held.
* No case opens the editor's window. A tool is driven through its own functions.

### Step 1 — The records

Write ADR-0361 to ADR-0365 from the owner's answers, and remove each question from this plan as it
is answered. Correct the points of the milestone's page that the survey lists. An answer other than
the recommended one changes the steps that follow from it, and this step rewrites those.

**Files**: `docs/adr/scene/`, `docs/adr/editor/`, `docs/adr/README.md`, `docs/adr/tags.md`, this
plan and `docs/roadmap/production/m08-ConstraintsIkAndClips.md`.

**Done when** the five records are accepted, and the links, prose and ADR gates pass.

### Step 2 — IK along a longer chain

`constraint::ChainIk`, a kind of its own for three joints or more, for a skeleton and for a rig. It
has a target, a tip, a weight and a softness as `Ik` has them. A skeleton's has a pole. `Ik` is
unchanged for two joints.

* **It keeps nothing between solves**, and has a fixed limit of passes.
* **Each joint keeps its twist** about its length from the pose it is given.
* **A target out of reach** straightens the chain towards it.
* **`Ik` on one joint takes a pole** on a skeleton, as an up direction, with the joint's axis that
  faces it. Without one it does as it does now.

**Files**: `api/animation/constraint/`, `api/animation/rig/constraint/`, `api/animation/internal/`,
`api/animation/tests/`, and [Animation.md](../api/Animation.md#inverse-kinematics).

**Cases**:

* The tip of chains of 3, 5 and 20 joints is on a target in reach, within a tolerance the step
  states.
* A target moved by a small step moves each joint by a small one, through full reach and back.
* A chain already on its target does not move. Weight 0 gives the pose, and a half weight turns each
  joint half of its turn.
* One pose solved twice gives the same bytes, whatever was solved between.
* A pole turns the chain's bend to its side. A straight chain bends towards it.
* Joints under an uneven scale keep their shape, and a joint of no length is passed over.
* An aimed joint's side axis faces its pole. Every case of `Ik` passes unchanged.

**Done when** the cases pass, and a measurement of 100 chains of 10 joints is in this step's state
note.

### Step 3 — Clips in the neutral scene

`interchange::Scene` lists clips. A clip is a name with its own channels and weight keys. `channels`
stays as it is, for the scene's own timeline.

* **The glTF reader** gives each animation of 3D nodes as a clip, under its name. It fills
  `channels` as it does now, so the editor's import does not change until step 16.
* **The glTF writer** writes each clip as an animation of its name, beside the one for `channels`.
* **A USD stage has one timeline**, so its writer leaves clips out with a note.
* **Rescaling** covers the clips' lengths.
* The new header goes in a directory of its own, since `api/interchange` holds 15.

**Files**: `api/interchange/` but for `rig/`, and [Interchange.md](../api/Interchange.md).

**Cases**:

* A file with a walk and a run that key the same joints gives two whole clips, and written again
  gives the same two.
* The games' loader reads both by name, and samples the values the scene holds.
* A scene with no clip is written to the bytes it was before.
* A clip keeps step, linear and cubic keys, and the weights of blend shapes.

**Done when** two clips go through glTF both ways with every key.

**State, 2027-01-01: done.** `clip::Clip`, in `api/interchange/clip/`, is the record, and
`Scene::clips` lists them. The reading of animations moved from `Reader` to `AnimationReader`,
which makes one clip of any set of a file's animations. `Reader` runs it once over all of them for
`channels`, and once for each clip. `Writer::addAnimation()` writes either.

* **A name is unique.** A name that is taken is numbered on reading, and a clip with no name is
  `clip`.
* **The timeline is the animation with no name**, in a file our own writer made. `read()` makes no
  clip of it, and leaves the named ones out of `channels`. A file from before the step has no clip
  in it, so `channels` is as it was for every file there is. Without this rule a file written again
  would gain a third clip.
* **For step 16**: the note that a part is keyed by more than one channel is still given for a file
  with a walk and a run, since it is true of `channels`. It is wrong once the import takes clips.
* **A node that a clip alone moves** has its skinned mesh held at the top of the scene, as one that
  the timeline moves has.
* `clips.glb` is Blender's own export of a walk and a run, by `make_clips_fixture.py`.

### Step 4 — A skeleton's constraints in the neutral scene

`interchange::Scene` holds the constraints of its 3D joints as the engine's own solvers, with the
scene's node for each joint they number. A figure's constraints are held by its rig already, in the
same form.

* **The glTF reader** reads them from the top of `V3D_rig`, and each clip's keys of their numbers,
  by the code the games' loader uses.
* **The glTF writer** writes them. What writes a rig's constraints and what writes a skeleton's
  share the fields that both have.
* **`V3D_rig` gains the type of step 2**, and `ik` on one joint gains its pole. Both loaders read
  them.
* **A target that no skin names** is added to the skin's joints, with no point that follows it,
  since the extension names only joints.
* **The USD writer** leaves constraints out with a note.

**Files**: `api/interchange/`, with `rig/` and `gltf/`, `api/asset/media/tests/`, and
[Models.md](../api/Models.md#constraints-in-gltf).

**Cases**:

* A skeleton with each kind of constraint is written and read with the same settings, order and
  keys.
* The games' loader solves the file to the pose the written skeleton has, at each frame.
* A target that is not in the skin is there after a round trip, and no point follows it.
* A constraint the reader would refuse is left out with a note.
* A file with no constraint is written to the bytes it was before.

**Done when** a leg held by IK is written, and the games' loader poses it within a stated tolerance.

### Step 5 — Expressions

An expression is parsed once and then run on numbers, in `api/script/expression`. It uses nothing of
the editor. Parsing gives the names it reads, or a failure with the place in the text.

**Files**: `api/script/expression/`, `api/script/tests/`, and [Scripting.md](../api/Scripting.md).

**Cases**:

* Each operator and function gives what QuickJS gives for the same text, over many inputs.
* A call, an assignment, a string or a name that is not an input is refused, with its place.
* A division by zero gives what TypeScript gives, and the caller is told that the result is not
  finite.
* One parsed expression is run on many threads at once.
* Text nested without end is refused, and does not overflow the stack.

**Done when** the cases pass, and the document lists the whole language.

### Step 6 — Constraints in the scene and the document

The scene holds its constraints in one ordered list. `scene/constraint/` has the record, the list,
and the kinds: IK, aim and parent. Nothing solves yet.

* **A record** has an id, a name, a kind, whether it is on, its numbers by setting, the items it
  poses, its target and its pole.
* **Its numbers are properties** of the first item it poses, with paths such as
  `constraint.12.weight`. A curve, a pending edit, auto key and the graph editor then work on them
  as on a deformer's.
* **`Scene` refuses** a constraint that poses an item twice, follows an item it poses or one beneath
  it, or has a chain whose joints are not each beneath the one before.
* **A removed item** takes the constraints that pose it. One that only reads it stays, and is idle.
* **A copy** of a rig copies the constraints among its items. A target outside the copy is kept.
* **The document** gets schema version 11, with a table of constraints.

**Files**: `vertical3d/src/scene/constraint/`, `scene/Scene`, `scene/Properties`,
`command/constraint/`, `command/Duplicate`, `command/Remove`, `store/`, `document/`, and
[Scene.md](../editor/Scene.md) and [Files.md](../editor/Files.md#scene-documents).

**Cases**:

* Each change of a constraint is one undo, which puts back the list exactly.
* A constraint, its order and its curves are saved, and read again. A save writes only what changed.
* A document of version 10 opens with no constraint.
* A mirrored, duplicated or removed chain leaves the list as the rules above say.
* Each refusal names the items.

**Done when** the cases pass, with no change to what any view shows.

### Step 7 — Constraints solved

The evaluation solves the constraints. `node::SolveNode` makes the solved places of each group of
items that constraints join, and `PlacedNode` reads them.

* **A group** is every item that some constraints pose or read, with what stands between them. Two
  groups with no item in common are solved apart, on threads.
* **The translation** is `game::Translation`'s, which learns to take items that are not joints. A
  matrix with a shear is placed by `Solved::place()`, since a pose holds none.
* **`Evaluation::placed()` is the solved place**, and `pose()` stays the item's own values. Each
  reader of `Pose::stands()` is looked at, and takes the solved place where it asks where an item
  is.
* **A cycle** through a parent, a deformer or a constraint is refused when it is made.
* **A manipulator on a posed item** changes its own values. The status bar names the constraint.

**Files**: `vertical3d/src/scene/node/`, `scene/evaluation/`, `scene/game/`, `scene/constraint/`,
`manipulator/`, `command/Placement`, `command/Place`, `render/`, and
[Scene.md](../editor/Scene.md#the-graph).

**Cases**:

* A leg held by IK keeps its foot on the target while the hips move, in an evaluation, in a render
  by moya and in the preview of a skin as a game shows it.
* The solved places are those `animation::solve()` gives a skeleton made by hand.
* Two constraints on one joint give the later one's result by its weight, and swap when reordered.
* A camera aims at a group, and a cup follows a hand under a group that is scaled unevenly.
* A change to one group computes nothing of another. Frames evaluated ahead match those evaluated
  alone.
* Every case of an item with no constraint passes unchanged.

**Done when** the cases pass, and the cost of a frame of the cat with four legs on IK is in the
state note.

### Step 8 — Constraints by command and in the panels

* **Commands**: `constraint::ik`, `aim`, `parent` and `point` make one. `constraint::set`, `enable`,
  `move`, `rename` and `remove` change one. `constraint::order` puts the list in the order
  `constraint::Order` suggests. Animate has a Constrain menu.
* **What they take**: the `items` and the `target`, or the selection, whose last item is the target.
* **The properties editor** lists the constraints that pose the selected item and those that follow
  it. Each has its switch, weight, target, pole, offset and place in the order.
* **A late one is marked**: a constraint that reads what a later one writes.
* **The outliner** marks an item that a constraint poses.

**Files**: `vertical3d/src/app/constraint/`, `control/constraint/`, `control/Outliner`,
`control/PropertiesEditor`, `data/vgui.json`, `data/scripts/editor.d.ts`, `data/icons/`, and
[Scripting.md](../editor/Scripting.md).

**Cases**:

* Each command leaves its items where they stand, and with `snap` puts them on the target.
* A drag of a weight is one undo. With auto key on, it keys the weight.
* Each command names what is missing when too little is selected.
* A constraint made by the menu and by a script is the same.

**Done when** a script and a test that drives the panel each put an arm on IK and a cup in its hand.

### Step 9 — IK in the views

* **`constraint::ik` makes its handles** when it is given none: a target at the chain's end, and a
  pole on the side the chain bends to. Both are groups, and the pose does not change.
* **The handles are drawn** and picked as joints are. A target is a box. A pole is a small ball with
  a line to the chain. A line runs from each constraint to what it follows.
* **A switch of the view** hides them.
* **A drag of a handle** is a drag of any item, so it is keyed and undone as one.

**Files**: `vertical3d/src/view/constraint/`, `view/ViewOverlay`, `tool/Picker`, `app/ViewCommands`,
`command/constraint/`, and [PickingAndManipulators.md](../editor/PickingAndManipulators.md).

**Cases**:

* IK put on a bent leg with no target moves no joint by more than the tolerance.
* A handle is picked through the mesh in front of it, and its drag bends the leg.
* A chain of three and a chain of two are both made from the two ends selected.
* A view with the handles off draws what it drew before.

**Done when** a leg can be put on IK and posed with the pointer's functions alone, in a headless
test.

### Step 10 — The switch between FK and IK

`constraint::to_ik` and `constraint::to_fk` switch a chain at a frame. Each keys the weight and the
pose it switches to.

* **To FK**: the chain's joints are keyed where IK has them, and the weight is keyed 0.
* **To IK**: the target and the pole are keyed where the chain's own keys put its end and its bend,
  and the weight is keyed 1.
* **The frame before** is keyed as it was, so the switch is between two frames. `over` gives it a
  length in frames.

**Files**: `vertical3d/src/command/constraint/`, `app/constraint/`, `data/vgui.json`, and
[Animation.md](../editor/Animation.md).

**Cases**:

* At the switch, each joint is where it was within the tolerance, both ways, for chains of two and
  three.
* The frames before the switch and after the next key are as they were.
* A switch over 10 frames passes smoothly from one pose to the other.
* It is one undo.

**Done when** an arm swings by FK, plants its hand by IK and swings again, with no jump at either
switch.

### Step 11 — Drivers by a curve

A driver names a property it sets, a property it reads, a curve from one value to the other, and a
weight. `scene/driver/` has the record. `node::DriveNode` stands between an item's own values and
its pose, or its stack.

* **The value** is the property's own plus each driver's, by weight. It is then held in the range
  the property has.
* **The weight is a property**, with a path such as `driver.9.weight`.
* **The source** is an item and a path, or its solved turn about one axis. `animation::Curve` holds
  the mapping, with values where it has frames.
* **The commands**: `driver::add`, `set`, `key` and `remove`. `driver::key` adds a point to the
  curve from the two values shown, so a driver is made by posing.
* **The document** gets schema version 12.

**Files**: `vertical3d/src/scene/driver/`, `scene/node/`, `scene/evaluation/`, `command/driver/`,
`app/driver/`, `store/`, `data/scripts/editor.d.ts`, and [Animation.md](../editor/Animation.md).

**Cases**:

* An elbow bent by IK raises a corrective shape along the curve.
* One number on a group curls fifteen finger joints, and a key on one of them still shows.
* Two drivers add, each by its weight. At weight 0 the property is as it was.
* A driver that reads its own result is refused, through a constraint too.
* An edit to a driven property changes its own value, and is pending and keyed as any edit is.
* A removed item's drivers go and come back with it.

**Done when** a script makes a hand that one number closes.

### Step 12 — Drivers by an expression, and the panel

* **A driver can hold an expression** of step 5 in place of a curve, with a name for each property
  it reads.
* **The properties editor** marks a driven number, shows its own value beside the one shown, and
  lists its drivers with their sources and weights. An expression is typed there, and its failure is
  shown under it.
* **The graph editor** draws a driver's curve on axes of the two values.

**Files**: `vertical3d/src/scene/driver/`, `control/driver/`, `control/GraphEditor`,
`control/PropertiesEditor`, `store/`, and [Scene.md](../editor/Scene.md#panels).

**Cases**:

* An expression over three properties of two items gives its value at each frame.
* One that is not finite leaves the property's own value, and the panel says so.
* A renamed item keeps its drivers, since they name it by id.
* A point of a driver's curve is dragged as a key is, in one undo.
* A document with an expression that does not parse opens, and names the driver.

**Done when** both forms of driver are made in the panel, in a test that drives its rows.

### Step 13 — Clips in the scene and the document

`scene/clip/` has the `Clip`, a named set of curves by item and path, and the `Strip` that places
one. `PoseNode` and `StackNode` take an item's strips as another input.

* **A strip** has a first frame, the part of the clip it plays, a speed, a count of repeats, and the
  curve of its blend with the strip before.
* **The travelling item** of a strip is one it names, such as the hips. A strip has an offset for
  it, and each repeat goes on from where the last one ended. `strip::match` sets the offset so that
  the item stands where the strip before leaves it.
* **Making one**: `clip::from_keys` moves keys of a range of frames from the timeline into a clip,
  and leaves a strip in their place. The motion does not change.
* **Editing one**: `clip::edit` opens a clip, and key commands then act on its curves, on its own
  frames. The other strips do not show meanwhile.
* **A removed item** takes its curves out of every clip, and an undo puts them back.
* **The document** gets schema version 13.

**Files**: `vertical3d/src/scene/clip/`, `scene/node/`, `scene/evaluation/`, `scene/Scene`,
`command/clip/`, `command/Keys`, `app/clip/`, `store/`, `data/scripts/editor.d.ts`, and
[Animation.md](../editor/Animation.md).

**Cases**:

* A range made into a clip and a strip shows the same motion at every frame, and between frames.
* A strip that is moved, trimmed, sped up and repeated plays what its numbers say.
* Two strips that overlap blend as `animation::Mixer` blends the same clips, at each frame.
* A walk of one step, repeated, moves ahead with no slide. A turn that is matched starts where it
  ends.
* A property keyed on the timeline shows those keys under a strip.
* A weight of a constraint and of a driver is keyed in a clip.
* A clip corrected once changes at both of its strips.

**Done when** a script blends a walk into a turn, and every case passes at frames evaluated ahead.

### Step 14 — Clips on the timeline

* **The timeline editor** has a row for the strips of the selected items. A strip is moved, trimmed
  by its ends and overlapped with another by dragging.
* **An open clip** is named above the ruler, with a button that closes it. The rows, the ruler and
  the graph editor then show its frames and keys.
* **The clips of the scene** are in a list, from which one is placed, renamed or removed.
* **The blend curve** of a strip is edited in the graph editor.

**Files**: `vertical3d/src/control/timeline/`, `control/TimelineEditor`, `control/GraphEditor`,
`selection/`, `data/vgui.json`, and [Animation.md](../editor/Animation.md#the-timeline-editor).

**Cases**:

* Each drag is one undo, and lands on whole frames.
* A drag that would put a third strip over an item stops at the edge of the second.
* With a clip open, Set Key, Delete Keys and a dragged key change the clip and no timeline key.
* The timeline of a scene with no strip has the rows it had.

**Done when** the blend of step 13 can be made by the editor's functions that the pointer calls, in
a headless test.

### Step 15 — Baking

`animation::bake` keys items over a range where they are shown, and then switches off what posed
them. It covers constraints, drivers and strips.

* **What is baked** is the `items` given, or the whole of each skeleton selected.
* **`into` a clip** puts the keys there, and not on the timeline.
* **`keep`** leaves the constraints and drivers on.
* **An angle goes on from the frame before**, so a joint that turns past half a circle does not
  jump.
* **What an export needs** is the same sampling, as a function that gives keys and changes nothing.

**Files**: `vertical3d/src/command/bake/`, `scene/bake/`, `app/clip/`, `data/vgui.json`, and
[Animation.md](../editor/Animation.md).

**Cases**:

* After a bake each joint stands where it did at every whole frame, within the tolerance.
* The bake is one undo, which puts back the curves, the switches and the strips.
* A joint under a group that moves, and one scaled unevenly, are baked where they can be. A shear
  that is lost is named.
* Blend weights that a driver sets are baked.

**Done when** the cat's legs, on IK, are baked and the constraints removed with no change to a
picture.

### Step 16 — Clips and constraints in files

* **An export bakes** what constraints, drivers and strips pose, through step 15. The timeline is
  one animation, and each clip another under its name.
* **A clip in a file** is baked with the constraints running, since a foot it does not key is held
  by IK.
* **`constraints: true`** keeps them in a glTF file, with each target among the skin's joints, and
  the clips then hold the weights' keys. A driver is always baked.
* **USD** gets the timeline alone, baked, and a note names the clips.
* **An import** reads each clip of a file as a clip of the scene, and a skeleton's constraints as
  constraints. A file with one animation goes on the timeline, as now. A kind the editor does not
  have is left out with a note.

**Files**: `vertical3d/src/scene/exchange/`, in directories of their own, `document/Import`,
`app/project/Files`, and [Files.md](../editor/Files.md#the-scene-an-export-writes).

**Cases**:

* The baked file, read by the games' loader, puts each joint where the editor does at every frame.
* The file that keeps its constraints does too, solved by `animation::solve()`.
* A walk and a turn are two animations, and the engine's mixer blends them as the strips do.
* Each file, imported, gives the clips, the constraints and their order.
* A scene with none of these is written to the bytes it was before, in glTF and USD.

**Done when** the cases pass in both formats.

### Step 17 — The cat walks

* **`cat.ts`** puts the legs on IK, with each target keyed. The trigonometry goes. It gains two
  clips, a walk and a turn, and a shot in which the walk blends into the turn.
* **The diorama** plays the exported clips through its mixer, and blends them as the shot does.
* **A hind leg** uses the chain of three, and a foreleg the chain of two.

**Files**: `vertical3d/data/scripts/examples/cat.ts`, `vertical3d/tests/`, `demos/diorama/`, and
[Demos.md](../Demos.md).

**The milestone's check**, in headless tests that run the example:

* While a foot is down, its joint moves less than a tolerance the step states, at every frame and
  half way between frames, in the walk and through the blend.
* The baked glTF puts each joint where the editor does, in the clips and in the blend.
* The same holds for the file that keeps its constraints.
* The diorama's cat, stepped as the demo steps it, stands where the editor's does at the same times.
* A render by moya of a frame in the blend matches one of the baked scene.

**Done when** the check passes.

### Step 18 — The documents

* **The manual** gets a page on posing with IK and constraints, one on drivers and one on clips.
  Menus.md, Bindings.md and Commands.md have the new entries.
* **The reference documents** are read once more against the code.
* **The changelog** names the features.
* **The roadmap.** The milestone's page moves to `docs/roadmap/completed/`. The pages that name it
  are brought up to date, with CO6's and CO7's account of what exists.

**Files**: `docs/manual/editor/`, `docs/editor/`, `docs/SUMMARY.md`, `docs/roadmap/` and
`CHANGELOG.md`.

**Done when** the gates and `node scripts/docs.ts` pass.

## Room for CO6 and CO7

[CO6](../roadmap/cutout/co06-ConstraintsLive.md) puts constraints on a figure, and
[CO7](../roadmap/cutout/co07-PlayingAsAGamePlays.md) plays a figure's clips through the mixer. Both
use what this plan makes:

* **The list takes 2D joints as it is.** A figure's constraints are those of the list that pose its
  joints, in their order. A skin of a figure can own one by its id. CO6 lifts the refusal of 2D
  joints.
* **A kind is a class**, so mapping, path, physics and slider constraints are further kinds. Each is
  translated to the engine's solver of its name.
* **The solve is the engine's**, so a figure's group is given to `rig::solve()` in the same node.
* **Physics reads its last step.** A node can declare an input at an earlier time, which CO6 needs
  for a spring. Nothing here assumes that a frame depends on itself alone.
* **The chain of step 2 has a rig's form**, and step 4 gives both forms a place in the file.
* **A clip holds whatever a curve can.** When [CO5](../roadmap/cutout/co05-KeysARigNeeds.md) keys
  attachments and events, they go in a clip by the same names.
* **A figure's clips are those whose curves are of its joints.** CO7's layers play those. The time a
  pair of clips takes to fade is kept by the figure, and not by a strip.
* **The preview stays apart.** A strip has no layer, mask or additive setting, so CO7 is free to
  give those to its own preview.

## What this plan leaves out

* **Animation layers**, as the milestone says. ADR-0120 names them as a reason to look again at how
  a pending edit works.
* **Mapping, path, physics and slider constraints.** CO6 brings them, and they then serve 3D joints
  too. A driver does what a mapping does in the editor.
* **Full body IK, and limits on how far a joint turns.**
* **A clip moved to another character** by joint names or proportions.
* **A switch keyed on and off.** Its weight does the same.
* **Drivers in a file.** They are baked, since the engine has none.
* **Constraints in USD.** Every one is baked.
