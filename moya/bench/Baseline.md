# moya_bench baseline

`moya_bench` run in the `x64-Release` build at `4f4d8279` with the room with outputs added, with
nothing else running. Compare a change against this table on the same machine, in the same build.
Two runs of one build differ by up to a tenth in the rates, so a smaller difference is noise.

- **Machine:** AMD Ryzen 7 5800X, 8 cores and 16 threads, Windows 11, MSVC 19.51. It has no
  AVX-512, so the table has no row for it.
- **Rays:** 1048576 of each kind, the fastest of three traces. A ray is traced for its nearest
  hit and for whether it meets anything, so each ray is two traversals.
- **Memory:** the hierarchies' nodes, references, instances and keys. The primitives' own points
  are not counted.

| scene | isa | primitives | gather ms | build ms | bytes per primitive | coherent Mrays/s | hit % | incoherent Mrays/s | hit % |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|
| small triangles | sse42 | 1048352 | 158.3 | 1440.4 | 57.5 | 10.87 | 100.0 | 10.32 | 45.9 |
| small triangles | avx2 | 1048352 | 158.3 | 1437.3 | 57.5 | 13.38 | 100.0 | 10.95 | 45.9 |
| large triangles | sse42 | 32 | 0.0 | 1.0 | 47.1 | 8.78 | 71.9 | 6.95 | 48.6 |
| large triangles | avx2 | 32 | 0.0 | 1.0 | 47.1 | 8.80 | 71.9 | 7.27 | 48.6 |
| curves | sse42 | 98304 | 11.6 | 66.3 | 59.5 | 4.12 | 46.1 | 4.04 | 59.2 |
| curves | avx2 | 98304 | 11.6 | 74.9 | 59.5 | 4.30 | 46.1 | 4.15 | 59.2 |
| instances | sse42 | 20000 | 3.0 | 161.1 | 56.8 | 8.61 | 100.0 | 7.96 | 47.3 |
| instances | avx2 | 20000 | 3.0 | 167.7 | 56.8 | 9.88 | 100.0 | 9.39 | 47.3 |
| motion | sse42 | 133120 | 26.3 | 388.9 | 134.1 | 6.24 | 100.0 | 6.49 | 58.1 |
| motion | avx2 | 133120 | 26.3 | 382.3 | 134.1 | 6.40 | 100.0 | 7.00 | 58.1 |

## The lit and textured rooms

The integrator over the lit room and the textured room, run in the same build on the same
machine. Each rate is of the fastest of three timed renders, over the passes alone. The rays are
counted in a fourth render, which also gives the shares of every thread's time in traversal, in
materials' programs and in texture lookups. A program's share holds the lookups it makes. Two runs
differ by up to a tenth in the rates.

| lit scene | isa | primitives | pixels | samples per pixel | Msamples/s | Mrays/s | rays per sample | traversal % | program % | texture % |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| lit room | sse42 | 1048364 | 65536 | 16 | 1.821 | 7.254 | 3.98 | 34.0 | 0.0 | 0.0 |
| lit room | avx2 | 1048364 | 65536 | 16 | 1.705 | 6.793 | 3.98 | 32.6 | 0.0 | 0.0 |
| textured room | sse42 | 1048364 | 65536 | 16 | 0.323 | 1.180 | 3.66 | 4.6 | 82.5 | 81.4 |
| textured room | avx2 | 1048364 | 65536 | 16 | 0.324 | 1.186 | 3.66 | 4.7 | 82.1 | 80.9 |

## The room with outputs

The lit room with the outputs a compositor asks for, run in the same build on the same machine.
They are five light path expressions, a channel for each of two light groups, Cryptomatte layers
of objects and of materials, and a deep file. Each round renders the plain lit room and then the
room with outputs, and each rate is of the fastest of three. The plain room's rate here is from
these rounds, not the table above. The coverage and deep shares are of the time the host takes
after each pass to merge Cryptomatte coverage and to join deep lists.

| outputs | isa | Msamples/s | rate of the lit room % | coverage % | deep % |
|---|---|---:|---:|---:|---:|
| lit room with outputs | sse42 | 1.574 | 93.9 | 1.0 | 1.4 |
| lit room with outputs | avx2 | 1.650 | 94.6 | 1.1 | 1.7 |

