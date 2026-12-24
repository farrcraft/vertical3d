# Entities and components

This page is for someone writing an app against the api. It covers how the tree uses
[EnTT](https://github.com/skypjack/entt/wiki/Crash-Course:-entity-component-system): the
registry an app's entities live in, `ecs::System`, the shared components in `api/ecs`, and
drawing entities between simulation steps. How entities are drawn is in
[rendering/](rendering/README.md). Terms are defined in the [glossary](README.md#glossary).

- [The registry](#the-registry)
- [Systems](#systems)
- [Components](#components)
- [Drawing between steps](#drawing-between-steps)
- [How entities are drawn](#how-entities-are-drawn)
- [Notes](#notes)

## The registry

`v3d::engine::Engine` holds one `entt::registry` by value. An app's engine subclass reaches it
through `registry()`, which is protected and returns it writable. Nothing outside the subclass
reaches it directly, so the subclass passes the registry to whatever else needs it: a pointer for
a system, a reference for the render functions.

An entity's components are added by the class that owns the entity's id, and read back through
the registry. Here `Position2D` is one of pong's own components:

```cpp
registry().emplace<Position2D>(id_, glm::vec2(0.0F));
...
auto& position = registry().get<Position2D>(id_);
position.value += velocity * step;
```

Use `try_get` when a component may be missing. odyssey's renderer uses it to draw the player
only when the player has a position.

`api/ecs` (`v3dlib_ecs`) depends on `api/animation`, `api/type`, glm and EnTT, and on no
device. Game rules written over it can be tested headless.

### Holding an entity across frames

**A stored `entt::entity` can come to name a different entity.** EnTT reuses a destroyed
entity's index for the next one it creates, with a new version. Hold an entity that may be
destroyed while you hold it in a `v3d::ecs::Ref`:

```cpp
v3d::ecs::Ref selected_;
...
selected_.set(clicked);
...
const entt::entity target = selected_.get(registry());   // entt::null once it is destroyed
if (target != entt::null) { ... }
```

- `get()` compares the stored version with the registry's, so it reads `entt::null` even after
  the index has been reused.
- `clear()` holds nothing, as does a default `Ref`.
- **A `Ref` is for view state**: a selection, an inspector's target, the entity a camera follows.
  A container the game rules keep, such as a turn order, holds plain entities. Whatever destroys
  an entity removes it from such a container, and a `Ref` there would hide a missed removal.

## Systems

`v3d::ecs::System` ([api/ecs/System.h](../../api/ecs/System.h)) is a registry pointer and one
pure virtual function:

```cpp
virtual bool simulate(float step) = 0;   // seconds, one fixed step
```

A system runs on the fixed simulation step, so call it from the engine's `simulate()`. odyssey's
`system::Movement` is the subclass in the tree. Nothing else in the api schedules systems; the
app calls them in the order it chooses.

## Components

### Shared components

The components in [api/ecs/component/](../../api/ecs/component/) are the ones more than one app
can use. All are in `v3d::ecs::component`.

| Component | What it is |
|---|---|
| `Transform` | Where a thing stands in a 3D world: a position, a quaternion and a scale. It is `type::Transform`. |
| `Mixer` | The animation clips an entity is playing, on layers, with their fades, and the springs of its skeleton's constraints. |
| `Figure` | A cut-out figure: its rig and skin, the clips it is playing, and the springs of its rig's constraints. |
| `Emitter` | A particle effect carried by an entity, and the particles it has made. |

Each is a plain value. Write its fields directly; there are no setters. `Transform`,
`Mixer` and `Figure` each have an `interpolate()` beside them, so they can be drawn between steps.

### Your own components

A component does not need to live in `api/ecs`. Define the rest beside the app's own code. pong
keeps `Position1D`, `Position2D`, `Color3`, `Score`, `Travel`, `Offset`, `PaddleSize`, `Size` and
`Direction` in [demos/pong/src/component/](../../demos/pong/src/component). Its two positions
each have an `interpolate()` beside them, so the engine can draw them between steps. Any type
works as a component: odyssey's player stands on a `grid::TileCoord`, the type its pathfinding
already uses.

### Transform

`Transform` ([api/ecs/component/Transform.h](../../api/ecs/component/Transform.h)) is the
position of a thing's origin (a sprite's feet, a mesh's own origin), its rotation and its
scale. It is the same type an editor item's placement is.

- `aboutY(radians)` builds a turn about `+Y`, for a world that turns about one axis. A positive
  angle turns `+Z` towards `+X`.
- `matrix()` and `interpolate()` are described in [Types.md](Types.md#transform).

`Transform` is for things drawn in a 3D world. A 2D game such as pong defines positions of its
own.

### Mixer

`Mixer` ([api/ecs/component/Mixer.h](../../api/ecs/component/Mixer.h)) holds the animation clips an
entity is playing. Its `mixer` is an [`animation::Mixer`](Animation.md#mixer), which plays clips on
layers, with fades and queues. Its `clips` are the model's clips and its `skeleton` the model's
skeleton, both shared by every entity that plays the model.

```cpp
const auto& skin = meshes.resolve(mesh)->skin;
component::Mixer playing;
playing.mixer = animation::Mixer(fades);
playing.clips = boost::shared_ptr<const std::vector<animation::Clip>>(skin, &skin->clips);
playing.skeleton = boost::shared_ptr<const animation::Skeleton>(skin, &skin->skeleton);
playing.mixer.play(0, { .clip = walk, .end = skin->clips[walk].duration, .loops = true });
registry().emplace<component::Mixer>(entity, playing);
```

- **`mixer.play(layer, start)`** starts a clip, and **`mixer.queue(layer, start, delay)`** one to
  follow. Playing the clip a layer is already playing changes nothing, so a game can call `play()`
  every step from whatever chooses its clip.
- **`advance(registry, step)`** moves every entity's mixer on by one step, then its
  [springs](#constraints-on-an-entity). Call it in `simulate()`, after the entities have moved. The
  engine has already taken the step's snapshot.
- **`mixer.notices()`** lists what the step did: entries that started, ended or completed a loop,
  and the [events](Animation.md#events) they passed, such as a footstep. Read it after `advance()`,
  as the next step replaces it.
- **`clips` are read for their event keys alone.** With none, the mixer plays the same and reports
  no events. The renderer samples the clips of the entity's mesh.
- **A `Fired` notice names its event by an index** into `Model::events()`. The renderer's
  `MeshRegistry` keeps a model's clips and not its events, so a game that reads events keeps the
  model's list itself.
- **The component plays a model's clips alone.** [`Figure`](#figure) plays a cut-out rig's.
- **An empty entry**, whose clip is `animation::Mixer::none`, draws the skeleton's rest pose on the
  lowest layer. Playing it with a fade fades the old clip out into the rest pose.
- It holds no pose. The renderer samples the pose from the interpolated mixer each frame.
- **`entity::poses()` solves the constraints of the entity's mesh** over that pose, with this
  component's springs. A game that needs the pose itself calls `solve()`.
- Between steps every entry's time, weight and fade are drawn part way, so the pose moves without a
  jump across a fade and across a chain of fades. Call `settle<Mixer>` after replacing an entity's
  `mixer` with another one, because the entries of two mixers cannot be matched.
- Which clip plays, and when it changes, is the game's decision. The api provides nothing that
  chooses a clip.

Background: [ADR-0316](../adr/scene/0316-animation-a-mixer-plays-clips-on-a-stack-of-layers.md)

### Figure

`Figure` ([api/ecs/component/Figure.h](../../api/ecs/component/Figure.h)) is a
[cut-out figure](Animation.md#cut-out-rigs) on an entity. Its `rig` and `clips` are shared by every
entity on the rig. Its `skin` is the index of the skin it shows, and its `mixer` plays the rig's
clips [as a model's are played](Animation.md#a-rig-through-a-mixer).

```cpp
component::Figure figure{ .mixer = animation::Mixer(fades), .rig = rig, .clips = clips };
figure.mixer.play(0, { .clip = walk, .end = (*clips)[walk].duration, .loops = true });
registry().emplace<component::Figure>(entity, figure);
...
component::animate(registry(), step);                                    // in simulate()
...
component::solve(interpolated<component::Figure>(registry(), entity, alpha()), &solved);   // when drawing
animation::rig::parts(*figure.rig, solved, figure.skin, &parts);
```

- **`animate(registry, step)`** moves every figure's mixer on by one step, then its
  [springs](#constraints-on-an-entity). Call it in `simulate()`, after the entities have moved.
- **The game draws the parts**, as
  [LinesAndWorldQuads.md](rendering/LinesAndWorldQuads.md#drawing-a-cut-out-figure) describes. The
  `place` it gives is the matrix of the entity's interpolated `Transform`, the space the springs
  follow.
- **`mixer.notices()`** lists what the step did, as a `Mixer`'s does. A `Fired` notice indexes
  `Rig::events`.
- A skin can change at any time. It is drawn changed for the whole of the step that changed it.
- A figure with no `rig` solves to a pose with no joints. One with no `clips` stands in its setup
  pose, and its constraints still solve.
- Call `settle<Figure>` after replacing an entity's `mixer` with another one.

### Constraints on an entity

A skeleton's or a rig's [constraints](Animation.md#constraints) are shared by every entity that uses
it. What one entity needs of its own is how its physics constraints swing. The
[`animation::Springs`](Animation.md#springing-a-joint) in its `Mixer` or `Figure` hold that.

- **In a step**, `advance()` and `animate()` step the clips, follow the resets the clips key, solve
  the constraints over the pose the clips give, and move each spring on once.
- **The springs follow the entity's `Transform`**, as it stands when the step is taken. Move the
  entities first. An entity with no `Transform` stands at the origin.
- **When drawing**, `realtime::entity::poses()` solves each model again. For anything else,
  `solve(mixer, &solved)` and `solve(figure, &solved)` sample and solve again, and step nothing.
  Give each what `interpolated()` returns. A foot held on a target is then on it in every frame, and
  a tail swings smoothly between steps.
- **In `simulate()`**, `solve()` on the component itself gives the pose at the end of the step, such
  as where a hand is.
- **When an entity is put somewhere else**, call `springs.reset()` to stop its swing or
  `springs.carry()` to keep it, before the next step. Without either, the springs swing as if the
  entity had crossed the distance. `settle<Transform>` alone does not tell them.
- **Wind and gravity** are one `ecs::Forces` ([api/ecs/Forces.h](../../api/ecs/Forces.h)) for every
  entity, given as the last argument of `advance()` and `animate()`. Each is a direction in the
  world. By default the wind blows along x and things fall along -y.
- **A `Mixer` with no `skeleton`** keeps its springs at rest, and `solve()` gives it a pose with no
  joints. The renderer uses its mesh's own skeleton, so it solves the other constraints and draws
  each physics joint at rest. A skeleton or a rig with no constraint costs nothing in a step.
- **A skinned mesh with no `Mixer`** is drawn in its skeleton's rest pose, with the constraints
  solved over it and each physics joint at rest.
- **A game that changes the pose before it is solved**, such as one that moves a target joint to the
  ground, cannot do so through these functions. It samples, steps and solves with
  [`api/animation`](Animation.md#constraints), and `ecs::motion()` gives it the entity's step.

Background: [ADR-0319](../adr/scene/0319-animation-physics-springs-advance-once-per-engine-step.md)

### Emitter

`Emitter` ([api/ecs/component/Emitter.h](../../api/ecs/component/Emitter.h)) holds a
`ecs::effect::Emitter` description and an `ecs::effect::State` with the particles. Construct it
with a seed to make its particles reproducible.
[Animation.md](Animation.md#particle-effects) describes the description fields and the
simulation.

- **`emit(registry, step)`** steps every emitter from its entity's `Transform`: the position is
  the emitter's origin and the rotation turns its spawn shape and direction. An emitter on an
  entity with no `Transform` stands at the origin.
- Call `emit()` from `simulate()` for effects that must be reproducible. A game that does not
  need that may call it from `tick()` with the frame time, and draw its particles at an alpha of
  one. A long frame then spawns all of that frame's particles at once and moves them in one
  large step.
- **Do not snapshot `Emitter`.** Each particle keeps its own previous position, and the renderer
  draws it between steps from that.
- When an effect fires is the game's decision: it sets `description.rate`, or calls
  `ecs::effect::burst()`.
- A particle's look is one texture and one clip per emitter. Smoke rising from a flame is a
  second emitter, on the same entity or a child.

Background: [ADR-0072](../adr/scene/0072-particles-an-emitter-component-owns-its-particles.md)

## Drawing between steps

The loop simulates at 60 Hz and draws at the display's rate. Drawn as simulated, motion snaps
to the last step and judders on a faster display. To draw smoothly, keep each moving value's
state from before the last step and blend towards the current state by `Engine::alpha()`.
[engine/Loop.md](engine/Loop.md#the-loop) explains the loop and alpha.

[api/ecs/Previous.h](../../api/ecs/Previous.h) does this with a second component,
`ecs::Previous<T>`:

| Function | What it does |
|---|---|
| `snapshot<T>(registry)` | Copies every entity's `T` into its `Previous<T>`, adding one if missing, and removes `Previous<T>` from every entity that no longer has a `T`. |
| `settle<T>(registry, entity)` | Makes an entity's previous value equal to its current one. |
| `interpolated<T>(registry, entity, alpha)` | Blends previous to current by `alpha`. An entity with no previous value yet gives its current value. |

The rules:

- **Register each type you draw between steps with `Engine::interpolate<T>()`**, once, in the
  app's constructor or `start()`. The engine calls `snapshot<T>` for it before every
  `simulate()`, before anything moves. Every entity with a `T` is snapshotted whether or not it
  is about to move, so a stopped entity is drawn where it stopped. Call `snapshot<T>` yourself
  only for a registry the engine does not step.
- **Call `settle<T>` after a teleport, once the new value is written.** It copies the value the
  entity has when it is called. An entity put somewhere rather than moved there is otherwise
  drawn sweeping across the screen for one frame, and nothing reports it.
- An entity that loses its `T` and is given one again in a later step is drawn at the new
  value, not blended from the value it lost. One that loses and regains it within one step keeps
  its `Previous<T>`, so call `settle<T>` for it.
- **`T` must be copyable and have an `interpolate(const T&, const T&, float)`** in its own
  namespace, found by argument-dependent lookup. A type without one fails to compile in
  `interpolated()`, rather than snapping silently. `grid::TileCoord` deliberately has none; a
  game that needs a unit to glide between tiles interpolates a position of its own.
- An entity created during a step has no previous value the first time it is drawn, and is drawn
  at its current value.

```cpp
MyEngine::MyEngine(const std::string& path) : v3d::engine::Engine(path) {
    interpolate<v3d::ecs::component::Transform>();
    interpolate<v3d::ecs::component::Mixer>();
    interpolate<v3d::ecs::component::Figure>();
}

bool MyEngine::simulate(float step) {
    // ... move things ...
    v3d::ecs::component::advance(registry(), step);   // every Mixer
    v3d::ecs::component::animate(registry(), step);   // every Figure
    return true;
}
```

pong registers `Position2D` and `Position1D` this way.

Background: [ADR-0060](../adr/scene/0060-ecs-interpolate-from-a-previous-step-component.md)

## How entities are drawn

An entity is drawn from a `Transform` plus one component for each kind of drawing. The drawing
components live in `api/render/realtime/component/`, beside the renderer handles they name, so
`api/ecs` stays free of any device:

| Component | Draws the entity as |
|---|---|
| `realtime::component::Sprite` | An upright quad facing the camera, standing on the transform's position. |
| `realtime::component::Mesh` | A model from a `MeshRegistry`, lit and optionally casting a shadow. |
| `realtime::component::Particles` | The particles of the entity's `ecs::component::Emitter`. |

The api provides the functions that find these entities and draw them, in `realtime::entity`:
`sprites()`, `particles()`, `meshes()` and `casters()`. Each takes the registry and `alpha()`,
and reads `Transform` through `interpolated<Transform>`. An entity whose game registers
`Transform` with `interpolate<T>()` is therefore drawn between steps with no further work.

A sprite ignores its transform's rotation, because a billboard faces the camera. A game shows
which way a sprite faces by choosing its region. A `Sprite` holds the region's texture
coordinates (`uv0`, `uv1`), not the region's name, so a game that reloads a sprite sheet must
look its regions up again and write them back. [rendering/](rendering/README.md) covers these
functions and the components in full.

Background: [ADR-0063](../adr/scene/0063-ecs-draw-from-a-transform-plus-a-component-per-kind.md)

## Notes

- A registry can call a listener when a component is constructed, destroyed or updated. Nothing
  in the tree uses this.
- The `entt::dispatcher` the engine creates is separate from the registry. The engine builds it
  in `initialize()` and hands it to the event router and the input devices. An app that plays
  sound builds an `audio::Player` over the same dispatcher, so a sound event published anywhere
  reaches it.
  See [engine/Audio.md](engine/Audio.md#audio).
