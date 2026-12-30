# M14. Grooming

Milestone 14 of the [production suite roadmap](../ProductionSuite.md). The editor gains grooming:
guide curves on a surface, hair interpolated between them, and clumping and noise. A groom follows
its surface as the skin deforms, which a groom read from a cache cannot do.

- **Gated by**: nothing.
- **Needs**: [M7](../completed/m07-JointsAndSkins.md), for a deforming skin, and
  [M12](m12-Caches.md), for grooms read in and their rendering.
- **Leads to**: nothing.

## What exists

- **moya renders hair.** Its curves are flat or round, and a round curve is swept by a sphere.
  Hair scatters by Chiang's model. [offline/Materials.md](../../offline/Materials.md) describes
  the BSDF.
- **The editor has curve items** of `api/curve`'s types: Bezier, Catmull-Rom, NURBS and poly
  curves. [api/Curves.md](../../api/Curves.md) describes them.
- **Nothing in the tree grooms.** There are no guides, no interpolation over a surface, and no
  clumping or noise.

[ADR-0247](../../adr/offline/0247-offline-hair-scatters-by-chiangs-model.md) and
[ADR-0211](../../adr/offline/0211-offline-a-round-curve-is-swept-by-a-sphere.md) decide moya's
side.

## What it needs

- **Guide curves** rooted on a mesh's surface, placed and combed in the views.
- **Interpolated hair**: many curves generated between the guides, by density over the surface.
- **Modifiers**: clumping, noise, length and width, painted or set over the surface.
- **Grooms that follow the surface**, as an evaluator of
  [M6](../completed/m06-EvaluationAndDeformers.md) on a skin of [M7](../completed/m07-JointsAndSkins.md).
- **Rendering**: hair sent to moya as curves with widths and motion, with the hair BSDF.
- **Export**: a groom written as Alembic curves and as USD basis curves.

## Decisions

None. Grooming in the editor follows from the
[survey](../ProductionSuiteSurvey.md#grooming): every closed groomer lives inside a closed DCC. A
choice that turns out to be hard to reverse, such as how a groom stores its guides, gets an ADR in
the milestone's plan.

## Done when

The cat's fur, groomed in the editor, follows its skin through the walk and renders with moya's
hair BSDF.