## The scenes of media, subsurface and hair

The fog room, the subsurface room and the hair lock, run at `e49b17d9` with them added, on the
same machine in the same build. Each rate is of the fastest of three timed renders, and the
shares are of a fourth, counted, as the lit and textured rooms' are. Tracking's share holds the
traversal, grid lookups and programs it makes. The lit room ran at 1.366 Msamples/s at sse42 and
1.420 at avx2 in the same run, so each scene can be read against it. Two runs differ by up to a
tenth in the rates.

| media scene | isa | primitives | pixels | samples per pixel | Msamples/s | Mrays/s | rays per sample | traversal % | tracking % | grid % | program % | hair % |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| fog room | sse42 | 1048364 | 65536 | 16 | 0.273 | 2.105 | 7.70 | 12.2 | 80.8 | 19.4 | 18.7 | 0.0 |
| fog room | avx2 | 1048364 | 65536 | 16 | 0.297 | 2.288 | 7.70 | 11.1 | 81.5 | 17.3 | 20.1 | 0.0 |
| subsurface room | sse42 | 1048367 | 65536 | 16 | 0.783 | 6.147 | 7.85 | 40.2 | 18.8 | 0.0 | 0.0 | 0.0 |
| subsurface room | avx2 | 1048367 | 65536 | 16 | 0.840 | 6.597 | 7.85 | 38.9 | 19.3 | 0.0 | 0.0 | 0.0 |
| hair lock | sse42 | 81920 | 65536 | 16 | 1.130 | 1.620 | 1.43 | 56.1 | 0.0 | 0.0 | 0.0 | 14.1 |
| hair lock | avx2 | 81920 | 65536 | 16 | 1.151 | 1.650 | 1.43 | 55.6 | 0.0 | 0.0 | 0.0 | 14.2 |

## Edits in a render session

A render session over the painted room, the lit room with a material on its walls, run in the
`x64-Release` build on the same machine with the interactive plan's step 14. Each row is one
build: from nothing, then after one edit of each kind, each sampled to its end before the next.
It gives each part's milliseconds as `Session::lastBuild()` gives them, what the build made
again, and the time from the edit to the session's first picture, which is coarse. The lit room
ran at 1.393 Msamples/s at sse42 and 1.352 at avx2 in the same run.

| interactive | isa | edit | geometry ms | surfaces ms | volumes ms | textures ms | lights ms | filter ms | film ms | rebuilt | first picture ms |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|
| painted room | sse42 | from nothing | 3764.0 | 68.9 | 0.0 | 0.0 | 75.7 | 0.1 | 2.3 | 5 geometries, 1 groups, 1 materials, 4 lights, light tree, volumes, surfaces, filter, film | 3960.6 |
| painted room | sse42 | camera move | 583.8 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 1.7 | nothing | 606.9 |
| painted room | sse42 | instance move | 338.9 | 60.4 | 0.0 | 0.0 | 15.3 | 0.0 | 1.4 | 1 groups, light tree, surfaces | 432.4 |
| painted room | sse42 | material change | 872.6 | 109.3 | 0.0 | 0.0 | 24.0 | 0.0 | 1.8 | 1 materials, surfaces | 1045.9 |
| painted room | sse42 | light change | 451.1 | 85.7 | 0.0 | 0.0 | 30.0 | 0.0 | 1.6 | 1 geometries, 1 groups, 1 lights, light tree, surfaces | 611.0 |
| painted room | avx2 | from nothing | 3823.1 | 58.7 | 0.0 | 0.0 | 81.6 | 0.2 | 2.2 | 5 geometries, 1 groups, 1 materials, 4 lights, light tree, volumes, surfaces, filter, film | 3983.6 |
| painted room | avx2 | camera move | 313.2 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 1.2 | nothing | 328.4 |
| painted room | avx2 | instance move | 316.8 | 57.5 | 0.0 | 0.0 | 15.4 | 0.0 | 1.6 | 1 groups, light tree, surfaces | 409.9 |
| painted room | avx2 | material change | 853.4 | 83.9 | 0.0 | 0.0 | 34.8 | 0.0 | 1.4 | 1 materials, surfaces | 1019.1 |
| painted room | avx2 | light change | 300.5 | 56.2 | 0.0 | 0.0 | 25.2 | 0.0 | 1.8 | 1 geometries, 1 groups, 1 lights, light tree, surfaces | 400.0 |

