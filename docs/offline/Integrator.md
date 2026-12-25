# The integrator

This page is for anyone changing how moya builds paths and gathers light. The kernel
side is in `moya/libmoya/kernel/integrate/`, in the namespace `v3d::moya::kernel::integrate`. The
host side is `integrate::render()`, in `moya/libmoya/integrate/`. [Surfaces.md](Surfaces.md)
covers the shading point, [Materials.md](Materials.md) the BSDF a path scatters by, and
[Lights.md](Lights.md) the lights a path meets.

## The path state

A path's state is what one stage hands the next. Its fields are declared once, in
`kernel/integrate/PathState.h`, as `MOYA_PATH_FIELDS`, a list of each field's type and name.

- **Each device lays the state out from the list.** The CPU makes it one structure per path,
  `PathState`, on the thread that runs the path. A GPU makes it one array per field.
- **Stage code reaches a field through `MOYA_PATH(state, field)`**, which reads a member of
  whatever state it is given. Every stage takes the state's type as a template parameter. The
  GPU layer's `gpu::stages::Path` holds a reference to a path's element of each array, so the same
  stage reads either layout.
- **A field is added to the list**, and every layout gains it.
- **The points a guided path keeps are outside the list.** The CPU's `PathState` holds them as a
  member, and a GPU's wave holds them in an array by path, which is empty while the field does not
  train. Stage code reaches them through `verticesOf(state)`, which each layout defines, so a
  render whose field does not train gives a GPU's paths no larger state.
