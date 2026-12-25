# Compositing

This page is for anyone changing or using what moya writes for a compositor beyond
the beauty: light path expressions, light groups, Cryptomatte and deep files. A scene asks for
each through its `channel` and `output` objects, as [Scene.md](Scene.md) describes. A RIB file
asks through `DisplayChannel`, `Display` and `PxrCryptomatte`, as [Rib.md](Rib.md) describes.
Alpha is in [Film.md](Film.md), the values at the first hit in
[Integrator.md](Integrator.md#values-at-the-first-hit), and the denoised channels in
[Output.md](Output.md#denoised-channels).

The code is in four places:

- `moya/libmoya/lpe/` compiles expressions.
- `moya/libmoya/kernel/integrate/` reports and records what a path does.
- `moya/libmoya/integrate/internal/` merges coverage and deep lists on the host.
- `moya/libmoya/output/` writes them.

## What a compositor gets

| Output | Asked for by | Written as |
|---|---|---|
| A light path expression | a channel of the source type `lpe` | a channel of three floats |
| A light group | a light's `lightGroup`, and a channel of an expression of its label | a channel of three floats |
| A closure's label | an OSL closure's `label` keyword, and a channel of an expression of it | a channel of three floats |
| A Cryptomatte layer | a raw channel of the source `crypto_object`, `crypto_material` or `crypto_asset` | its ranks' channels, and its manifest in the header |
| A deep file | an output of the format `deepexr` | a deep scanline EXR file |

## The events of a path

A path reports each of its events as OSL's light path expressions name them, as a
`kernel::integrate::Event`: its type, how it scatters, and its label. The events are reported
beside what the path gathers, and change nothing it gathers.

| Type | Letter | Where a path reports it |
|---|---|---|
| Camera | `C` | first, as the camera sample is generated |
| Reflection | `R` | a bounce that leaves on the side of the surface it arrived from |
| Transmission | `T` | a bounce that crosses the surface |
| Volume | `V` | a scattering event in a medium |
| Light | `L` | each light of the scene whose light it gathers |
| Object | `O` | each emitting material whose light it gathers |

- **A bounce's scattering** is singular, `S`, for a sample from a closure that scatters into one
  direction. It is diffuse, `D`, for a sample from a diffuse, Oren-Nayar or fuzz closure, and
  glossy, `G`, for any other. The camera, a light and an object scatter none.
- **An event in a medium scatters none.** Its type alone tells it apart from a surface's bounce,
  whatever the phase function's anisotropy. A collision that absorbs the path reports no event,
  and neither does a surface a path passes by, such as a medium's boundary.
- **A bounce reports its event** once its depth limits allow it, before Russian roulette.
- **A bounce carries the label of the closure it scatters by**, as
  [Closure labels](#closure-labels) says, and so does a light sample's closure event. An event in
  a medium and an object carry none.
- **A light's event is reported wherever the path gathers its light.** That is at a light sample
  that brings some in, a light's shape the ray meets, and a mesh light at a shading point. It is
  also at each dome or distant light that a ray leaving the scene meets. A path goes on from the
  event before a light's, so a light it meets follows the bounce that sent the path to it.
- **A light sample is gathered closure by closure**, each part after the event of the bounce its
  closure would make towards the light, and then the light's. A diffuse wall lit by a light sample
  reports `<RD>` then `L`, as a bounce to the light would. Those events come after the bounce
  that arrived at the shading point and before the bounce that leaves it.
- **A manifold walk's light is gathered as a light sample's is**, with a transmission at each
  caster of its chain between the closure's event and the light's. A caster is singular, `S`,
  when it is smooth and glossy, `G`, when it is rough, and carries its refracting closure's
  label. A floor lit through a glass ball by a walk reports `<RD>`, `<TS>`, `<TS>`, then `L`, as
  a path the BSDF draws through the ball would, so `C<RD><TS>+L` collects the caustic and
  `C<RD>L` does not.
- **A dispersive surface's bounce** reports a transmission where its direction crosses the
  surface, as any dielectric's does, whichever wavelength leads.
- **A light sample in a medium** reports `V` and then the light's event. The path then reports
  `V` again as it leaves along the phase function's direction. A fog's single scattering under a
  sun reports `C`, `V`, `L`.
- **A surface that is cut out** reports no event where a ray passes through it.

`render()` fills an `integrate::Trails` when it is given one, for inspecting what paths do. It
holds the events of each pixel's sample zero, in the order they were reported, up to
`kernel::integrate::kTrailSteps` of them, with each light's event marked as gathered. It also
holds the names of the labels. The picture is the same as a render's without one. Sample zero
lies in the first pass, so a render that resumes past it records nothing.

Background: [ADR-0235](../adr/offline/0235-offline-a-bounce-samples-one-closure-alone.md)

## Light path expressions

`lpe::compile()` reads every light path expression of a render, in OSL's grammar, and compiles
them into one deterministic automaton, an `lpe::Automaton`. A path steps it once for each event,
and a state names each expression the events so far match.

- **Each event is one symbol**, which `kernel::integrate::symbolOf()` gives it. The symbols are
  the camera, a reflection and a transmission of each scattering, an event in a medium, an
  object, and a light in no group, none of them labelled. Each label's seven symbols follow, by
  its place, laid out as the first seven are. The label's light takes the camera's place, and a
  reflection and a transmission of each scattering follow it. A render of n labels reads 10 + 7n.
- **An event of a label past those the automaton was compiled under** steps as one of no label.
- **An event is written `<type scattering label>`.** Each place is a letter, a quoted label, `.`
  for any, or a set in brackets, `[...]`, or of all but them, `[^...]`. Places left off match
  anything. The types are `C`, `R`, `T`, `V`, `L`, `O` and `B`, and the scatterings `D`, `G`,
  `S` and `s`. Paths here have no background or straight events, so `B` and `s` match none.
- **An event in a medium has no scattering**, so it matches a scattering's place only where that
  place is left off or is `.`. `V` and `<V.>` match it, and `<VD>` matches nothing.
- **A letter alone is one event**: a type's letter is any event of that type, and a scattering's
  any event of that scattering, so `D` matches no event in a medium. `RD` is a reflection and
  then a diffuse event, and a diffuse reflection is `<RD>`. A quoted label alone, such as
  `'key'`, is an event of that label, a light of that group or a bounce by a closure of it, and
  `.` is any event.
- **Patterns follow one another**, are grouped in parentheses, and are alternatives across `|`.
  A set of events in brackets matches any of them, and `[^...]` any event but them. A pattern
  repeats by `*`, `+`, `?`, `{n}`, `{n,}` or `{n,m}`, a count at most `lpe::kMostRepeats`, 32.
  Spaces between parts are ignored.
- **A label the render's labels do not hold matches nothing.** A light in no group, and a
  closure of no label, carry none.
- **An expression that cannot be read** matches nothing. `compile()` names it with a
  `type::Failure` that says why, placed on line 1 at the column, from 1, where reading it stopped.
  `parse()` returns the same failure.
- **The automaton is built by subset construction**, visiting each state's symbols in order,
  and is then made minimal. Its states are numbered as a walk from the start first reaches them,
  so two sets of expressions that match the same paths give the same automaton.
- **A set is refused** when its automaton holds more than `lpe::kMostStates`, 1024, states
  while it is built, and `compile()` returns why.

### Channels of light path expressions

A channel whose `sourceType` is `lpe` and whose `sourceName` is an expression, of three
components, takes the light of the paths its expression matches, in ACEScg.

- **A render compiles its channels' expressions into one automaton**, under its labels, and the
  path state holds the path's state of it. A path steps it at the camera and at each bounce.
- **A render's labels** are its light groups' names, then each label its expressions quote that
  none of them is, once, in the order the expressions first quote it, as `lpe::labelsOf()`
  gives them. `structures::Builder::labels()` holds them once the lights are built.
- **Each light the path gathers** steps a copy of that state by the light's event, or by a light
  sample's closure event and then the light's. The light, times the path's throughput, is added
  to the channel of each expression the copy accepts, by the channel's combine, with the
  sample's filter weight. The path's own state is left as it is.
- **The light is split as the beauty gathers it.** Channels that split every path one way add up
  to the beauty, to float rounding, and the beauty is the same with any channels or none.
- **A render takes the first `kernel::integrate::kMostExpressions`, 32, channels of
  expressions.** One past them, one of other components than three, one whose expression cannot
  be read, and every one of a set the automaton refuses is reported, and holds zero.

Background:
[ADR-0231](../adr/offline/0231-offline-light-path-expressions-run-as-one-automaton.md)

## Light groups

A light group lets a compositor change the light of some lights after rendering.

- **A light's label is its light group's**: the place of its `lightGroup` among the render's
  labels, which are the groups' names, sorted, each once. A light whose `lightGroup` is empty, and
  an object, carry none.
- **A light group's channel is an expression of its label**, such as `C.*<L.'key'>`. The light
  of the lights no group names is `C.*<L.[^'key''fill']>` for a render whose groups are `key` and
  `fill`, and an emitting material's is `C.*O`. Those channels split every path one way. A
  group's channel added to the beauty once more is the picture of its lights twice as bright.

## Closure labels

A closure's label lets a compositor take apart the light each closure of an OSL surface
scatters. An OSL closure takes it as its `label` keyword, as
[Materials.md](Materials.md#osl-surfaces) says, and MaterialX's closure nodes carry none.

- **A closure's label is its place among the render's labels.** moya_osl numbers it against the
  labels `osl::library::Services` gives it, which `osl::Groups::label()` sets once the lights
  are built, and writes one more than the place in its node's `kNodeLabel` float. A label the
  render's labels do not hold, and a closure of none, write zero, which is no label. Since the
  render's labels hold every label an expression quotes, no expression can tell such a closure
  from one of no label.
- **`bsdf::Flattened::add()` gives each closure its node's label**, and a sample and a part of
  the closure carry it into the event of the bounce.
- **A closure label's channel is an expression of its label** in an event's third place, such as
  `C<[RT].'coat'>.*` for the light whose first bounce is by a closure labelled `coat`. With
  `C<[RT].[^'coat']>.*` and `C[VLO].*`, it splits every path one way.
- **A label is a light group's and a closure's at once**, so `'key'` matches a light of the
  group `key` and a bounce by a closure labelled `key`.

## Cryptomatte

A Cryptomatte layer gives each pixel the IDs of the objects, materials or assets its samples met,
each with its share of the pixel. It is a raw channel of the source name `crypto_object`,
`crypto_material` or `crypto_asset`, as [Scene.md](Scene.md) says.

### Coverage

- **An ID names what a camera sample first met.** An object's ID is the name of the innermost
  instance that placed the surface, and a material's the name of the surface's material. An
  asset's is the name of the group the outermost instance places, or of that instance when it
  places a geometry. A sample that met nothing, or a light's shape, covers no ID.
- **A camera ray that collides in a medium before any surface covers the medium.** Its object
  and asset are the volume's, or those of the closed surface whose medium it is. Its material is
  the volume's or that surface's. A fog's coverage is then its alpha.
- **A camera sample keeps one surface**, so a surface that is cut out is covered by the samples
  it stops, and glass takes its own ID. A blended surface is covered by the share it hides, as
  [Integrator.md](Integrator.md#values-at-the-first-hit) says, so a glow has no mask.
- **Each camera sample records what it covers and its filter weight** in a buffer of the pass,
  `kernel::integrate::Covered`. A record starts as one that met nothing, of the sample's weight,
  so a path that ends before its camera ray meets anything holds its weight there. A stopped
  pixel's records are empty.
- **After each pass, the host adds each pixel's records in sample order**, in
  `integrate::internal::Coverage`. Each ID's weights are summed, and so is the weight of every
  sample the pixel took. An ID's coverage is its weight over that whole weight. Nothing is lost
  however many IDs a pixel holds.
- **A layer keeps each pixel's IDs of the most coverage**, `ranks` of them, the lower ID first in
  a tie. They are written to the film channels `<layer>00`, `<layer>01` and on, two ranks to a
  channel of four floats: an ID, its coverage, an ID, its coverage. A rank of no ID is zero. Each
  ID is the float whose bits are its hash, as [its files](#files) says.
- **A snapshot holds each layer's manifest**, a JSON object of every name its IDs hold in the
  picture and each one's ID, by the layer's name in `manifests`.

Background:
[ADR-0232](../adr/offline/0232-offline-cryptomatte-coverage-is-merged-on-the-host.md),
[ADR-0249](../adr/offline/0249-offline-a-collision-in-a-medium-is-a-first-hit.md)

### Files

An output of a Cryptomatte layer writes it as the Cryptomatte specification lays it out.

- **Its ranks are the channels `<layer>00.R` to `.A`, `<layer>01` and on**, of 32-bit floats,
  beside a beauty of the output's precision.
- **An ID is a name's 32-bit MurmurHash3**, `channel::idOf()`, with the lowest bit of its exponent
  flipped when the exponent is all zeros or all ones. Its float is never a NaN, an infinity or a
  denormal.
- **The header names each layer under its key**, the first seven hex digits of the layer name's
  hash. It writes `cryptomatte/<key>/name`, `hash` as `MurmurHash3_32` and `conversion` as
  `uint32_to_float32`. Its `manifest` is a JSON object of each name in the picture and its ID, as
  eight hex digits.

## Deep output

### Deep lists

A render of a deep output keeps each pixel's samples in depth, which a deep file holds. Each
camera sample records, beside what Cryptomatte reads, how far along its ray it met anything and
the radiance it gathered, in ACEScg.

- **After each pass, the host joins each pixel's records in sample order**, in
  `integrate::internal::Deep`. A record joins the first entry of its object and material whose
  depth lies within the options' `deepTolerance`, a share of that entry's depth, of its own. It
  starts an entry otherwise. A record of no surface joins by its depth in the same way, and every
  record that met nothing joins one entry behind all the others.
- **A holdout's share of a record joins what met nothing**, with no light. A record carries the
  share of its sample a holdout cut from its coverage, and only the rest of its weight joins its
  own entry, with all its light. Flattening the pixel's samples then gives the beauty's alpha.
- **An entry is a point sample at the depth of its first record.** A camera sample keeps one
  surface, so a surface that is cut out is a sample of its own, and a surface behind glass is part
  of the glass's sample. A blended surface is a sample of its own, of the share it hides. A camera
  sample's whole light goes to the surface it keeps, so a glow's light is held by what lies
  behind it.
- **A collision in a medium records its depth as a surface's hit does**, and joins only an entry
  of collisions. That entry spans from the least depth its records hold to the most. A medium
  then gives a sample for each stretch of the ray the tolerance cuts it into, from a front depth
  to a back one, and a surface inside the fog composites between them.
- **A snapshot resolves each pixel's entries front to back**, by their front depths. An entry's
  alpha is its weight over the weight of the samples that reached its front depth, and its
  colour its weighted radiance over that
  weight, premultiplied. Compositing a pixel's samples over each other gives its flat beauty and
  alpha. The entry of what met nothing has an alpha of zero, and is left out when it holds no
  light. A pixel no record reached holds no sample.
- **Each sample names its object's and material's IDs**, the MurmurHash3 of their names as
  Cryptomatte's IDs are, or zero for none.

Background: [ADR-0233](../adr/offline/0233-offline-deep-pixels-are-merged-on-the-host.md),
[ADR-0250](../adr/offline/0250-offline-a-volumes-deep-samples-are-cut-by-the-tolerance.md)

### Deep files

An output of the format `deepexr` writes the snapshot's deep samples, as
[Deep lists](#deep-lists) describes them, to a deep scanline EXR file with
`output::writeDeepExr()`.

- **Each sample is `R`, `G`, `B` and `A`**, its colour premultiplied by its alpha, at the
  output's precision, then `Z` and `ZBack`, its front and back depths, as 32-bit floats. A
  surface's sample is a point, whose two depths are one. A pixel's samples run front to back by
  their front depths. A medium's sample may span a surface's depth, so the file is tidy only
  where none does.
- **`objectid` and `materialid` are unsigned integers**, the IDs of OpenEXR's Deep IDs. The
  header's `idManifest` names each by MurmurHash3, the object's under `objectid` and the
  material's under `materialid`.
- **The header names the colour space** as `colorInteropID`, `lin_ap1_scene`.
- **A deep file is compressed by none, RLE or ZIPS**, which is all OpenEXR's deep files take. Any
  other compression the output asks for is written as ZIPS, ZIP the fallback among them.