A camera move builds no hierarchy, surfaces, lights, filter or film. Its time is in the geometry's
lap: the gather places every geometry in new prototypes, and the assembly is laid out again,
though every hierarchy is kept. That is most of the time to a first picture after any edit but a
material change, whose lap also compiles the material.

## The GPU

Each of the tables above on the GPU, run with step 21 of the moya HIP plan in a Release build
with the HIP back end. The machine is the same, with an AMD Radeon RX 6600 and ROCm 10.2. The CPU's
tables were run again in the same build just before, and the rates that ran there are given
against the GPU's below. The rays are in the device's memory before their traces are timed, on
both devices.

| gpu scene | gpu | primitives | gather ms | build ms | coherent Mrays/s | hit % | incoherent Mrays/s | hit % |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| small triangles | HIP on AMD Radeon RX 6600, gfx10-3-generic | 1048352 | 182.9 | 1986.7 | 45.41 | 99.9 | 11.49 | 45.9 |
| large triangles | HIP on AMD Radeon RX 6600, gfx10-3-generic | 32 | 10.1 | 9.8 | 28.54 | 71.9 | 12.55 | 48.6 |
| curves | HIP on AMD Radeon RX 6600, gfx10-3-generic | 98304 | 31.1 | 203.8 | 3.19 | 46.1 | 2.06 | 59.2 |
| instances | HIP on AMD Radeon RX 6600, gfx10-3-generic | 20000 | 9.6 | 222.8 | 27.20 | 99.8 | 6.40 | 47.3 |
| motion | HIP on AMD Radeon RX 6600, gfx10-3-generic | 133120 | 43.4 | 604.9 | 26.49 | 100.0 | 0.22 | 58.1 |

At AVX2 in the same run, the CPU traced these coherent and incoherent Mrays/s: 17.81 and 14.97
through the small triangles, 12.13 and 7.83 through the large, and 4.71 and 4.37 through the
curves. It traced 12.95 and 12.70 through the instances, and 7.90 and 8.49 through the motion. It
met every coherent ray of the small triangles and the instances.

| gpu scene | gpu | primitives | pixels | samples per pixel | Msamples/s | Mrays/s | rays per sample | intersect % | medium % | surface % | shadow % | other stages % |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| lit room | HIP on AMD Radeon RX 6600, gfx10-3-generic | 1048364 | 65536 | 16 | 2.349 | 9.356 | 3.98 | 33.8 | 0.0 | 38.3 | 16.1 | 7.8 |
| textured room | HIP on AMD Radeon RX 6600, gfx10-3-generic | 1048364 | 65536 | 16 | 1.829 | 7.694 | 4.21 | 26.5 | 0.0 | 45.1 | 12.9 | 8.0 |
| fog room | HIP on AMD Radeon RX 6600, gfx10-3-generic | 1048364 | 65536 | 16 | 0.438 | 3.371 | 7.70 | 8.7 | 37.5 | 5.4 | 43.2 | 2.8 |
| subsurface room | HIP on AMD Radeon RX 6600, gfx10-3-generic | 1048367 | 65536 | 16 | 0.472 | 3.705 | 7.86 | 19.5 | 10.9 | 19.2 | 12.5 | 6.4 |
| hair lock | HIP on AMD Radeon RX 6600, gfx10-3-generic | 81920 | 65536 | 16 | 2.115 | 3.032 | 1.43 | 66.6 | 0.0 | 5.0 | 17.4 | 7.1 |

At AVX2 in the same run, the CPU rendered the lit room at 1.557 Msamples/s and the textured room
at 0.300. It rendered the fog room at 0.288, the subsurface room at 0.801 and the hair lock at
0.910. The
stages' shares are of a counted render's passes, each stage timed from its launch to its end.
What they leave of the whole is the host's work between launches. The textured room traces 4.21
rays a sample on the GPU and 3.66 on the CPU, since a path that misses a page of texture is
generated again and traces its rays again.