- **A shadow ray has a state of its own**, declared the same way as `MOYA_SHADOW_FIELDS` in
  `kernel/integrate/shadow/State.h`, and reached through the same `MOYA_PATH`. A light sample makes
  it, as [Lights](#lights) says. It holds the shadow ray and the media it starts in. It holds
  the light, what the light sends, and what each scatterer sends towards it. It also holds the
  fields of the path that the light is gathered with: the pixel, the sample, the bounce, the
  wavelengths, the weight, the expressions' state, the throughput and the chances.

The state holds the pixel and the sample, the ray traced next and its cone, the throughput and
the light gathered so far. It also holds the wavelengths, the pixel filter's weight, and the
count of bounces in all and of each kind, a scattering event in a medium being a volume bounce.
Its subsurfaceBounces count the events of its walks below surfaces. The count of bounces in all
holds them too, and no other depth limit counts them.
Its chances are the densities with which it would have been tracked through media at each of its
wavelengths, as [tracking through a medium](Volumes.md#tracking-through-a-medium) says. A
dispersive surface rescales them by its wavelengths' densities, as
[Spectra.md](Spectra.md#dispersion) says. Its
lightChances are those with which a shadow ray would have tracked it through volumes, as
[tracking through volumes](Volumes.md#tracking-through-volumes) says. Last, it holds the
last BSDF or phase function sample's density and whether it was specular, and the point it was
drawn at with its shading normal and its set of linked lights. Its coverage is one once the
camera ray has met something, as [Coverage](#coverage) says. Its media are the closed surfaces
it is inside, as [nested media](Volumes.md#nested-media) says.

Background: [ADR-0212](../adr/offline/0212-offline-the-path-state-is-declared-once-laid-out-per-device.md)

## Where a path draws its numbers

Each draw takes its dimension of the sampler from a fixed place, in `kernel/integrate/Dimensions.h`.

- **The camera's draws come first**: the pixel filter's offset, the point on the lens, the time
  and the wavelengths.
- **Each bounce has a block of `kBounceDraws` dimensions**, and each draw has a fixed place in it.
  The draws are the BSDF's direction, Russian roulette, the light a light sample draws, the point
  on it, a mesh light's triangle, and the BSDF's choice between reflecting and transmitting. The
  last decides what the bounce's ray passes through where surfaces are cut out, and the camera's
  ray takes the first bounce's.
- **`bounceDimension(bounce, place)`** gives a draw's dimension. Any stage then draws its numbers
  from the pixel, the sample, the bounce and the place alone.
- **A scattering event in a medium draws from its bounce's block** as a shading point does. The
  phase function's direction takes the BSDF's direction, and its lobe the BSDF's choice. Its
  light sample and Russian roulette take their own places.
- **Each event of a walk below a surface draws from a block of its own**, since the count of
  bounces in all counts it. A walk's events take the blocks after the bounce that entered the
  surface, so a walk of any length draws numbers apart.
- **A collision in a medium takes its numbers from a hash**, `collisionDraw()`, of the pixel in
  the image, the sample, the bounce and the collision's count within the bounce. A path meets a
  count of collisions no block could hold a place for. The numbers are the same on every run, but
  they do not gain from the sampler's stratification.

## The stages

`kernel::integrate::paths` is the kernel function a launch runs for each pixel. For each sample of
the pass, from `first`, it runs `generate()` and then `trace()`, and adds the sample to the pixel
in index order. Each stage after generate is a function that takes the path's state and gives the
stage that runs next, as `Stage` in `kernel/integrate/Stage.h` names it. `trace()` runs them back
to back on one thread, from intersect, until a stage gives `Stage::Ended`.

- **Generate** draws the sample's place in the pixel from the pixel filter, with the filter's
  weight, and its point on the lens, its time and its wavelengths. Its ray and its cone are the
  camera's.
- **Intersect**, `intersect()`, traces the ray through the traversal the launch was built with,
  passing through what is cut out as [Surfaces that are cut out](#surfaces-that-are-cut-out) says,
  and keeps the hit in the path's state. In a scene with a medium or a volume, the medium stage
  runs next. Otherwise the surface stage does, or the leave stage when the ray met nothing.
- **Shade a medium**, `shadeMedium()`, tracks the path through the medium it is in, up to the hit,
  as [tracking through a medium](Volumes.md#tracking-through-a-medium) says. A path that scatters
  there traces its new ray next, and one the medium absorbs ends. One that reaches the hit goes on
  to the surface stage, or the leave stage.
- **Leave the scene**, `leaveScene()`, gathers the path's share of the dome lights and the distant
  lights its ray meets, as [Lights](#lights) says, times its throughput, and ends the path.
- **Shade a surface**, `shadeSurface()`, turns the hit into a shading point, with the footprint the
  path's cone makes there. A path whose ray meets a light's shape gathers its share of the
  radiance the light sends back along it, times its throughput, and ends there. A path whose ray
  meets a geometry a mesh light makes emit gathers its share of what the light emits, and goes on
  to scatter there. At a shading point, a path gathers a light sample, as [Lights](#lights) says,
  and then scatters, and traces the ray it leaves by next.
- **Scatter** draws a direction from the BSDF at the shading point. The throughput is multiplied by
  the sample's projected value over its density, both of the closure that drew it alone, as
  [Materials.md](Materials.md) says. A specular sample's holds no cosine, and the
  path marks the sample specular. The ray that leaves
  starts from the shading point's leaving point when it leaves on the geometric normal's side,
  and from the shading point on the other side, offset off the surface as
  [Traversal.md](Traversal.md#leaving-a-surface) says. It is an indirect ray, and its cone is the
  one [A ray's footprint](#a-rays-footprint) says leaves.
- **Accumulate** adds the light the path gathered to its pixel, with the filter's weight, and its
  coverage to the pixel's alpha.

A path ends when it leaves the scene, when it meets a light, at a depth limit, when the BSDF
refuses a sample, when a medium absorbs it, or by Russian roulette.

## The stages on a GPU

A GPU runs the same stages, each as a launch of its own over a queue of paths: a kernel on HIP,
and a ray generation program of OptiX's pipeline on CUDA. Both run the GPU layer's one schedule.

- **A pass runs in waves.** A wave is a block of the pixels still sampling, in the order the film's
  pixels run, times the pass's samples. A pixel adaptive sampling has stopped has no path in any
  wave. The number of paths in flight is sized from the device's free memory, and capped. While
  the guiding field trains, the points each path keeps count in its size.
- **Each path writes what it adds into a slot of its own**, with its records. Accumulate is a
  final kernel that adds each pixel's slots to the film in index order. The film's sums are then
  taken in the CPU's order, and the picture is the same on every run. A path's state is its
  slot: accumulate reads its light, weight, wavelengths and coverage.
- **What a path records in the film's channels is kept in its slot**: its first hit, a denoiser's
  features and the light its light path expressions match. The slot is laid out as a pixel of the
  film, and starts as the film's pixels start. Accumulate merges each pixel's slots into the film
  in index order, by each channel's combine, so a closest, least or most channel holds the CPU's
  value. A mean or a sum adds a path's sum, so a channel a path adds to more than once, as an
  expression may, differs from the CPU's by rounding.
- **A path writes what its camera sample covers in its own record**, as on the CPU, and accumulate
  adds the light it gathered. A pass empties every record before its waves, so a pixel that has
  stopped records nothing.
- **The kernels** are generate, intersect, shadow, shade a surface, shade a medium, leave the scene
  and accumulate. A shadow ray is traced by the traversal's `any`.
- **A wave runs in steps.** Generate puts each path of a pixel still sampling on the list to
  intersect. Each step then runs intersect, shade a medium, shade a surface, leave the scene and
  shadow, each over the whole of its list. A stage appends each path to the list of the stage it
  gives next. A wave ends when no path is left to intersect.
- **A light sample's shadow ray is appended to the wave's shadow rays**, by the GPU layer's
  `cast()`. The shadow stage traces each in the step that made it, and adds its light to its path
  before the path runs another stage, so a path gathers its light in the CPU's order.
- **A path whose texture lookup missed a page runs no further.** Once a wave's steps end, the
  host loads the pages its paths requested, and the wave generates the paths that missed again
  and runs steps again, as [Textures.md](Textures.md#textures-on-a-gpu) says. Accumulate runs once
  no path of the wave has missed.
- **A path that records its pixel's trail traces its shadow rays at once**, as the CPU does, so the
  light a light sample gathers is recorded before the bounce the path goes on by. Only a pixel's
  sample zero records a trail.
- **A guided path keeps the light its shadow rays gather in the points it kept after them.** While
  the field trains, the wave holds, beside each shadow ray, how many points its path had kept when
  it took the light sample. The shadow stage adds the ray's light to what each point kept after
  that had gathered, since on the CPU the light reached the path before those points were kept.
  A path generated again keeps its points from none.
- **Accumulate trains the field** from each path's points, while the field trains, once every
  shadow ray of the wave has added its light.
- **A queue is a count and a list of paths**, which a stage appends to by an atomic. The order of a
  queue never reaches the picture, since each path writes only its own slot.
- **Paths waiting to be shaded are sorted by material**, so that neighbouring threads shade the
  same material. A path that joins the surface list counts itself into the bucket of its hit's
  material, read from the hit's face and instances alone. A hit of no material has a bucket of
  its own. One thread then sums the counts into where each bucket starts, and a kernel places each
  path at its bucket's next place in a sorted list, which the surface stage runs. A thread's place
  never reaches the picture, so the bytes are those of an unsorted render.
- **Only a scene of at least two materials is sorted.** The sort adds two launches to every step,
  which a scene of one material never gains back. A wave is sorted as one run. Cycles also groups
  the buckets by runs of neighbouring paths, so that a sorted path's state lies near its
  neighbours'. On an RX 6600 that was slower than one run, at runs of 16384 and of 65536 paths.
- **Tracking through a medium and a walk below a surface** each run as a loop within their own
  kernel. A path goes back to the queues between bounces.
- **A manifold walk runs within the surface stage**, as the CPU runs it within a bounce. The
  stage traces the walk's rays through the traversal, and adds the light it finds to its path at
  once, so a GPU gathers a caustic in the CPU's order.
- **A stop is asked between waves.** A pass that stops is dropped whole, as on the CPU.

Background: [ADR-0267](../adr/offline/0267-offline-a-gpu-adds-each-sample-from-its-own-slot-in-order.md)

## A ray's footprint

A path carries a cone, `geometry::Cone`: how wide the area its camera sample covers is where its
ray starts, and how much wider it grows over each unit of distance along the ray. A texture
lookup filters over the area the cone covers where it meets a surface.

- **A pinhole camera's cone** starts with no width, and spreads by a pixel's width over each unit
  of depth. A pixel's width is the screen window's width over the image's width in pixels, at a
  depth of one. A plane square to the camera therefore takes a footprint a pixel wide at every
  pixel.
- **A lens's cone** starts as wide as the lens, and narrows to a pixel's width at the depth in
  focus. It widens again beyond, as a defocused point's blur does.
- **An orthographic camera's cone** is a pixel wide and does not spread.
- **At a hit** the cone's width there is projected onto the plane of the shading normal, as an
  ellipse. Its minor axis lies across the ray and is the cone's width. Its major axis lies along
  the ray as the surface sees it, and is the width over the cosine between the ray and the normal.
  The cosine is held to at least `kLeastCosine`, so a grazing footprint is at most a hundred
  times longer than wide.
- **The cone that leaves a bounce** starts as wide as the footprint. Its spread grows by the
  arctangent of the sampled lobe's roughness, a tuned rule, so a diffuse bounce adds an eighth of
  a turn. A reflection's spread also grows by twice the surface's curvature times the width, so a
  convex surface spreads it and a concave one focuses it. A transmission keeps the curvature out.
- **A lobe's roughness** is its GGX alpha, or the geometric mean of an anisotropic lobe's two. It
  is one for a diffuse, Oren-Nayar or fuzz lobe, and zero for a specular sample.

The cone is round, so a pixel stretched along one axis gains its stretch only where the cone is
projected. A shading point holds its footprint in the world, and
[Surfaces.md](Surfaces.md#the-footprint) says how it is given in texture coordinates.

Background: [ADR-0224](../adr/offline/0224-offline-a-rays-footprint-is-a-cone.md)

## Lights

A path finds a light in two ways: by a light sample at each shading point, and by the direction its
BSDF draws meeting the light. A light with a shape is met where a ray hits its shape, and a mesh
light where a ray hits its geometry from the side it emits from. A distant light with an angle is
met where a ray that leaves the scene lies inside its cone. The options'
`lightSampling` chooses between the two ways.

- **A light sample** draws one light that lights the shading point, as
  [Lights.md](Lights.md#light-linking) says. It draws by the light tree or in proportion to its
  power as the options' `lightPicking` says, then a point on it, as
  [Lights.md](Lights.md#drawing-a-light) and [Lights.md](Lights.md#sampling-a-light) say. The tree
  draws by the shading point and its shading normal, which the path keeps for a BSDF sample that
  meets a light. A shadow ray from the shading point towards the point says how much of the light
  passes what lies between. It stops short of the point by `kShadowShort` of its length, and a
  light's shape never stops one. A shadow ray towards a distant light runs on past everything in the
  scene. The sample gathers the BSDF's projected value times what the light sends to the shading
  point, over the chance of the light times the point's density.
- **A point and a distant light of no angle are found by light samples alone**, since no
  direction a BSDF draws meets them. A light whose shadow link leaves an instance out is found by
  light samples alone too. A light sample of any of them takes its whole weight whatever the
  strategy, and is drawn under `bsdf` too.
- **A BSDF sample that meets a light gathers nothing of a light that does not light the shading
  point it left**, which the path keeps the set of linked lights of.
- **A specular sample that meets a light gathers all of it**, whatever the strategy, since no
  light sample could have drawn its direction, unless a walk finds its chain of caustic casters.
  A light sample at a shading point of singular closures alone gathers nothing, since they have
  no value for its direction.
- **No light sample is drawn on an emitting surface that is marked to light nothing**, and only a
  path that no diffuse closure or medium has scattered gathers it, as
  [Lights.md](Lights.md#surfaces-that-light-nothing) says.
- **With the options' `mnee` on, a light sample also walks through caustic casters** to the
  light it drew. A specular path through casters that meets a light shares its light with that
  walk, as [Lights.md](Lights.md#caustics-through-glass) says. The walk's light is gathered
  after each closure's event and a transmission at each caster, as
  [Compositing.md](Compositing.md#the-events-of-a-path) says. It is held to the same depth
  limits as a BSDF sample through the same casters.
- **`mis`**, the fallback, weighs the two by multiple importance sampling with the power
  heuristic, closure by closure. A light sample gathers each closure's part apart, weighed by the
  light's density against that closure's density for its direction. A BSDF sample that meets a
  light is weighed by the density of the closure that drew it. That is weighed against the chance
  of the light times the light's density for the point it met, seen from the shading point it
  left.
- **`light`** finds the lights by light samples alone, and a BSDF sample that meets a light
  gathers nothing.
- **`bsdf`** finds them by BSDF samples alone. A light sample gathers nothing but the light of a
  point or a distant light of no angle.
- **A camera ray that meets a light's shape gathers all of it**, whatever the strategy, since
  nothing else samples the light for it. A camera ray sees no distant light, and sees what a mesh
  light emits only while its `camera` is 1.
- **A mesh light whose emission is shaded is shaded where it is met.** A BSDF sample or a camera
  ray that meets it gathers the BSDF's emission at the hit. A light sample gathers the emission
  its material gives at the point it draws, towards the shading point, as
  [Lights.md](Lights.md#mesh-lights) says.
- **A mesh light's triangle is part of its density.** A light sample of a mesh light, and a BSDF
  sample that meets one, are weighed by the chance of the light, times the chance of the
  triangle, times the point's density on the triangle.
- **A bounce that a depth limit refuses draws no light sample.** A shading point at `maxDepth`
  bounces draws none. Below it, each closure gathers the light sample only while its own kind of
  bounce towards the light is within that kind's limit, since the BSDF's sample of that bounce
  would end the path. A glossy lobe past the diffuse limit is still lit.
- **A light sample is drawn one way at a surface and in a medium.** `lightSample()` picks the
  light and draws its point, and makes the shadow ray's state from what each scatterer sends
  towards the point and what the light sends. A surface gives it the value of each closure and
  its shadow ray, and a medium its phase function and its own. A sample that can gather nothing,
  whatever passes, makes no state. `lit()` then weighs what passed along the ray and gathers it.
  The CPU traces the shadow ray as soon as its state is made.
- **A dome light is met by every ray that leaves the scene**, and camera rays see it. Its light
  sample is drawn by its image's compensated way under `mis`, and by its other way under
  `light`, as [Lights.md](Lights.md#dome-lights) says, so each strategy draws by the density it
  weighs by.
- **A volume light is found by a light sample, or where a path collides in its medium**, as
  [Emission in media](Volumes.md#emission-in-media) says.

## Surfaces that are cut out

A surface whose material is cut out lets a ray through where its opacity is less than one, as
OpenPBR's `geometry_opacity` says. Each device's traversal asks the integrator's filter about a
hit on such a surface, as [Traversal.md](Traversal.md#the-traversal-a-stage-takes) says, so a ray
passes any number of them in one traversal, with no limit on how many.

- **The opacity at a hit** is what the material's program gives there, read with its images at
  their finest level, held to between zero and one. A material whose program does not give it
  holds a constant one. A surface whose material is not cut out is opaque.
  `opacity::opacityAt()` gives it.
- **A camera or an indirect ray keeps a hit with a chance of its opacity**, and passes through
  it otherwise. `opacity::Keeping` decides by a number hashed from the bounce's own draw and
  the primitive. It hashes too the place among the world's instances of each instance of the
  primitive's chain, and the place on the primitive for any but a triangle. Each surface along a
  ray takes a number apart from the others, the near and far sides of one primitive too, and the
  picture is the same on every run. An instance's place counts only the instances before it, so
  the decisions do not change with the other objects a scene makes, such as its channels and
  outputs. A ray meets a triangle once, and a GPU's hardware rounds a triangle's place apart from
  the CPU's test, so leaving it out gives each device the same decisions. A kept hit is shaded
  in full, so on average the surface shows in the share its opacity gives.
- **A shadow ray carries one minus the opacity of each surface it meets.** `opacity::Passing`
  multiplies them, and stops the traversal once nothing passes. A sphere's near and far sides are
  two surfaces, with media in the scene or without. The light sample gathers what passes, so a
  shadow through a half-opaque surface is smooth rather than drawn at random.
- **A light with a shadow link** passes through what casts none of its shadows, as
  [Lights.md](Lights.md#light-linking) says, and carries one minus the opacity of each surface
  that does. A ray from such a light meets each surface by a traversal of its own.

Background: [ADR-0227](../adr/offline/0227-offline-opacity-is-tested-inside-the-traversal.md)

### Blended surfaces

A blended surface adds the light it emits and lets a share of each colour through, as a part of a
cut-out figure drawn additive, multiply or screen does. Its material says so, as
[Materials.md](Materials.md#a-blended-material) says. Its opacity cuts it out first, as any
surface's does, and what follows is about a hit that is kept.

- **The share that passes** is `Bsdf::passes` at each wavelength. The rest of the BSDF is what the
  surface reflects, and holds nothing that transmits.
- **A path goes straight on or scatters, by a chance**, as `blending()` in `Paths.h` decides. It
  goes on with a chance of the mean share that passes, over that share and the albedo of what
  reflects. A surface that reflects nothing passes every path. The draw is hashed for the hit as an
  opacity's is, apart from it.
- **A path that goes on makes no bounce.** Its throughput takes the share over the chance. It keeps
  its depth, its cone and the density its last sample was drawn by, and reports no event, so a
  light it meets is weighed as if the surface were not there. No limit counts the surfaces it
  passes. It goes on from the same place to the parts below in a figure, and otherwise from just
  past the surface. After a triangle that is a millionth of the hit's distance, so a wall close
  behind a sheet is met.
- **A light sample is taken wherever the surface reflects**, whether the path then goes on or
  scatters. A path at `maxDepth` takes none and goes on.
- **A shadow ray is tinted by the share.** `opacity::Passing` multiplies its light at each
  wavelength by `opacity::clearAt()`. That is one less the opacity, and the opacity's part of the
  share. A glow that passes everything therefore casts no shadow, and a multiply casts a tinted
  one.
- **A surface that is not blended keeps its glass.** A thin tinted sheet without the mark bends and
  counts bounces as glass does, and casts a black shadow.
- **What reflects is drawn by chance**, so a surface that both reflects and passes has noise that
  one doing either alone does not. Several such surfaces along one ray draw their light samples
  from the same numbers.
- **Each surface a path passes costs a ray and a shading.** In a figure the ray looks again at every
  part under it, so a stack of blended parts costs about the square of its depth.
- **The surface stage is compiled for two kinds of scene**, one that holds a blended surface and one
  that does not. A scene without one does not pay for the choice to blend.

Background: [ADR-0344](../adr/offline/0344-offline-a-blend-mode-adds-light-and-passes-each-colour.md)

### Through the parts of a figure

The parts of a cut-out figure lie in one plane, and a ray meets the one in front by its number, as
[Traversal.md](Traversal.md#figures) says.

- **A part that a filter does not keep is not met.** A camera or an indirect ray meets the highest
  number it keeps. A shadow ray carries what every part of the figure lets through.
- **A path that passes a hit by goes on from the same place to the parts below it.** It passes one
  by where a material has no surface, or at the boundary of a medium. `figure::Beneath` counts no
  hit of the figure that is not below the part passed last. The path leaves the figure when it
  meets something else, and then starts just past the farthest part it passed.
- **`figure::Onward` does the same for a search that passes surfaces one at a time.** Such a search
  finds the media a ray starts in, and the chain of a caustic. A shadow ray makes one in a scene
  with media or under a light with a shadow link.
- **No medium lies between two parts**, so a ray is not tracked from one to the next. The parts of
  one figure count as one surface towards the most a ray passes.
- **A path that scatters off a part leaves the figure.** A bounce, a transmission and a light
  sample start off the surface, so they do not meet the figure's other parts at that place. A
  part casts no shadow on another of its figure, and glass does not show the part below it.

Background: [ADR-0342](../adr/offline/0342-offline-a-figures-parts-are-ordered-by-number.md)

## Media

A path carries the media it is inside, and along each ray it tracks through them at its four
wavelengths. It may scatter or be absorbed there, and gathers what they emit.
[Volumes.md](Volumes.md) states the rules. It says which medium a path is in where surfaces
nest, and how the path is tracked through a medium and through volumes. It says how a grid is
read, and how emission and a volume's light are sampled.

## Path guiding

A guided render draws some of its directions from a field of where light arrived from in earlier
samples. It is off by default, and the options' `guiding` turns it on. [Guiding.md](Guiding.md)
says what the field is and when it learns. This section says how a bounce draws from it.

- **A point is guided** where the render is guided and the leaf the point is in has learned
  light. Elsewhere every closure samples as it does unguided, with the same bytes.
- **A bounce picks a closure as it does unguided**, by its albedo. A guided closure then takes the
  field's direction half the time, and its own lobe's otherwise. The field is chosen with half the
  share of the BSDF's albedo the guided closures hold. A BSDF with no guided closure is not guided.
- **The guided closures** are those that are not singular and spread wider than a GGX alpha of
  0.05: the diffuse ones, and the glossy ones rougher than that, a hair's by its roughness. A
  dispersive dielectric and a dielectric that walks are never guided.
- **A guided closure's density is its mixture's**: the mean of the field's density and its own,
  times its chance of being picked. A sample's value, kind of bounce and label are the closure's
  own, whichever drew the direction, and a direction the field draws takes the kind the closure
  makes between the two directions. A direction the field draws that the closure sends no light
  along is no sample, and the path ends there.
- **MIS weighs each guided closure by its mixture.** A light sample weighs each closure's light
  against that closure's mixture, and a BSDF sample that meets a light weighs by the sample's.
- **A guided bounce takes no draw of its own.** The closure's draw picks the closure, and is then
  rescaled to choose the field or the lobe, and rescaled again for the direction. The direction's
  other draw serves whichever is chosen.
- **In a medium, the phase function is guided** at a point the field guides, but on a walk below
  a surface. It takes the field's direction half the time, and its own otherwise. The scatter
  choice's draw chooses, and is rescaled to pick the phase function's lobe. The direction's draw
  serves either. The density is the mean of the field's and the phase function's, and the value
  the phase function's. A direction the field draws that the phase function sends no light along
  is no sample. The light sample at the point weighs by the same mean, and a direction that meets
  a light after it weighs by its density.
- **Russian roulette is unchanged**, by throughput, as
  [Depth limits and Russian roulette](#depth-limits-and-russian-roulette) states.
- **A guided path keeps the points it scatters from**, and trains the field with them when it
  ends, as [Guiding.md](Guiding.md#training-samples) says.

Background: [ADR-0299](../adr/offline/0299-offline-a-guided-bounce-mixes-field-and-bsdf-evenly.md),
[ADR-0303](../adr/offline/0303-offline-a-guided-closure-mixes-the-field-with-its-own-lobe.md)

## Walking a subsurface

A path that enters a surface through its subsurface's closure walks the medium below it, as
[Materials.md](Materials.md#the-medium-below-a-subsurface) gives it, until it leaves the surface
again. The walk is tracking through a medium, as [Volumes.md](Volumes.md#tracking-through-a-medium)
says, with these differences.

- **The medium is the subsurface's**, not the one the material's transmission gives, while the
  winning surface is one the path walks.
- **A scattering event takes no light sample** and no Russian roulette. Its direction counts as
  specular for a light the path meets next, since no light sample could have drawn it.
- **The walk ends where it meets its surface from inside.** `bsdf::Layering::walk()` gives the
  surface there as a white Lambertian lobe that goes through it, whatever the surface's
  roughness and Fresnel factor. Its weight is the square of the subsurface's index relative to
  the medium beyond the surface. A refraction into the surface divides radiance by that square,
  so the lobe gives it back, and a white walk keeps a furnace's light. Its light sample is taken
  as at any diffuse bounce, and its sample leaves the surface as a transmission, which counts
  against the depth limits as any bounce does. The light that enters still passes the
  subsurface's dielectric, so the walk is not reciprocal. Below a flattened or closured
  material's subsurface node, `bsdf::Flattened::walk()` gives the lobe a weight of one, since
  that walk entered by a diffuse lobe, which bends no light.
- **Each scattering event of the walk counts against `subsurfaceDepth`**, and against no other
  limit. A walk at its limit is absorbed.

Background: [ADR-0246](../adr/offline/0246-offline-subsurface-is-a-random-walk-inside-the-surface.md),
[ADR-0252](../adr/offline/0252-offline-a-walk-leaves-its-surface-by-a-lambertian-lobe.md)

## Depth limits and Russian roulette

The scene's options set the integrator's `Settings`, which `integrate::settingsOf()` reads.

- **`maxDepth`** is the most bounces a path makes, twelve by default. A path at its limit gathers
  nothing more where it next meets a surface. A limit of zero shows the dome lights where camera
  rays miss, and nothing where they meet a surface.
- **`diffuseDepth`, `glossyDepth`, `specularDepth` and `transmissionDepth`** each limit one kind of
  bounce: four diffuse and four glossy by default, and twelve of the others. A bounce of a kind
  at its limit ends the path. A bounce that crosses the surface is a transmission, smooth or
  rough. One that stays on its side is specular from a singular closure, glossy from a
  microfacet lobe, and diffuse from a diffuse one.
- **`volumeDepth`** is the most scattering events a path makes in media, four by default. A
  scattering event counts against `maxDepth` too. One a limit refuses ends the path there,
  before its light sample. Cycles' limit of zero lets a path scatter once in a medium, and moya
  counts that event, so its default is four rather than Cycles' zero.
- **`subsurfaceDepth`** is the most events a walk below a surface makes, 256 by default, as
  Cycles' walk makes. A walk's events count against no other limit, and `maxDepth` and
  `rouletteDepth` count the bounces of a path but those events.
- **`rouletteDepth`** is the bounce from which Russian roulette may end a path, the third by
  default. A scattering event in a medium counts as any bounce. A path survives with the chance
  of its largest throughput, held to one, and a
  survivor's throughput is divided by that chance, so the picture's mean is unchanged.
- **A depth below zero is taken as zero.**

## Rendering a scene

`integrate::render(device, scene, logger, config, checkpoints)` renders a scene through the
integrator on a device, through the hierarchy, and gives the film's snapshot. Its overload that
takes `geometry::Prototypes` renders those in place of gathering them from the scene, so a case
can change what was gathered, such as a material's closures, before it renders.

- **The integrator runs through the device's work**, as [Devices.md](Devices.md#how-host-code-reaches-a-device)
  says. On the CPU that is the `paths` entry point of the library for its instruction set, since
  only those libraries define the CPU's traversal.
- **Each pixel takes the samples the options name**, rounded up to a power of two, in passes of
  at most `kSamplesPerPass`. The options' pixel filter and frame are used.
- **The scene's lights** are lit, through `light::Lights`, with the world's reach from the box
  that bounds its hierarchy.
- **Adaptive sampling** stops each pixel at the options' `noiseThreshold`, as
  [the next section](#adaptive-sampling) says.
- **A channel that reads the first hit** is filled where each camera ray first meets the scene,
  past any surface it passes as cut out, as [the next section](#values-at-the-first-hit) says.
- **The picture is the same on any thread count** and however the samples are split into passes,
  since each pixel's samples are added in index order.
- **The options' `crop` renders a window of the image.** Its pixels are those RI's crop window
  names: on each axis, from `ceil(side * least)` up to and not including `ceil(side * most)`. The
  film holds the window's pixels alone. Each draws the samples of its place in the image, and the
  camera sees it there, so a pixel of a crop is the same, bit for bit, as that pixel of the whole
  image. The snapshot names the image and the window's place in it. A window of no pixels is
  logged, and the whole image is rendered.
- **A render is a session that takes no edits**, run to its end, as
  [Interactive.md](Interactive.md) says, so a batch and an interactive render take one path.
- **`moya`** reads a RIB file through the scene client and writes each of the scene's
  outputs, as [Output.md](Output.md#a-scenes-outputs) says.
  [CommandLine.md](../manual/moya/CommandLine.md) lists its options.

## A render session

`integrate::Session` renders a scene while clients edit it, keeps what each edit leaves as it
was, and makes pictures as it samples. [Interactive.md](Interactive.md) describes it. A render is
a session that takes no edits, run to its end.

## Coverage

A camera sample's coverage is what the beauty's alpha adds. It is one once the camera ray meets a
surface, a light's shape, or a collision in a medium that scatters or absorbs. A camera ray that
leaves the scene meeting nothing covers its sample by one less the mean of its throughput over
its wavelengths. Tracking weighs that throughput by what each wavelength passed, so the expected
alpha is one less the mean transmittance along the ray, and a grey fog over nothing composites
over a plate. A camera ray that passes a cut-out surface or a medium's boundary covers nothing
there. One that goes on past a blended surface covers its sample by one less the mean share that
passed, as a fog does, so a glow over nothing adds light and has no alpha. A holdout the camera ray
meets cuts its share from the coverage, weighed by the mean of the throughput that reached it, so a
matte leaves its share of the pixel clear. A holdout met after a bounce cuts only the colour, as its
weight does.

Background: [ADR-0251](../adr/offline/0251-offline-alpha-through-a-medium-is-its-mean-transmittance.md)

## Values at the first hit

A raw channel names a value by its `sourceName`, which a camera ray reads where it first meets
the scene. `channel::kRaws` is the one table of them: each one's name, what it reads, its
components, its combine, and the guide a denoiser adds for it. Each is added to its channel by
the channel's combine, as
[Film.md](Film.md#the-films-pixels) says. A closest channel keeps the sample of the least depth.

A blended surface is a sample's first hit with a chance of one less the mean share it passes, and
wherever the path scatters from it. A sample keeps the first such surface along its ray, and one
that passes them all takes what lies behind. A glow that passes everything therefore has no depth,
normal or ID of its own.

| Name | Components | Value | Where the ray meets nothing |
|---|---|---|---|
| `depth` | 1 | the hit's depth along the camera's view | infinity |
| `position` | 3 | the hit's point in the world | zero |
| `normal` | 3 | the shading normal in the world, on the geometric normal's side | zero |
| `st` | 2 | the `st` primvar, or the hit's place on its primitive without one | zero |
| `instance` | 1 | the innermost instance that placed the hit, or -1 for none | -1 |
| `face` | 1 | the face or curve of the mesh the hit's primitive was cut from | -1 |
| `motion` | 2 | how far the hit moves across the picture while the shutter is open, in pixels | zero |

- **A light's shape the ray meets** has its depth and position, a zero normal, `st` and motion,
  and an instance and a face of -1.
- **A collision in a medium is a first hit** when it comes before any surface: one that scatters
  or absorbs, not a null collision. Its depth and position are the collision's. Its instance is
  the volume's innermost instance, or that of the closed surface whose medium it is. Its normal,
  `st` and motion are zero, its face -1, and a primvar reads nothing. Tracking picks the medium a
  collision names with the chance its extinction at the tracked wavelength is of the whole there,
  the closed surface's medium first and then each volume.
- **A motion** is the hit's raster position as the shutter closes less its position as it opens,
  with y down the picture. The hit is found again at each time, as its geometry and its instances
  stand then. A triangle's hit follows its corners. A point's or a curve's follows its primitive's
  first point or control. A quadric's own motion is not followed.
- **A primvar channel** reads the primvar its `sourceName` names, of the channel's components,
  and zero on a surface without it. The gather reads the primvar for the channel, though no
  material reads it.
- **A denoiser's `albedo` and `denoisingNormal`**, of three components each, are read where
  the path first meets a surface whose singular closures hold less than half of its estimated
  albedo. A path passes mirrors and smooth glass by, and the albedo it then gives is the
  surface's times what they let through. It gives nothing once it leaves a surface through a lobe
  that is not singular, or meets no surface. The albedo is that of the surface's closures that
  are not singular, under ACES white, so a white surface's is one. The normal is the surface's
  shading normal.
- **A collision in a medium gives a denoiser its albedo** when the path has given none yet: the
  medium's scattering over its extinction there, times the path's throughput, under ACES white.
  Its normal points back along the ray. The path gives nothing past it.
- **Any other raw or primvar channel holds zero, and is reported**: a raw name not in the
  table, and a raw value of other components than its channel's. A light path expression's
  channel is filled as [Compositing.md](Compositing.md#channels-of-light-path-expressions)
  says.

Background: [ADR-0249](../adr/offline/0249-offline-a-collision-in-a-medium-is-a-first-hit.md)

## Light path expressions

A path reports each of its events, and a channel may take the light of the paths a light path
expression matches. Both, with light groups, are in [Compositing.md](Compositing.md).

## Adaptive sampling

A render stops each pixel once its noise falls below the options' `noiseThreshold`. The samples
the options name are the most a pixel takes. A threshold of zero, the fallback, samples every
pixel to the most. [Film.md](Film.md#stopping-a-pixel) says how a pixel's noise is measured.

- **The threshold is in the working space**, ACEScg, so it means the same under every view.
- **A pixel is checked only between passes**, once the film holds whole runs of
  `kSamplesPerPass`, from the samples of the passes before. The same pixels then stop on every run,
  on any thread count, and however the samples are split into passes.
- **The first check comes once a pixel holds `minSamples`**, 16 unless the options give
  another, so both halves hold a few samples before they are compared. A check comes before each
  pass from then on.
- **A render ends early** when a check leaves no pixel sampling.
- **RI's `PixelVariance`** sets the threshold, as RenderMan's path tracer reads it.

Background: [ADR-0215](../adr/offline/0215-offline-a-pixels-noise-is-the-difference-of-two-halves.md)

## Checkpoint and resume

`render()` takes an `integrate::Checkpoints` as its last argument. With its `path` empty, the
fallback, a render keeps no checkpoint.

- **A checkpoint is written after each pass**, or after the first pass once `interval` seconds
  have passed since the last write. The last pass a render runs is always written. Only a film of
  whole runs of `kSamplesPerPass` is written, and the checkpoint counts those runs as its passes.
  [Film.md](Film.md#checkpoints) describes the file.
- **`resume` continues the render the checkpoint holds**, at the pass after its last. Its
  picture is the same, byte for byte, as that of a render that never stopped, on any thread
  count. A pixel that adaptive sampling stopped stays stopped, and the noise check before the
  next pass is made again from the same sums.
- **A checkpoint of another scene or film is refused** by its fingerprint, and `render()`
  returns why. The sampler's samples depend on the samples per pixel, so a render resumed to more
  samples than it began with is another render, and is refused too.
- **`stop` is asked before each pass and before each tile** with the passes the film holds, one
  thread at a time. A render it answers true for before a pass stops there. One it answers true
  for during a pass lets the tiles already running end and drops the pass, so the film holds the
  passes before it. Either writes its checkpoint and returns the snapshot of what it holds.
- **A render returns why it stopped**, as an `integrate::Rendered`, a `std::expected` of the
  snapshot. It stops when the device cannot run kernel code, or when a checkpoint cannot be
  written. It also stops when the checkpoint to resume from cannot be read, is of another scene,
  or lacks the coverage or deep lists the render keeps.

## Profiling a render

`render()` fills an `integrate::Profile` when it is given one, for a benchmark.

- **`seconds` is always measured**: the time the passes took, summed, without the noise checks
  and checkpoints between them.
- **`coverage` and `deep` are always measured too.** They are the seconds the host took after
  each pass, summed, to merge its samples' Cryptomatte coverage and to join their deep lists.
  Each is part of `seconds`, and each is zero for a render with neither output.
- **A counted render**, with `counted` true, asks the device's work to count. On the CPU it
  runs the library's `profiled` entry point in place of `paths`. It wraps the traversal in
  `device::cpu::Profiled`, which counts each ray into its pixel's `device::cpu::Tally` and reads
  the processor's time-stamp counter around it, and the whole pixel's time around that. Each
  pixel has a tally of its own, so no two threads write one.
- **The textures are wrapped too**, in `device::cpu::ProfiledTextures`. The texture access is
  the one timer every stage of a path reaches, so the kernel tells it when each kind of
  `kernel::texture::Work` starts and ends, through `kernel::texture::started()` and
  `finished()`. These are a material's program, a texture lookup, tracking through media, a
  volume's grid lookups, and the hair model. Only a texture access that defines both is told, so
  an ordinary render reads no counter.
- **The counts are the rays traced** for their nearest hit, `nearest`, and for whether they meet
  anything, `any`. `traversal` is the share of every thread's time in the passes that traversal
  took, from 0 to 1. `programs` and `lookups` are the shares that materials' programs and
  texture lookups took. A program's share holds the lookups it makes.
- **`tracking`, `grids` and `hair` are the shares of media and hair.** `tracking` is a path's
  tracking along each ray, and a surface's shadow rays in a scene of media. It holds the
  traversal, grid lookups and programs it makes, and the light samples taken in a medium.
  `grids` is reading a volume's grids at a point and bounding them over a cell. `hair` is the
  time a hair's BSDF is made, sampled and evaluated.
- **On a GPU, a counted render counts the rays and times each stage.** A GPU device runs each
  stage's counted twin, as Devices.md says for [HIP](Devices.md#the-hip-device) and for
  [CUDA](Devices.md#the-cuda-back-end). It gives `nearest`
  and `any`, and `kernels`: each stage's share of the passes' time, by the stage's name. A stage
  is timed from its launch to its end, and the host's work between launches is in no stage's
  share, so the shares sum to less than one. The shares of traversal and the rest are zero.
- **A counted render gives the same picture** as one that is not counted. Reading the counter
  around every ray makes it slower, so its `seconds` is not the render's speed. A benchmark times
  one render and counts another.

`moya_bench` times the integrator this way over a lit room, a textured one and one with outputs,
and over scenes of fog, subsurface and hair, as [Traversal.md](Traversal.md#speed) describes. It
also times a session over a painted room, the lit room with a material on its walls. It gives each
build's `lastBuild()` from nothing and after a camera move, an instance move, a material change and
a light change, and the time from each edit to its first picture. A camera move that makes
anything again but the film's sampling fails the run. It times a guided room beside its unguided
twin, and a glass ball's caustic walked beside the same ball with walks off, each against a
converged picture. Built with a GPU back end, it times each
of those on the GPU too, and the painted room and a mixed room sorted by material and unsorted.
The mixed room has 64 balls on its floor, each of a material of its own, of seven kinds of
OpenPBR's lobes.
