# Draw curves

`Curves` draws thin ribbons or round tubes along lines or smooth curves. Use it for hair, grass,
wires and lines.

## Draw a curve

```
Format 160 120 1
PixelSamples 8 8
Projection "perspective" "fov" [40]
Clipping 0.1 100
WorldBegin
LightSource "ambientlight" 1 "intensity" [0.3]
LightSource "distantlight" 2 "to" [0 0 1]
Surface "matte"
Color [0.9 0.9 0.3]
Curves "linear" [3] "nonperiodic" "P" [-1.5 -1 5  0 1 5  1.5 -1 5] "constantwidth" [0.05]
Color [0.3 0.8 0.9]
Basis "catmull-rom" 1 "catmull-rom" 1
Curves "cubic" [6] "nonperiodic"
    "P" [-1.5 0 5  -1.5 0 5  -0.5 0.8 5  0.5 -0.8 5  1.5 0 5  1.5 0 5]
    "width" [0.02 0.1 0.1 0.02]
WorldEnd
```

The yellow curve is a thin inverted V. The blue curve is a wave that is thick in the middle and
thin at each end.

The arguments of `Curves`:

1. `"linear"` joins the points with straight lines. `"cubic"` draws a smooth curve through
   them, shaped by the current `Basis`.
2. A list with the number of points in each curve. `[3]` is one curve of three points, and
   `[2 5]` is two curves, of two and five points.
3. `"nonperiodic"` for an open curve, or `"periodic"` for a closed one.
4. `"P"`, three numbers for each point, in the order of the curves.
5. The width: see [Width](#width).
6. The profile, for a round curve: see [Round or flat](#round-or-flat).

Any other type or wrap is an error, and moya stops reading the file.

## Choose the basis of a cubic curve

`Basis` sets how a cubic curve's points shape it, for the curves that follow:

```
Basis "catmull-rom" 1 "catmull-rom" 1
```

Give the basis twice, once for each direction of a surface. A curve uses the second. Each name
is followed by its step, the number of points from one segment to the next, from 1 to 4.

| Basis | Usual step | The curve |
|---|---|---|
| `"bezier"` | 3 | Passes through every third point, and the points between pull it |
| `"b-spline"` | 1 | Passes near the points, smoothly |
| `"catmull-rom"` | 1 | Passes through every point but the first and the last |
| `"hermite"` | 2 | Each pair of values is a point and a tangent |
| `"power"` | 4 | The values are the coefficients of a polynomial |

The basis is the one in force at the `Curves` request. It is bezier with step 3 by default. A
basis given as 16 numbers, rather than by name, is logged, and the curves after it are drawn as
bezier.

A nonperiodic cubic curve of n points has `(n - 4) / step + 1` segments. In the example, the
first and last points are repeated so that the catmull-rom curve reaches the ends.

## Width

- `"constantwidth" [w]` gives every curve in the request the width w.
- `"width"` gives a width at each end of each segment. A linear curve of n points has n widths.
  A nonperiodic cubic curve has one more width than it has segments. A width for each point in
  `"P"` is also read.
- With neither, the width is 1.

The width is the ribbon's full width, or the tube's diameter, in object space, as the points are.
A width given at each end of a segment changes evenly along it.

## Round or flat

`"profile"` gives every curve in the request its shape:

```
Curves "linear" [2] "nonperiodic" "P" [-1.5 0 5  1.5 0 5] "constantwidth" [0.5]
    "constant string profile" ["round"]
```

- **`"flat"` is a ribbon that faces each ray.** It is the default. Use it for lines, and for
  curves too thin to show their shape.
- **`"round"` is a tube**, with a rounded end where the curve starts and ends. Light falls off
  around it as it does around a wire. Use it for wires and cables seen close.

**MaterialX's hair node expects a round curve.** `ND_chiang_hair_bsdf` describes light that
reflects off a round fibre and passes through it. moya renders hair darker than that node
describes, and round hair more so than flat, so a thick lock can look dark and grainy. Try both
shapes. [scenes/gallery-hair.rib](scenes/gallery-hair.rib) is flat for that reason.

Write the declaration `constant string` as shown, because `profile` is moya's own parameter. Any
other profile is logged, and the curves are flat. Both shapes cover the same part of the picture,
so changing the profile changes only the shading.

In a USD file it is the other way round: curves are tubes unless they have normals, and
`string primvars:moya:profile = "flat"` makes them ribbons.

## What curves do not do

- **A flat curve always faces the ray.** `"N"` does not turn it.
- **A curve does not glow** under `AreaLightSource` or `PxrMeshLight`.
- **A curve is not displaced.**
- **A `Curves` request whose counts do not fit is not drawn**, and the log says so. That is a
  count of points that does not add up to `"P"`, a curve too short for one segment, or widths of
  neither count above.