| outputs | gpu | Msamples/s | rate of the lit room % | coverage % | deep % |
|---|---|---:|---:|---:|---:|
| lit room with outputs | HIP on AMD Radeon RX 6600, gfx10-3-generic | 2.109 | 88.8 | 1.3 | 2.5 |

| interactive | gpu | edit | geometry ms | surfaces ms | volumes ms | textures ms | lights ms | filter ms | film ms | rebuilt | first picture ms |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|---:|
| painted room | HIP on AMD Radeon RX 6600, gfx10-3-generic | from nothing | 2147.1 | 27.0 | 30.5 | 0.0 | 12.3 | 0.3 | 1.6 | 5 geometries, 1 groups, 1 materials, 4 lights, light tree, volumes, surfaces, filter, film | 2233.9 |
| painted room | HIP on AMD Radeon RX 6600, gfx10-3-generic | camera move | 178.8 | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 1.6 | nothing | 192.3 |
| painted room | HIP on AMD Radeon RX 6600, gfx10-3-generic | instance move | 143.5 | 23.4 | 36.2 | 0.0 | 1.1 | 0.0 | 1.5 | 1 groups, light tree, surfaces | 219.1 |
| painted room | HIP on AMD Radeon RX 6600, gfx10-3-generic | material change | 180.7 | 18.1 | 31.5 | 0.0 | 0.0 | 0.0 | 2.0 | 1 materials, surfaces | 246.8 |
| painted room | HIP on AMD Radeon RX 6600, gfx10-3-generic | light change | 169.4 | 25.8 | 31.3 | 0.0 | 9.4 | 0.0 | 1.6 | 1 geometries, 1 groups, 1 lights, light tree, surfaces | 250.3 |

At AVX2 in the same run, the CPU's first picture came 1966.6 ms after nothing. It came 235.5,
235.8, 257.6 and 224.0 ms after a camera move, an instance move, a material change and a light
change. Its volumes took no time. The GPU's take about 31 ms after each edit that makes the
surfaces again, in a room with no volume.

## The parts of a figure

200 rectangles that overlap in one plane, first as cards and then as the parts of one figure. About
fifty lie under the middle. They were run in the `hip-release` build on the same machine, with
nothing else running.

| scene | device | primitives | coherent Mrays/s | hit % | incoherent Mrays/s | hit % |
|---|---|---:|---:|---:|---:|---:|
| cards | CPU, avx2 | 400 | 7.83 | 97.8 | 16.61 | 32.1 |
| figure | CPU, avx2 | 400 | 1.14 | 97.8 | 2.93 | 32.1 |
| cards | HIP on AMD Radeon RX 6600, gfx1032 | 400 | 1.66 | 97.8 | 1.04 | 32.1 |
| figure | HIP on AMD Radeon RX 6600, gfx1032 | 400 | 1.09 | 97.8 | 0.65 | 32.1 |

A ray through the figure looks at every part it meets, so its cost grows with the depth of the
stack.

The same rectangles were rendered under a dome, in front of a floor, at 512 by 512 pixels and 64
samples. As a figure they lie in one plane, and as cards each stands 0.0001 behind the one before.
Each time is the faster of two whole runs of `moya`, in seconds.

| opacity | CPU, figure | CPU, cards | HIP, figure | HIP, cards |
|---:|---:|---:|---:|---:|
| 1 | 14.3 | 8.3 | 18.3 | 6.2 |
| 0.5 | 17.3 | 18.0 | 25.5 | 19.0 |
| 0.1 | 20.5 | 32.4 | 34.0 | 44.3 |

## Blended parts

The same rectangles with blended surfaces, at 256 by 256 pixels and 16 samples. The build and the
machine are the same. A glow passes at least nine tenths of each colour and emits up to a tenth.
A lit part passes nine tenths and reflects the rest as a matte. In the last row every tenth part is
a glow and the others are opaque. Each time is the fastest of three whole runs of `moya`, in
seconds. About 1.6 seconds of each run on HIP is spent before the first sample.

| parts | CPU, figure | CPU, cards | HIP, figure | HIP, cards |
|---|---:|---:|---:|---:|
| opaque | 1.4 | 0.8 | 2.7 | 1.9 |
| of half opacity | 1.5 | 1.5 | 3.0 | 2.9 |
| glows | 37.8 | 14.4 | 50.2 | 17.9 |
| lit | 16.7 | 22.1 | 25.4 | 26.8 |
| a tenth glows | 1.4 | 0.9 | 2.9 | 2.1 |

