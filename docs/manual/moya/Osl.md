# Write a shader in OSL

Open Shading Language (OSL) is a language for shaders, which many renderers read. In moya an OSL
shader can be a pattern that feeds a material's inputs, or a whole surface made of closures. It
can sit in one material beside MaterialX nodes, and each can feed the other.

moya reads OSL when it is built with OSL. A release of Vertical|3D is, on Windows and in the
Flatpak. A material that names an OSL shader in a build without OSL renders without it, and the
log says why.

## 1. Write the shader

A shader is a text file whose name ends in `.osl`. This one is a pattern. It mixes two colours by
a noise of the position, and gives a roughness of the same noise:

```
shader mottled(float frequency = 4.0,
               color low = color(0.1, 0.3, 0.1),
               color high = color(0.8, 0.7, 0.2),
               output color Cout = 0,
               output float rough = 0)
{
    float amount = 0.5 + 0.5 * noise("snoise", P * frequency);
    Cout = mix(low, high, amount);
    rough = 0.2 + 0.4 * amount;
}
```

- **Each parameter is an input**, which the scene can set. Each `output` parameter is an output,
  which another node can read.
- **A connection carries a `float`, an `int`, a `color`, a `point`, a `vector`, a `normal` or a
  `matrix`.** A string, an array or a closure cannot be connected, though a shader may take one
  as a value.
- **`P`, `N`, `u`, `v` and `I` are the point being shaded**, in world space. `u` and `v` are the
  point's place on its triangle or its surface, not its texture coordinates.
- **Colours are in ACEScg**, the space moya renders in. A colour you write in a shader is read as
  ACEScg, and `texture()` gives a texture's colour converted into ACEScg.
- **`getattribute()` reads a primvar of the surface by its name**, such as `"st"` or a primvar
  your scene gives the geometry. It also reads the camera's attributes, such as `"camera:fov"`,
  and the object's name as `"geom:name"`.
