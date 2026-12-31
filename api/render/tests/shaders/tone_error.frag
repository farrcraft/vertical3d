#version 450
#extension GL_GOOGLE_include_directive : require

/**
 * How far a scene's light, as it is shown, is from the answer it was given. A texel of the first
 * source holds the light and the same texel of the second holds the answer, as display values. Each
 * channel written is the difference, where 1 is TONE_RANGE steps of 255.
 *
 * Built with TABLE, the light is looked up between the entries of the table tone_fill.frag drew, by
 * the weights a sampler uses, which have 8 bits. Without it, the light goes through the shader that
 * fills the table.
 **/

#ifndef TABLE
#include "../../shaders/tone/aces.glsl"
#endif
#include "../../shaders/tone/shaper.glsl"
#include "../../shaders/srgb.glsl"

layout(set = 1, binding = 0) uniform sampler2D lights;
layout(set = 1, binding = 1) uniform sampler2D answers;
#ifdef TABLE
layout(set = 1, binding = 2) uniform sampler2D table;
#endif

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;

const float TONE_RANGE = 8.0;

#ifdef TABLE
vec3 entry(ivec3 at) {
    return texelFetch(table, ivec2(at.z % 16, at.z / 16) * TONE_SIZE + at.xy, 0).rgb;
}

vec3 toned(vec3 light) {
    vec3 place = shaped(light) * float(TONE_SIZE - 1);
    ivec3 low = min(ivec3(place), ivec3(TONE_SIZE - 2));
    vec3 weight = round((place - vec3(low)) * 256.0) / 256.0;
    vec3 sum = vec3(0.0);
    for (int corner = 0; corner < 8; corner++) {
        ivec3 step = ivec3(corner & 1, (corner >> 1) & 1, corner >> 2);
        vec3 part = mix(1.0 - weight, weight, vec3(step));
        sum += part.x * part.y * part.z * entry(low + step);
    }
    return sum;
}
#else
vec3 toned(vec3 light) {
    return displayLight(vec4(light, 1.0)).rgb;
}
#endif

void main() {
    ivec2 at = ivec2(gl_FragCoord.xy);
    vec3 shown = display(clamp(toned(texelFetch(lights, at, 0).rgb), 0.0, 1.0));
    vec3 error = abs(shown - texelFetch(answers, at, 0).rgb);
    colour = vec4(error * 255.0 / TONE_RANGE, 1.0);
}