A path passes every glow under it, about fifty, where it stops at the second or third part of half
opacity. In a figure the ray to each looks again at every part under it, so the time grows with the
square of the depth. Glows among opaque parts add almost nothing.

The noise of one card in front of a light, under a dome of one everywhere, as the relative standard
error of one sample. It was measured at 1024 samples over 64 pixels, on the CPU.

| card | light it sends | relative error of one sample |
|---|---:|---:|
| an opaque matte of 0.3 | 0.3 | 0.17 |
| a matte of 0.6 at half opacity | 0.5 | 0.25 |
| a glow of 0.3 that passes a half | 0.5 | 0.04 |
| a lit part of 0.3 that passes a half | 0.5 | 0.44 |
| a lit part of 0.3 that passes all | 0.7 | 0.43 |

A glow makes hardly any noise, since every path passes it. A lit part takes about three times the
samples of the half-opaque matte for the same error, because its light and what lies behind it are
drawn in turns.

A scene with no blended surface takes as long as before the change. The opaque figure and cards
above were rendered at 512 by 512 pixels and 64 samples by the two builds in turn. On HIP the
fastest times differ by less than a hundredth, and on the CPU by less than three hundredths either
way. The parts of half opacity take about a sixth less, since an opacity that is a constant no
longer looks for a program.

## Surfaces that light nothing

The same rectangles at 256 by 256 pixels and 16 samples, timed as the blended parts are. A painted
part only emits its colour. A marked part has `lightless` set, so no light sample is drawn on it.

| parts | CPU, figure | CPU, cards | HIP, figure | HIP, cards |
|---|---:|---:|---:|---:|
| opaque mattes | 1.5 | 0.9 | 2.8 | 2.1 |
| painted | 1.3 | 0.7 | 2.6 | 1.9 |
| painted and marked | 1.3 | 0.7 | 2.5 | 1.9 |
| glows | 41.1 | 15.8 | 49.5 | 17.7 |
| glows, marked | 40.9 | 15.6 | 49.6 | 17.6 |

The mark costs nothing. A painted part reflects nothing, so a path ends there and draws no light
sample with or without the mark.

A scene with no marked part takes as long as before the change. The opaque figure and cards were
rendered at 512 by 512 pixels and 64 samples by the two builds in turn. On HIP the fastest times
differ by less than a hundredth. `moya_bench` gives the same rates for both builds, within what
two runs of one build differ by.

## Sorting on the GPU

The painted room and the mixed room on the GPU, shaded unsorted and sorted by material. They
ran with step 15 of the moya HIP plan, in a Release build with the HIP back end. The
machine is the same, with an AMD Radeon RX 6600 and ROCm 10.2. Each rate is of the fastest of
three renders, over the passes alone. The rates are of one run, and the last column gives the
sorted rate as a share of the unsorted in each of three runs. The painted room has one material,
so the device does not sort it, and both of its rates are of the same work. Two runs differ by up
to three hundredths in the share, so sorting neither gains nor costs anything measurable on this
GPU in either room.

| sorted scene | gpu | unsorted Msamples/s | sorted Msamples/s | sorted rate of unsorted %, three runs |
|---|---|---:|---:|---:|
| painted room | HIP on AMD Radeon RX 6600, gfx10-3-generic | 2.214 | 2.200 | 99.4, 99.9, 98.6 |
| mixed room | HIP on AMD Radeon RX 6600, gfx10-3-generic | 0.640 | 0.640 | 100.0, 97.8, 101.0 |

## Sampling

Path guiding and manifold walks, each beside a twin with it off, run in the `x64-Release` build
on the same machine with step 22 of the moya guiding plan, on top of `3f953b5d`. Each scene
renders 128 by 128 pixels at 256 samples, and each time is the fastest of three renders over
their passes, which hold the guiding field's updates. The error is the relative mean squared error
of the luminance against a converged picture of 4096 samples, drawn from another frame's numbers.
The last column takes the error to fall as one over the time, and gives it at the twin's time.
The errors are the same on every run, and the times differ by up to a tenth. The lit room ran at
1.253 Msamples/s at sse42 and 1.395 at avx2 in the same run.

