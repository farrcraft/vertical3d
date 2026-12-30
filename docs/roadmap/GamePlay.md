# Game Play: Collision, Movement and Gamepads

What the games half of the api needs, beyond drawing, for a third-person game: a character that
moves through a solid street, played with a gamepad or a keyboard. It is written for whoever decides
what that half of the tree works on next.

The [reference game](https://github.com/farrcraft/vertical3d-v1-reference-game) sets the target.
Each milestone is proved in this tree first, by tests and a demo. The game then takes it from a
release.

The numbers begin with GP, because M and a number names a milestone of
[ProductionSuite.md](ProductionSuite.md), and RT one of [RealtimeRendering.md](RealtimeRendering.md).

| # | Milestone | What it builds | Gated by | Needs |
|---|---|---|---|---|
| GP1 | [Collision shapes](#gp1-collision-shapes) | Solid shapes in the api, and questions asked of a world of them | A library, or the api's own code | Nothing |
| GP2 | [A character that moves](#gp2-a-character-that-moves) | A capsule that walks, slides, climbs steps and falls | Nothing | GP1 |
| GP3 | [Gamepads](#gp3-gamepads) | A gamepad as an input device, bound to commands as keys are | Nothing | Nothing |

GP1 comes before GP2. GP3 can go at any time.

## GP1. Collision shapes

### What exists

- **`api/type/geometry` holds boxes, rectangles, frustums, planes, lines and rays.** An `AABBox`
  says whether it contains a point or overlaps another box.
  [Types.md](../api/Types.md) describes them.
- **There is no sphere, capsule or convex hull**, and nothing sweeps a shape or finds what a shape
  touches.

### What it needs

- **Boxes, spheres, capsules, convex hulls and fixed triangle meshes** as shapes, each placed by a
  transform.
- **A world of shapes** that is asked what a ray hits, what a shape overlaps, and what a moving
  shape meets first, with the point and the normal.
- **A structure that keeps a question's cost low** in a street of thousands of shapes.
- **Layers**, so a question can leave out what it should not meet.
- **Shapes on an entity**, which follow its transform.
- **The shapes drawn over a scene**, for finding mistakes.

[M20](production/m20-BakingLodsAndCollision.md) makes shapes in the editor and exports them with an
asset. This milestone holds what a game does with them, and builds them in code until then.

### Decisions

- **Whether a library answers the questions, or the api's own code does.** A physics library, such
  as Jolt, brings bodies that push each other as well. The api's own code covers only what is listed
  here. Established engines have not been surveyed for it.

### Done when

Tests check each question against answers worked out by hand, for every pair of shapes. A test
world of a few thousand shapes answers a frame's questions in a time its plan records.

## GP2. A character that moves

### What exists

- **No player in the demos is stopped by the world.** voxel's moves freely, because its check
  against the world is empty.
- **The engine steps simulation at a fixed rate**, and draws between steps.
  [Loop.md](../api/engine/Loop.md) describes it.

### What it needs

- **A capsule moved by a wanted velocity** on the fixed step, which stops at what is solid and
  slides along it.
- **Slopes and steps**: it climbs a slope up to an angle, and a step up to a height.
- **Falling, landing and jumping**, and whether it stands on something.
- **Ground that moves** carries it.
- **A third-person camera that does not pass through walls.**

### Decisions

None.

### Done when

A skinned character in a demo walks a street with kerbs, a ramp, stairs and a moving platform. It
never passes through a wall at any speed the demo allows, nor shakes in a corner. The same input
gives the same path at any frame rate.

## GP3. Gamepads

### What exists

- **`api/input` has a keyboard and a mouse.** Each publishes source events, which the binding
  document turns into commands. [Input.md](../api/engine/Input.md) describes them.
- **SDL3 reads gamepads**, and the engine does not start that part of it.
- **`Engine::held()` answers for keys alone**, as on or off. No command carries an amount.

### What it needs

- **A gamepad's buttons as sources** in the binding document, beside keys and mouse buttons.
- **Sticks and triggers as amounts**, with a dead zone, read on the fixed step. One command can be
  driven by a stick or by keys.
- **A gamepad connected or taken away while the game runs.**
- **Rebinding**, saved as a key's is.
- **The game menu worked by a gamepad.**

### Decisions

None.

### Done when

A demo is played from its menu to its end with a gamepad alone. Taking the gamepad away and
connecting it again loses no control. Tests drive it with SDL's virtual gamepad, so CI needs none.

## Not in this roadmap

- **Bodies that push each other**, unless GP1's decision brings them.
- **Cloth and springs**, which the animation library's constraints cover.

## Done when

The three milestones are done, and one demo has a skinned character walking a solid street with a
gamepad.
