#version 450
#extension GL_GOOGLE_include_directive : require

/**
 * How far a scene's light, put through the shader that fills the tone table, is from the answer
 * it was given. A texel of the first source holds the light and the same texel of the second holds
 * the answer, as display values. Each channel written is the difference, where 1 is TONE_RANGE
 * steps of 255.
 **/

#include "../../shaders/tone/aces.glsl"
#include "../../shaders/srgb.glsl"

layout(set = 1, binding = 0) uniform sampler2D lights;
layout(set = 1, binding = 1) uniform sampler2D answers;

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;

const float TONE_RANGE = 8.0;

void main() {
    ivec2 at = ivec2(gl_FragCoord.xy);
    vec3 given = displayLight(vec4(texelFetch(lights, at, 0).rgb, 1.0)).rgb;
    vec3 shown = display(clamp(given, 0.0, 1.0));
    vec3 error = abs(shown - texelFetch(answers, at, 0).rgb);
    colour = vec4(error * 255.0 / TONE_RANGE, 1.0);
}