| sampled scene | isa | sampling | pixels | samples per pixel | ms | Msamples/s | relative error | relative error at the twin's time |
|---|---|---|---:|---:|---:|---:|---:|---:|
| guided room | sse42 | unguided | 16384 | 256 | 4373.7 | 0.959 | 4.846e-03 | 4.846e-03 |
| guided room | sse42 | guided | 16384 | 256 | 4234.4 | 0.991 | 4.797e-03 | 4.645e-03 |
| guided room | avx2 | unguided | 16384 | 256 | 3778.2 | 1.110 | 4.846e-03 | 4.846e-03 |
| guided room | avx2 | guided | 16384 | 256 | 3975.7 | 1.055 | 4.797e-03 | 5.048e-03 |
| caustic ball | sse42 | unwalked | 16384 | 256 | 3272.1 | 1.282 | 2.210e-01 | 2.210e-01 |
| caustic ball | sse42 | walked | 16384 | 256 | 9507.6 | 0.441 | 1.349e-01 | 3.921e-01 |
| caustic ball | avx2 | unwalked | 16384 | 256 | 3332.4 | 1.259 | 2.210e-01 | 2.210e-01 |
| caustic ball | avx2 | walked | 16384 | 256 | 10428.6 | 0.402 | 1.349e-01 | 4.223e-01 |

Guiding costs nothing measurable here: a guided sample takes as long as an unguided one, within
the noise of the times. It also gains almost nothing: the guided room's error is a hundredth
below its twin's at the same samples, and at the twin's time the two lie within the noise.

Walks cut the caustic ball's error by two fifths at the same samples. A walked sample takes
about three times as long, though, so at the twin's time the walked render's error is nearly
twice its twin's. A sphere light is one a path can meet, so the twin finds the caustic too. The
case walks are for, a point light's caustic, has no twin to compare, since without walks it is
missing.

The same table on the GPU, run in a Release build with the HIP back end on the same machine's
AMD Radeon RX 6600, with ROCm 10.2. Its converged pictures are rendered on the GPU. The lit room
ran at 2.034 Msamples/s on the GPU in the same run.

| sampled scene | gpu | sampling | pixels | samples per pixel | ms | Msamples/s | relative error | relative error at the twin's time |
|---|---|---|---:|---:|---:|---:|---:|---:|
| guided room | HIP on AMD Radeon RX 6600, gfx10-3-generic | unguided | 16384 | 256 | 1738.7 | 2.412 | 4.846e-03 | 4.846e-03 |
| guided room | HIP on AMD Radeon RX 6600, gfx10-3-generic | guided | 16384 | 256 | 1850.3 | 2.267 | 4.830e-03 | 5.140e-03 |
| caustic ball | HIP on AMD Radeon RX 6600, gfx10-3-generic | unwalked | 16384 | 256 | 1903.5 | 2.203 | 2.211e-01 | 2.211e-01 |
| caustic ball | HIP on AMD Radeon RX 6600, gfx10-3-generic | walked | 16384 | 256 | 5112.4 | 0.820 | 1.350e-01 | 3.626e-01 |

The GPU renders each scene in about half the time the CPU takes at avx2, and its errors at the
same samples lie within a hundredth of the CPU's. A guided sample costs about a sixteenth more
than an unguided one, and a walked sample about two and a half times an unwalked one.

## The delegate over stages

hdMoya, the Hydra render delegate, over the scenes written as USD stages, run in the
`x64-Release` build on the same machine with step 22 of the Hydra plan, on top of `9b28f6b0`. The
benchmark is a Hydra host of the delegate, loaded through Plug. A stage makes the benchmark's scene
object for object, but that Hydra makes an instanced prototype a group of its own, so the instances
and motion scenes' placed patches lie one group deeper. The lit room ran at 1.205 Msamples/s at
sse42 and 1.272 at avx2 in the same run.

A sync runs from making the render index over the stage to the end of the index's sync, which
leaves the delegate's scene committed, and is the fastest of three.

| stage | primitives | sync ms |
|---|---:|---:|
| small triangles stage | 1048352 | 83.5 |
| large triangles stage | 32 | 0.6 |
| curves stage | 98304 | 14.5 |
| instances stage | 20000 | 9.4 |
| motion stage | 133120 | 13.8 |
| painted room stage | 1048364 | 97.4 |

