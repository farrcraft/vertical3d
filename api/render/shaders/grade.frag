#version 450
#extension GL_GOOGLE_include_directive : require

/**
 * The colour grade: the scene, looked up in a 16 cubed table.
 *
 * The table maps a colour as it is shown to the colour it is shown as, as a strip authored in an
 * image editor does. A scene read from an sRGB target arrives decoded to linear light, so a
 * stage built with LINEAR_SCENE encodes it before the lookup. An sRGB target encodes what it
 * stores, so a stage built with LINEAR_TARGET decodes the result before writing it.
 *
 * A stage built with FLOAT_SCENE reads a floating-point scene, which holds light brighter than a
 * screen shows. It scales the light by the exposure and looks it up in the tone table, which
 * gives the light the screen gives off. That is encoded, and then graded like any other. The
 * exposure is pushed, or with FOLLOWED too it is read from a target of one texel.
 **/

#include "srgb.glsl"
#ifdef FLOAT_SCENE
#include "tone/shaper.glsl"
#endif

layout(set = 1, binding = 0) uniform sampler2D scene;
layout(set = 1, binding = 1) uniform sampler3D table;
#ifdef FLOAT_SCENE
layout(set = 1, binding = 2) uniform sampler3D tones;

#ifdef FOLLOWED
layout(set = 1, binding = 3) uniform sampler2D followed;  // the exposure, in stops
#else
layout(push_constant) uniform Exposure {
    float scale;  // what the scene's light is multiplied by
} exposure;
#endif
#endif

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;

// a colour of 0 or 1 would land on the edge of the outer texels rather than their centres, and
// be half filtered with the clamp. Scaling into the texel centres keeps the ends exact
const float size = 16.0;
const float scale = (size - 1.0) / size;
const float bias = 0.5 / size;

#ifdef FLOAT_SCENE
// the display value a scene's light is shown as
vec3 toned(vec3 light) {
    // a channel that is not a number or is below 0 counts as black. shaped() would clamp the
    // second, but what a clamp gives for the first is undefined
    light = mix(light, vec3(0.0), isnan(light));
    // into the texel centres, as the grade table is read
    const float entries = float(TONE_SIZE);
    vec3 given = texture(tones, (shaped(light) * (entries - 1.0) + 0.5) / entries).rgb;
    return display(clamp(given, 0.0, 1.0));
}
#endif

void main() {
    vec3 shown = texture(scene, uv).rgb;
#ifdef FLOAT_SCENE
#ifdef FOLLOWED
    shown = toned(shown * exp2(texelFetch(followed, ivec2(0), 0).r));
#else
    shown = toned(shown * exposure.scale);
#endif
#endif
#ifdef LINEAR_SCENE
    shown = display(shown);
#endif
    vec3 graded = texture(table, shown * scale + bias).rgb;
#ifdef LINEAR_TARGET
    graded = linear(graded);
#endif
    colour = vec4(graded, 1.0);
}
