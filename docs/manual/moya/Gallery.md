# Gallery

Each picture on this page is a scene in `scenes/`, rendered by moya at 960 by 540 on the
CPU. The line under a picture names its scene and links the page that explains what it shows.

Every scene is a RIB file you can read and render. A scene names each file it reads, such as an
image, an IES profile or an OpenVDB file, by its bare name, and the files are in
`scenes/data/`. moya reads a bare name from the folder you run it from, so render a
scene from that folder:

```
cd docs/manual/moya/scenes/data
moya --file ../gallery-volumes.rib --output volumes.png
```

Most of the scenes take 1024 samples a pixel, and each takes from three to ten minutes in a
Release build on a desktop CPU of 16 threads. Add `--width 480 --height 270` to render one in about
a quarter of the time.

## Materials

![Spheres of clay, chrome, copper, glossy red, blue velvet and tinted metal](images/gallery-materials.png)

Six spheres, each one OpenPBR material. From the left: diffuse with no specular layer, a smooth
and a rough metal, a clear coat over red, and fuzz over blue. The last is a thin film over a
metal, which tints what it reflects. A large rect light, a strip light on the left and a dim dome
light them.

*[scenes/gallery-materials.rib](scenes/gallery-materials.rib). Materials are in
[Materials.md](Materials.md#rendermans-bxdf-and-pattern).*

## Glass

![A glass lens, a clear glass ball and a blue glass ball, each with a bright caustic in its shadow](images/gallery-glass.png)

A lens, a ball and a tinted ball of smooth glass, each marked as a caustic caster, under a point
light behind them. Each focuses the light into its shadow, and the tinted ball's caustic takes
its colour. Caustics and path guiding are on.

*[scenes/gallery-glass.rib](scenes/gallery-glass.rib). Caustics are in
[Caustics.md](Caustics.md#caustics-through-glass).*

## Area lights

![Four posts on a floor, each in its own pool of light, before a wall lit by three scalloped beams](images/gallery-area-lights.png)

From the left, a rect, a disk, a sphere and a cylinder light, each over a post and held to a cone,
so each post casts its own soft shadow. Three small lamps shaped by an IES profile throw a scallop
of light down the wall.

*[scenes/gallery-area-lights.rib](scenes/gallery-area-lights.rib), with `paths.ies`. Area lights
are in [Lights.md](Lights.md#rendermans-lights).*

## A sky

![A clay, a gold, a chrome and a glass sphere on a floor under a blue sky, casting long shadows](images/gallery-dome.png)

A diffuse, a gold and a chrome sphere and a ball of glass, under a dome light that holds a sky
and a distant light for its sun. The camera sees the sky behind them to the horizon. The glass
is a caustic caster, so it focuses the sun into its shadow.

*[scenes/gallery-dome.rib](scenes/gallery-dome.rib), with `sky.exr`. The dome light is in
[Lights.md](Lights.md#rendermans-lights).*

## Many lights

![A grid of small coloured lights over a dark floor, among three white spheres](images/gallery-many-lights.png)

285 small sphere lights in a grid just above a dark floor, among three white spheres that take
the colours around them. For each point, moya chooses among the lights near it, so a picture of
hundreds of lights takes about as long as one of a few.

*[scenes/gallery-many-lights.rib](scenes/gallery-many-lights.rib). Lights are in
[Lights.md](Lights.md), and samples in [Quality.md](Quality.md#pixel-samples).*

## Volumes

![Smoke under a spot light, a glowing fire, and a beam through a ball of fog](images/gallery-volumes.png)

A plume of smoke under a spot light and a fire, each simulated in Blender and read from an
OpenVDB file. The fire glows by the colour of its temperature. On the right, a spot light's beam
shows through a ball of thin fog.

*[scenes/gallery-volumes.rib](scenes/gallery-volumes.rib), with `smoke.vdb`, `fire.vdb` and
`fire.mtlx`. The `Volume` request is in [Rib.md](Rib.md#geometry).*

## Subsurface scattering

![Marble, skin and wax shapes before a dark wall, each glowing where it is thin](images/gallery-subsurface.png)

Marble, skin and wax, each an OpenPBR material with subsurface scattering. A light directly
behind the row shows through each thin part: the marble slab, the ears and the slender candle.

*[scenes/gallery-subsurface.rib](scenes/gallery-subsurface.rib). Materials are in
[Materials.md](Materials.md#rendermans-bxdf-and-pattern).*

## Hair

![Three locks of hair, fair, auburn and dark, before a dark background](images/gallery-hair.png)

Three locks of 400 hairs, each a curve with a hair material, fair, auburn and dark by the melanin
in it. A key light on the left and a light behind them light the locks. The scene takes 400
samples a pixel.

*[scenes/gallery-hair.rib](scenes/gallery-hair.rib). Curves are in [Curves.md](Curves.md).*

## Depth of field and motion blur

![Five spheres on a checked floor, one sharp, beside a pinwheel with blurred blades](images/gallery-camera.png)

Five spheres from near to far through a lens focused on the third, so the rest blur by their
distance from it. The pinwheel stands as far away as the third sphere, so its stick is sharp,
and its blades turn while the shutter is open, so they smear.

*[scenes/gallery-camera.rib](scenes/gallery-camera.rib). Depth of field and motion blur are in
[Camera.md](Camera.md).*

## Displacement

![An orange pumpkin, a white twisted column and a grey rock on a studio floor](images/gallery-displacement.png)

A pumpkin of ten lobes, a column of eight twisted flutes and a rock of fractal noise. Each is a
cube or a stack of boxes as a subdivision surface, shaped by a MaterialX graph that displaces it.

*[scenes/gallery-displacement.rib](scenes/gallery-displacement.rib), with `displaced.mtlx`.
Displacement is in [Displacement.md](Displacement.md).*