- **`texture()` reads an image**, found as any texture is
  ([Textures.md](Textures.md#where-moya-looks-for-the-image)). Its `t` runs down the image, so
  `texture(file, s, 1 - t)` reads what MaterialX's image node reads at the texture coordinate
  `(s, t)`. Name the image by a constant string, or by a string parameter the scene sets. A name
  the shader builds while it runs reads only an image another material names.

A surface is a shader of the kind `surface` that sets `Ci` to its closures. This one is a glaze,
a smooth reflection layered over a diffuse base:

```
surface glazed(color base_color = color(0.2, 0.5, 0.3),
               float roughness = 0.2)
{
    float alpha = roughness * roughness;
    Ci = layer(dielectric_bsdf(N, normalize(dPdu), color(1), color(0), alpha, alpha, 1.5, "ggx"),
               oren_nayar_diffuse_bsdf(N, base_color, 0.0, "energy_compensation", 1));
}
```

moya renders the closures MaterialX defines, and OSL's older standard ones:

| Kind | Closures |
|---|---|
| Diffuse | `oren_nayar_diffuse_bsdf`, `burley_diffuse_bsdf`, `diffuse`, `oren_nayar` |
| Through the surface | `translucent_bsdf`, `translucent`, `transparent_bsdf`, `transparent` |
| Reflection and refraction | `dielectric_bsdf`, `conductor_bsdf`, `generalized_schlick_bsdf`, `microfacet`, `reflection`, `refraction` |
| Sheen | `sheen_bsdf` |
| Below the surface | `subsurface_bssrdf` |
| Hair | `chiang_hair_bsdf` |
| Light | `emission`, `uniform_edf`, which make the surface a light |
| The inside of the surface | `medium_vdf`, `anisotropic_vdf`, which fill what the surface encloses |
| Compositing | `holdout`, which cuts the surface out of the picture and its alpha |

- **`layer(top, base)` puts one closure over another**, and the base takes what the top lets
  through. Closures can be added and scaled too.
- **A closure's `"label"` names it in a light path expression**
  ([Output.md](Output.md#add-channels)).
- **A closure moya does not define, such as one of Cycles', is reported**, and the material is
  diffuse.

## 2. Compile it, if you want to

moya compiles a `.osl` file itself each time it reads the material. A compiled shader, a `.oso`
file beside it, is read instead when it was written after the `.osl`. Compile one to check a
shader without rendering, or to keep moya from compiling it on every render.

`oslc`, OSL's compiler, is installed beside moya, and the standard headers every shader includes
are in the `osl` folder beside it. Give it that folder:

```
"C:\Program Files\Vertical3D\oslc.exe" -I "C:\Program Files\Vertical3D\osl" mottled.osl
```

In the Flatpak, run it through `flatpak run`:

```
flatpak run --command=/app/lib/vertical3d/oslc com.farrcraft.Vertical3D \
    -I /app/lib/vertical3d/osl mottled.osl
```

`oslc` writes `mottled.oso` beside the source, or prints the line of each mistake.

## 3. Use it from RIB

A `Pattern` or a `Bxdf` names an OSL shader in place of a MaterialX node. Put the shader's folder
on the shader search path, and give its name as the type:

```
Option "searchpath" "shader" ["C:/renders/shaders"]
WorldBegin
AttributeBegin
Pattern "mottled" "m1" "float frequency" [4]
Bxdf "ND_open_pbr_surface_surfaceshader" "stone" "reference color base_color" ["m1:Cout"]
    "reference float specular_roughness" ["m1:rough"]
Sphere 1 -1 1 360
AttributeEnd
AttributeBegin
Translate 2.5 0 0
Bxdf "glazed" "glaze" "float roughness" [0.3]
Sphere 1 -1 1 360
AttributeEnd
WorldEnd
```

- **The type is the shader's name.** moya reads `mottled.osl` or `mottled.oso` from the first
  folder on the path that holds either, and the `.osl` when it holds both. A type ending in
  `.osl` or `.oso` is a file, found as an image is.
- **A name MaterialX defines is MaterialX's node**, even when a shader of that name is on the path.
- **`reference` names the shader's outputs and inputs** by their names in the shader, as
  `"m1:Cout"` does. An OSL shader can feed a MaterialX node, and a MaterialX node an OSL shader.
- **A `Bxdf` written in OSL is the surface**, and its closures make the material.
- **A parameter the shader does not take, or a shader moya cannot find or compile**, is reported
  in the log and left out of the material.
- **RenderMan's `PxrOSL` is not read.** The log says so, and its node is left out. Name the
  shader as the type instead.

## 4. Use it from USD

A shader names its OSL file as its source, and the file is found beside the layer as a texture's
is:

```
def Material "stone"
{
    token outputs:mtlx:surface.connect = </stone/surface.outputs:out>
    def Shader "m1"
    {
        uniform token info:implementationSource = "sourceAsset"
        uniform asset info:osl:sourceAsset = @shaders/mottled.osl@
        float inputs:frequency = 4
        color3f outputs:Cout
        float outputs:rough
    }
    def Shader "surface"
    {
        uniform token info:id = "ND_open_pbr_surface_surfaceshader"
        color3f inputs:base_color.connect = </stone/m1.outputs:Cout>
        float inputs:specular_roughness.connect = </stone/m1.outputs:rough>
        token outputs:out
    }
}
```

- **The source is `info:osl:sourceAsset`**, or `info:sourceAsset` when its file ends in `.osl` or
  `.oso`, with `info:implementationSource` of `sourceAsset`. OSL written into the file as
  `info:osl:sourceCode` is not read: the log says so, and its node is left out.
- **Outputs and inputs keep the shader's names**, as `outputs:Cout` does.
- **A surface written in OSL is the material's surface**, connected to `outputs:mtlx:surface` or
  `outputs:surface`.

## Where OSL runs

- **The CPU runs every OSL shader.**
- **An NVIDIA GPU runs OSL too**, with `--device gpu`. There a `trace()` meets nothing, and
  `printf()` prints nothing.
- **An AMD GPU runs no OSL.** Each OSL shader gives its outputs' defaults, and a surface written in
  OSL is diffuse, in its `Cs`. The rest of the material renders as on the CPU.
- **The log names each material that lost its OSL**, and why. Render with `--device cpu` to
  render it.

## What moya does not read

- An OSL shader as a material's volume. The log says so, and the volume is left out.
- `texture3d()` and `environment()`, which give their missing colour. The log names the material.
- RenderMan's `PxrOSL` and USD's `info:osl:sourceCode`, as above.