The painted room's stage renders interactively on the CPU, with the session's four edits made
through USD, each sampled to its end before the next. Sync is the time from the edit to the end of
the host's sync and execute. The first picture is the first the delegate writes to an 8-bit buffer
of the beauty, which the host reads every millisecond, so it is that coarse. The session's first
picture is a render session's over the same room in the same run, at the same instruction set, as
the editor renders one.

| stage interactive | isa | edit | sync ms | rebuilt | first picture ms | session's first picture ms |
|---|---|---|---:|---|---:|---:|
| painted room stage | avx2 | from nothing | 96.1 | 5 geometries, 1 groups, 1 materials, 4 lights, light tree, volumes, surfaces, filter, film | 2431.9 | 2207.0 |
| painted room stage | avx2 | camera move | 0.6 | nothing | 248.1 | 224.7 |
| painted room stage | avx2 | instance move | 0.7 | 1 groups, light tree, surfaces | 272.4 | 227.5 |
| painted room stage | avx2 | material change | 0.8 | 1 materials, surfaces | 269.2 | 263.2 |
| painted room stage | avx2 | light change | 0.9 | 1 geometries, 1 groups, 1 lights, light tree, surfaces | 276.7 | 273.5 |

Each edit rebuilds what the same edit rebuilds in the session. The delegate's sync of an edit takes
under a millisecond, and its sync of the whole room a tenth of a second. Its first picture comes
within a fifth of the session's after each edit, and about a tenth after nothing. Most of either
is the session's build, which the delegate's render runs too, and most of that is the geometry's lap
that the table of edits above gives.

## OSL

The lit room in OSL and the same room written in MaterialX's nodes, run with step 24 of the moya
OSL plan, on top of `5ab3534a`. They ran in a Release build with OSL, on vcpkg's
`x64-windows-release` triplet, on the same machine. Other programs held about two fifths of the
processor through both runs, so the rates here are not comparable with the tables above. The lit
room ran at 1.250 Msamples/s at sse42 and 1.463 at avx2 in the first run, and at 0.786 and 0.962
in the second. Each rate is of the fastest of three timed renders, and the shares are of a fourth,
counted, as the lit and textured rooms' are. A program's share holds the OSL groups it runs. The
table is of the first run, and its last column gives the OSL room's rate as a share of its twin's
in each run.

| osl scene | isa | primitives | pixels | samples per pixel | Msamples/s | Mrays/s | rays per sample | traversal % | program % | rate of the twin %, two runs |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| OSL room | sse42 | 1048364 | 65536 | 16 | 0.872 | 3.397 | 3.90 | 23.0 | 6.2 | 81.6, 102.9 |
| OSL room | avx2 | 1048364 | 65536 | 16 | 1.031 | 4.015 | 3.90 | 21.2 | 6.5 | 102.8, 83.8 |
| OSL room in MaterialX | sse42 | 1048364 | 65536 | 16 | 1.069 | 4.163 | 3.89 | 24.2 | 6.6 | |
| OSL room in MaterialX | avx2 | 1048364 | 65536 | 16 | 1.003 | 3.906 | 3.89 | 22.4 | 7.1 | |

The OSL room's rate lies within a fifth of its twin's at each instruction set, faster in some runs
and slower in others, so the difference is within what the load on the machine moves. Its
programs take the same share of its time as its twin's, about a fifteenth, and it traces the same
rays a sample.

Each room's materials compiled, the fastest of three, with each shader's compilation from its
source for the OSL room. The first run's milliseconds are given, then the second's.

| compiled | material | shader ms | material ms |
|---|---|---:|---:|
| OSL room | floor | 5.61, 5.59 | 14.45, 23.41 |
| OSL room | walls | 5.58, 5.83 | 17.21, 26.38 |
| OSL room in MaterialX | floor | - | 0.53, 0.55 |
| OSL room in MaterialX | walls | - | 0.33, 0.32 |

An OSL material compiles in 14 to 27 milliseconds, most of it in building its group and having
LLVM compile it, where its twin compiles in under a millisecond. Each shader takes about 6
milliseconds more to compile from its source, once for each material that reads it.
