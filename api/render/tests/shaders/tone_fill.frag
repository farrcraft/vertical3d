#version 450
#extension GL_GOOGLE_include_directive : require

/**
 * Fills the tone table as a flat picture: a slice for each blue, 16 slices to a row, with red
 * across a slice and green down it.
 **/

#include "../../shaders/tone/aces.glsl"
#include "../../shaders/tone/shaper.glsl"

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;

void main() {
    ivec2 at = ivec2(gl_FragCoord.xy);
    ivec2 slice = at / TONE_SIZE;
    ivec3 entry = ivec3(at % TONE_SIZE, (slice.y * 16) + slice.x);
    colour = displayLight(vec4(unshaped(vec3(entry) / float(TONE_SIZE - 1)), 1.0));
}
