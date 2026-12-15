# Render caustics, dispersion and guided light

Some light is hard for a path tracer to find. Light that glass focuses onto a floor is a
**caustic**, and a path from the floor finds the light behind the glass only by chance. Light
that reaches a room through a small gap is found as rarely. moya has three settings for such
light, each off by default:

- **Caustics through glass** find the light that marked glass focuses, from every kind of light.
- **Dispersion** makes glass split white light into colours.
- **Path guiding** learns where light comes from while it renders, and sends more paths that
  way.

![A glass ball with a caustic in its shadow, and a crystal ball](images/caustics.png)

*[scenes/caustics.rib](scenes/caustics.rib): a glass ball marked as a caster and a crystal
ball under a point light, rendered by `node scripts/pictures.ts`.*

## Caustics through glass

Mark the glass that casts caustics, and turn caustics on before `WorldBegin`:

```
Option "moya" "int mnee" [1]
WorldBegin
LightSource "pointlight" 1 "intensity" [14] "from" [-2 2 3]
AttributeBegin
Attribute "moya" "int caster" [1]
Bxdf "ND_open_pbr_surface_surfaceshader" "glass" "float transmission_weight" [1] "float specular_ior" [1.5] "float specular_roughness" [0]
Sphere 0.6 -0.6 0.6 360
AttributeEnd
```

`Attribute "moya" "int caster" [1]` marks the objects that follow it in its attribute block as
caustic casters. moya then finds the light each caster refracts onto the surfaces around it,
by a method called manifold next event estimation.

- **Without it, a point light casts no caustic.** A point light and a distant light of no angle
  are found only by aiming at them, and glass blocks that aim. Their caustics are missing, not
  grainy. An area light's caustic is found without it too, but grainy.
- **Mark only the glass that casts caustics you want**, such as a glass, a lens or a pool's
  water. Following a caster made a sample three times as slow in a simple scene. A
  scene with no marked object renders as it does with caustics off.
- **The glass must be smooth or nearly so.** A rough caster is followed as if it were smooth, so
  its caustic is an approximation.
- **Only refracted light is found.** A caustic that a mirror or a metal reflects is found only by
  chance, from a light a path can meet.
- **Each caustic is found along one route through the glass.** Past a ball's focus, light reaches
  a point through the ball along several routes. A point light then loses the others.
- **A caster's normal and bump maps are ignored**, and the caustic follows its smooth normals. A
  coarse mesh's facets show in its caustic, so give a caster enough faces.
- **A dispersive glass is not followed.** Leave it unmarked.
- `Option "moya" "int mneeInterfaces" [n]` sets the most casters' surfaces a caustic's light
  crosses. The default is 4, which is two balls of glass, and the most is 8.
- `Option "moya" "int mneeIterations" [n]` sets the most steps taken to find each caustic's
  light. The default is 64.

A light path expression collects the caustic as light through transmissions:
`C<RD><TS>+L` takes the light that reaches a diffuse surface through smooth glass
([Output.md](Output.md#add-channels)).

## Glass that splits light

OpenPBR's dispersion makes the index of refraction vary with the colour of the light, so white
light leaves glass as a spread of colours:

```
Bxdf "ND_open_pbr_surface_surfaceshader" "crystal" "float transmission_weight" [1] "float specular_ior" [1.6] "float specular_roughness" [0]
    "float transmission_dispersion_scale" [1] "float transmission_dispersion_abbe_number" [20]
```

- `transmission_dispersion_abbe_number` is the glass's Abbe number. A lower number spreads the
  colours more: 20 is a strong crystal, and window glass is near 60.
- `transmission_dispersion_scale` scales the spread, and 0 turns it off.
- Standard Surface's `transmission_dispersion` is an Abbe number, and glTF's `dispersion` is 20
  over one.
- A thin-walled surface bends no light, so it does not disperse.
- A smooth dispersive glass follows one colour at a time through it, so its colours are grainier
  than its light. Give it more samples.

## Guide paths to the light

```
Option "moya" "int guiding" [1]
```

Path guiding learns, from the samples a render has already taken, which directions brought light
to each part of the scene. Later paths are sent those ways more often.

- **It helps where light arrives from a few directions**: a room lit through a door or a gap in
  its ceiling, or a scene lit by light bounced off one bright wall. In a scene lit evenly it
  gains little.
- **It learns while the first samples render.** It learns again each time a pixel's samples
  double, and stops at `Option "moya" "int guidingLimit" [n]`, 128 samples by default. The
  samples after that use what it learned.
- **Each sample still counts in full**, so the picture is as bright on average with guiding on
  or off. Only its grain differs.
- **A render is still the same on every run**, on any number of threads, resumed from a
  checkpoint, and on an AMD GPU as well as the CPU.
- **Guiding learns from diffuse and rough surfaces, and from fog and smoke.** Smooth mirrors and
  glass are not guided.

## From a USD file

The settings prim names each setting, and a primvar marks a caster:

```
def RenderSettings "settings"
{
    int moya:guiding = 1
    int moya:guidingLimit = 64
    int moya:mnee = 1
    int moya:mneeInterfaces = 2
}

def Sphere "glass"
{
    int primvars:moya:caster = 1
}
```

An OpenPBR material takes `inputs:transmission_dispersion_scale` and
`inputs:transmission_dispersion_abbe_number` as RIB's does. [Usd.md](Usd.md) says how moya
renders a USD file.
