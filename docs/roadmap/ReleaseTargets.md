# Release Targets

Which plans and milestones each release aims for, from 0.4.0 to 1.0.0, and what 1.0.0 needs. It is
for whoever decides what each lane works on next.

These are targets. They have no dates, and a release holds no work back: a step that is ready goes
in whichever release is next. The order matters more than the numbers.

## What 1.0.0 means

**1.0.0 is feature completeness.** Two reference projects can be made from start to finish with a
release:

- [the reference film](https://github.com/farrcraft/vertical3d-v1-reference-project), made in the
  editor and rendered by moya, with no Blender.
- [the reference game](https://github.com/farrcraft/vertical3d-v1-reference-game), played in the
  film's world and built on the api.

Each project keeps a feature matrix in its `docs/feature-matrix.md`. A row says what the project
needs, whether it is a "must" or a "should", and whether it works yet.

1.0.0 is released when all of these hold:

- Every "must" row of both matrices works, tested on a release.
- Every "should" row works, or the owner has waived it.
- The film renders from start to finish, and the game's last milestone can be played through.
- [Cut-out authoring](CutOutAuthoring.md) is done, by its own check.
- The [MoyaMetal](../plans/MoyaMetal.md) plan is done.
- No review finding is open in [TODO.md](../TODO.md#known-review-findings).

Background: [ADR-0353](../adr/project/0353-releases-1-0-0-means-feature-completeness.md)

## What the projects need

M numbers are milestones of [ProductionSuite.md](ProductionSuite.md), RT of
[RealtimeRendering.md](RealtimeRendering.md), CO of [CutOutAuthoring.md](CutOutAuthoring.md) and GP
of [GamePlay.md](GamePlay.md).

- **Both**: M3, M7 and M8.
- **The film must have** M4, M5, M10, M12, M13 and M14, M17's denoising without flicker, and
  M15's fog over a whole scene. Its scale, or a "should" row, asks for M9, M11 and the rest of M15.
- **The game must have** RT1 to RT6, RT8, GP1 and GP2. RT7, RT9, RT10, GP3 and M20's levels of
  detail are wanted too.
- **Neither needs** M16, M19, M21, most of M18, or the MoyaOptix plan. They are not part of 1.0.0's
  check.

## How the lanes are filled

Work runs in two lanes, and two steps that change the same files cannot run at once. Nearly every
production milestone changes the editor.

- **Lane 1 is the editor. Lane 2 is moya, realtime rendering and the libraries.**
- **Lane 2 takes the library half of an editor milestone** where it can, because lane 1 has the
  longer path to 1.0.0.
- **Four plans have no release**: [CiPackagesAndTiers](../plans/CiPackagesAndTiers.md),
  [MoyaGpuReleases](../plans/MoyaGpuReleases.md), [MoyaOptix](../plans/MoyaOptix.md) and
  [MacosHomebrew](../plans/MacosHomebrew.md). They fill gaps in either lane, and no release waits
  for them.
- **Each release takes from [TODO.md](../TODO.md)**: the review findings open when it starts, and a
  batch from the areas its lanes work in. An entry that a reference project hits goes first.

## The releases

| Release | Lane 1 | Lane 2 |
|---|---|---|
| 0.4.0 | [CutOutRigs](../plans/completed/CutOutRigs.md), [JointsAndSkins](../plans/completed/JointsAndSkins.md) and [EvaluationAndDeformers](../plans/completed/EvaluationAndDeformers.md), split between both lanes by directory | The same three plans |
| 0.5.0 | [CO2](../plans/completed/ImagesIn.md), [CO3](../plans/completed/MeshesFromImages.md), [CO4](../plans/completed/FigureWeights.md), then [M8](../plans/ConstraintsAndClips.md) | A reader of layered images for CO2, then MoyaMetal, with [RT1](../plans/completed/LightAboveWhite.md) while Metal waits for a run on a Mac |
| 0.6.0 | CO5, CO6, then M4 | RT2, M3's material evaluation and its comparison with moya, RT3, CO8's atlas packing, GP3 |
| 0.7.0 | CO7, CO8, then M5 | RT4, RT5, RT6 |
| 0.8.0 | M10, M3's editor half, then M9 | M12's library half, RT7, RT8 |
| 0.9.0 | M12's editor half, then M13 | GP1, GP2, RT9, RT10 |
| 0.10.0 | M14, then M15 | M17's denoising without flicker, M15's fog over a whole scene, M20's baking and levels of detail |
| 0.11.0 | M11, then M20's editor half | What the two projects have reported |
| 0.12.0 on | What the two projects report | What the two projects report |

- **0.4.0** tags a candidate first. A release builds every package from source, so the candidate
  also shows that every package can still be downloaded.
- **0.5.0** may end before MoyaMetal does. If lane 1's four milestones take too long, M8 moves to
  0.6.0, ahead of CO6.
- **0.12.0 on** is as many releases as the projects need. Each fixes what they report while the film
  is rendered and the game is finished.
