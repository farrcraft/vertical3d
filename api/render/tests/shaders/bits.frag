#version 450

/**
 * Writes the red of its source's first texel as it is stored: a pixel for each of the float's
 * bytes, from the lowest. A case drawing it into 4 by 1 pixels reads the float back exactly.
 **/

layout(set = 1, binding = 0) uniform sampler2D source;

layout(location = 0) in vec2 uv;
layout(location = 0) out vec4 colour;

void main() {
    uint bits = floatBitsToUint(texelFetch(source, ivec2(0), 0).r);
    uint shown = (bits >> (8 * int(gl_FragCoord.x))) & 255u;
    colour = vec4(vec3(float(shown) / 255.0), 1.0);
}
