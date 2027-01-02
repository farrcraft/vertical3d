#version 450

/**
 * A full-screen pass that copies its source, a texel per pixel, with its colour multiplied by the
 * scale it is pushed. It brings light brighter than white into the range an 8-bit picture holds.
 **/

layout(set = 1, binding = 0) uniform sampler2D source;

layout(push_constant) uniform Push {
    float scale;
} push;

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;

void main() {
    vec4 light = texelFetch(source, ivec2(gl_FragCoord.xy), 0);
    colour = vec4(light.rgb * push.scale, light.a);
}
